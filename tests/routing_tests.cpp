#include "inputhub/interaction/interaction.hpp"
#include "inputhub/routing/routing.hpp"
#include "inputhub/routing/templates.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <iostream>

using namespace inputhub;
namespace {
struct Sink: routing::Destination {
    mutable std::mutex mutex;std::vector<routing::RoutePacket> packets;std::vector<Timestamp> dispatch_times;std::atomic<bool> fail{false};
    bool enqueue(const routing::RoutePacket& p)override{std::lock_guard lock(mutex);if(fail)return false;packets.push_back(p);dispatch_times.push_back(Clock::now());return true;}
    routing::DestinationStatus status()const override{std::lock_guard lock(mutex);return {!fail,fail?"failed":"ready",packets.size()};}
    std::vector<routing::RoutePacket> copy()const{std::lock_guard lock(mutex);return packets;}
    std::vector<Timestamp> times()const{std::lock_guard lock(mutex);return dispatch_times;}
};
bool near(double a,double b){return std::abs(a-b)<1e-5;}
void policies(){
    const auto now=Clock::now();
    SignalSnapshot a,b;a.descriptor.path="/ih/v1/source/a";a.sample={.2,{},now-20'000'000,true,.9};
    b.descriptor.path="/ih/v1/source/b";b.sample={.8,{},now-10'000'000,true,.5};
    interaction::Policy p;p.candidates={{a.descriptor.path,3},{b.descriptor.path,1}};
    const std::vector snapshots{a,b};
    p.selection=interaction::Selection::Manual;assert(near(interaction::evaluate(p,snapshots,now).value,.2));
    p.selection=interaction::Selection::Preferred;assert(near(interaction::evaluate(p,snapshots,now).value,.2));
    p.selection=interaction::Selection::LatestValid;assert(near(interaction::evaluate(p,snapshots,now).value,.8));
    p.selection=interaction::Selection::HighestConfidence;assert(near(interaction::evaluate(p,snapshots,now).value,.2));
    p.selection=interaction::Selection::Maximum;assert(near(interaction::evaluate(p,snapshots,now).value,.8));
    p.selection=interaction::Selection::Minimum;assert(near(interaction::evaluate(p,snapshots,now).value,.2));
    p.selection=interaction::Selection::Average;assert(near(interaction::evaluate(p,snapshots,now).value,.5));
    p.selection=interaction::Selection::WeightedBlend;assert(near(interaction::evaluate(p,snapshots,now).value,.35));
    a.sample.valid=false;
    p.selection=interaction::Selection::Manual;assert(!interaction::evaluate(p,{a,b},now).valid);
    p.selection=interaction::Selection::Preferred;assert(near(interaction::evaluate(p,{a,b},now).value,.8));
    a.sample.valid=true;p.selection=interaction::Selection::WeightedBlend;
    b.sample.valid=false;assert(near(interaction::evaluate(p,{a,b},now).value,.2));
    a.sample.timestamp=now-1'000'000'000;assert(!interaction::evaluate(p,{a,b},now).valid);
    assert(interaction::vocabulary().size()==22);
    assert(interaction::default_policies().size()==22);
}
void processors(){
    const auto t=Clock::now();const std::vector<SignalSnapshot> snapshot;
    auto one=[&](routing::Processor p,double input){routing::Pipeline line({p});return line.process(input,t,false,snapshot);};
    using O=routing::Operation;
    assert(near(*one({O::Remap,0,1,10,20},.4),14));
    assert(near(*one({O::Invert,0,1},.3),.7));
    assert(near(*one({O::Clamp,0,1},2),1));
    assert(near(*one({O::Curve,0,2},.5),.25));
    assert(near(*one({O::DeadZone,0,.2},.1),0));
    assert(near(*one({O::Threshold,.5},.6),1));
    assert(near(*one({O::Quantize,.25},.62),.5));
    routing::Pipeline smooth({{O::Smooth,0,.1}});assert(near(*smooth.process(0,t,false,snapshot),0));
    assert(*smooth.process(1,t+100'000'000,false,snapshot)>.6);
    routing::Pipeline release({{O::AttackRelease,.01,1}});release.process(0,t,false,snapshot);
    assert(*release.process(1,t+100'000'000,false,snapshot)>.9);
    assert(*release.process(0,t+200'000'000,false,snapshot)>.8);
    routing::Pipeline hys({{O::Hysteresis,.3,.7}});
    assert(near(*hys.process(.6,t,false,snapshot),0));assert(near(*hys.process(.8,t+1,false,snapshot),1));
    assert(near(*hys.process(.5,t+2,false,snapshot),1));assert(near(*hys.process(.2,t+3,false,snapshot),0));
    routing::Pipeline rate({{O::RateLimit,.1}});assert(rate.process(.2,t,false,snapshot));
    assert(!rate.process(.3,t+50'000'000,false,snapshot));assert(rate.process(.4,t+150'000'000,false,snapshot));
    routing::Pipeline slew({{O::Slew,2,2}});slew.process(0,t,false,snapshot);
    assert(near(*slew.process(1,t+100'000'000,false,snapshot),.2));
    routing::Pipeline derivative({{O::Derivative}});derivative.process(1,t,false,snapshot);
    assert(near(*derivative.process(2,t+500'000'000,false,snapshot),2));
    assert(near(*derivative.process(4,t+1'000'000'000,false,snapshot),4));
    routing::Pipeline integrate({{O::Integrate}});integrate.process(2,t,false,snapshot);
    assert(near(*integrate.process(2,t+500'000'000,false,snapshot),1));
    routing::Pipeline sample_hold({{O::SampleHold,.2}});
    assert(near(*sample_hold.process(.1,t,false,snapshot),.1));
    assert(near(*sample_hold.process(.8,t+100'000'000,false,snapshot),.1));
    assert(near(*sample_hold.process(.8,t+250'000'000,false,snapshot),.8));
    routing::Pipeline hold({{O::Hold,.2,.5}});
    assert(near(*hold.process(.9,t,false,snapshot),.9));
    assert(near(*hold.process(0,t+100'000'000,false,snapshot),.9));
    assert(near(*hold.process(0,t+250'000'000,false,snapshot),0));
    routing::Pipeline debounce({{O::Debounce,.1}});
    assert(near(*debounce.process(0,t,false,snapshot),0));
    assert(near(*debounce.process(1,t+10'000'000,false,snapshot),0));
    assert(near(*debounce.process(1,t+120'000'000,false,snapshot),1));
    SignalSnapshot extra;extra.descriptor.path="/ih/v1/source/extra";extra.sample={.8,{},t,true,1};
    std::vector<SignalSnapshot> mixed{extra};
    routing::Processor mix{O::WeightedMix,0,3};mix.inputs={{extra.descriptor.path,1}};
    routing::Pipeline mixer({mix});assert(near(*mixer.process(.2,t,false,mixed),.35));
    for(const auto [operation,expected]:std::vector<std::pair<O,double>>{
        {O::Minimum,.2},{O::Maximum,.8},{O::Average,.5},{O::Sum,1.0}}){
        routing::Processor p{operation};p.inputs={{extra.descriptor.path,1}};
        routing::Pipeline line({p});assert(near(*line.process(.2,t,false,mixed),expected));
    }
    routing::Processor gate{O::Gate,.5};gate.inputs={{extra.descriptor.path,1}};
    routing::Pipeline gated({gate});assert(near(*gated.process(.2,t,false,mixed),.2));
    extra.sample.value=.2;assert(!gated.process(.2,t+1,false,{extra}));
    routing::Pipeline event({{O::Smooth,0,1},{O::AttackRelease,.1,.2}});
    assert(near(*event.process(.3,t,true,snapshot),.3));
    assert(near(*event.process(.9,t+100'000'000,true,snapshot),.9));
    routing::Pipeline event_limit({{O::RateLimit,.3}});
    assert(event_limit.process(1,t,true,snapshot));
    assert(!event_limit.process(1,t+100'000'000,true,snapshot));
    assert(event_limit.process(1,t+350'000'000,true,snapshot));
}
void routes(){
    Registry registry;SignalDescriptor scalar{"/ih/v1/source/camera/test","Test","camera"};
    auto source=registry.register_signal(scalar);
    auto good=std::make_shared<Sink>(),bad=std::make_shared<Sink>();bad->fail=true;
    routing::Engine engine(registry);
    assert(engine.add({"good","/ih/v1/source/camera/test","/ih/v1/test",{},good}));
    assert(engine.add({"bad","/ih/v1/source/camera/test","/ih/v1/test",{},bad}));
    engine.start();registry.publish(source,{.7,{},Clock::now(),true,1});
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    engine.stop();assert(good->copy().size()==1);assert(bad->copy().empty());
    const auto monitors=engine.monitors();assert(monitors.size()==2&&monitors[0].updates==1&&monitors[1].drops==1);
    for(const auto& name:routing::template_names()){
        auto preset=routing::make_template(name,good);assert(preset.routes.size()==4);
        if(name=="generic_osc")assert(preset.routes[0].address==preset.routes[0].source_path);
    }
    Registry events;const auto event_id=events.register_signal({"/ih/v1/event/test/pulse","Pulse","test",SignalType::Event,DataLevel::Events});
    auto impulse=std::make_shared<Sink>();routing::Engine event_router(events);
    assert(event_router.add({"impulse","/ih/v1/event/test/pulse","/impulse",{{routing::Operation::Smooth,0,1}},impulse}));
    event_router.start();const auto original=Clock::now()-5'000'000;
    assert(events.publish(event_id,{.9,{},original,true,1}));
    std::this_thread::sleep_for(std::chrono::milliseconds(40));event_router.stop();
    auto delivered=impulse->copy();assert(delivered.size()==1&&delivered[0].source_time==original
        &&near(std::get<double>(delivered[0].value),.9));
}
void bounded_outputs(){
    Registry registry;auto signal=registry.register_signal({"/ih/v1/source/bounded/x","X","bounded",SignalType::Continuous,DataLevel::Semantic,"unitless",Range{-1,1},Range{-1,1}});
    auto sink=std::make_shared<Sink>();routing::Engine router(registry);assert(router.add({"bounded","/ih/v1/source/bounded/x","/x",{},sink}));router.set_output_policy(true,20);router.start();
    const auto begin=Clock::now();for(int i=0;i<80;++i){registry.publish(signal,{i%2?2.:-2.,{},Clock::now(),true,1});std::this_thread::sleep_for(std::chrono::milliseconds(3));}
    router.stop();auto packets=sink->copy();assert(!packets.empty()&&packets.size()<=std::size_t((Clock::now()-begin)/50'000'000+2));
    const auto times=sink->times();
    for(std::size_t i=0;i<packets.size();++i){
        assert(std::abs(std::get<double>(packets[i].value))<=1);
        if(i){assert(packets[i].source_time>packets[i-1].source_time);assert(times[i]-times[i-1]>=48'000'000);}
    }
    sink=std::make_shared<Sink>();routing::Engine unchanged(registry);assert(unchanged.add({"constant","/ih/v1/source/bounded/x","/x",{},sink}));unchanged.set_output_policy(true,30);unchanged.start();
    for(int i=0;i<80;++i){registry.publish(signal,{.5,{},Clock::now(),true,1});std::this_thread::sleep_for(std::chrono::milliseconds(3));}unchanged.stop();assert(sink->copy().size()<=2);
    Registry events;auto id=events.register_signal({"/ih/v1/event/bounded/pulse","Pulse","bounded",SignalType::Event,DataLevel::Events});sink=std::make_shared<Sink>();routing::Engine discrete(events);assert(discrete.add({"events","/ih/v1/event/bounded/pulse","/pulse",{},sink}));discrete.set_output_policy(true,10);discrete.start();
    const auto original=Clock::now()-1'000'000;for(int i=0;i<20;++i)assert(events.publish(id,{1.,{},original+i,true,1}));std::this_thread::sleep_for(std::chrono::milliseconds(40));discrete.stop();auto output=sink->copy();assert(output.size()==20&&output.front().source_time==original);
}
void throttled_output_delivers_trailing_change(){
    Registry registry;
    const auto id=registry.register_signal({"/ih/v1/source/sparse/cap","Capped","sparse"});
    auto sink=std::make_shared<Sink>();
    routing::Engine router(registry);
    assert(router.add({"capped","/ih/v1/source/sparse/cap","/cap",{},sink}));
    router.set_output_policy(true,5);
    router.start();
    const auto wait_for=[&](std::size_t count){
        const auto until=Clock::now()+450'000'000;
        while(Clock::now()<until&&sink->copy().size()<count)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        return sink->copy().size()>=count;
    };
    assert(registry.publish(id,{.1,{},Clock::now(),true,1}));
    assert(wait_for(1));
    assert(registry.publish(id,{.4,{},Clock::now(),true,1}));
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    const auto latest_time=Clock::now();
    assert(registry.publish(id,{.8,{},latest_time,true,.75}));
    assert(wait_for(2));
    router.stop();
    const auto packets=sink->copy();
    assert(packets.size()==2&&near(std::get<double>(packets.back().value),.8));
    assert(packets.back().source_time==latest_time&&packets.back().confidence==.75);
}
void superseded_queue_failure_is_not_replayed(){
    Registry registry;
    const auto id=registry.register_signal({"/ih/v1/source/sparse/retry","Retry","sparse"});
    auto sink=std::make_shared<Sink>();
    routing::Engine router(registry);
    assert(router.add({"retry","/ih/v1/source/sparse/retry","/retry",{},sink}));
    router.set_output_policy(true,30);
    router.set_hold_last(true);
    router.start();
    const auto wait_for=[&](auto condition, Timestamp timeout_ns){
        const auto until=Clock::now()+timeout_ns;
        while(Clock::now()<until&&!condition())
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        return condition();
    };
    assert(registry.publish(id,{.2,{},Clock::now(),true,1}));
    assert(wait_for([&]{return sink->copy().size()==1;},450'000'000));

    sink->fail=true;
    assert(registry.publish(id,{.9,{},Clock::now(),true,1}));
    assert(wait_for([&]{return router.monitors()[0].drops>=1;},450'000'000));
    // The control returns to the last delivered value before the destination recovers.
    assert(registry.publish(id,{.2,{},Clock::now(),true,1}));
    assert(wait_for([&]{auto m=router.monitors()[0];return m.processed&&near(std::get<double>(*m.processed),.2);},450'000'000));
    sink->fail=false;
    assert(wait_for([&]{return sink->copy().size()>=2;},1'350'000'000));
    router.stop();
    const auto packets=sink->copy();
    assert(near(std::get<double>(packets.back().value),.2));
}
void sparse_outputs(){
    Registry registry;auto id=registry.register_signal({"/ih/v1/source/sparse/x","Sparse","sparse"});
    auto sink=std::make_shared<Sink>();routing::Engine router(registry);router.set_output_policy(true,30);router.set_hold_last(true);
    assert(router.add({"sparse","/ih/v1/source/sparse/x","/x",{},sink}));router.start();
    const auto original=Clock::now();registry.publish(id,{.02,.02,original,true,1});std::this_thread::sleep_for(std::chrono::milliseconds(60));
    // Recompute an existing route even when no new input arrives, bypassing
    // the continuous-send cap exactly once for the explicit user edit.
    router.set_processors("/ih/v1/source/sparse/x",{{routing::Operation::Remap,0,.04,0,1},{routing::Operation::Clamp,0,1}});
    std::this_thread::sleep_for(std::chrono::milliseconds(50));assert(near(std::get<double>(*router.monitors()[0].output),.5));
    registry.invalidate_signal(id);std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    const auto held=router.monitors()[0];assert(held.held&&held.output&&near(std::get<double>(*held.output),.5));
    const auto source=registry.find(id);assert(!source->sample.valid&&source->sample.timestamp==original&&near(std::get<double>(*source->sample.raw_value),.02));
    const auto repeats=sink->copy();assert(repeats.size()>=3&&repeats.size()<=4&&repeats.back().source_time==original&&near(std::get<double>(repeats.back().value),.5));
    registry.publish(id,{.01,.01,Clock::now(),true,1});std::this_thread::sleep_for(std::chrono::milliseconds(60));
    assert(!router.monitors()[0].held&&near(std::get<double>(*router.monitors()[0].output),.25));
    registry.publish(id,{0.,0.,Clock::now(),true,1});std::this_thread::sleep_for(std::chrono::milliseconds(60));
    assert(!router.monitors()[0].held&&near(std::get<double>(*router.monitors()[0].output),0));
    sink->fail=true;registry.invalidate_signal(id);std::this_thread::sleep_for(std::chrono::milliseconds(1250));
    assert(router.monitors()[0].drops<=2);router.stop();
    const auto known_time=Clock::now();registry.publish(id,{.25,.25,known_time,true,1});
    const auto missing=registry.register_signal({"/ih/v1/source/sparse/missing","Missing","sparse"});
    std::this_thread::sleep_for(std::chrono::milliseconds(550));sink=std::make_shared<Sink>();routing::Engine restored(registry);
    restored.set_hold_last(true);restored.set_output_policy(true,30);
    assert(restored.add({"restored","/ih/v1/source/sparse/x","/x",{},sink}));
    assert(restored.add({"missing","/ih/v1/source/sparse/missing","/missing",{},sink}));restored.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(60));const auto restored_values=restored.monitors();
    assert(restored_values[0].held&&near(std::get<double>(*restored_values[0].output),.25)&&restored_values[0].source_time==known_time);
    assert(!restored_values[1].output&&registry.find(missing)->updates==0);restored.stop();
    sink=std::make_shared<Sink>();sink->fail=true;routing::Engine late_destination(registry);late_destination.set_hold_last(true);
    assert(late_destination.add({"late","/ih/v1/source/sparse/x","/x",{},sink}));late_destination.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(60));assert(!late_destination.monitors()[0].output);sink->fail=false;
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));late_destination.stop();
    assert(late_destination.monitors()[0].held&&near(std::get<double>(*late_destination.monitors()[0].output),.25));
    assert(sink->copy().size()==1&&sink->copy()[0].source_time==known_time);
}
}
int main(){policies();processors();routes();bounded_outputs();throttled_output_delivers_trailing_change();superseded_queue_failure_is_not_replayed();sparse_outputs();std::cout<<"Phase 4 interaction and routes: PASS\n";}
