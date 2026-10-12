#include "inputhub/analysis/video.hpp"
#include "inputhub/analysis/audio.hpp"
#include "inputhub/analysis/leap.hpp"
#include "inputhub/analysis/face.hpp"
#include <iostream>
#include <random>
#include <numbers>
#include <stdexcept>
#include <limits>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#endif
using namespace inputhub;
using namespace inputhub::analysis;
namespace {
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
const Feature& feature(const Result& r,const std::string& path){for(const auto& f:r.features)if(f.path==path)return f;throw std::runtime_error("Missing "+path);}
double number(const Result& r,const std::string& path){return std::get<double>(feature(r,path).value);}
bool event(const Result& r,const std::string& path){for(const auto& e:r.events)if(e.path==path){check(e.time==r.time,"event timestamp preserved");return true;}return false;}
RgbFrame solid(int w,int h,int value,Timestamp t){return {w,h,t,1,std::vector<uint8_t>(size_t(w)*h*3,uint8_t(value))};}
void rectangle(RgbFrame& f,int x,int y,int w,int h){for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)for(int c=0;c<3;++c)f.rgb[(j*f.width+i)*3+c]=255;}
void video_test(){
    VideoConfig config;config.blur=false;config.morphology=false;VideoAnalyzer a(config);
    auto old=solid(80,48,0,1'000'000'000),now=solid(80,48,0,1'050'000'000);rectangle(now,50,12,12,12);
    auto result=a.process(now,{});check(!feature(result.data,"motion/energy").valid,"missing history invalid");
    a.reset();std::array<const RgbFrame*,5> refs{&old,&old,&old,&old,&old};result=a.process(now,refs);
    check(std::abs(number(result.data,"temporal/50ms/actual_delay")-50)<.001,"50ms timestamp window");
    check(number(result.data,"motion/x")>.6,"motion centroid right");check(number(result.data,"motion/occupancy")>.03,"motion occupancy");
    check(number(result.data,"motion/activity/right")>number(result.data,"motion/activity/left"),"regional activity");
    check(std::get<bool>(feature(result.data,"blob/0/presence").value),"geometric blob");
    check(event(result.data,"motion/onset"),"motion onset timestamp");
    const auto persisted=number(result.data,"temporal/persistence");old=now;now.time+=50'000'000;
    result=a.process(now,refs);check(number(result.data,"temporal/persistence")>0&&number(result.data,"temporal/persistence")<persisted,"decayed persistence");
    check(!event(result.data,"motion/onset"),"no repeated stationary onset");
    a.learn_background();for(int i=0;i<20;++i){now.time+=50'000'000;result=a.process(now,refs);}
    check(std::get<bool>(feature(result.data,"background/ready").value),"background learned");
    const auto learned=a.background();check(learned.has_value(),"calibration exported");
    VideoAnalyzer restored(config);check(restored.restore_background(*learned),"calibration restored");
    auto invalid=*learned;invalid.mean.pop_back();check(!restored.restore_background(invalid),"truncated calibration rejected");
    rectangle(now,5,5,10,10);now.time+=50'000'000;result=a.process(now,refs);
    check(number(result.data,"foreground/area")>.02,"foreground relative to calibration");
    auto restored_result=restored.process(now,refs);
    check(number(restored_result.data,"foreground/area")>.02,"restored foreground calibration active");
    config.grid_columns=8;config.grid_rows=4;a.configure(config);now.time+=50'000'000;result=a.process(now,refs);
    check(feature(result.data,"grid/3/7/luminance").valid,"8x4 grid");
    check(!std::get<bool>(feature(result.data,"background/ready").value),"reconfiguration clears incompatible calibration");
    old.time=now.time;now.time+=50'000'000;std::fill(now.rgb.begin(),now.rgb.end(),255);result=a.process(now,refs);
    check(number(result.data,"scene/luminance")>.99,"scene color");check(event(result.data,"light/onset"),"light onset");
    for(const auto& f:result.data.features)check(finite_value(f.value),"finite video feature");
}
void periodic_flow_test(){
    VideoConfig c;c.blur=false;c.morphology=false;VideoAnalyzer a(c);auto old=solid(32,24,0,1);
    std::array<const RgbFrame*,5> refs{&old,&old,&old,&old,&old};VideoResult r;
    for(int i=0;i<90;++i){auto now=solid(32,24,int(128+100*std::sin(2*std::numbers::pi*i/10)),1'000'000'000LL+i*100'000'000LL);old.time=now.time-50'000'000;r=a.process(now,refs);}
    check(number(r.data,"periodic/regularity")>.95,"periodic motion history");check(std::abs(number(r.data,"periodic/period")-1)<.11,"approximate period");
    c.optical_flow=true;a.configure(c);old=solid(80,60,0,2'000'000'000);std::mt19937 rng(7);for(auto& p:old.rgb)p=uint8_t(rng()%256);
    auto now=old;now.time+=50'000'000;for(int y=0;y<60;++y)for(int x=2;x<80;++x)for(int k=0;k<3;++k)now.rgb[(y*80+x)*3+k]=old.rgb[(y*80+x-2)*3+k];
    r=a.process(now,refs);check(feature(r.data,"flow/x").valid&&number(r.data,"flow/x")>0,"sparse flow right");
}
void persistence_test(){
    VideoConfig c;c.blur=false;c.morphology=false;
    VideoAnalyzer analyzer(c);
    auto old=solid(80,48,0,1'000'000'000),now=old;now.time+=50'000'000;rectangle(now,20,12,12,12);
    std::array<const RgbFrame*,5> refs{&old,&old,&old,&old,&old};
    const auto initial=number(analyzer.process(now,refs).data,"temporal/persistence");check(initial>0,"trail fixture missing");
    old=now;now.time+=50'000'000;analyzer.set_persistence_seconds(10);
    const auto slow=number(analyzer.process(now,refs).data,"temporal/persistence");
    check(std::abs(slow/initial-std::exp(-.05/10))<1e-9,"duration change reset trail or used wrong decay");
    old=now;now.time+=50'000'000;analyzer.set_persistence_seconds(.05);
    const auto fast=number(analyzer.process(now,refs).data,"temporal/persistence");
    check(std::abs(fast/slow-std::exp(-1.))<1e-9,"short decay duration ineffective");
    for(double invalid:{0.,-1.,11.,std::numeric_limits<double>::infinity()}){bool rejected=false;try{analyzer.set_persistence_seconds(invalid);}catch(const std::exception&){rejected=true;}check(rejected,"invalid persistence duration accepted");}
}
void dark_noise_test(){
    VideoAnalyzer analyzer;auto old=solid(80,48,0,1'000'000'000);std::array<const RgbFrame*,5> refs{&old,&old,&old,&old,&old};
    for(int i=0;i<50;++i){auto current=solid(80,48,i%2?5:0,old.time+(i%3?66'700'000:83'300'000));
        auto r=analyzer.process(current,refs);check(number(r.data,"motion/energy")==0,"black noise produced interactive energy");check(number(r.data,"motion/occupancy")==0,"black noise produced motion occupancy");
        check(!event(r.data,"motion/onset"),"black noise generated onset");
        if(i%2){check(number(r.data,"motion/difference")>0,"original black noise difference lost");check(std::get<double>(*feature(r.data,"motion/energy").raw)>0,"raw noise missing from filtered energy");}old=current;
    }
    auto current=old;current.time+=66'700'000;rectangle(current,20,12,16,16);auto r=analyzer.process(current,refs);
    check(number(r.data,"motion/energy")>.03&&event(r.data,"motion/onset"),"noise filter erased real motion");
    VideoConfig clean;clean.blur=false;VideoAnalyzer isolated(clean);old=solid(80,48,0,1'000'000'000);current=old;current.time+=50'000'000;rectangle(current,20,20,1,1);auto clean_result=isolated.process(current,refs);
    check(number(clean_result.data,"motion/energy")==0&&number(clean_result.data,"temporal/16ms/energy")==0&&number(clean_result.data,"grid/1/1/energy")==0&&number(clean_result.data,"motion/difference")>0,"clean mask and energy/grid disagree on isolated noise");
    AudioAnalyzer audio;audio.setSpectralEnabled(false);std::vector<float> pcm(2048,.2f);const auto data=audio.process(pcm,48000,1'000'000'000);
    check(!data.empty()&&std::abs(number(data.back(),"peak")-.2)<1e-5&&audio.spectrum().empty(),"peak-only demand computed FFT or lost amplitude");
}
void audio_test(){
    AudioAnalyzer a;std::vector<float> samples(4096);for(size_t i=0;i<samples.size();++i)samples[i]=float(.5*std::sin(2*std::numbers::pi*1000*i/48000));
    auto results=a.process(samples,48000,1'000'000'000);check(!results.empty(),"FFT output");const auto& r=results.back();
    check(std::abs(number(r,"rms")-.35355)<.01,"sine RMS");check(std::abs(number(r,"spectrum/centroid")-1000)<50,"sine spectral centroid");
    check(number(r,"spectrum/mid")>.99&&number(r,"tonality")>.95,"sine spectrum");
    check(r.time<=1'000'000'000+Timestamp(samples.size()*1e9/48000),"audio source time");
    const auto prior_time=r.time;
    results=a.process(samples,48000,1'070'000'000);
    check(results.front().time>prior_time,"delivery jitter must not rewind sample clock");
    a.reset();std::fill(samples.begin(),samples.end(),0.f);results=a.process(samples,48000,2'000'000'000);
    check(std::get<bool>(feature(results.back(),"silence").value),"silence flag");check(!feature(results.back(),"spectrum/centroid").valid,"silent spectrum missing not zero");
    for(size_t i=0;i<samples.size();++i)samples[i]=float(.8*std::sin(2*std::numbers::pi*500*i/48000));
    results=a.process(samples,48000,2'085'333'333);bool onset=false;for(auto& x:results)onset|=event(x,"onset");check(onset,"audio onset after silence");
    std::mt19937 rng(1);std::uniform_real_distribution<float> noise(-.5,.5);for(auto& s:samples)s=noise(rng);a.reset();results=a.process(samples,48000,3'000'000'000);
    check(number(results.back(),"noisiness")>.3,"noise spectral flatness");
}
void leap_test(){
    LeapAnalyzer a;HandFrame f;f.time=1'000'000'000;for(int i=0;i<2;++i){auto& h=f.hands[i];h.present=true;h.confidence=1;h.tracking_id=i+1;h.position={i?150.:-150.,250,0};h.extended.fill(true);}
    auto r=a.process(f);check(event(r,"a/entry")&&event(r,"b/entry"),"symmetric entry");check(!feature(r,"a/acceleration").valid,"first derivative unavailable");
    for(const auto& x:r.features)if(x.path.starts_with("a/"))check(feature(r,"b/"+x.path.substr(2)).unit==x.unit,"symmetric public schemas");
    f.time+=20'000'000;f.hands[0].pinch=.8;r=a.process(f);check(event(r,"a/pinch_on"),"pinch onset");
    f.time+=20'000'000;f.hands[0].pinch=.65;r=a.process(f);check(!event(r,"a/pinch_off"),"pinch hysteresis");
    f.time+=20'000'000;f.hands[0].pinch=.4;r=a.process(f);check(event(r,"a/pinch_off"),"pinch release");
    f.time+=20'000'000;f.hands[0].position.x=-40;f.hands[1].position.x=40;r=a.process(f);check(event(r,"pair/clap"),"two hand clap geometry");
    f.time+=20'000'000;f.hands[0].present=false;r=a.process(f);check(event(r,"a/exit"),"hand exit");check(!feature(r,"a/x").valid&&!feature(r,"pair/distance").valid,"missing hand invalidates semantics");
    f.time+=20'000'000;f.hands[0].present=true;r=a.process(f);check(feature(r,"a/x").raw.has_value(),"raw millimeters retained");
    bool dwell=false;for(int i=0;i<50;++i){f.time+=20'000'000;r=a.process(f);dwell|=event(r,"a/dwell");}check(dwell,"dwell timestamped event");
}
void face_test(){
    FaceGeometry a;FaceLandmarks f;f.present=true;f.confidence=.9;for(auto& p:f.points)p={.5,.5};
    auto eyes=[&](double openness){for(int start:{36,42}){const double x=start==36?.3:.6;f.points[start]={x,.3};f.points[start+3]={x+.1,.3};
        f.points[start+1]={x+.025,.3-openness/2};f.points[start+2]={x+.075,.3-openness/2};f.points[start+4]={x+.075,.3+openness/2};f.points[start+5]={x+.025,.3+openness/2};}};
    eyes(.03);f.points[58]={.4,.6};f.points[62]={.6,.6};for(int i:{59,60,61})f.points[i]={.5,.59};for(int i:{63,64,65})f.points[i]={.5,.61};
    a.process(f,1'000'000'000);eyes(.005);auto r=a.process(f,1'100'000'000);check(!event(r,"blink"),"blink waits reopening");
    eyes(.03);r=a.process(f,1'250'000'000);check(event(r,"blink"),"geometric blink");
    for(int i:{63,64,65})f.points[i].y=.7;r=a.process(f,1'400'000'000);check(event(r,"mouth_open"),"mouth open event");
    f.present=false;r=a.process(f,1'500'000'000);check(!feature(r,"head/yaw").valid,"missing face pose invalid");
}
double cpu_seconds(){
#ifdef _WIN32
    FILETIME creation,exit,kernel,user;GetProcessTimes(GetCurrentProcess(),&creation,&exit,&kernel,&user);
    ULARGE_INTEGER k,u;k.LowPart=kernel.dwLowDateTime;k.HighPart=kernel.dwHighDateTime;u.LowPart=user.dwLowDateTime;u.HighPart=user.dwHighDateTime;return (k.QuadPart+u.QuadPart)/1e7;
#else
    return double(std::clock())/CLOCKS_PER_SEC;
#endif
}
void benchmark(){for(int mode=0;mode<3;++mode){const auto b=budget(Profile(mode));VideoAnalyzer a;auto old=solid(b.width,b.height,20,1'000'000'000);std::array<const RgbFrame*,5> refs{&old,&old,&old,&old,&old};
    const auto start=std::chrono::steady_clock::now();const auto cpu=cpu_seconds();const int frames=120;
    for(int i=0;i<frames;++i){auto f=old;f.time+=50'000'000;rectangle(f,10+i%(b.width-45),20,30,30);a.process(f,refs);old=f;}
    const auto wall=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();const auto cost=(cpu_seconds()-cpu)/frames;
    std::cout<<"PROFILE "<<mode<<" "<<b.width<<"x"<<b.height<<" wall_ms/frame="<<wall*1000/frames<<" CPU_ms/frame="<<cost*1000<<" one_core_percent_at_target="<<cost*b.video_hz*100<<'\n';
}}
}
int main(int argc,char** argv){try{if(argc>1&&std::string(argv[1])=="--benchmark"){benchmark();return 0;}
    for(const auto& test:std::initializer_list<std::pair<const char*,void(*)()>>{{"video",video_test},{"editable persistence without trail reset",persistence_test},{"dark noise / selective FFT",dark_noise_test},{"periodicity/flow",periodic_flow_test},{"audio",audio_test},{"Leap",leap_test},{"face geometry",face_test}}){test.second();std::cout<<"PASS "<<test.first<<'\n';}return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}

