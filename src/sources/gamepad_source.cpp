#include "inputhub/sources/gamepad_source.hpp"
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <GameInput.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <unordered_map>

namespace inputhub {
namespace {
HRESULT create_gameinput(IGameInput** api){
    // GameInput is optional: missing system runtime must not prevent app launch.
    static const HMODULE module=LoadLibraryExW(L"GameInput.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    using Create=HRESULT(WINAPI*)(IGameInput**);
    static const auto create=module?reinterpret_cast<Create>(GetProcAddress(module,"GameInputCreate")):nullptr;
    return create?create(api):E_NOINTERFACE;
}
std::string device_name(const GameInputDeviceInfo* info, unsigned slot) {
    return "controller/" + std::to_string(slot) + "/vid_" + std::to_string(info->vendorId)
        + "_pid_" + std::to_string(info->productId);
}
}
struct GamepadSource::Impl {
    struct Device { IGameInputDevice* handle{}; unsigned slot{}; std::uint64_t sequence{};
        bool has_reading{}; std::vector<bool> buttons; std::uint32_t gamepad_buttons{}; };
    IGameInput* api{};
    Timestamp clock_offset{};
    GameInputCallbackToken callback{};
    std::mutex mutex;
    std::vector<Device> devices;
    unsigned next_slot{};
    std::unordered_map<std::string, SignalId> signals;
    void reset() {
        if (api && callback) { api->UnregisterCallback(callback, 1'000'000); callback = 0; }
        std::lock_guard lock(mutex);
        for (auto& entry : devices) entry.handle->Release();
        devices.clear();
        if (api) { api->Release(); api = nullptr; }
    }
    static void CALLBACK changed(GameInputCallbackToken, void* context, IGameInputDevice* device,
        std::uint64_t, GameInputDeviceStatus current, GameInputDeviceStatus) {
        auto& self = *static_cast<Impl*>(context);
        std::lock_guard lock(self.mutex);
        const auto it = std::find_if(self.devices.begin(), self.devices.end(),
            [device](const Device& entry) { return entry.handle == device; });
        if (current & GameInputDeviceConnected) {
            if (it == self.devices.end() && self.devices.size() < 16) {
                device->AddRef();
                self.devices.push_back({device, self.next_slot++});
            }
        } else if (it != self.devices.end()) {
            it->handle->Release();
            self.devices.erase(it);
        }
    }
    ~Impl() { reset(); }
};
GamepadSource::GamepadSource(Registry& registry, std::shared_ptr<Channel> channel)
    : registry_(registry), metrics_(channel->source_id, "gamepad", channel), impl_(std::make_unique<Impl>()) {}
GamepadSource::~GamepadSource() { stop(); }
std::vector<GamepadDeviceInfo> GamepadSource::enumerate() {
    std::vector<GamepadDeviceInfo> result;
    IGameInput* api{};
    if (FAILED(create_gameinput(&api))) return result;
    struct State { std::vector<GamepadDeviceInfo>* result; } state{&result};
    GameInputCallbackToken token{};
    const auto callback = [](GameInputCallbackToken, void* context, IGameInputDevice* device,
        std::uint64_t, GameInputDeviceStatus current, GameInputDeviceStatus) {
        if (!(current & GameInputDeviceConnected)) return;
        const auto* info = device->GetDeviceInfo();
        auto& list = *static_cast<State*>(context)->result;
        list.push_back({device_name(info, static_cast<unsigned>(list.size())), info->vendorId,
            info->productId, info->controllerAxisCount, info->controllerButtonCount});
    };
    if (SUCCEEDED(api->RegisterDeviceCallback(nullptr,
            static_cast<GameInputKind>(GameInputKindController | GameInputKindGamepad),
            GameInputDeviceConnected, GameInputBlockingEnumeration, &state, callback, &token)))
        api->UnregisterCallback(token, 1'000'000);
    api->Release();
    return result;
}
void GamepadSource::configure(SourceConfig config) {
    if (!config.empty()) throw std::invalid_argument("Gamepad adapter has no options");
}
void GamepadSource::start() {
    std::lock_guard lock(lifecycle_);
    if (!worker_.joinable()) worker_ = std::jthread([this](std::stop_token stop) { run(stop); });
}
void GamepadSource::stop() {
    std::lock_guard lock(lifecycle_);
    if (worker_.joinable()) { worker_.request_stop(); worker_.join(); }
    metrics_.connected(false);
}
void GamepadSource::reconnect() { stop(); start(); }
SourceStatus GamepadSource::status() const {
    auto value = metrics_.status();
    std::lock_guard lock(lifecycle_); value.running = worker_.joinable();
    return value;
}
void GamepadSource::run(std::stop_token stop) {
    if (FAILED(create_gameinput(&impl_->api))) {
        metrics_.error("Windows GameInput unavailable"); return;
    }
    impl_->clock_offset=Clock::now()-static_cast<Timestamp>(impl_->api->GetCurrentTimestamp()*1000);
    if (FAILED(impl_->api->RegisterDeviceCallback(nullptr,
            static_cast<GameInputKind>(GameInputKindController | GameInputKindGamepad),
            GameInputDeviceConnected, GameInputBlockingEnumeration, impl_.get(),
            &Impl::changed, &impl_->callback))) {
        metrics_.error("GameInput device discovery failed"); impl_->reset(); return;
    }
    while (!stop.stop_requested()) {
      {
        std::lock_guard lock(impl_->mutex);
        metrics_.connected(!impl_->devices.empty());
        if (impl_->devices.empty()) metrics_.error("No game controller recognized by Windows GameInput");
        else metrics_.clear_error();
        for (auto& device : impl_->devices) {
            IGameInputReading* reading{};
            auto result = impl_->api->GetCurrentReading(GameInputKindGamepad, device.handle, &reading);
            if (FAILED(result)) result = impl_->api->GetCurrentReading(GameInputKindController, device.handle, &reading);
            if (FAILED(result) || !reading) {
                metrics_.error("GameInput reading unavailable (HRESULT " + std::to_string(static_cast<unsigned>(result)) + ")");
                continue;
            }
            metrics_.clear_error();
            const auto seq = reading->GetSequenceNumber(reading->GetInputKind());
            if (device.has_reading && seq > device.sequence + 1) metrics_.drop(seq - device.sequence - 1);
            const bool had_reading=device.has_reading;
            device.has_reading = true;
            device.sequence = seq;
            const auto time = Clock::now();
            const auto native_stamp=reading->GetTimestamp();
            const auto event_time=std::clamp(impl_->clock_offset+static_cast<Timestamp>(native_stamp*1000),Timestamp{0},time);
            const auto* info = device.handle->GetDeviceInfo();
            const auto root = "/ih/v1/source/gamepad/" + metrics_.id() + "/" + device_name(info, device.slot);
            auto publish = [&](const std::string& suffix, Value value, SignalType type, DataLevel level,
                               std::optional<Value> raw = {}) {
                const auto path = level == DataLevel::Events
                    ? "/ih/v1/event/gamepad/" + metrics_.id() + "/" + device_name(info, device.slot) + suffix
                    : root + suffix;
                auto it = impl_->signals.find(path);
                if (it == impl_->signals.end()) {
                    auto id = registry_.register_signal({path, suffix, metrics_.id(), type, level,
                        "unitless", {}, {}, {{"vendor_id", std::to_string(info->vendorId)},
                        {"product_id", std::to_string(info->productId)}}});
                    it = impl_->signals.emplace(path, id).first;
                }
                metrics_.channel()->publish(it->second, {value, raw, level==DataLevel::Events?event_time:time, true, 1});
            };
            publish("/reading_timestamp_us",static_cast<std::int64_t>(native_stamp),SignalType::Integer,DataLevel::Raw);
            std::array<float, 32> axes{};
            const auto axes_count = reading->GetControllerAxisState(static_cast<std::uint32_t>(axes.size()), axes.data());
            for (unsigned i = 0; i < std::min(axes_count, static_cast<std::uint32_t>(axes.size())); ++i)
                publish("/axis/" + std::to_string(i), static_cast<double>(axes[i]),
                    SignalType::Continuous, DataLevel::Raw);
            std::array<bool, 64> buttons{};
            const auto button_count = reading->GetControllerButtonState(static_cast<std::uint32_t>(buttons.size()), buttons.data());
            if (device.buttons.size() < button_count) device.buttons.resize(std::min(button_count, static_cast<std::uint32_t>(buttons.size())));
            for (unsigned i = 0; i < std::min(button_count, static_cast<std::uint32_t>(buttons.size())); ++i) {
                publish("/button/" + std::to_string(i), buttons[i], SignalType::Boolean, DataLevel::Raw);
                if (had_reading && device.buttons[i] != buttons[i])
                    publish("/button/" + std::to_string(i) + (buttons[i] ? "/down" : "/up"),
                        buttons[i], SignalType::Event, DataLevel::Events);
                device.buttons[i] = buttons[i];
            }
            GameInputGamepadState pad{};
            if (reading->GetGamepadState(&pad)) {
                publish("/gamepad/buttons", static_cast<std::int64_t>(pad.buttons), SignalType::Integer, DataLevel::Raw);
                const std::array<std::pair<const char*, float>, 6> values{{
                    {"left_trigger", pad.leftTrigger}, {"right_trigger", pad.rightTrigger},
                    {"left_x", pad.leftThumbstickX}, {"left_y", pad.leftThumbstickY},
                    {"right_x", pad.rightThumbstickX}, {"right_y", pad.rightThumbstickY}}};
                for (const auto& [name, value] : values)
                    publish(std::string("/gamepad/") + name, static_cast<double>(value),
                        SignalType::Continuous, DataLevel::Raw);
                const auto changed = static_cast<std::uint32_t>(pad.buttons) ^ device.gamepad_buttons;
                for (unsigned bit = 0; bit < 32; ++bit) if (had_reading && (changed & (1u << bit))) {
                    const bool down = (static_cast<std::uint32_t>(pad.buttons) & (1u << bit)) != 0;
                    publish("/gamepad/button/" + std::to_string(bit) + (down ? "/down" : "/up"),
                        down, SignalType::Event, DataLevel::Events);
                }
                device.gamepad_buttons = static_cast<std::uint32_t>(pad.buttons);
            }
            metrics_.tick(time);
            reading->Release();
        }
      }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    impl_->reset();
    metrics_.connected(false);
}
}
#endif
