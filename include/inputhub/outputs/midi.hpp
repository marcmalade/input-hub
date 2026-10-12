#pragma once
#include "inputhub/routing/routing.hpp"
#include <condition_variable>
#include <deque>

namespace inputhub::outputs {
enum class MidiOutputKind { Note, ControlChange, PitchBend, ProgramChange };
struct MidiTarget { MidiOutputKind kind{MidiOutputKind::ControlChange};int channel{},number{},velocity{100};int note_ms{100}; };
struct MidiOutputPort { unsigned index{};std::string name; };
std::vector<MidiOutputPort> midi_output_ports();
class MidiDestination final:public routing::Destination {
public:
    explicit MidiDestination(std::string port_name_substring = {});
    ~MidiDestination()override;
    bool set_target(std::string route_id,MidiTarget target);
    void start();
    void stop();
    bool enqueue(const routing::RoutePacket& packet)override;
    routing::DestinationStatus status()const override;
    std::string port_name() const { return port_name_; }
    std::optional<MidiTarget> target(const std::string& route_id) const;
private:
    void run(std::stop_token stop);
    std::string port_name_;
    mutable std::mutex mutex_;std::condition_variable_any wake_;
    std::map<std::string,MidiTarget> targets_;
    std::deque<routing::RoutePacket> queue_;
    routing::DestinationStatus status_;
    std::jthread worker_;
    std::atomic<bool> accepting_{false};
};
}
