#pragma once
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <variant>

namespace inputhub {
using Timestamp = std::int64_t; // nanoseconds from a process-local steady epoch
class Clock {
public:
    static Timestamp now() noexcept {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - epoch_).count();
    }
private:
    inline static const auto epoch_ = std::chrono::steady_clock::now();
};
struct Vec2 { double x{}, y{}; };
struct Vec3 { double x{}, y{}, z{}; };
// Shared immutable text keeps asynchronous queue copies allocation-free.
using Text = std::shared_ptr<const std::string>;
using Value = std::variant<double, bool, std::int64_t, Vec2, Vec3, Text>;
enum class SignalType { Continuous, State, Event, Boolean, Integer, Vector2, Vector3, Text };
enum class DataLevel { Raw, Normalized, Semantic, Events, Interaction };
struct Range { double minimum{}, maximum{1}; };
struct SignalDescriptor {
    std::string path, name, source_id;
    SignalType type{SignalType::Continuous};
    DataLevel level{DataLevel::Raw};
    std::string unit;
    std::optional<Range> physical_range;
    std::optional<Range> normalized_range;
    std::map<std::string, std::string> metadata;
};
struct Sample {
    Value value{0.0};
    std::optional<Value> raw_value;
    Timestamp timestamp{};
    bool valid{false};
    double confidence{};
};
using SignalId = std::uint32_t;
struct SignalSnapshot {
    SignalId id{};
    SignalDescriptor descriptor;
    Sample sample;
    Timestamp age_ns{};
    std::uint64_t updates{};
};
struct Event {
    std::uint64_t sequence{};
    SignalId signal{};
    Sample original; // immutable journal copy, timestamp is never retimed
};
inline bool finite_value(const Value& value) {
    return std::visit([](auto v) {
        using T = decltype(v);
        if constexpr (std::is_same_v<T, Vec2>) return std::isfinite(v.x) && std::isfinite(v.y);
        else if constexpr (std::is_same_v<T, Vec3>) return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        else if constexpr (std::is_same_v<T, double>) return std::isfinite(v);
        else return true;
    }, value);
}
}
