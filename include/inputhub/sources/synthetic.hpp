#pragma once
#include "source.hpp"
#include "inputhub/core/engine.hpp"
#include <array>
#include <condition_variable>

namespace inputhub {
struct SyntheticConfig {
    double update_hz{120};
    double frequency_hz{1};
    std::uint32_t seed{42};
};
class SyntheticSource final : public Source {
public:
    SyntheticSource(Registry& registry, std::shared_ptr<Channel> channel);
    ~SyntheticSource() override;
    void configure(SourceConfig config) override;
    void configure(SyntheticConfig config);
    void start() override;
    void stop() override;
    void reconnect() override;
    SourceStatus status() const override;
    SourceConfig configuration() const override;
private:
    void start_locked();
    void stop_locked();
    void run(std::stop_token stop, SyntheticConfig config) noexcept;
    std::shared_ptr<Channel> channel_;
    std::array<SignalId, 9> signals_{};
    mutable std::mutex lifecycle_;
    SyntheticConfig config_;
    std::jthread worker_;
    std::mutex wait_mutex_;
    std::condition_variable_any wake_;
    std::atomic<Timestamp> last_update_{0};
    std::atomic<double> actual_hz_{0};
    std::atomic<std::uint64_t> overruns_{0};
    std::atomic<bool> failed_{false};
};
}
