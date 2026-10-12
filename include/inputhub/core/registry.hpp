#pragma once
#include "signal.hpp"
#include "queue.hpp"
#include <atomic>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace inputhub {
struct EventBatch {
    std::vector<Event> events;
    std::uint64_t latest_sequence{};
    std::uint64_t missed{};
};
struct RecordedUpdate { SignalId signal{}; Sample sample; };
struct RecordingTap {
    SpscQueue<RecordedUpdate,65536> queue;
    std::atomic<std::uint64_t> dropped{0};
};
struct PeakCapture {
    double minimum{},maximum{},amplitude{};
    std::uint64_t samples{};
};
class Registry {
public:
    explicit Registry(std::size_t event_capacity = 4096);
    SignalId register_signal(SignalDescriptor descriptor);
    std::size_t size() const noexcept{return count_.load();}
    bool publish(SignalId id, const Sample& sample);
    void invalidate_source(const std::string& source_id);
    void invalidate_signal(SignalId id);
    std::vector<SignalSnapshot> snapshot() const;
    std::optional<SignalSnapshot> find(const std::string& path) const;
    std::optional<SignalSnapshot> find(SignalId id) const;
    EventBatch events_since(std::uint64_t cursor) const;
    // A nonblocking, bounded tap for accepted samples. Detach before destroying it.
    void set_recording_tap(RecordingTap* tap);
    // Aggregate every accepted numeric sample; independent of UI cadence and recording.
    bool begin_peak_capture(SignalId id);
    std::optional<PeakCapture> peak_capture(SignalId id) const;
    std::optional<PeakCapture> end_peak_capture(SignalId id);
private:
    mutable std::mutex mutex_;
    std::vector<SignalSnapshot> signals_;
    std::unordered_map<std::string, SignalId> paths_;
    std::deque<Event> events_;
    std::size_t event_capacity_;
    std::uint64_t sequence_{};
    RecordingTap* tap_{};
    std::unordered_map<SignalId,PeakCapture> peak_captures_;
    std::atomic<std::size_t> count_{0};
};
}
