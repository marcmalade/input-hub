#include "inputhub/routing/routing.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace inputhub::routing {
namespace {
std::optional<double> numeric(const Value& v){
    if(auto p=std::get_if<double>(&v))return *p;
    if(auto p=std::get_if<bool>(&v))return *p?1.:0.;
    if(auto p=std::get_if<std::int64_t>(&v))return static_cast<double>(*p);
    return {};
}
std::optional<double> lookup(const std::vector<SignalSnapshot>& snapshot,const std::string& path){
    const auto it=std::find_if(snapshot.begin(),snapshot.end(),[&](const auto& s){return s.descriptor.path==path;});
    if(it==snapshot.end()||!it->sample.valid||it->descriptor.type==SignalType::Event||it->age_ns>500'000'000)return {};
    return numeric(it->sample.value);
}
double blend(double old,double next,double seconds,double dt){return seconds<=0?next:old+(next-old)*(1-std::exp(-dt/seconds));}
}
Pipeline::Pipeline(std::vector<Processor> p):processors_(std::move(p)),states_(processors_.size()){}
std::optional<double> Pipeline::process(double input,Timestamp time,bool discrete,const std::vector<SignalSnapshot>& snapshot){
    if(!std::isfinite(input))return {};
    double value=input;
    for(size_t i=0;i<processors_.size();++i){const auto& p=processors_[i];auto& s=states_[i];
        const double dt=s.initialized&&time>s.time?(time-s.time)/1e9:0;
        const double old=s.previous,input_before=value;
        bool update_emit=true;
        // Source events remain timestamped impulses. State filters never reshape them.
        if(discrete) {
            switch(p.operation){
            case Operation::Smooth:case Operation::AttackRelease:case Operation::Debounce:
            case Operation::Hold:case Operation::Slew:
            case Operation::SampleHold:case Operation::Derivative:case Operation::Integrate:
                continue;
            default:break;
            }
        }
        switch(p.operation){
        case Operation::Remap: if(p.b==p.a)return {};value=p.c+(value-p.a)*(p.d-p.c)/(p.b-p.a);break;
        case Operation::Invert:value=p.a+p.b-value;break;
        case Operation::Clamp:value=std::clamp(value,std::min(p.a,p.b),std::max(p.a,p.b));break;
        case Operation::Curve:value=std::copysign(std::pow(std::abs(value),std::max(.001,p.b)),value);break;
        case Operation::DeadZone:if(std::abs(value-p.a)<std::abs(p.b))value=p.a;break;
        case Operation::Smooth:if(s.initialized)value=blend(old,value,std::max(0.,p.b),dt);break;
        case Operation::AttackRelease:if(s.initialized)value=blend(old,value,value>old?std::max(0.,p.a):std::max(0.,p.b),dt);break;
        case Operation::Threshold:value=value>=p.a?1:0;break;
        case Operation::Hysteresis:s.gate=s.gate?value>p.a:value>=p.b;value=s.gate?1:0;break;
        case Operation::Gate:{auto gate=p.inputs.empty()?std::optional<double>{p.b}:lookup(snapshot,p.inputs.front().first);
            if(!gate||*gate<p.a)return {};break;}
        case Operation::Debounce:
            if(s.initialized&&value!=old){
                if(!s.pending||s.candidate!=value){s.pending=true;s.candidate=value;s.candidate_since=time;}
                if(time-s.candidate_since<static_cast<Timestamp>(std::max(0.,p.a)*1e9)){value=old;update_emit=false;}
                else s.pending=false;
            }else s.pending=false;
            break;
        case Operation::Hold:if(s.initialized&&value<p.b&&time-s.last_emit<static_cast<Timestamp>(std::max(0.,p.a)*1e9)){value=old;update_emit=false;}break;
        case Operation::RateLimit:if(s.initialized&&time-s.last_emit<static_cast<Timestamp>(std::max(0.,p.a)*1e9))return {};break;
        case Operation::Slew:if(s.initialized)value=std::clamp(value,old-std::max(0.,p.a)*dt,old+std::max(0.,p.b)*dt);break;
        case Operation::Quantize:if(p.a>0)value=std::round(value/p.a)*p.a;break;
        case Operation::SampleHold:if(s.initialized&&time-s.last_emit<static_cast<Timestamp>(std::max(0.,p.a)*1e9)){value=old;update_emit=false;}break;
        case Operation::Derivative:value=dt>0?(value-s.previous_input)/dt:0;break;
        case Operation::Integrate:s.accumulator+=value*dt;value=s.accumulator;break;
        case Operation::Minimum:case Operation::Maximum:case Operation::Average:case Operation::Sum:case Operation::WeightedMix:{
            double total=value*(p.operation==Operation::WeightedMix?p.b:1);double weight=p.operation==Operation::WeightedMix?p.b:1;
            for(const auto& [path,w]:p.inputs)if(const auto other=lookup(snapshot,path)){
                if(p.operation==Operation::Minimum)total=std::min(total,*other);
                else if(p.operation==Operation::Maximum)total=std::max(total,*other);
                else {const double factor=p.operation==Operation::WeightedMix?w:1.;total+=*other*factor;weight+=factor;}
            }
            value=(p.operation==Operation::Average||p.operation==Operation::WeightedMix)&&weight>0?total/weight:total;break;
        }
        }
        if(!std::isfinite(value))return {};
        s.previous_input=input_before;s.previous=value;s.time=time;s.initialized=true;
        if(update_emit)s.last_emit=time;
    }
    return value;
}
Engine::Engine(const Registry& registry):registry_(registry){}
Engine::~Engine(){stop();}
bool Engine::add(RouteConfig config){
    if(config.id.empty()||config.source_path.empty()||!config.destination||!config.source_path.starts_with("/ih/v1/"))return false;
    std::lock_guard lock(mutex_);
    if(std::any_of(routes_.begin(),routes_.end(),[&](const auto& r){return r.config.id==config.id;}))return false;
    RouteMonitor monitor;monitor.id=config.id;monitor.source_path=config.source_path;monitor.address=config.address;
    Pipeline pipeline(config.processors);routes_.push_back({std::move(config),std::move(pipeline),std::move(monitor)});return true;
}
bool Engine::remove(const std::string& id){
    std::lock_guard lock(mutex_);
    const auto old=routes_.size();
    std::erase_if(routes_,[&](const Entry& r){return r.config.id==id;});
    return routes_.size()!=old;
}
void Engine::clear(){std::lock_guard lock(mutex_);routes_.clear();}
void Engine::set_processors(const std::string& path,std::vector<Processor> processors){
    std::lock_guard lock(mutex_);for(auto& r:routes_)if(r.config.source_path==path){r.config.processors=processors;r.pipeline=Pipeline(processors);r.reshape=true;}
}
void Engine::set_source_enabled(const std::string& path,bool enabled){
    std::lock_guard lock(mutex_);for(auto& r:routes_)if(r.config.source_path==path){r.config.enabled=enabled;if(enabled)r.reshape=true;}
}
void Engine::set_output_policy(bool bounded,int hz){bounded_=bounded;output_hz_=std::clamp(hz,0,120);}
std::vector<RouteConfig> Engine::configs()const{
    std::lock_guard lock(mutex_);std::vector<RouteConfig> result;result.reserve(routes_.size());
    for(const auto& route:routes_)result.push_back(route.config);return result;
}
void Engine::start(){if(worker_.joinable())return;
    event_cursor_=registry_.events_since(std::numeric_limits<std::uint64_t>::max()).latest_sequence;
    worker_=std::jthread([this](std::stop_token stop){run(stop);});}
void Engine::stop(){if(worker_.joinable()){worker_.request_stop();worker_.join();}}
std::vector<RouteMonitor> Engine::monitors()const{
    std::lock_guard lock(mutex_);std::vector<RouteMonitor> result;
    for(const auto& r:routes_){auto m=r.monitor;m.enabled=r.config.enabled;m.destination=r.config.destination->status();result.push_back(std::move(m));}return result;
}
void Engine::run(std::stop_token stop){
    while(!stop.stop_requested()){
        const auto batch=registry_.events_since(event_cursor_);event_cursor_=batch.latest_sequence;
        {
        std::lock_guard lock(mutex_);
        std::vector<SignalSnapshot> snapshot;
        auto include=[&](const std::string& path){if(std::none_of(snapshot.begin(),snapshot.end(),[&](const auto& s){return s.descriptor.path==path;}))if(auto s=registry_.find(path))snapshot.push_back(*s);};
        for(const auto& route:routes_)if(route.config.enabled){include(route.config.source_path);for(const auto& p:route.config.processors)for(const auto& [path,w]:p.inputs)include(path);}
        for(auto& route:routes_)if(route.config.enabled){
            const auto it=std::find_if(snapshot.begin(),snapshot.end(),[&](const auto& s){return s.descriptor.path==route.config.source_path;});
            if(it==snapshot.end())continue;
            const bool discrete=it->descriptor.type==SignalType::Event;
            route.monitor.event=discrete;
            const bool missing=!it->sample.valid||it->age_ns>500'000'000;
            const auto now=Clock::now();
            if(!discrete&&missing&&!hold_last_){
                route.deferred_packet.reset();
                route.monitor.error=it->sample.valid?"source stale":"source invalid";
                route.monitor.hz=0;route.monitor.processed.reset();route.monitor.output.reset();
                route.pipeline=Pipeline(route.config.processors);continue;
            }
            const auto output_hz=output_hz_.load();
            const bool output_due=output_hz==0||!route.last_delivery
                ||now-route.last_delivery>=1'000'000'000/output_hz;
            auto send_packet=[&](const RoutePacket& packet){
                route.last_delivery=now;
                if(route.config.destination->enqueue(packet)){
                    route.monitor.output=packet.value;const auto previous=route.monitor.last_output;
                    if(previous&&packet.source_time>previous)route.monitor.hz=1e9/double(packet.source_time-previous);
                    route.monitor.last_output=packet.source_time;++route.monitor.updates;route.monitor.error.clear();
                    route.output_confidence=packet.confidence;route.pending_packet.reset();
                }else{if(!discrete)route.pending_packet=packet;++route.monitor.drops;route.monitor.error="destination queue full or stopped";}
            };
            auto deliver=[&](const Sample& sample,bool force=false){
                if(!discrete){
                    // The latest sample supersedes both an unsent update and
                    // a failed attempt, even if it matches the last output.
                    route.deferred_packet.reset();
                    route.pending_packet.reset();
                }
                route.monitor.raw=sample.value;route.monitor.source_time=sample.timestamp;
                if(!sample.valid){route.monitor.error="source invalid";return;}
                const auto n=numeric(sample.value);if(!n){route.monitor.error="source is not scalar";++route.monitor.errors;return;}
                auto processed=route.pipeline.process(*n,sample.timestamp,discrete,snapshot);
                if(!processed){route.monitor.error="processor suppressed sample";return;}
                if(bounded_){const auto range=it->descriptor.normalized_range?it->descriptor.normalized_range:it->descriptor.physical_range;
                    double lower=range&&range->minimum<0?-1.:0.;
                    for(auto p=route.config.processors.rbegin();p!=route.config.processors.rend();++p)if(p->operation==Operation::Clamp){lower=p->a<0?-1.:0.;break;}
                    *processed=std::clamp(*processed,lower,1.);route.monitor.output_min=lower;}
                for(auto p=route.config.processors.rbegin();p!=route.config.processors.rend();++p)if(p->operation==Operation::Clamp){route.monitor.output_min=p->a<0?-1.:0.;break;}
                route.monitor.processed=*processed;
                if(!force&&!discrete&&output_hz>0&&route.monitor.output&&now-route.last_delivery<1'000'000'000)
                    if(auto old=numeric(*route.monitor.output);old&&std::abs(*old-*processed)<.0001)return;
                RoutePacket packet{route.config.id,route.config.address,*processed,sample.timestamp,sample.confidence,discrete};
                if(!force&&!discrete&&!output_due){
                    // Retain the newest value until the next permitted send,
                    // even if a sparse source produces no subsequent updates.
                    route.deferred_packet=std::move(packet);return;
                }
                send_packet(packet);
            };
            if(discrete){for(const auto& event:batch.events)if(event.signal==it->id)deliver(event.original);
                if(batch.missed){route.monitor.drops+=batch.missed;route.monitor.error="event journal overflow";}}
            else {
                route.monitor.held=missing&&route.monitor.output.has_value();
                if(!missing){
                    if(route.monitor.error=="holding last value")route.monitor.error.clear();
                    route.last_valid=it->sample;
                    if(route.reshape||it->updates!=route.last_updates){const bool force=route.reshape;route.reshape=false;route.last_updates=it->updates;deliver(it->sample,force);}
                    else if(route.deferred_packet&&output_due){
                        send_packet(*route.deferred_packet);route.deferred_packet.reset();
                    }
                }else{
                    // Held outputs may preserve the final valid change. Do not
                    // release a deferred packet from a disconnected source.
                    if(route.deferred_packet&&it->sample.valid)route.pending_packet=std::move(route.deferred_packet);
                    route.deferred_packet.reset();
                    // A route created/reloaded after a sparse control last
                    // changed can start from that known valid value, marked
                    // HELD. An invalid/uninitialized source never invents zero.
                    if(!route.last_valid&&!route.monitor.output&&it->sample.valid&&it->updates){route.last_valid=it->sample;route.reshape=false;deliver(it->sample,true);}
                    if(route.reshape&&route.last_valid){route.reshape=false;deliver(*route.last_valid,true);}
                    route.monitor.held=route.monitor.output.has_value();route.monitor.hz=0;
                    route.monitor.error=route.monitor.held?"holding last value":(it->sample.valid?"source stale":"source invalid");
                    // A sparse control retains its last delivered value. The packet keeps
                    // original source time; no new acquisition sample or event is invented.
                    if((route.pending_packet||route.monitor.output)&&route.last_valid&&now-route.last_delivery>=1'000'000'000){
                        RoutePacket packet=route.pending_packet?*route.pending_packet:RoutePacket{route.config.id,route.config.address,*route.monitor.output,route.monitor.last_output,route.output_confidence,false};
                        route.last_delivery=now; // Bound retries too when a destination is stopped/full.
                        if(route.config.destination->enqueue(packet)){route.monitor.output=packet.value;route.monitor.last_output=packet.source_time;route.output_confidence=packet.confidence;route.pending_packet.reset();route.monitor.held=true;route.monitor.error="holding last value";++route.monitor.updates;}
                        else{++route.monitor.drops;route.monitor.error="destination queue full or stopped";}
                    }
                }
            }
        }}
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
}
