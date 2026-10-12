#pragma once
#include "inputhub/sources/detail/metrics.hpp"
#include "inputhub/sources/midi_message.hpp"
#include <optional>
#include <unordered_map>

namespace inputhub {
struct MidiDeviceInfo { unsigned index{}; std::string name; };
class MidiSource final : public Source {
public:
    MidiSource(Registry& registry, std::shared_ptr<Channel> channel);
    ~MidiSource() override;
    static std::vector<MidiDeviceInfo> enumerate();
    unsigned active_port_count() const noexcept;
    void configure(SourceConfig config) override;
    void start() override;
    void stop() override;
    void reconnect() override;
    SourceStatus status() const override;
    SourceConfig configuration() const override;
private:
    struct Impl;
    void run(std::stop_token stop) noexcept;
    void publish(const MidiMessage& message, unsigned port_index, const std::string& port_name);
    Registry& registry_;
    SourceMetrics metrics_;
    std::unique_ptr<Impl> impl_;
    mutable std::mutex lifecycle_;
    std::jthread worker_;
    std::optional<unsigned> device_index_; // absent: listen to every available MIDI input
    SignalId raw_id_{};
    std::unordered_map<std::string, SignalId> paths_;
};
}
