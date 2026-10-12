#include "inputhub/interaction/interaction.hpp"
#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace inputhub::interaction {
namespace {
std::optional<double> numeric(const Value& value) {
    if (auto p=std::get_if<double>(&value)) return *p;
    if (auto p=std::get_if<bool>(&value)) return *p?1.0:0.0;
    if (auto p=std::get_if<std::int64_t>(&value)) return static_cast<double>(*p);
    return {};
}
const std::string video="/ih/v1/source/video/camera/";
const std::string leap="/ih/v1/source/leap/orion/semantic/";
const std::string audio="/ih/v1/source/audio/microphone/";
}
const std::vector<std::string>& vocabulary() {
    static const std::vector<std::string> names={"gate","presence","energy","stillness",
        "focus_x","focus_y","focus_z","expansion","contraction","scale","rotation",
        "flow","chaos","symmetry","pressure","release","attention","density",
        "impact","trigger","balance_x","balance_y"};
    return names;
}
std::map<std::string,Policy> default_policies() {
    std::map<std::string,Policy> result;
    auto add=[&](std::string name,std::initializer_list<std::string> paths) {
        Policy p;for(const auto& path:paths)p.candidates.push_back({path,1});
        result.emplace(std::move(name),std::move(p));
    };
    add("gate",{leap+"a/presence",video+"motion/presence",audio+"activity"});
    add("presence",{leap+"a/presence",video+"motion/presence",audio+"activity"});
    add("energy",{video+"motion/energy",audio+"energy",leap+"a/pinch"});
    add("stillness",{leap+"a/stillness",video+"motion/stillness"});
    add("focus_x",{leap+"a/x",video+"motion/x"});
    add("focus_y",{leap+"a/y",video+"motion/y"});
    add("focus_z",{leap+"a/z"});
    add("expansion",{leap+"pair/expansion_velocity",video+"motion/spread_x"});
    add("contraction",{leap+"pair/contraction"});
    add("scale",{leap+"pair/span",video+"motion/occupancy"});
    add("rotation",{leap+"pair/rotation",video+"motion/direction"});
    add("flow",{leap+"a/flow",video+"temporal/fast"});
    add("chaos",{leap+"a/scribble",video+"temporal/complexity",audio+"noisiness"});
    add("symmetry",{leap+"pair/symmetry"});
    add("pressure",{leap+"a/pinch",audio+"rms"});
    add("release",{leap+"a/open"});
    add("attention",{video+"motion/focus",leap+"a/point"});
    add("density",{video+"foreground/area",video+"motion/occupancy"});
    add("impact",{video+"motion/difference",audio+"transient"});
    add("trigger",{leap+"a/pinch",video+"motion/presence"});
    add("balance_x",{video+"motion/balance_x",leap+"a/x"});
    add("balance_y",{video+"motion/balance_y",leap+"a/y"});
    return result;
}
Decision evaluate(const Policy& policy,const std::vector<SignalSnapshot>& signals,Timestamp now) {
    struct Item { const SignalSnapshot* signal; double value,weight; };
    std::vector<Item> found;
    for(std::size_t index=0;index<policy.candidates.size();++index) {
        if(policy.selection==Selection::Manual&&index>0)break;
        const auto& candidate=policy.candidates[index];
        if(!std::isfinite(candidate.weight)||candidate.weight<=0)continue;
        const auto it=std::find_if(signals.begin(),signals.end(),[&](const auto& s){return s.descriptor.path==candidate.path;});
        if(it==signals.end()||!it->sample.valid||it->descriptor.type==SignalType::Event
            ||it->sample.timestamp>now||now-it->sample.timestamp>policy.maximum_age_ns)continue;
        if(const auto v=numeric(it->sample.value);v&&std::isfinite(*v))found.push_back({&*it,*v,candidate.weight});
    }
    if(found.empty())return {};
    const auto one=[&](const Item& item){return Decision{true,item.value,item.signal->sample.confidence,
        item.signal->sample.timestamp,{item.signal->descriptor.path}};};
    switch(policy.selection) {
    case Selection::Manual: case Selection::Preferred: return one(found.front());
    case Selection::LatestValid: return one(*std::max_element(found.begin(),found.end(),[](auto& a,auto& b){return a.signal->sample.timestamp<b.signal->sample.timestamp;}));
    case Selection::HighestConfidence: return one(*std::max_element(found.begin(),found.end(),[](auto& a,auto& b){return a.signal->sample.confidence<b.signal->sample.confidence;}));
    case Selection::Maximum: return one(*std::max_element(found.begin(),found.end(),[](auto& a,auto& b){return a.value<b.value;}));
    case Selection::Minimum: return one(*std::min_element(found.begin(),found.end(),[](auto& a,auto& b){return a.value<b.value;}));
    case Selection::Average: case Selection::WeightedBlend: break;
    }
    Decision result;result.valid=true;double total=0;
    for(const auto& item:found){const double weight=policy.selection==Selection::Average?1:item.weight;
        result.value+=item.value*weight;result.confidence+=item.signal->sample.confidence*weight;
        result.source_time=std::max(result.source_time,item.signal->sample.timestamp);
        result.selected_paths.push_back(item.signal->descriptor.path);total+=weight;}
    result.value/=total;result.confidence/=total;return result;
}
Engine::Engine(inputhub::Engine& runtime):runtime_(runtime),channel_(runtime.create_channel("interaction")),policies_(default_policies()) {
    for(const auto& name:vocabulary()) {
        SignalDescriptor d;d.path="/ih/v1/interaction/"+name;d.name="Interaction "+name;
        d.source_id="interaction";d.level=DataLevel::Interaction;d.type=SignalType::Continuous;
        d.unit="unitless";d.metadata={{"description","Sensor-independent configurable interaction value"}};
        ids_[name]=runtime.registry().register_signal(std::move(d));
    }
}
Engine::~Engine(){stop();}
void Engine::start(){if(worker_.joinable())return;channel_->connected=true;worker_=std::jthread([this](std::stop_token stop){run(stop);});}
void Engine::stop(){if(worker_.joinable()){worker_.request_stop();worker_.join();}channel_->connected=false;}
bool Engine::set_policy(const std::string& name,Policy policy){
    if(!ids_.contains(name)||policy.candidates.empty()||policy.candidates.size()>64||policy.maximum_age_ns<=0
        ||int(policy.selection)<0||int(policy.selection)>int(Selection::WeightedBlend))return false;
    for(const auto& c:policy.candidates)if(c.path.empty()||!std::isfinite(c.weight)||c.weight<=0)return false;
    std::unique_lock lock(mutex_);policies_[name]=std::move(policy);return true;
}
std::map<std::string,Policy> Engine::policies()const{std::shared_lock lock(mutex_);return policies_;}
std::map<std::string,Decision> Engine::decisions()const{std::shared_lock lock(mutex_);return decisions_;}
void Engine::run(std::stop_token stop){
    while(!stop.stop_requested()){
        std::vector<SignalSnapshot> snapshot;const auto now=Clock::now();
        const auto policies= this->policies();std::map<std::string,Decision> next;
        for(const auto& [name,policy]:policies)if(channel_->wanted(ids_.at(name)))for(const auto& c:policy.candidates)
            if(std::none_of(snapshot.begin(),snapshot.end(),[&](const auto& s){return s.descriptor.path==c.path;}))if(auto s=runtime_.registry().find(c.path))snapshot.push_back(*s);
        for(const auto& [name,policy]:policies)if(channel_->wanted(ids_.at(name))){auto d=evaluate(policy,snapshot,now);
            channel_->publish(ids_.at(name),{d.value,{},now,d.valid,d.confidence});next[name]=std::move(d);}
        {std::unique_lock lock(mutex_);decisions_=std::move(next);}
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}
}
