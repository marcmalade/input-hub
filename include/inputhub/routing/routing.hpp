#pragma once
#include "inputhub/core/engine.hpp"
#include <atomic>
#include <mutex>
#include <thread>

namespace inputhub::routing {
enum class Operation { Remap, Invert, Clamp, Curve, DeadZone, Smooth, AttackRelease,
    Threshold, Hysteresis, Gate, Debounce, Hold, RateLimit, Slew, Quantize,
    SampleHold, Derivative, Integrate, Minimum, Maximum, Average, Sum, WeightedMix };
// a/b/c/d are operation-specific; seconds for time parameters. Inputs remain doubles.
struct Processor {
    Operation operation{};
    double a{},b{1},c{},d{1};
    std::vector<std::pair<std::string,double>> inputs; // mixer/hold trigger paths, weight optional
};
struct RoutePacket {
    std::string route_id, address;
    Value value{0.0};
    Timestamp source_time{};
    double confidence{1};
    bool event{};
};
struct DestinationStatus { bool connected{}; std::string detail; std::uint64_t sent{},dropped{},errors{}; };
class Destination {
public:
    virtual ~Destination()=default;
    virtual bool enqueue(const RoutePacket& packet)=0; // bounded and nonblocking
    virtual DestinationStatus status()const=0;
};
struct RouteConfig {
    std::string id, source_path, address;
    std::vector<Processor> processors;
    std::shared_ptr<Destination> destination;
    bool enabled{true};
};
struct RouteMonitor {
    std::string id,source_path,address;
    std::optional<Value> raw,processed,output;
    Timestamp source_time{},last_output{};
    double hz{};
    std::uint64_t updates{},errors{},drops{};
    std::string error;
    DestinationStatus destination;
    bool held{},event{},enabled{true};
    double output_min{};
};
// Stateful processor instance, owned by one route. Never shared between routes.
class Pipeline {
public:
    explicit Pipeline(std::vector<Processor> processors = {});
    std::optional<double> process(double input,Timestamp time,bool discrete,
        const std::vector<SignalSnapshot>& snapshot);
private:
    struct State { bool initialized{},gate{},pending{};double previous{},previous_input{},candidate{},accumulator{};
        Timestamp time{},last_emit{},candidate_since{}; };
    std::vector<Processor> processors_;
    std::vector<State> states_;
};
class Engine final {
public:
    explicit Engine(const Registry& registry);
    ~Engine();
    bool add(RouteConfig route);
    bool remove(const std::string& id);
    void set_processors(const std::string& path,std::vector<Processor> processors);
    void set_source_enabled(const std::string& path,bool enabled);
    void set_output_policy(bool bounded,int hz=30);
    void set_hold_last(bool enabled) {hold_last_=enabled;}
    void clear();
    std::vector<RouteConfig> configs() const;
    void start();
    void stop();
    std::vector<RouteMonitor> monitors()const;
private:
    struct Entry { RouteConfig config;Pipeline pipeline;RouteMonitor monitor;std::uint64_t last_updates{};
        std::optional<Sample> last_valid;Timestamp last_delivery{};double output_confidence{1};bool reshape{};
        std::optional<RoutePacket> pending_packet,deferred_packet; };
    void run(std::stop_token stop);
    const Registry& registry_;
    mutable std::mutex mutex_;
    std::vector<Entry> routes_;
    std::jthread worker_;
    std::uint64_t event_cursor_{};
    std::atomic<bool> bounded_{false};
    std::atomic<int> output_hz_{0};
    std::atomic<bool> hold_last_{false};
};
}
