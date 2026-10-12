#pragma once
#include "types.hpp"
#include <complex>

namespace inputhub::analysis {
class AudioAnalyzer {
public:
    static constexpr std::size_t fft_size = 1024, hop_size = 512;
    std::vector<Result> process(std::span<const float> mono, int sample_rate, Timestamp first_sample);
    void reset();
    void setSpectralEnabled(bool value){if(value!=spectral_enabled_){initialized_=false;previous_spectrum_.clear();flux_average_=.001;}spectral_enabled_=value;}
    const std::vector<double>& spectrum() const { return spectrum_; }
private:
    Result analyze(Timestamp time);
    std::array<float,fft_size> samples_{};
    std::size_t write_{}, count_{}, since_hop_{};
    int rate_{};
    Timestamp last_sample_{}, last_onset_{};
    double flux_average_{.001}, previous_rms_{};
    bool initialized_{};
    bool spectral_enabled_{true};
    std::vector<double> previous_spectrum_, spectrum_;
};
}
