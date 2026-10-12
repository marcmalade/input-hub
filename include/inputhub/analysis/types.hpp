#pragma once
#include "inputhub/core/signal.hpp"
#include <algorithm>
#include <array>
#include <span>
#include <vector>

namespace inputhub::analysis {
enum class Profile { Eco, Balanced, Full };
struct Budget { int width, height, video_hz, leap_hz, face_hz; };
inline Budget budget(Profile p) {
    switch (p) {
    case Profile::Eco: return {160, 90, 15, 50, 2};
    case Profile::Full: return {320, 180, 30, 100, 10};
    default: return {240, 135, 25, 75, 5};
    }
}
struct Feature {
    std::string path, unit;
    Value value{0.0};
    bool valid{true};
    double confidence{1};
    std::optional<Range> range;
    std::optional<Value> raw;
};
struct Occurrence { std::string path; Timestamp time{}; Value value{true}; double confidence{1}; };
struct Result {
    Timestamp time{};
    std::vector<Feature> features;
    std::vector<Occurrence> events;
    void number(std::string path, double value, std::string unit = "unitless", bool valid = true,
                double confidence = 1, std::optional<Range> range = {}) {
        features.push_back({std::move(path), std::move(unit), std::isfinite(value) ? value : 0.0,
            valid && std::isfinite(value), valid ? std::clamp(confidence, 0.0, 1.0) : 0, range, {}});
    }
    void normalized(std::string path, double value, bool valid = true, double confidence = 1) {
        number(std::move(path), std::clamp(value, 0.0, 1.0), "unitless", valid, confidence, Range{0,1});
    }
    void flag(std::string path, bool value, bool valid = true, double confidence = 1) {
        features.push_back({std::move(path), "boolean", value, valid, valid ? confidence : 0, {}, {}});
    }
    void event(std::string path, Value value = true, double confidence = 1) {
        events.push_back({std::move(path), time, std::move(value), confidence});
    }
};
struct RgbFrame {
    int width{}, height{};
    Timestamp time{};
    std::uint64_t sequence{};
    std::vector<std::uint8_t> rgb;
    bool valid() const { return width > 0 && height > 0 && width <= 1280 && height <= 720
        && rgb.size() == static_cast<std::size_t>(width) * height * 3; }
};
struct ImagePlane { int width{}, height{}; Timestamp time{}; std::vector<std::uint8_t> pixels; };
inline double length(Vec3 v) { return std::sqrt(v.x*v.x + v.y*v.y + v.z*v.z); }
inline Vec3 sub(Vec3 a, Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vec3 scale(Vec3 a, double k) { return {a.x*k,a.y*k,a.z*k}; }
inline double dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
}
