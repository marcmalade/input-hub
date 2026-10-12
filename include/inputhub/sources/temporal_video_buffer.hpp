#pragma once
#include "inputhub/core/signal.hpp"
#include <QImage>
#include <deque>
#include <mutex>

namespace inputhub {
struct VideoFrame {
    QImage image; // acquisition pixels, without analysis resizing or processing
    Timestamp timestamp{};
    std::uint64_t sequence{};
    std::optional<Timestamp> source_time_ns; // untouched camera/player presentation time
    bool still{}; // one loaded image; no invented video cadence or temporal references
};
// Thread-safe bounded history; query by elapsed nanoseconds, never frame count.
class TemporalVideoBuffer {
public:
    explicit TemporalVideoBuffer(std::size_t max_frames = 64,
                                 std::size_t max_bytes = 96 * 1024 * 1024);
    bool try_push(VideoFrame frame);
    std::optional<VideoFrame> nearest(Timestamp target) const;
    std::optional<VideoFrame> historical(Timestamp target, Timestamp before) const;
    std::optional<VideoFrame> shifted(Timestamp now, std::chrono::nanoseconds offset) const;
    std::optional<VideoFrame> latest() const;
    std::size_t size() const;
    void clear();
    std::uint64_t contention_drops() const noexcept { return contention_drops_.load(); }
private:
    static std::size_t bytes(const VideoFrame& frame);
    mutable std::mutex mutex_;
    std::deque<VideoFrame> frames_;
    std::size_t used_bytes_{}, max_frames_, max_bytes_;
    std::atomic<std::uint64_t> contention_drops_{0};
};
}
