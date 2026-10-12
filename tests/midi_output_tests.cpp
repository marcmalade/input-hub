#include "inputhub/outputs/midi.hpp"
#include "inputhub/sources/midi_source.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace inputhub;
using namespace std::chrono_literals;
namespace {
bool wait_for(auto predicate,int milliseconds=2000){
    const auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(milliseconds);
    while(std::chrono::steady_clock::now()<end){if(predicate())return true;std::this_thread::sleep_for(10ms);}
    return predicate();
}
bool path_seen(const Registry& registry,const std::string& tail){
    for(const auto& s:registry.snapshot())if(s.descriptor.path.find("/midi/")!=std::string::npos
        &&s.descriptor.path.ends_with(tail)&&s.sample.valid&&s.updates>0)return true;
    return false;
}
}
int main(){
    const auto ports=outputs::midi_output_ports();
    const auto found=std::find_if(ports.begin(),ports.end(),[](const auto& p){return p.name.find("Loopback (A)")!=std::string::npos;});
    if(found==ports.end()){std::cout<<"SKIP virtual MIDI loopback unavailable\n";return 0;}
    Engine runtime;MidiSource input(runtime.registry(),runtime.create_channel("test_midi_input"));
    outputs::MidiDestination output("Loopback (A)");
    if(!output.set_target("note",{outputs::MidiOutputKind::Note,0,60,100,70})
        ||!output.set_target("cc",{outputs::MidiOutputKind::ControlChange,0,74})
        ||!output.set_target("bend",{outputs::MidiOutputKind::PitchBend,0,0})
        ||!output.set_target("program",{outputs::MidiOutputKind::ProgramChange,0,0}))return 1;
    runtime.start();input.start();output.start();
    if(!wait_for([&]{return input.status().connected&&output.status().connected;}))return 2;
    auto send=[&](const char* id,double value){return output.enqueue({id,"",value,Clock::now(),1,true});};
    if(!send("note",.8)||!wait_for([&]{return path_seen(runtime.registry(),"/channel/0/note_on");}))return 3;
    if(!wait_for([&]{return path_seen(runtime.registry(),"/channel/0/note_off");}))return 4;
    if(!send("cc",.5)||!wait_for([&]{return path_seen(runtime.registry(),"/channel/0/cc/74");}))return 5;
    if(!send("bend",.5)||!wait_for([&]{return path_seen(runtime.registry(),"/channel/0/pitch_bend");}))return 6;
    if(!send("program",12)||!wait_for([&]{return path_seen(runtime.registry(),"/channel/0/program_change");}))return 7;
    // Software fault injection: absent selected device, then restore enumeration.
    input.stop();runtime.synchronize();input.configure({{"device_index",std::int64_t{65535}}});input.start();
    if(!wait_for([&]{return !input.status().error.empty()&&!input.status().connected;}))return 9;
    if(!output.status().connected)return 10;
    input.stop();input.configure({});input.start();
    if(!wait_for([&]{return input.status().connected;})||!send("cc",.75)
        ||!wait_for([&]{return path_seen(runtime.registry(),"/channel/0/cc/74");}))return 11;
    const auto state=output.status();output.stop();input.stop();runtime.stop();
    if(state.sent<5||state.errors)return 8;
    std::cout<<"PASS MIDI output Note/CC/PitchBend/ProgramChange with loopback, sent="<<state.sent<<"\n";
    std::cout<<"PASS MIDI unavailable input and software reconnect; output remains active\n";
}
