#pragma once
#include "inputhub/sources/detail/metrics.hpp"
#include "inputhub/sources/osc_packet.hpp"
#include <memory>
#include <unordered_map>

namespace inputhub {
struct OscLearnEntry {
    std::string address, tags;
    Timestamp last_seen{};
    std::uint64_t messages{};
    std::vector<std::string> registered_paths;
};
struct OscRawPacket { std::vector<std::byte> bytes; Timestamp received{}; std::uint64_t sequence{}; };
struct OscRawBatch { std::vector<OscRawPacket> packets; std::uint64_t latest_sequence{}, missed{}; };
class OscSource final : public Source {
public:
    OscSource(Registry& registry, std::shared_ptr<Channel> channel);
    ~OscSource() override;
    void configure(SourceConfig config) override;
    void start() override;
    void stop() override;
    void reconnect() override;
    SourceStatus status() const override;
    SourceConfig configuration() const override;
    std::vector<OscLearnEntry> discovered() const;
    OscRawBatch raw_since(std::uint64_t cursor) const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Registry& registry_;
    SourceMetrics metrics_;
    mutable std::mutex lifecycle_, learn_mutex_, raw_mutex_;
    bool started_{};
    std::uint16_t port_{9000};
    std::string bind_address_{"0.0.0.0"};
    std::unordered_map<std::string, OscLearnEntry> learned_;
    std::deque<OscRawPacket> raw_packets_;
    std::uint64_t raw_sequence_{};
};
}
