#include "inputhub/outputs/spout.hpp"
#ifdef _WIN32
#include <SpoutDX/SpoutDX.h>
#endif
#include <QImage>

namespace inputhub::outputs {
struct SpoutOutput::Sender {
    std::string stream,name;
    std::function<std::pair<QImage,Timestamp>()> image;
    std::function<bool()> retained;
    mutable std::mutex mutex;MediaStatus state;
    std::jthread worker;
    Sender(std::string key,std::string sender,std::function<std::pair<QImage,Timestamp>()> reader,std::function<bool()> still=[] {return false;})
        :stream(std::move(key)),name(std::move(sender)),image(std::move(reader)),retained(std::move(still)) {state.stream=stream;state.sender=name;}
    void start(){if(worker.joinable())return;worker=std::jthread([this](std::stop_token stop){
#ifdef _WIN32
        spoutDX spout;
        const bool opened=spout.OpenDirectX11()&&spout.SetSenderName(name.c_str());
        if(opened)spout.SetSenderFormat(DXGI_FORMAT_B8G8R8A8_UNORM);
        {std::lock_guard lock(mutex);state.connected=false;
            state.error=opened?"Waiting for fresh media frame":"DirectX11 Spout initialization failed";}
        Timestamp last{};qint64 last_key{};
        while(!stop.stop_requested()){
            auto [frame,time]=image();
            const bool still=retained(),stale=!still&&Clock::now()-time>500'000'000;
            if(!opened||frame.isNull()||time<last||(time==last&&(!still||frame.cacheKey()==last_key))||stale){
                if(!opened||frame.isNull()||stale){std::lock_guard lock(mutex);
                    state.connected=false;if(opened)state.error="Waiting for fresh media frame";}
                std::this_thread::sleep_for(std::chrono::milliseconds(20));continue;}
            auto data=frame.convertToFormat(QImage::Format_ARGB32);
            const bool ok=spout.SendImage(data.constBits(),static_cast<unsigned>(data.width()),
                static_cast<unsigned>(data.height()),static_cast<unsigned>(data.bytesPerLine()));
            {std::lock_guard lock(mutex);if(ok){state.hz=last&&time>last?1e9/double(time-last):0;
                ++state.frames;state.last_time=time;state.connected=true;state.error.clear();}
                else{++state.failures;state.connected=false;state.error="Spout SendImage failed";}}
            last=time;last_key=frame.cacheKey();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        spout.ReleaseSender();spout.CloseDirectX11();
#else
        (void)stop;
#endif
        std::lock_guard lock(mutex);state.connected=false;
    });}
    void stop(){if(worker.joinable()){worker.request_stop();worker.join();}}
    MediaStatus status()const{std::lock_guard lock(mutex);return state;}
};
SpoutOutput::SpoutOutput(const VideoSource& video,const Perception& perception):video_(video),perception_(perception){
    auto camera=[this,cached=QImage{},key=qint64{},flags=-1]()mutable->std::pair<QImage,Timestamp>{
        if(auto frame=video_.frames().latest()){
            const auto orientation=perception_.imageFlips().value("camera").toMap();const int current=(orientation.value("horizontal").toBool()?1:0)|(orientation.value("vertical").toBool()?2:0);
            if(key!=frame->image.cacheKey()||flags!=current){cached=perception_.orientImage("camera",frame->image);key=frame->image.cacheKey();flags=current;}
            return {cached,frame->timestamp};}cached={};key=0;return {};
    };
    senders_.push_back(std::make_unique<Sender>("camera","INPUT HUB Camera",camera,[this]{auto frame=video_.frames().latest();return frame&&frame->still;}));
    for(const auto& [key,name]:std::vector<std::pair<std::string,std::string>>{{"motion","INPUT HUB Motion"},
            {"foreground","INPUT HUB Foreground"},{"temporal_50ms","INPUT HUB Temporal 50ms"},
            {"persistence","INPUT HUB Persistence"},{"leap_ir_a","INPUT HUB Leap IR A"},{"leap_ir_b","INPUT HUB Leap IR B"}}){
        senders_.push_back(std::make_unique<Sender>(key,name,[this,key]()->std::pair<QImage,Timestamp>{
            return perception_.imageWithTime(QString::fromStdString(key));
        }));
    }
}
SpoutOutput::~SpoutOutput(){stop();}
void SpoutOutput::start(){for(auto& sender:senders_)sender->start();}
void SpoutOutput::stop(){for(auto& sender:senders_)sender->stop();}
std::vector<MediaStatus> SpoutOutput::statuses()const{std::vector<MediaStatus> result;for(const auto& sender:senders_)result.push_back(sender->status());return result;}
}
