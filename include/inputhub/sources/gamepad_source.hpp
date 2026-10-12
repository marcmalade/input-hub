#pragma once
#include "inputhub/sources/detail/metrics.hpp"
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace inputhub {
struct GamepadDeviceInfo {
    std::string id;
    std::uint16_t vendor_id{}, product_id{};
    unsigned axes{}, buttons{};
};
// Windows GameInput adapter. Unknown devices remain visible as unavailable.
class GamepadSource final : public Source {
public:
    GamepadSource(Registry& registry, std::shared_ptr<Channel> channel);
    ~GamepadSource() override;
    static std::vector<GamepadDeviceInfo> enumerate();
    void configure(SourceConfig config) override;
    void start() override;
    void stop() override;
    void reconnect() override;
    SourceStatus status() const override;
private:
    struct Impl;
    void run(std::stop_token stop);
    Registry& registry_;
    SourceMetrics metrics_;
    std::unique_ptr<Impl> impl_;
    mutable std::mutex lifecycle_;
    std::jthread worker_;
};
}
