#pragma once
#include "types.hpp"
#include <deque>

namespace inputhub::analysis {
struct VideoConfig {
    int grid_columns{4}, grid_rows{4}, max_blobs{8};
    double difference_threshold{0.08}, persistence_seconds{0.7};
    bool blur{true}, morphology{true}, optical_flow{false};
    bool spatial_data{true};
    bool blob_data{true};
    bool grid_colors{true},periodic_data{true},foreground_data{true};
    std::array<bool,5> temporal_windows{true,true,true,true,true};
};
struct VideoResult {
    Result data;
    ImagePlane motion, persistence, foreground;
};
class VideoAnalyzer {
public:
    struct Background {int width{},height{},frames{};std::vector<double> mean,variance;};
    explicit VideoAnalyzer(VideoConfig config = {});
    void configure(VideoConfig config);
    void set_persistence_seconds(double seconds);
    void learn_background();
    void reset();
    std::optional<Background> background() const;
    bool restore_background(const Background& background);
    // References correspond to 16,33,50,100,250 ms. Null means no historical evidence.
    VideoResult process(const RgbFrame& current, const std::array<const RgbFrame*,5>& references);
private:
    struct Blob { bool present{}; double x{},y{},width{},height{},area{},vx{},vy{}; Timestamp born{},time{}; };
    VideoConfig config_;
    int width_{},height_{};
    Timestamp previous_time_{}, last_onset_{}, last_light_{}, last_dark_{};
    double previous_x_{.5},previous_y_{.5}; bool previous_motion_{}, onset_armed_{true};
    std::vector<double> persistence_, age_, background_, background_variance_;
    int background_frames_{};
    bool learning_{false}, background_ready_{false};
    std::array<Blob,8> blobs_{};
    std::deque<std::pair<Timestamp,double>> energy_history_;
};
}

