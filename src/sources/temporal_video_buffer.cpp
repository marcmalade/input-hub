#include "inputhub/sources/temporal_video_buffer.hpp"
#include <algorithm>
#include <stdexcept>

namespace inputhub {
TemporalVideoBuffer::TemporalVideoBuffer(std::size_t max_frames, std::size_t max_bytes)
    : max_frames_(max_frames), max_bytes_(max_bytes) {
    if (!max_frames || !max_bytes) throw std::invalid_argument("Temporal video bounds must be positive");
}
std::size_t TemporalVideoBuffer::bytes(const VideoFrame& frame) {
    return static_cast<std::size_t>(frame.image.sizeInBytes());
}
bool TemporalVideoBuffer::try_push(VideoFrame frame) {
    std::unique_lock lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock()) { ++contention_drops_; return false; }
    const auto amount = bytes(frame);
    if (frame.timestamp < 0 || frame.image.isNull() || amount > max_bytes_
        || (!frames_.empty() && frame.timestamp < frames_.back().timestamp)) return false;
    while (!frames_.empty() && (frames_.size() >= max_frames_ || used_bytes_ + amount > max_bytes_)) {
        used_bytes_ -= bytes(frames_.front()); frames_.pop_front();
    }
    used_bytes_ += amount;
    frames_.push_back(std::move(frame));
    return true;
}
std::optional<VideoFrame> TemporalVideoBuffer::nearest(Timestamp target) const {
    std::lock_guard lock(mutex_);
    if (frames_.empty()) return {};
    const auto candidate = std::lower_bound(frames_.begin(), frames_.end(), target,
        [](const VideoFrame& frame, Timestamp time) { return frame.timestamp < time; });
    if (candidate == frames_.begin()) return *candidate;
    if (candidate == frames_.end()) return frames_.back();
    const auto prior = std::prev(candidate);
    return target - prior->timestamp <= candidate->timestamp - target ? *prior : *candidate;
}
std::optional<VideoFrame> TemporalVideoBuffer::shifted(Timestamp now, std::chrono::nanoseconds offset) const {
    return nearest(now - offset.count());
}
std::optional<VideoFrame> TemporalVideoBuffer::historical(Timestamp target, Timestamp before) const {
    std::lock_guard lock(mutex_);
    const VideoFrame* best=nullptr;
    for(const auto& frame:frames_) if(frame.timestamp<before && (!best ||
        std::abs(frame.timestamp-target)<std::abs(best->timestamp-target))) best=&frame;
    return best?std::optional<VideoFrame>(*best):std::nullopt;
}
std::optional<VideoFrame> TemporalVideoBuffer::latest() const {
    std::lock_guard lock(mutex_);
    return frames_.empty() ? std::optional<VideoFrame>{} : frames_.back();
}
std::size_t TemporalVideoBuffer::size() const { std::lock_guard lock(mutex_); return frames_.size(); }
void TemporalVideoBuffer::clear() { std::lock_guard lock(mutex_); frames_.clear(); used_bytes_ = 0; }
}
