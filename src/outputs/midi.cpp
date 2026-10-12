#include "inputhub/outputs/midi.hpp"
#include <algorithm>
#include <cmath>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <mmsystem.h>
#endif

namespace inputhub::outputs {
std::optional<MidiTarget> MidiDestination::target(const std::string& route_id) const {
    std::lock_guard lock(mutex_);const auto it=targets_.find(route_id);
    return it==targets_.end()?std::optional<MidiTarget>{}:it->second;
}
std::vector<MidiOutputPort> midi_output_ports(){
    std::vector<MidiOutputPort> result;
#ifdef _WIN32
    for(unsigned i=0;i<midiOutGetNumDevs();++i){MIDIOUTCAPSA caps{};
        if(midiOutGetDevCapsA(i,&caps,sizeof(caps))==MMSYSERR_NOERROR)result.push_back({i,caps.szPname});}
#endif
    return result;
}
MidiDestination::MidiDestination(std::string port):port_name_(std::move(port)){status_.detail="stopped";}
MidiDestination::~MidiDestination(){stop();}
bool MidiDestination::set_target(std::string id,MidiTarget target){
    if(id.empty()||target.channel<0||target.channel>15||target.number<0||target.number>127
        ||target.velocity<0||target.velocity>127||target.note_ms<1||target.note_ms>60000
        ||int(target.kind)<0||int(target.kind)>int(MidiOutputKind::ProgramChange))return false;
    std::lock_guard lock(mutex_);if(worker_.joinable())return false;targets_[std::move(id)]=target;return true;
}
void MidiDestination::start(){if(worker_.joinable())return;accepting_=true;worker_=std::jthread([this](std::stop_token s){run(s);});}
void MidiDestination::stop(){accepting_=false;if(worker_.joinable()){worker_.request_stop();wake_.notify_all();worker_.join();}}
bool MidiDestination::enqueue(const routing::RoutePacket& packet){std::lock_guard lock(mutex_);
    if(!accepting_||queue_.size()>=1024){++status_.dropped;return false;}
    queue_.push_back(packet);wake_.notify_one();return true;}
routing::DestinationStatus MidiDestination::status()const{std::lock_guard lock(mutex_);return status_;}
void MidiDestination::run(std::stop_token stop){
#ifdef _WIN32
    HMIDIOUT handle{};
    auto next_scan=std::chrono::steady_clock::time_point{};
    auto open_port=[&]{
        const auto ports=midi_output_ports();
        const auto selected=std::find_if(ports.begin(),ports.end(),[&](const auto& p){return port_name_.empty()||p.name.find(port_name_)!=std::string::npos;});
        if(selected!=ports.end()&&midiOutOpen(&handle,selected->index,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)handle=nullptr;
        std::lock_guard lock(mutex_);status_.connected=handle!=nullptr;status_.detail=handle?selected->name:"MIDI output port unavailable; retrying";
    };
    struct NoteOff{std::chrono::steady_clock::time_point due;std::uint32_t word;};
    std::vector<NoteOff> pending;
    auto transmit=[&](std::uint32_t word){const auto ok=handle&&midiOutShortMsg(handle,word)==MMSYSERR_NOERROR;
        if(!ok&&handle){midiOutReset(handle);midiOutClose(handle);handle=nullptr;}
        std::lock_guard lock(mutex_);if(ok){++status_.sent;status_.connected=true;}
        else{++status_.errors;status_.connected=false;status_.detail="MIDI short-message send failed; retrying";}return ok;};
    while(!stop.stop_requested()){
        const auto now=std::chrono::steady_clock::now();
        if(!handle&&now>=next_scan){open_port();next_scan=now+std::chrono::seconds(1);}
        for(auto it=pending.begin();it!=pending.end();)if(it->due<=now){transmit(it->word);it=pending.erase(it);}else ++it;
        routing::RoutePacket packet;bool ready=false;MidiTarget target;
        {std::unique_lock lock(mutex_);wake_.wait_for(lock,std::chrono::milliseconds(5),[&]{return !queue_.empty()||stop.stop_requested();});
            if(!queue_.empty()){packet=std::move(queue_.front());queue_.pop_front();
                const auto found=targets_.find(packet.route_id);if(found!=targets_.end()){target=found->second;ready=true;}else ++status_.errors;}}
        if(!ready)continue;
        const auto* value=std::get_if<double>(&packet.value);if(!value||!std::isfinite(*value))continue;
        const auto normalized=std::clamp(*value,0.,1.);
        const auto status_byte=[&](int kind){return std::uint32_t(kind|(target.channel&15));};
        std::uint32_t word{};
        switch(target.kind){
        case MidiOutputKind::Note:{const int velocity=std::clamp(int(std::lround(normalized*target.velocity)),1,127);
            word=status_byte(0x90)|(target.number<<8)|(velocity<<16);
            if(transmit(word)){
                const auto off=status_byte(0x80)|(target.number<<8);
                auto prior=std::find_if(pending.begin(),pending.end(),[&](const auto& p){return p.word==off;});
                const auto due=std::chrono::steady_clock::now()+std::chrono::milliseconds(target.note_ms);
                if(prior!=pending.end())prior->due=due;else pending.push_back({due,off});
            }
            continue;}
        case MidiOutputKind::ControlChange:word=status_byte(0xB0)|(target.number<<8)|(std::uint32_t(std::lround(normalized*127))<<16);break;
        case MidiOutputKind::PitchBend:{const auto bend=std::uint32_t(std::lround(normalized*16383));word=status_byte(0xE0)|((bend&127)<<8)|(((bend>>7)&127)<<16);break;}
        case MidiOutputKind::ProgramChange:word=status_byte(0xC0)|(std::uint32_t(std::clamp(int(std::lround(*value)),0,127))<<8);break;
        }
        transmit(word);
    }
    if(handle){for(const auto& note:pending)transmit(note.word);midiOutReset(handle);midiOutClose(handle);}
#else
    (void)stop;
#endif
    std::lock_guard lock(mutex_);status_.connected=false;status_.detail="stopped";status_.dropped+=queue_.size();queue_.clear();
}
}
