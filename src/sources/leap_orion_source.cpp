#include "inputhub/sources/leap_orion_source.hpp"
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <algorithm>
#include <stdexcept>

namespace inputhub {
namespace {
using Create = decltype(&LeapCreateConnection);
using Open = decltype(&LeapOpenConnection);
using Poll = decltype(&LeapPollConnection);
using Destroy = decltype(&LeapDestroyConnection);
using GetNow = decltype(&LeapGetNow);
using RequestImages = decltype(&LeapRequestImages);
using CancelImages = decltype(&LeapCancelImageFrameRequest);
struct LeapLibrary {
    HMODULE module{};
    Create create{}; Open open{}; Poll poll{}; Destroy destroy{}; GetNow get_now{};
    RequestImages request_images{}; CancelImages cancel_images{};
    bool load(const std::string& path) {
        if(module)return create&&open&&poll&&destroy&&request_images&&cancel_images;
        std::wstring wide;
        if (!path.empty()) {
            const auto size = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
            wide.resize(size);
            MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wide.data(), size);
        }
        module = LoadLibraryW(path.empty() ? L"LeapC.dll" : wide.c_str());
        if (!module) return false;
        create = reinterpret_cast<Create>(GetProcAddress(module, "LeapCreateConnection"));
        open = reinterpret_cast<Open>(GetProcAddress(module, "LeapOpenConnection"));
        poll = reinterpret_cast<Poll>(GetProcAddress(module, "LeapPollConnection"));
        destroy = reinterpret_cast<Destroy>(GetProcAddress(module, "LeapDestroyConnection"));
        get_now = reinterpret_cast<GetNow>(GetProcAddress(module, "LeapGetNow"));
        request_images = reinterpret_cast<RequestImages>(GetProcAddress(module, "LeapRequestImages"));
        cancel_images = reinterpret_cast<CancelImages>(GetProcAddress(module, "LeapCancelImageFrameRequest"));
        return create && open && poll && destroy && request_images && cancel_images;
    }
    // The legacy service owns internal DLL threads. Keep its module loaded until
    // process teardown rather than unloading it on each source transition.
    ~LeapLibrary() = default;
};
Vec3 vector(const LEAP_VECTOR& v) { return {v.x, v.y, v.z}; }
}
LeapOrionSource::LeapOrionSource(Registry& registry, std::shared_ptr<Channel> channel)
    : registry_(registry), metrics_(channel->source_id, "leap_orion", channel) {
    const auto id = metrics_.status().id;
    const char* names[]{"presence", "tracking_id", "palm_position", "palm_velocity", "palm_normal",
        "palm_direction", "orientation/x", "orientation/y", "orientation/z", "orientation/w",
        "pinch_strength", "grab_strength", "pinch_distance", "grab_angle"};
    for (std::size_t hand = 0; hand < 2; ++hand) {
        const auto root = "/ih/v1/source/leap/" + id + (hand == 0 ? "/a/" : "/b/");
        for (std::size_t i = 0; i < 14; ++i) {
            const auto type = i == 0 ? SignalType::Boolean : i == 1 ? SignalType::Integer
                : (i >= 2 && i <= 5) ? SignalType::Vector3 : SignalType::Continuous;
            const auto level = i == 10 || i == 11 ? DataLevel::Normalized : DataLevel::Raw;
            const auto unit = i == 2 || i == 12 ? "mm" : i == 3 ? "mm/s" : i == 13 ? "radian" : "unitless";
            ids_[hand][i] = registry_.register_signal({root + names[i], names[i], id, type,
                level, unit, {}, level == DataLevel::Normalized ? std::optional<Range>{Range{0, 1}} : std::optional<Range>{},
                {{"hand_slot", hand == 0 ? "HAND A" : "HAND B"}, {"index_semantics", "not anatomical"}}});
        }
    }
    const auto root = "/ih/v1/source/leap/" + id + "/infrared/";
    const char* image_names[]{"frame_id", "width", "height", "bytes_per_pixel"};
    for (std::size_t i = 0; i < image_ids_.size(); ++i)
        image_ids_[i] = registry_.register_signal({root + image_names[i], image_names[i], id,
            SignalType::Integer, DataLevel::Raw, i == 0 ? "frame" : "pixel", {}, {},
            {{"stereo", "left/right original buffers available in native image history"}}});
}
LeapOrionSource::~LeapOrionSource() { stop();if(worker_.joinable()){worker_.request_stop();worker_.join();} }
void LeapOrionSource::configure(SourceConfig config) {
    std::string path;bool supplied=false;
    for (const auto& [key, value] : config) {
        if(key=="infrared"&&std::holds_alternative<bool>(value)){infrared_=std::get<bool>(value);continue;}
        if (key != "dll_path" || !std::holds_alternative<std::string>(value))
            throw std::invalid_argument("Unknown Leap option or wrong type: " + key);
        path = std::get<std::string>(value);supplied=true;
    }
    std::lock_guard lock(lifecycle_);
    if (active_) throw std::logic_error("Stop Leap before configuring");
    if(!supplied)return;
    if(worker_.joinable()&&path!=dll_path_)throw std::logic_error("Leap DLL path changes require restarting INPUT HUB");
    dll_path_ = std::move(path);
}
SourceConfig LeapOrionSource::configuration() const {
    std::lock_guard lock(lifecycle_);return {{"dll_path",dll_path_},{"infrared",infrared_.load()}};
}
void LeapOrionSource::start() {
    std::lock_guard lock(lifecycle_);
    if(!active_.exchange(true))resumed_=true;
    if (worker_.joinable()) return;
    worker_ = std::jthread([this](std::stop_token stop) { run(stop); });
}
void LeapOrionSource::stop() {
    active_=false;
    metrics_.connected(false);
}
void LeapOrionSource::reconnect() { stop(); start(); }
SourceStatus LeapOrionSource::status() const {
    auto result = metrics_.status();
    result.running = active_.load();
    if(!result.running)result.connected=false;
    return result;
}
std::optional<LeapNativeFrame> LeapOrionSource::latest_native_frame() const {
    std::lock_guard lifecycle(lifecycle_);if(worker_.joinable()&&!active_)return {};
    std::lock_guard lock(native_mutex_);
    return native_;
}
std::shared_ptr<const LeapNativeImage> LeapOrionSource::latest_native_image() const {
    std::lock_guard lock(native_mutex_);
    return image_history_.empty() ? nullptr : image_history_.back();
}
std::vector<std::shared_ptr<const LeapNativeImage>> LeapOrionSource::image_history() const {
    std::lock_guard lock(native_mutex_);
    return {image_history_.begin(), image_history_.end()};
}
void LeapOrionSource::ingest(const LEAP_TRACKING_EVENT& frame, Timestamp time, std::optional<double> latency) {
    if (frame.nHands && !frame.pHands) return;
    if (previous_frame_ && frame.tracking_frame_id > previous_frame_ + 1)
        metrics_.drop(static_cast<std::uint64_t>(frame.tracking_frame_id - previous_frame_ - 1));
    previous_frame_ = frame.tracking_frame_id;
    LeapNativeFrame native;
    native.frame_id = frame.tracking_frame_id;
    native.service_timestamp_us = frame.info.timestamp;
    native.received = time;
    for (std::size_t i = 0; i < 2 && i < frame.nHands; ++i) native.hands[i] = frame.pHands[i];
    { std::unique_lock lock(native_mutex_, std::try_to_lock); if (lock.owns_lock()) native_ = native; }
    if (latency) metrics_.latency_ms(*latency);
    metrics_.connected(true); metrics_.clear_error(); metrics_.tick(time);
    auto channel = metrics_.channel();
    for (std::size_t slot = 0; slot < 2; ++slot) {
        const auto* hand = slot < frame.nHands ? &frame.pHands[slot] : nullptr;
        const auto valid = hand != nullptr;
        const double confidence = valid ? std::clamp(static_cast<double>(hand->confidence), 0.0, 1.0) : 0;
        const auto& ids = ids_[slot];
        channel->publish(ids[0], {valid, Value{valid}, time, true, 1});
        if (!valid) {
            for (std::size_t i = 1; i < ids.size(); ++i) {
                const Value empty = i == 1 ? Value{std::int64_t{0}} : i <= 5 ? Value{Vec3{}} : Value{0.0};
                channel->publish(ids[i], {empty, {}, time, false, 0});
            }
            continue;
        }
        channel->publish(ids[1], {static_cast<std::int64_t>(hand->id), {}, time, true, confidence});
        channel->publish(ids[2], {vector(hand->palm.position), {}, time, true, confidence});
        channel->publish(ids[3], {vector(hand->palm.velocity), {}, time, true, confidence});
        channel->publish(ids[4], {vector(hand->palm.normal), {}, time, true, confidence});
        channel->publish(ids[5], {vector(hand->palm.direction), {}, time, true, confidence});
        const double orientation[]{hand->palm.orientation.x, hand->palm.orientation.y,
            hand->palm.orientation.z, hand->palm.orientation.w};
        for (std::size_t i = 0; i < 4; ++i)
            channel->publish(ids[6+i], {orientation[i], {}, time, true, confidence});
        channel->publish(ids[10], {static_cast<double>(hand->pinch_strength), Value{static_cast<double>(hand->pinch_strength)}, time, true, confidence});
        channel->publish(ids[11], {static_cast<double>(hand->grab_strength), Value{static_cast<double>(hand->grab_strength)}, time, true, confidence});
        channel->publish(ids[12], {static_cast<double>(hand->pinch_distance), {}, time, true, confidence});
        channel->publish(ids[13], {static_cast<double>(hand->grab_angle), {}, time, true, confidence});
    }
}
void LeapOrionSource::run(std::stop_token stop) noexcept {
    LeapLibrary library;
    std::string path;{std::lock_guard lock(lifecycle_);path=dll_path_;}
    while(!stop.stop_requested()&&!library.load(path)) {
        metrics_.error("Orion LeapC.dll unavailable; configure dll_path");
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    while (!stop.stop_requested()) {
        LEAP_CONNECTION connection{};
        if (library.create(nullptr, &connection) != eLeapRS_Success || !connection) {
            metrics_.error("Orion connection creation failed");
            std::this_thread::sleep_for(std::chrono::milliseconds(500)); continue;
        }
        if (library.open(connection) != eLeapRS_Success) {
            metrics_.error("Orion service unavailable"); library.destroy(connection);
            std::this_thread::sleep_for(std::chrono::milliseconds(500)); continue;
        }
        bool connected = false;
        std::vector<std::uint8_t> image_buffer(1);
        LEAP_IMAGE_FRAME_REQUEST_TOKEN image_token{};
        bool image_pending = false;
        while (!stop.stop_requested()) {
            LEAP_CONNECTION_MESSAGE message{}; message.size = sizeof(message);
            const auto result = library.poll(connection, 50, &message);
            if (result == eLeapRS_Timeout) continue;
            if (result != eLeapRS_Success) {
                metrics_.error("Orion polling failed (code " + std::to_string(static_cast<unsigned>(result)) + ")"); break;
            }
            switch (message.type) {
            case eLeapEventType_Connection: connected = true; metrics_.clear_error(); break;
            case eLeapEventType_Device: if(active_)metrics_.connected(true); metrics_.clear_error(); break;
            case eLeapEventType_ConnectionLost: case eLeapEventType_DeviceLost:
            case eLeapEventType_DeviceFailure:
                metrics_.connected(false); metrics_.error("Orion device/service disconnected"); connected = false; break;
            case eLeapEventType_Tracking:
                if (active_ && connected && message.tracking_event) {
                    if(resumed_.exchange(false))previous_frame_=0;
                    const auto time = Clock::now();
                    std::optional<double> latency;
                    if (library.get_now) latency = std::max(0.0, static_cast<double>(library.get_now() - message.tracking_event->info.timestamp) / 1000.0);
                    ingest(*message.tracking_event, time, latency);
                    if(!active_)metrics_.connected(false);
                    if (infrared_ && image_demand_ && !image_pending) {
                        LEAP_IMAGE_FRAME_DESCRIPTION request{};
                        request.frame_id = message.tracking_event->info.frame_id;
                        request.type = eLeapImageType_Raw;
                        request.buffer_len = image_buffer.size();
                        request.pBuffer = image_buffer.data();
                        image_pending = library.request_images(connection, &request, &image_token) == eLeapRS_Success;
                    }
                }
                break;
            case eLeapEventType_ImageRequestError:
                if (message.image_request_error_event) {
                    const auto& error = *message.image_request_error_event;
                    if (error.error == eLeapImageRequestError_InsufficientBuffer
                            && error.required_buffer_len <= 16 * 1024 * 1024)
                        image_buffer.resize(static_cast<std::size_t>(error.required_buffer_len));
                    else if (error.error == eLeapImageRequestError_ImagesDisabled)
                        metrics_.error("Leap infrared images disabled in Orion service settings");
                }
                image_pending = false;
                break;
            case eLeapEventType_ImageComplete:
                if (active_ && infrared_ && image_demand_ && image_pending && message.image_complete_event && message.image_complete_event->properties) {
                    const auto& image = *message.image_complete_event;
                    const auto& props = *image.properties;
                    const auto side_size = static_cast<std::uint64_t>(props.width) * props.height * props.bpp;
                    if (props.format == eLeapImageFormat_IR && side_size > 0
                            && side_size <= 8 * 1024 * 1024 && image.data_written >= side_size * 2
                            && image.data_written <= image_buffer.size()) {
                        auto native = std::make_shared<LeapNativeImage>();
                        native->frame_id = image.info.frame_id;
                        native->service_timestamp_us = image.info.timestamp;
                        native->received = Clock::now();
                        native->properties = props;
                        native->matrix_version = image.matrix_version;
                        native->infrared[0].assign(image_buffer.begin(), image_buffer.begin() + side_size);
                        native->infrared[1].assign(image_buffer.begin() + side_size, image_buffer.begin() + side_size * 2);
                        for (std::size_t side = 0; side < 2; ++side)
                            if (image.distortion_matrix[side]) native->distortion[side] = *image.distortion_matrix[side];
                        { std::lock_guard lock(native_mutex_);
                          image_history_.push_back(native);
                          if (image_history_.size() > 16) image_history_.pop_front(); }
                        // Metadata describes this received IR buffer. The original
                        // service timestamp remains untouched in native history.
                        const auto time = native->received;
                        const std::int64_t values[]{image.info.frame_id, props.width, props.height, props.bpp};
                        for (std::size_t i = 0; i < image_ids_.size(); ++i)
                            metrics_.channel()->publish(image_ids_[i], {values[i], {}, time, true, 1});
                    }
                }
                image_pending = false;
                break;
            case eLeapEventType_DroppedFrame: metrics_.drop(); break;
            default: break;
            }
            if(message.type==eLeapEventType_ConnectionLost||message.type==eLeapEventType_DeviceLost||message.type==eLeapEventType_DeviceFailure)break;
        }
        if (image_pending) library.cancel_images(connection, image_token);
        library.destroy(connection); metrics_.connected(false);
        if (!stop.stop_requested()) std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}
}
#endif
