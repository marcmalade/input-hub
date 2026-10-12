#include "inputhub/analysis/audio.hpp"
#include <numbers>
#include <stdexcept>

namespace inputhub::analysis {
namespace {
void fft(std::array<std::complex<double>,AudioAnalyzer::fft_size>& a) {
    const auto n=a.size();
    for(std::size_t i=1,j=0;i<n;++i){auto bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(a[i],a[j]);}
    for(std::size_t len=2;len<=n;len<<=1){const auto root=std::polar(1.,-2*std::numbers::pi/len);
        for(std::size_t i=0;i<n;i+=len){std::complex<double> w=1;for(std::size_t j=0;j<len/2;++j){const auto u=a[i+j],v=a[i+j+len/2]*w;
            a[i+j]=u+v;a[i+j+len/2]=u-v;w*=root;}}}
}
}
void AudioAnalyzer::reset(){write_=count_=since_hop_=0;rate_=0;last_sample_=last_onset_=0;flux_average_=.001;previous_rms_=0;initialized_=false;previous_spectrum_.clear();spectrum_.clear();samples_.fill(0);}
std::vector<Result> AudioAnalyzer::process(std::span<const float> mono,int sample_rate,Timestamp first_sample) {
    if(sample_rate<8000||sample_rate>192000||mono.size()>65536||first_sample<0)throw std::invalid_argument("Invalid PCM analysis block");
    if(rate_!=sample_rate||(last_sample_&&std::abs(first_sample-last_sample_)>100'000'000)){reset();rate_=sample_rate;}
    // Buffer delivery jitters; contiguous PCM follows the sample clock, not
    // callback spacing. A reported gap resets this clock at the adapter boundary.
    if(last_sample_)first_sample=last_sample_;
    std::vector<Result> results;
    for(std::size_t i=0;i<mono.size();++i){samples_[write_]=std::isfinite(mono[i])?std::clamp(mono[i],-1.f,1.f):0;
        write_=(write_+1)%fft_size;count_=std::min(count_+1,fft_size);++since_hop_;
        const auto time=first_sample+static_cast<Timestamp>(i*1e9/rate_);
        if(count_==fft_size&&since_hop_>=hop_size){since_hop_=0;results.push_back(analyze(time));}
    }
    last_sample_=first_sample+static_cast<Timestamp>(mono.size()*1e9/rate_);
    return results;
}
Result AudioAnalyzer::analyze(Timestamp time) {
    Result result;result.time=time;std::array<std::complex<double>,fft_size> bins;
    double energy=0,peak=0;
    for(std::size_t i=0;i<fft_size;++i){const auto v=samples_[(write_+i)%fft_size];energy+=v*v;peak=std::max(peak,std::abs(double(v)));
        if(spectral_enabled_)bins[i]=v*(.5-.5*std::cos(2*std::numbers::pi*i/(fft_size-1)));}
    energy/=fft_size;const auto rms=std::sqrt(energy);
    if(!spectral_enabled_){result.normalized("rms",rms);result.normalized("peak",peak);result.normalized("energy",energy);
        result.flag("silence",rms<=.005);result.flag("activity",rms>.005);spectrum_.clear();return result;}
    fft(bins);spectrum_.resize(fft_size/2+1);
    double sum=0,weighted=0,logsum=0,low=0,mid=0,high=0,flux=0;
    for(std::size_t i=0;i<spectrum_.size();++i){const auto amplitude=std::abs(bins[i])*4/fft_size;spectrum_[i]=amplitude;
        if(i==0)continue;const auto power=amplitude*amplitude,frequency=i*double(rate_)/fft_size;
        sum+=power;weighted+=frequency*power;logsum+=std::log(std::max(power,1e-16));
        if(frequency<250)low+=power;else if(frequency<4000)mid+=power;else high+=power;
        if(previous_spectrum_.size()==spectrum_.size())flux+=std::max(0.,amplitude-previous_spectrum_[i]);
    }
    const bool audible=rms>.005;const double centroid=sum>1e-12?weighted/sum:0;
    double cumulative=0,rolloff=0;for(std::size_t i=1;i<spectrum_.size();++i){cumulative+=spectrum_[i]*spectrum_[i];if(cumulative>=sum*.85){rolloff=i*double(rate_)/fft_size;break;}}
    const auto flatness=sum>1e-12?std::clamp(std::exp(logsum/(fft_size/2))/(sum/(fft_size/2)),0.,1.):0;
    const auto band_total=std::max(sum,1e-12);const auto crest=rms>1e-9?peak/rms:0;
    const bool transient=initialized_&&audible&&flux>std::max(.03,flux_average_*2.2)
        && (rms>previous_rms_*1.08 || flux>flux_average_*4);
    result.normalized("rms",rms);result.normalized("peak",peak);result.normalized("energy",energy);
    result.normalized("spectrum/low",low/band_total,audible);result.normalized("spectrum/mid",mid/band_total,audible);result.normalized("spectrum/high",high/band_total,audible);
    result.number("spectrum/centroid",centroid,"Hz",audible);result.number("spectrum/rolloff",rolloff,"Hz",audible);
    result.number("spectrum/flux",flux,"amplitude",initialized_);result.normalized("spectrum/flatness",flatness,audible);
    result.normalized("noisiness",flatness,audible);result.normalized("tonality",1-flatness,audible);
    result.flag("transient",transient);result.number("crest",crest,"ratio",audible);
    result.normalized("brightness",centroid/(rate_*.5),audible);result.normalized("warmth",low/band_total,audible);
    result.normalized("fullness",(low+mid)/band_total,audible);result.flag("silence",!audible);result.flag("activity",audible);
    if(transient&&time-last_onset_>=100'000'000){result.event("onset",flux);last_onset_=time;}
    flux_average_=.95*flux_average_+.05*flux;previous_rms_=rms;previous_spectrum_=spectrum_;initialized_=true;
    return result;
}
}
