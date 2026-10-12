#pragma once
#include "inputhub/sources/detail/metrics.hpp"
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

namespace inputhub {
struct LeapLegacyGesture {
    std::int64_t id{}, frame_id{}, service_timestamp_us{}, duration_us{};
    Timestamp timestamp{};
    std::string type, state;
    Vec3 position, direction;
    double speed{}, radius{}, progress{};
};
// Orion 3.2.1 legacy recognizer, independent of the LeapC tracking adapter.
class LeapLegacyGestureSource final : public Source {
public:
    LeapLegacyGestureSource(Registry& registry, std::shared_ptr<Channel> channel);
    ~LeapLegacyGestureSource() override;
    void configure(SourceConfig config) override;
    void start() override;
    void stop() override;
    void reconnect() override;
    SourceStatus status() const override;
    std::vector<LeapLegacyGesture> recent_gestures() const;
private:
    void run(std::stop_token stop) noexcept;
    Registry& registry_;
    SourceMetrics metrics_;
    mutable std::mutex lifecycle_, history_mutex_;
    std::jthread worker_;
    std::atomic<bool> active_{false};
    std::deque<LeapLegacyGesture> history_;
    std::unordered_map<std::string, SignalId> paths_;
};
}
