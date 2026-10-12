#pragma once
#include "inputhub/core/signal.hpp"
#include <optional>

namespace inputhub {
enum class SourceHealth { Stopped, Running, Degraded, Error };
// Configuration is interpreted and validated by each adapter, never by core.
using ConfigValue = std::variant<double, std::int64_t, bool, std::string>;
using SourceConfig = std::map<std::string, ConfigValue>;
struct SourceStatus {
    std::string id, type;
    bool connected{};
    bool running{}; // lifecycle active even while a missing device is reconnecting
    SourceHealth health{SourceHealth::Stopped};
    double update_hz{};
    std::optional<double> latency_ms;
    Timestamp last_update{};
    Timestamp age_ns{};
    std::uint64_t dropped{}, overruns{};
    std::string error;
};
class Source {
public:
    virtual ~Source() = default;
    virtual void configure(SourceConfig config) = 0;
    virtual void start() = 0;
    virtual void stop() = 0;
    virtual void reconnect() = 0;
    virtual SourceStatus status() const = 0;
    virtual SourceConfig configuration() const { return {}; }
    // Optional image payload interest; acquisition timing remains adapter-owned.
    virtual void set_image_demand(bool) {}
};
}
