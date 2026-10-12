#include "inputhub/sources/leap_legacy_gesture_source.hpp"
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <Leap.h>
#include <algorithm>
#include <chrono>
#include <stdexcept>

namespace inputhub {
namespace {
Vec3 vector(const Leap::Vector& v) { return {v.x, v.y, v.z}; }
const char* type_name(Leap::Gesture::Type type) {
    switch (type) {
    case Leap::Gesture::TYPE_SWIPE: return "swipe";
    case Leap::Gesture::TYPE_CIRCLE: return "circle";
    case Leap::Gesture::TYPE_KEY_TAP: return "key_tap";
    case Leap::Gesture::TYPE_SCREEN_TAP: return "screen_tap";
    default: return "unknown";
    }
}
const char* state_name(Leap::Gesture::State state) {
    switch (state) {
    case Leap::Gesture::STATE_START: return "start";
    case Leap::Gesture::STATE_UPDATE: return "update";
    case Leap::Gesture::STATE_STOP: return "stop";
    default: return "unknown";
    }
}
}
LeapLegacyGestureSource::LeapLegacyGestureSource(Registry& registry, std::shared_ptr<Channel> channel)
    : registry_(registry), metrics_(channel->source_id, "leap_gestures", channel) {}
LeapLegacyGestureSource::~LeapLegacyGestureSource() { stop();if(worker_.joinable()){worker_.request_stop();worker_.join();} }
void LeapLegacyGestureSource::configure(SourceConfig config) {
    if (!config.empty()) throw std::invalid_argument("Legacy Leap gesture adapter has no options");
}
void LeapLegacyGestureSource::start() {
    std::lock_guard lock(lifecycle_);
    active_=true;
    if (!worker_.joinable()) worker_ = std::jthread([this](std::stop_token stop) { run(stop); });
}
void LeapLegacyGestureSource::stop() {
    active_=false;
    metrics_.connected(false);
}
void LeapLegacyGestureSource::reconnect() { stop(); start(); }
SourceStatus LeapLegacyGestureSource::status() const {
    auto result = metrics_.status();
    result.running = active_.load();
    if(!result.running)result.connected=false;
    return result;
}
std::vector<LeapLegacyGesture> LeapLegacyGestureSource::recent_gestures() const {
    std::lock_guard lock(history_mutex_);
    return {history_.begin(), history_.end()};
}
void LeapLegacyGestureSource::run(std::stop_token stop) noexcept {
    wchar_t path[MAX_PATH]{};
    const auto length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dll(path, length);
    const auto slash = dll.find_last_of(L"\\/");
    dll = dll.substr(0, slash + 1) + L"Leap.dll";
    HMODULE module{};while(!stop.stop_requested()&&!module){module=LoadLibraryW(dll.c_str());if(!module){metrics_.error("Legacy Orion Leap.dll unavailable");std::this_thread::sleep_for(std::chrono::milliseconds(500));}}
    if(!module)return;
    try {
        Leap::Controller controller;
        controller.enableGesture(Leap::Gesture::TYPE_SWIPE);
        controller.enableGesture(Leap::Gesture::TYPE_CIRCLE);
        controller.enableGesture(Leap::Gesture::TYPE_KEY_TAP);
        controller.enableGesture(Leap::Gesture::TYPE_SCREEN_TAP);
        std::int64_t previous_frame = -1;
        while (!stop.stop_requested()) {
            if(!active_){metrics_.connected(false);std::this_thread::sleep_for(std::chrono::milliseconds(50));continue;}
            if (!controller.isConnected()) {
                metrics_.connected(false);
                metrics_.error("Legacy Orion service/device unavailable");
                previous_frame = -1;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
            metrics_.connected(true); metrics_.clear_error();
            const auto frame = controller.frame();
            if (!frame.isValid() || frame.id() == previous_frame) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2)); continue;
            }
            previous_frame = frame.id();
            const auto now_us = controller.now();
            const auto time = Clock::now() - std::max<std::int64_t>(0, now_us - frame.timestamp()) * 1000;
            metrics_.tick(time);
            const auto gestures = frame.gestures();
            for (int i = 0; i < gestures.count(); ++i) {
                const auto gesture = gestures[i];
                LeapLegacyGesture native;
                native.id = gesture.id(); native.frame_id = frame.id();
                native.service_timestamp_us = frame.timestamp(); native.timestamp = time;
                native.duration_us = gesture.duration();
                native.type = type_name(gesture.type()); native.state = state_name(gesture.state());
                if (gesture.type() == Leap::Gesture::TYPE_SWIPE) {
                    const Leap::SwipeGesture swipe(gesture);
                    native.position = vector(swipe.position()); native.direction = vector(swipe.direction());
                    native.speed = swipe.speed();
                } else if (gesture.type() == Leap::Gesture::TYPE_CIRCLE) {
                    const Leap::CircleGesture circle(gesture);
                    native.position = vector(circle.center()); native.direction = vector(circle.normal());
                    native.radius = circle.radius(); native.progress = circle.progress();
                } else if (gesture.type() == Leap::Gesture::TYPE_KEY_TAP) {
                    const Leap::KeyTapGesture tap(gesture);
                    native.position = vector(tap.position()); native.direction = vector(tap.direction());
                    native.progress = tap.progress();
                } else if (gesture.type() == Leap::Gesture::TYPE_SCREEN_TAP) {
                    const Leap::ScreenTapGesture tap(gesture);
                    native.position = vector(tap.position()); native.direction = vector(tap.direction());
                    native.progress = tap.progress();
                }
                { std::lock_guard lock(history_mutex_);
                  history_.push_back(native);
                  if (history_.size() > 1024) history_.pop_front(); }
                const auto path = "/ih/v1/event/leap/" + metrics_.id() + "/" + native.type + "/" + native.state;
                auto found = paths_.find(path);
                if (found == paths_.end()) {
                    const auto id = registry_.register_signal({path, native.type + " " + native.state,
                        metrics_.id(), SignalType::Event, DataLevel::Events, "gesture", {}, {},
                        {{"recognizer", "Orion 3.2.1 legacy Leap.dll"}, {"timestamp", "original service frame"}}});
                    found = paths_.emplace(path, id).first;
                }
                metrics_.channel()->publish(found->second,
                    {static_cast<std::int64_t>(native.id), {}, time, true, 1});
            }
        }
    } catch (...) { metrics_.error("Legacy Leap gesture adapter failed"); }
    metrics_.connected(false);
    // Keep the legacy SDK module loaded until process teardown: its internal
    // service threads may outlive a Controller instance.
}
}
#endif
