#pragma once
#include "types.hpp"

namespace inputhub::analysis {
// OpenSeeFace's 66-point layout; coordinates normalized to the original image.
struct FaceLandmarks { bool present{}; double confidence{}; std::array<Vec2,66> points{}; };
class FaceGeometry {
public:
    Result process(const FaceLandmarks& face, Timestamp time);
    void reset() { closed_since_=last_time_=0; mouth_open_=false; }
private:
    Timestamp closed_since_{},last_time_{};
    bool mouth_open_{};
};
}
