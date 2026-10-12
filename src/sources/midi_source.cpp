#include "inputhub/sources/midi_source.hpp"
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <chrono>
#include <stdexcept>

namespace inputhub {
struct MidiSource::Impl {
    struct Raw { std::uint32_t word{}, driver_ms{}; Timestamp received{}; };
    struct Port {
        Impl* owner{};
        unsigned index{};
        std::string name;
        SpscQueue<Raw, 4096> queue;
        std::atomic<bool> disconnected{false};
        std::optional<Timestamp> driver_origin;
        std::uint32_t previous_driver_ms{};
        std::uint64_t driver_wraps{};
        HMIDIIN handle{};
        static void CALLBACK callback(HMIDIIN, UINT kind, DWORD_PTR instance, DWORD_PTR data, DWORD_PTR ms) {
            auto* port = reinterpret_cast<Port*>(instance);
            if (kind == MIM_DATA || kind == MIM_MOREDATA) {
                if (!port->queue.try_push({static_cast<std::uint32_t>(data),
                                           static_cast<std::uint32_t>(ms), Clock::now()}))
                    ++port->owner->overflows;
            } else if (kind == MIM_CLOSE) port->disconnected.store(true, std::memory_order_release);
        }
    };
    std::vector<std::unique_ptr<Port>> ports;
    std::atomic<std::uint64_t> overflows{0};
    std::atomic<unsigned> active_ports{0};
    static void close(Port& port) {
        if (!port.handle) return;
        midiInStop(port.handle);
        midiInReset(port.handle);
        midiInClose(port.handle);
        port.handle = nullptr;
    }
};
MidiSource::MidiSource(Registry& registry, std::shared_ptr<Channel> channel)
    : registry_(registry), metrics_(channel->source_id, "midi", channel), impl_(std::make_unique<Impl>()) {
    const auto id = metrics_.id();
    raw_id_ = registry_.register_signal({"/ih/v1/source/midi/" + id + "/raw_word",
        "Original MIDI short message (all ports)", id, SignalType::Integer, DataLevel::Raw,
        "uint32", {}, {}, {}});
}
MidiSource::~MidiSource() { stop(); }
unsigned MidiSource::active_port_count() const noexcept {
    return impl_->active_ports.load(std::memory_order_acquire);
}
std::vector<MidiDeviceInfo> MidiSource::enumerate() {
    std::vector<MidiDeviceInfo> result;
    for (UINT i = 0; i < midiInGetNumDevs(); ++i) {
        MIDIINCAPSW caps{};
        if (midiInGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            char utf8[512]{};
            WideCharToMultiByte(CP_UTF8, 0, caps.szPname, -1, utf8, sizeof(utf8), nullptr, nullptr);
            result.push_back({i, utf8});
        }
    }
    return result;
}
void MidiSource::configure(SourceConfig config) {
    std::optional<unsigned> selected;
    for (const auto& [key, value] : config) {
        if (key != "device_index" || !std::holds_alternative<std::int64_t>(value))
            throw std::invalid_argument("Unknown MIDI option or wrong type: " + key);
        const auto requested = std::get<std::int64_t>(value);
        if (requested < 0 || requested > 65535) throw std::invalid_argument("Invalid MIDI device index");
        selected = static_cast<unsigned>(requested);
    }
    std::lock_guard lock(lifecycle_);
    if (worker_.joinable()) throw std::logic_error("Stop MIDI before configuring");
    device_index_ = selected;
}
SourceConfig MidiSource::configuration() const {
    std::lock_guard lock(lifecycle_);
    return device_index_?SourceConfig{{"device_index",std::int64_t(*device_index_)}}:SourceConfig{};
}
void MidiSource::start() {
    std::lock_guard lock(lifecycle_);
    if (worker_.joinable()) return;
    worker_ = std::jthread([this](std::stop_token stop) { run(stop); });
}
void MidiSource::stop() {
    std::lock_guard lock(lifecycle_);
    if (worker_.joinable()) { worker_.request_stop(); worker_.join(); }
    metrics_.connected(false);
}
void MidiSource::reconnect() { stop(); start(); }
SourceStatus MidiSource::status() const {
    auto result = metrics_.status();
    result.dropped += impl_->overflows.load(std::memory_order_relaxed);
    std::lock_guard lock(lifecycle_);
    result.running = worker_.joinable();
    return result;
}
void MidiSource::run(std::stop_token stop) noexcept {
    auto last_scan = std::chrono::steady_clock::time_point{};
    while (!stop.stop_requested()) {
        const auto now = std::chrono::steady_clock::now();
        if (now - last_scan >= std::chrono::milliseconds(500)) {
            last_scan = now;
            const auto devices = enumerate();
            unsigned failures = 0;
            auto wanted = [this, &devices](const Impl::Port& port) {
                return std::any_of(devices.begin(), devices.end(), [&](const auto& device) {
                    return device.index == port.index && device.name == port.name
                        && (!device_index_ || *device_index_ == device.index);
                });
            };
            for (auto it = impl_->ports.begin(); it != impl_->ports.end();) {
                if ((*it)->disconnected.load(std::memory_order_acquire) || !wanted(**it)) {
                    Impl::close(**it);
                    it = impl_->ports.erase(it);
                } else ++it;
            }
            for (const auto& device : devices) {
                if (device_index_ && *device_index_ != device.index) continue;
                if (std::any_of(impl_->ports.begin(), impl_->ports.end(), [&](const auto& port) {
                    return port->index == device.index && port->name == device.name;
                })) continue;
                auto port = std::make_unique<Impl::Port>();
                port->owner = impl_.get();
                port->index = device.index;
                port->name = device.name;
                const auto opened = midiInOpen(&port->handle, port->index,
                    reinterpret_cast<DWORD_PTR>(&Impl::Port::callback),
                    reinterpret_cast<DWORD_PTR>(port.get()), CALLBACK_FUNCTION);
                if (opened != MMSYSERR_NOERROR) {
                    ++failures;
                    metrics_.error("MIDI port " + std::to_string(port->index) + " unavailable (WinMM "
                        + std::to_string(opened) + ")");
                    continue;
                }
                if (midiInStart(port->handle) != MMSYSERR_NOERROR) {
                    ++failures;
                    Impl::close(*port);
                    metrics_.error("MIDI port " + std::to_string(port->index) + " failed to start");
                    continue;
                }
                impl_->ports.push_back(std::move(port));
            }
            const bool connected = !impl_->ports.empty();
            impl_->active_ports.store(static_cast<unsigned>(impl_->ports.size()), std::memory_order_release);
            metrics_.connected(connected);
            if (failures) metrics_.error(std::to_string(failures) + " MIDI input port(s) could not be opened");
            else if (connected) metrics_.clear_error();
            else if (devices.empty()) metrics_.error("No MIDI input device available");
            else if (device_index_) metrics_.error("Selected MIDI input unavailable");
        }
        for (auto& port : impl_->ports) {
            Impl::Raw raw;
            unsigned count = 0;
            while (count++ < 512 && port->queue.try_pop(raw)) {
                if (port->driver_origin && raw.driver_ms < port->previous_driver_ms
                        && port->previous_driver_ms - raw.driver_ms > 0x80000000u)
                    ++port->driver_wraps;
                port->previous_driver_ms = raw.driver_ms;
                const auto extended_ms = static_cast<std::uint64_t>(raw.driver_ms)
                    + (port->driver_wraps << 32);
                if (!port->driver_origin)
                    port->driver_origin = raw.received - static_cast<Timestamp>(extended_ms * 1'000'000);
                const auto source_time = std::min(raw.received,
                    *port->driver_origin + static_cast<Timestamp>(extended_ms * 1'000'000));
                const auto message = decode_midi(raw.word, source_time, raw.driver_ms);
                try { publish(message, port->index, port->name); } catch (...) { metrics_.drop(); }
                metrics_.tick(raw.received);
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    for (auto& port : impl_->ports) Impl::close(*port);
    impl_->ports.clear();
    impl_->active_ports.store(0, std::memory_order_release);
    metrics_.connected(false);
}
void MidiSource::publish(const MidiMessage& message, unsigned port_index, const std::string& port_name) {
    const auto channel = metrics_.channel();
    channel->publish(raw_id_, {static_cast<std::int64_t>(message.raw), {}, message.received, true, 1});
    const auto port_path = "/port/" + std::to_string(port_index);
    const auto raw_path = "/ih/v1/source/midi/" + metrics_.id() + port_path + "/raw_word";
    auto found_raw = paths_.find(raw_path);
    if (found_raw == paths_.end()) {
        const auto id = registry_.register_signal({raw_path, port_name + " raw MIDI short message",
            metrics_.id(), SignalType::Integer, DataLevel::Raw, "uint32", {}, {},
            {{"port_name", port_name}, {"port_index", std::to_string(port_index)}}});
        found_raw = paths_.emplace(raw_path, id).first;
    }
    channel->publish(found_raw->second, {static_cast<std::int64_t>(message.raw), {},
        message.received, true, 1});
    const auto driver_path = "/ih/v1/source/midi/" + metrics_.id() + port_path + "/driver_timestamp_ms";
    auto driver = paths_.find(driver_path);
    if (driver == paths_.end()) {
        const auto id = registry_.register_signal({driver_path, port_name + " native driver time",
            metrics_.id(), SignalType::Integer, DataLevel::Raw, "ms", {}, {},
            {{"port_name", port_name}, {"clock", "WinMM timestamp since midiInStart"}}});
        driver = paths_.emplace(driver_path, id).first;
    }
    channel->publish(driver->second, {static_cast<std::int64_t>(message.driver_milliseconds), {},
        message.received, true, 1});
    if (message.kind == MidiKind::Unsupported) return;
    std::string suffix = "/channel/" + std::to_string(message.channel) + "/";
    bool event = false;
    Value value{0.0};
    SignalType type = SignalType::Continuous;
    DataLevel level = DataLevel::Normalized;
    switch (message.kind) {
    case MidiKind::NoteOn: suffix += "note_on"; event = true; value = std::int64_t{message.number}; break;
    case MidiKind::NoteOff: suffix += "note_off"; event = true; value = std::int64_t{message.number}; break;
    case MidiKind::ControlChange: suffix += "cc/" + std::to_string(message.number); value = message.value / 127.0; break;
    case MidiKind::PitchBend: suffix += "pitch_bend"; value = message.pitch_bend / 8192.0; break;
    case MidiKind::PolyAftertouch: suffix += "aftertouch/note/" + std::to_string(message.number); value = message.value / 127.0; break;
    case MidiKind::ChannelAftertouch: suffix += "aftertouch/channel"; value = message.value / 127.0; break;
    case MidiKind::ProgramChange: suffix += "program_change"; event = true; value = std::int64_t{message.value}; break;
    default: return;
    }
    if (event) { type = SignalType::Event; level = DataLevel::Events; }
    const auto root = std::string(event ? "/ih/v1/event/midi/" : "/ih/v1/source/midi/")
        + metrics_.id() + port_path + suffix;
    auto found = paths_.find(root);
    if (found == paths_.end()) {
        const auto range = event ? std::optional<Range>{} : message.kind == MidiKind::PitchBend
            ? std::optional<Range>{Range{-1, 1}} : std::optional<Range>{Range{0, 1}};
        const auto id = registry_.register_signal({root, port_name + suffix, metrics_.id(), type,
            level, event ? "event" : "unitless", {}, range,
            {{"port_name", port_name}, {"port_index", std::to_string(port_index)},
             {"raw_format", "winmm_short_word"}, {"driver_timestamp_unit", "ms"}}});
        found = paths_.emplace(root, id).first;
    }
    channel->publish(found->second, {value, Value{static_cast<std::int64_t>(message.raw)},
        message.received, true, 1});
}
}
#endif
