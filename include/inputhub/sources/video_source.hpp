#pragma once
#include "inputhub/sources/detail/metrics.hpp"
#include "inputhub/sources/temporal_video_buffer.hpp"
#include <memory>

namespace inputhub {
struct VideoMode { int width{}, height{}; double minimum_fps{}, maximum_fps{}; };
struct VideoDeviceInfo { std::string id, description; std::vector<VideoMode> modes; bool is_default{}; };
class VideoSource final : public Source {
public:
    VideoSource(Registry& registry, std::shared_ptr<Channel> channel);
    ~VideoSource() override;
    static std::vector<VideoDeviceInfo> enumerate();
    void configure(SourceConfig config) override;
    void start() override;
    void stop() override;
    void reconnect() override;
    SourceStatus status() const override;
    SourceConfig configuration() const override;
    struct Playback {bool available{},playing{},paused{},loop{};double position{},duration{},speed{1};};
    Playback playback() const;
    void playFile();
    void pauseFile();
    void stopFile();
    void seekFile(double seconds);
    void setFileSpeed(double speed);
    void setFileLoop(bool enabled);
    TemporalVideoBuffer& frames() noexcept { return frames_; }
    const TemporalVideoBuffer& frames() const noexcept { return frames_; }
    struct Settings {
        std::string device_id; // Qt device id encoded as hex; empty selects default
        std::string file_path;bool file_loop{true};
        int width{}, height{}; // 0 uses backend preferred mode
        double fps{}; // 0 uses backend preferred rate; otherwise require supported mode
        int analysis_width{320}, analysis_height{180}; // retained separately, not applied to acquisition
    };
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    SourceMetrics metrics_;
    TemporalVideoBuffer frames_;
    std::array<SignalId, 4> ids_{};
    Settings settings_;
    mutable std::mutex lifecycle_;
    bool started_{};
};
}
