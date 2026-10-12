#include "inputhub/sources/synthetic.hpp"
#include <numbers>
#include <limits>
#include <random>
#include <stdexcept>

namespace inputhub {
SyntheticSource::SyntheticSource(Registry& registry, std::shared_ptr<Channel> channel)
    : channel_(std::move(channel)) {
    if (!channel_) throw std::invalid_argument("Channel required");
    const std::array<std::string, 9> names{"sine", "triangle", "saw", "random", "noise", "pulse", "xy_circle", "presence", "trigger"};
    for (std::size_t i = 0; i < names.size(); ++i) {
        SignalDescriptor descriptor;
        descriptor.path = (i == 8 ? "/ih/v1/event/synthetic/" : "/ih/v1/source/synthetic/")
            + channel_->source_id + "/" + names[i];
        descriptor.source_id = channel_->source_id;
        descriptor.name = names[i];
        descriptor.unit = "unitless";
        descriptor.type = i == 8 ? SignalType::Event : i == 6 ? SignalType::Vector2
            : (i == 5 || i == 7) ? SignalType::Boolean : SignalType::Continuous;
        descriptor.level = i == 8 ? DataLevel::Events : DataLevel::Normalized;
        if (i != 8) descriptor.normalized_range = Range{0, 1};
        descriptor.metadata = {{"generator", names[i]}, {"raw_unit", "unitless"},
            {"description", "Hardware-free diagnostic test signal"}};
        signals_[i] = registry.register_signal(std::move(descriptor));
    }
}
SyntheticSource::~SyntheticSource() { stop(); }
SourceConfig SyntheticSource::configuration() const {
    std::lock_guard lock(lifecycle_);
    return {{"update_hz",config_.update_hz},{"frequency_hz",config_.frequency_hz},
        {"seed",std::int64_t(config_.seed)}};
}
void SyntheticSource::configure(SourceConfig config) {
    SyntheticConfig typed;
    for (const auto& [key, value] : config) {
        if (key == "update_hz" && std::holds_alternative<double>(value)) typed.update_hz = std::get<double>(value);
        else if (key == "frequency_hz" && std::holds_alternative<double>(value)) typed.frequency_hz = std::get<double>(value);
        else if (key == "seed" && std::holds_alternative<std::int64_t>(value)) {
            const auto seed = std::get<std::int64_t>(value);
            if (seed < 0 || seed > std::numeric_limits<std::uint32_t>::max()) throw std::invalid_argument("Seed outside uint32 range");
            typed.seed = static_cast<std::uint32_t>(seed);
        } else throw std::invalid_argument("Unknown source option or wrong option type: " + key);
    }
    configure(typed);
}
void SyntheticSource::configure(SyntheticConfig config) {
    if (!std::isfinite(config.update_hz) || config.update_hz < 1 || config.update_hz > 2000
        || !std::isfinite(config.frequency_hz) || config.frequency_hz <= 0
        || config.frequency_hz > config.update_hz / 4)
        throw std::invalid_argument("Rate must be 1..2000 Hz; frequency must be >0 and <= rate/4");
    std::lock_guard lock(lifecycle_);
    if (worker_.joinable()) throw std::logic_error("Stop source before configuring");
    config_ = config;
}
void SyntheticSource::start() { std::lock_guard lock(lifecycle_); start_locked(); }
void SyntheticSource::stop() { std::lock_guard lock(lifecycle_); stop_locked(); }
void SyntheticSource::reconnect() { std::lock_guard lock(lifecycle_); stop_locked(); start_locked(); }
void SyntheticSource::start_locked() {
    if (worker_.joinable()) return;
    failed_ = false;
    channel_->connected.store(true, std::memory_order_release);
    try { worker_ = std::jthread([this, config = config_](std::stop_token stop) { run(stop, config); }); }
    catch (...) { channel_->connected = false; failed_ = true; throw; }
}
void SyntheticSource::stop_locked() {
    if (worker_.joinable()) {
        worker_.request_stop();
        wake_.notify_all();
        worker_.join();
    }
    channel_->connected.store(false, std::memory_order_release);
    actual_hz_ = 0;
}
SourceStatus SyntheticSource::status() const {
    SourceStatus result;
    result.id = channel_->source_id;
    result.type = "synthetic";
    result.connected = channel_->connected.load();
    result.running = result.connected;
    result.dropped = channel_->dropped.load();
    result.overruns = overruns_.load();
    result.health = failed_ ? SourceHealth::Error : !result.connected ? SourceHealth::Stopped
        : result.dropped ? SourceHealth::Degraded : SourceHealth::Running;
    result.update_hz = actual_hz_.load();
    result.last_update = last_update_.load();
    result.age_ns = result.last_update ? Clock::now() - result.last_update : 0;
    if (failed_) result.error = "Synthetic worker failed";
    return result;
}
void SyntheticSource::run(std::stop_token stop, SyntheticConfig config) noexcept {
    try {
        std::mt19937 random(config.seed);
        std::uniform_real_distribution<double> uniform(-1, 1);
        const auto begin = Clock::now();
        const auto period = std::chrono::nanoseconds(static_cast<Timestamp>(1e9 / config.update_hz));
        auto deadline = std::chrono::steady_clock::now();
        std::int64_t last_cycle = 0, last_random_step = -1;
        double held_random = 0;
        Timestamp rate_begin = begin;
        std::uint64_t ticks = 0;
        while (!stop.stop_requested()) {
            const auto now = Clock::now();
            const double cycles = static_cast<double>(now - begin) * 1e-9 * config.frequency_hz;
            const auto cycle = static_cast<std::int64_t>(cycles);
            const double phase = cycles - static_cast<double>(cycle);
            const auto random_step = static_cast<std::int64_t>(cycles * 4);
            if (random_step != last_random_step) { held_random = uniform(random); last_random_step = random_step; }
            const double angle = phase * 2 * std::numbers::pi;
            const std::array<double, 5> raw{std::sin(angle), 1 - 4 * std::abs(phase - 0.5),
                2 * phase - 1, held_random, uniform(random)};
            for (std::size_t i = 0; i < raw.size(); ++i)
                channel_->publish(signals_[i], {(raw[i] + 1) * 0.5, Value{raw[i]}, now, true, 1});
            const bool pulse = phase < 0.2;
            channel_->publish(signals_[5], {pulse, Value{pulse}, now, true, 1});
            const Vec2 xy{std::cos(angle), std::sin(angle)};
            channel_->publish(signals_[6], {Vec2{(xy.x + 1) * 0.5, (xy.y + 1) * 0.5}, Value{xy}, now, true, 1});
            const bool presence = cycle % 4 < 3;
            channel_->publish(signals_[7], {presence, Value{presence}, now, true, 1});
            if (cycle > last_cycle) {
                channel_->publish(signals_[8], {cycle, Value{cycle}, now, true, 1});
                last_cycle = cycle;
            }
            last_update_.store(now);
            ++ticks;
            if (now - rate_begin >= 250'000'000) {
                actual_hz_ = static_cast<double>(ticks) * 1e9 / static_cast<double>(now - rate_begin);
                ticks = 0;
                rate_begin = now;
            }
            deadline += period;
            if (deadline < std::chrono::steady_clock::now()) {
                ++overruns_;
                deadline = std::chrono::steady_clock::now() + period;
            }
            std::unique_lock lock(wait_mutex_);
            wake_.wait_until(lock, stop, deadline, [] { return false; });
        }
    } catch (...) {
        failed_ = true;
        channel_->connected.store(false, std::memory_order_release);
    }
}
}
