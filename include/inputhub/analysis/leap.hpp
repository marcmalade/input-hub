#pragma once
#include "types.hpp"

namespace inputhub::analysis {
struct Hand {
    bool present{}; std::uint32_t tracking_id{}; double confidence{};
    Vec3 position, velocity, normal, direction;
    std::array<double,4> orientation{0,0,0,1};
    double pinch{},grab{};
    std::array<Vec3,5> tips{}, finger_directions{};
    std::array<bool,5> extended{};
};
struct HandFrame { Timestamp time{}; std::array<Hand,2> hands; };
struct LeapConfig { Vec3 minimum{-300,50,-300}, maximum{300,600,300}; };
class LeapAnalyzer {
public:
    explicit LeapAnalyzer(LeapConfig config = {});
    Result process(const HandFrame& frame);
    void reset();
private:
    struct State { bool present{},pinch{},grab{},point{},dwelled{},acceleration_valid{}; std::uint32_t id{};
        Vec3 velocity{},acceleration{},anchor{}; double speed{};
        Timestamp time{},dwell_start{},last_flick{},last_impact{}; };
    LeapConfig config_;
    std::array<State,2> states_{};
    double previous_distance_{},previous_dx_{};
    Timestamp pair_time_{},last_clap_{},last_cross_{};
};
}
