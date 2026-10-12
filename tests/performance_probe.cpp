#include "inputhub/analysis/video.hpp"
#include "inputhub/analysis/audio.hpp"
#include "inputhub/analysis/face_inference.hpp"
#include "inputhub/platform/runtime_support.hpp"
#include <QGuiApplication>
#include <chrono>
#include <iostream>
#include <numbers>
using namespace inputhub;
using namespace inputhub::analysis;
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);platform::RuntimeSupport metrics;
    auto measure=[&](const std::string& name,int n,auto operation){
        const auto begin=std::chrono::steady_clock::now();const auto cpu=metrics.cpuSeconds();
        for(int i=0;i<n;++i)operation(i);
        std::cout<<name<<" iterations="<<n<<" wall_ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()/n
            <<" cpu_ms="<<(metrics.cpuSeconds()-cpu)*1000/n<<" ram_mb="<<metrics.ramBytes()/1048576<<'\n';
    };
    for(int mode=0;mode<3;++mode)for(bool flow:{false,true}){
        const auto b=budget(Profile(mode));VideoConfig config;config.optical_flow=flow;VideoAnalyzer analyzer(config);
        RgbFrame prior{b.width,b.height,1'000'000'000,1,std::vector<std::uint8_t>(b.width*b.height*3)};
        for(size_t i=0;i<prior.rgb.size();++i)prior.rgb[i]=std::uint8_t(i*13%255);
        std::array<const RgbFrame*,5> refs{&prior,&prior,&prior,&prior,&prior};
        measure("VIDEO profile="+std::to_string(mode)+" flow="+std::to_string(flow),120,[&](int i){
            auto frame=prior;frame.time+=50'000'000;frame.sequence++;std::rotate(frame.rgb.begin(),frame.rgb.begin()+3,frame.rgb.end());
            auto result=analyzer.process(frame,refs);prior=std::move(frame);
        });
    }
    AudioAnalyzer audio;std::vector<float> samples(1024);
    for(size_t i=0;i<samples.size();++i)samples[i]=float(.5*std::sin(2*std::numbers::pi*1000*i/48000));
    measure("AUDIO 1024_samples_48k",1000,[&](int i){audio.process(samples,48000,1'000'000'000LL+i*21'333'333LL);});
    try{
        FaceInference face(INPUTHUB_FACE_MODEL_DIR);QImage blank(640,480,QImage::Format_RGB888);blank.fill(Qt::black);
        face.infer(blank);measure("AI detector_blank_640x480",50,[&](int){face.infer(blank);});
    }catch(const std::exception& e){std::cout<<"AI unavailable="<<e.what()<<'\n';return 2;}
    return 0;
}
