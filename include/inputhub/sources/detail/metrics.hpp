#pragma once
#include "inputhub/sources/source.hpp"
#include "inputhub/core/engine.hpp"
#include <atomic>

namespace inputhub {
// Shared status bookkeeping for acquisition adapters. Only the producer calls tick().
class SourceMetrics {
public:
    SourceMetrics(std::string id, std::string type, std::shared_ptr<Channel> channel)
        : id_(std::move(id)), type_(std::move(type)), channel_(std::move(channel)) {}
    void connected(bool value) noexcept { channel_->connected.store(value, std::memory_order_release); }
    void tick(Timestamp time) noexcept {
        last_.store(time, std::memory_order_relaxed);
        ++ticks_;
        if (time - window_start_ >= 250'000'000) {
            rate_.store(static_cast<double>(ticks_) * 1e9 / static_cast<double>(time - window_start_));
            window_start_ = time; ticks_ = 0;
        }
    }
    void error(std::string message) {
        error_.store(message.empty() ? nullptr : std::make_shared<const std::string>(std::move(message)), std::memory_order_release);
    }
    void clear_error() noexcept { error_.store(nullptr, std::memory_order_release); }
    void drop(std::uint64_t count = 1) noexcept { dropped_.fetch_add(count, std::memory_order_relaxed); }
    void latency_ms(double value) noexcept { latency_ms_.store(value, std::memory_order_relaxed); }
    SourceStatus status() const {
        SourceStatus result;
        result.id = id_; result.type = type_;
        result.connected = channel_->connected.load(std::memory_order_acquire);
        result.last_update = last_.load(std::memory_order_relaxed);
        result.age_ns = result.last_update ? Clock::now() - result.last_update : 0;
        result.update_hz = result.connected ? rate_.load(std::memory_order_relaxed) : 0;
        result.dropped = dropped_.load(std::memory_order_relaxed) + channel_->dropped.load(std::memory_order_relaxed);
        const auto latency = latency_ms_.load(std::memory_order_relaxed);
        if (latency >= 0) result.latency_ms = latency;
        if (const auto current_error = error_.load(std::memory_order_acquire)) result.error = *current_error;
        result.health = !result.error.empty() ? SourceHealth::Error : !result.connected ? SourceHealth::Stopped
            : result.dropped ? SourceHealth::Degraded : SourceHealth::Running;
        return result;
    }
    std::shared_ptr<Channel> channel() const noexcept { return channel_; }
    const std::string& id() const noexcept { return id_; }
private:
    std::string id_, type_;
    std::shared_ptr<Channel> channel_;
    std::atomic<Timestamp> last_{0};
    std::atomic<double> rate_{0};
    std::atomic<std::uint64_t> dropped_{0};
    std::atomic<double> latency_ms_{-1};
    Timestamp window_start_{Clock::now()};
    std::uint64_t ticks_{};
    std::atomic<std::shared_ptr<const std::string>> error_{nullptr};
};
}
