#pragma once
#include "inputhub/sources/detail/metrics.hpp"
#include <LeapC.h>
#include <array>
#include <optional>
#include <deque>
#include <vector>

namespace inputhub {
struct LeapNativeFrame {
    std::int64_t frame_id{}, service_timestamp_us{};
    Timestamp received{};
    std::array<std::optional<LEAP_HAND>, 2> hands;
};
struct LeapNativeImage {
    std::int64_t frame_id{}, service_timestamp_us{};
    Timestamp received{};
    LEAP_IMAGE_PROPERTIES properties{};
    std::array<std::vector<std::uint8_t>, 2> infrared;
    std::array<std::optional<LEAP_DISTORTION_MATRIX>, 2> distortion;
    std::uint64_t matrix_version{};
};
class LeapOrionSource final : public Source {
public:
    LeapOrionSource(Registry& registry, std::shared_ptr<Channel> channel);
    ~LeapOrionSource() override;
    void configure(SourceConfig config) override;
    void start() override;
    void stop() override;
    void reconnect() override;
    SourceStatus status() const override;
    SourceConfig configuration() const override;
    void set_image_demand(bool enabled) override { image_demand_=enabled; }
    bool images_enabled()const {return infrared_.load();}
    std::optional<LeapNativeFrame> latest_native_frame() const;
    std::shared_ptr<const LeapNativeImage> latest_native_image() const;
    std::vector<std::shared_ptr<const LeapNativeImage>> image_history() const;
    // Ingest boundary is testable without a device; production uses LeapPollConnection.
    void ingest(const LEAP_TRACKING_EVENT& frame, Timestamp received, std::optional<double> latency_ms = {});
private:
    void run(std::stop_token stop) noexcept;
    Registry& registry_;
    SourceMetrics metrics_;
    std::array<std::array<SignalId, 14>, 2> ids_{};
    std::array<SignalId, 4> image_ids_{};
    mutable std::mutex lifecycle_, native_mutex_;
    std::optional<LeapNativeFrame> native_;
    std::deque<std::shared_ptr<const LeapNativeImage>> image_history_;
    std::jthread worker_;
    std::atomic<bool> active_{false},infrared_{false},resumed_{true},image_demand_{true};
    std::string dll_path_;
    std::int64_t previous_frame_{};
};
}
