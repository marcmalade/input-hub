#include "inputhub/sources/synthetic.hpp"
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace inputhub;
using namespace std::chrono_literals;
void check(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
template<class F> void throws(F fn) { bool caught = false; try { fn(); } catch (const std::exception&) { caught = true; } check(caught, "expected exception"); }
template<class F> void eventually(F fn) {
    auto deadline = std::chrono::steady_clock::now() + 2s;
    while (!fn()) {
        check(std::chrono::steady_clock::now() < deadline, "condition timed out");
        std::this_thread::sleep_for(2ms);
    }
}
SignalDescriptor descriptor(std::string path, SignalType type = SignalType::Continuous) {
    return {std::move(path), "Test signal", "test", type,
        type == SignalType::Event ? DataLevel::Events : DataLevel::Raw, "unitless", {}, {}, {}};
}
Sample sample(Value value = 0.0) { return {value, value, Clock::now(), true, 0.75}; }
void registry_stress() {
    Registry registry;
    auto id = registry.register_signal(descriptor("/ih/v1/source/test/value"));
    for (int i = 0; i < 100000; ++i) check(registry.publish(id, sample(static_cast<double>(i))), "publish failed");
    auto snapshot = registry.snapshot();
    check(snapshot[0].updates == 100000, "lost updates");
    check(std::get<double>(snapshot[0].sample.value) == 99999, "incorrect latest value");
    throws([&] { registry.register_signal(descriptor("/ih/v1/source/test/value")); });
    throws([&] { registry.register_signal(descriptor("/ih/v2/source/test/value")); });
    throws([&] { registry.register_signal(descriptor("/ih/v1/source/test//value")); });
    auto bad = descriptor("/ih/v1/source/test/bad"); bad.normalized_range = Range{2, 1};
    throws([&] { registry.register_signal(bad); });
}
void validity_and_types() {
    Registry registry;
    auto id = registry.register_signal(descriptor("/ih/v1/source/test/zero"));
    check(!registry.snapshot()[0].sample.valid, "new signal must be invalid");
    const auto zero = sample();
    check(registry.publish(id, zero), "valid zero refused");
    auto bad = zero; bad.confidence = 1.1; check(!registry.publish(id, bad), "bad confidence accepted");
    bad = zero; bad.value = std::numeric_limits<double>::quiet_NaN(); check(!registry.publish(id, bad), "NaN accepted");
    bad = zero; bad.raw_value = Value{std::numeric_limits<double>::infinity()}; check(!registry.publish(id, bad), "bad raw accepted");
    bad = zero; bad.timestamp = -1; check(!registry.publish(id, bad), "negative timestamp accepted");
    bad.timestamp = Clock::now() + 1'000'000'000; check(!registry.publish(id, bad), "future timestamp accepted");
    bad = zero; bad.timestamp = zero.timestamp - 1; check(!registry.publish(id, bad), "stale sample accepted");
    check(!registry.publish(id, sample(true)), "incorrect type accepted");
    registry.invalidate_source("test");
    auto invalid = registry.snapshot()[0];
    check(!invalid.sample.valid && invalid.sample.confidence == 0, "disconnect still valid");
    check(invalid.sample.timestamp == zero.timestamp && invalid.sample.raw_value.has_value(), "raw data changed on disconnect");
    check(invalid.age_ns >= 0, "negative age");
    const std::array<SignalType, 5> types{SignalType::Boolean, SignalType::Integer, SignalType::State, SignalType::Vector2, SignalType::Vector3};
    const std::array<Value, 5> values{true, std::int64_t{4}, std::int64_t{2}, Vec2{0, 1}, Vec3{-1, 0, 1}};
    for (std::size_t i = 0; i < types.size(); ++i) {
        auto typed = registry.register_signal(descriptor("/ih/v1/source/test/type" + std::to_string(i), types[i]));
        check(registry.publish(typed, sample(values[i])), "type not supported");
    }
}
void recording_tap(){
    Registry registry;auto tap=std::make_unique<RecordingTap>();
    const auto id=registry.register_signal(descriptor("/ih/v1/source/test/record"));
    registry.set_recording_tap(tap.get());
    const auto original=sample(.42);check(registry.publish(id,original),"recording source publish");
    registry.invalidate_source("test");registry.set_recording_tap(nullptr);
    RecordedUpdate first,second;
    check(tap->queue.try_pop(first)&&tap->queue.try_pop(second),"recording tap missed sample or disconnect");
    check(first.signal==id&&first.sample.valid&&first.sample.timestamp==original.timestamp,"original recording changed");
    check(!second.sample.valid&&second.sample.timestamp>=original.timestamp,"disconnect recording missing");
    check(!tap->queue.try_pop(first)&&tap->dropped==0,"unexpected recording tap overflow");
}
void event_journal() {
    Registry registry(3);
    auto id = registry.register_signal(descriptor("/ih/v1/event/test/trigger", SignalType::Event));
    auto original = sample(std::int64_t{1});
    for (int i = 0; i < 5; ++i) check(registry.publish(id, original), "event rejected");
    auto batch = registry.events_since(0);
    check(batch.events.size() == 3 && batch.missed == 2 && batch.latest_sequence == 5, "journal gap not reported");
    for (const auto& event : batch.events) check(event.original.timestamp == original.timestamp, "event retimed");
    check(registry.events_since(5).events.empty(), "cursor repeats events");
    auto late = original; late.timestamp -= 1;
    check(registry.publish(id, late), "late event lost");
    check(registry.events_since(5).events[0].original.timestamp == late.timestamp, "late event changed");
    registry.invalidate_source("test");
    check(registry.events_since(5).events[0].original.valid, "disconnect changed original event");
}
void peak_capture() {
    Registry registry;
    const auto a=registry.register_signal(descriptor("/ih/v1/source/test/peak_a"));
    const auto b=registry.register_signal(descriptor("/ih/v1/source/test/peak_b",SignalType::Integer));
    const auto event=registry.register_signal(descriptor("/ih/v1/event/test/peak",SignalType::Event));
    auto tap=std::make_unique<RecordingTap>();registry.set_recording_tap(tap.get());
    check(registry.publish(a,sample(99.)),"pre-capture publish");
    check(registry.begin_peak_capture(a)&&registry.begin_peak_capture(b),"parallel capture start");
    check(!registry.begin_peak_capture(event),"events must not enter amplitude calibration");
    check(registry.peak_capture(a)->samples==0,"capture included pre-click value");
    for(double value:{.1,7.,.2,-9.,.3})check(registry.publish(a,sample(value)),"capture publish");
    auto invalid=sample(100.);invalid.valid=false;check(registry.publish(a,invalid),"invalid fixture");
    check(registry.publish(b,sample(std::int64_t{4})),"integer capture");
    auto captured=registry.end_peak_capture(a);
    check(captured&&captured->samples==5&&captured->maximum==7&&captured->minimum==-9&&captured->amplitude==9,"brief peak or signed amplitude lost");
    check(registry.peak_capture(b)->maximum==4&&registry.peak_capture(b)->samples==1,"peer peak capture changed");
    check(!registry.peak_capture(a)&&registry.publish(a,sample(200.)),"capture stop");
    check(std::get<double>(*registry.find(a)->sample.raw_value)==200.,"capture modified raw data");
    registry.set_recording_tap(nullptr);RecordedUpdate recorded;int count=0;while(tap->queue.try_pop(recorded))++count;
    check(count==9&&tap->dropped==0,"capture stole the recording stream");
    check(registry.begin_peak_capture(a)&&registry.publish(a,sample(0.)),"zero sequence");
    captured=registry.end_peak_capture(a);check(captured->samples==1&&captured->amplitude==0,"zero became an invented peak");
    registry.end_peak_capture(b);
}
void queue_concurrency() {
    SpscQueue<std::uint64_t, 128> queue;
    constexpr std::uint64_t count = 200000;
    std::jthread producer([&] { for (std::uint64_t i = 0; i < count; ++i) while (!queue.try_push(i)) std::this_thread::yield(); });
    for (std::uint64_t i = 0; i < count; ++i) {
        std::uint64_t value{};
        while (!queue.try_pop(value)) std::this_thread::yield();
        check(value == i, "queue reordered data");
    }
    producer.join();
    SpscQueue<Update, 2> typed;
    const auto text=std::make_shared<const std::string>("caption");
    const auto raw=std::make_shared<const std::string>("original");
    const Update input{7,{text,raw,Clock::now(),true,.8}};
    Update output;
    for(int i=0;i<8;++i) {
        check(typed.try_push(input)&&typed.try_pop(output),"typed queue did not wrap");
        check(output.signal==input.signal&&std::get<Text>(output.sample.value)==text
            &&std::get<Text>(*output.sample.raw_value)==raw&&output.sample.timestamp==input.sample.timestamp,
            "typed queue lost immutable data or timestamp");
    }
    Channel channel("overflow");
    for (int i = 0; i < 2048; ++i) check(channel.publish(0, sample()), "queue too small");
    check(!channel.publish(0, sample()) && channel.dropped == 1, "overflow not observable");
}
void concurrent_registry() {
    Registry registry;
    std::atomic<bool> done{false};
    std::jthread reader([&] { while (!done) { (void)registry.snapshot(); std::this_thread::yield(); } });
    std::vector<std::jthread> writers;
    std::atomic<bool> failed{false};
    for (int i = 0; i < 4; ++i) writers.emplace_back([&, i] {
        auto id = registry.register_signal(descriptor("/ih/v1/source/test/parallel" + std::to_string(i)));
        for (int j = 0; j < 10000; ++j) if (!registry.publish(id, sample(static_cast<double>(j)))) failed = true;
    });
    for (auto& writer : writers) writer.join();
    done = true; reader.join();
    check(!failed, "concurrent publish rejected");
    check(registry.snapshot().size() == 4, "dynamic discovery lost signal");
    for (const auto& signal : registry.snapshot()) check(signal.updates == 10000, "concurrent update lost");
}
void source_lifecycle() {
    Engine engine;
    SyntheticSource fast(engine.registry(), engine.create_channel("fast"));
    SyntheticSource slow(engine.registry(), engine.create_channel("slow"));
    Source& generic = fast;
    generic.configure({{"update_hz", 120.0}, {"frequency_hz", 2.0}, {"seed", std::int64_t{42}}});
    throws([&] { generic.configure({{"unknown", true}}); });
    throws([&] { generic.configure({{"seed", std::int64_t{-1}}}); });
    fast.configure({240, 10, 42}); slow.configure({5, 1, 43});
    throws([&] { slow.configure({0, 1, 1}); });
    engine.start(); fast.start(); slow.start();
    eventually([&] { return engine.registry().events_since(0).events.size() >= 2; });
    throws([&] { fast.configure({120, 1, 1}); });
    throws([&] { engine.create_channel("late"); });
    // Dynamic signal registration is allowed while acquisition is running.
    auto dynamic = engine.registry().register_signal(descriptor("/ih/v1/system/test/live"));
    check(engine.registry().publish(dynamic, sample()), "runtime registration failed");
    auto live = engine.registry().snapshot();
    // Assert independent progress, not a precise scheduler-dependent Hz ratio.
    check(live[0].updates > live[9].updates, "source rates coupled");
    for (std::size_t i = 0; i < 8; ++i) {
        check(live[i].sample.valid && live[i].sample.raw_value.has_value(), "generator absent");
        check(live[i].sample.confidence == 1, "confidence absent");
        if (i < 5) {
            const auto normalized = std::get<double>(live[i].sample.value);
            const auto raw = std::get<double>(*live[i].sample.raw_value);
            check(normalized >= 0 && normalized <= 1 && std::abs(normalized - (raw + 1) / 2) < 1e-10, "normalization destroys raw");
        }
    }
    auto before = live[9].updates;
    fast.stop();
    eventually([&] { auto state = engine.registry().snapshot(); return !state[0].sample.valid && state[9].updates > before; });
    check(!fast.status().connected && slow.status().connected, "source isolation broken");
    fast.reconnect();
    eventually([&] { return engine.registry().snapshot()[0].sample.valid; });
    for (int i = 0; i < 20; ++i) { fast.stop(); fast.start(); }
    fast.stop(); slow.stop(); engine.stop();
    for (const auto& signal : engine.registry().snapshot()) if (signal.descriptor.source_id != "test")
        check(!signal.sample.valid, "shutdown leaves valid source");
    check(engine.rejected() == 0 && fast.status().dropped == 0 && slow.status().dropped == 0, "normal operation lost data");
    engine.start(); fast.start();
    eventually([&] { return engine.registry().snapshot()[0].sample.valid; });
    fast.stop(); engine.stop();
}
void interruptible_shutdown() {
    const auto begin = std::chrono::steady_clock::now();
    {
        Engine engine;
        SyntheticSource source(engine.registry(), engine.create_channel("slow"));
        source.configure({1, 0.1, 1});
        engine.start(); source.start();
        eventually([&] { return engine.registry().snapshot()[0].updates > 0; });
        // Destructors must interrupt the one-second producer sleep.
    }
    check(std::chrono::steady_clock::now() - begin < 500ms, "shutdown blocked on source clock");
}
void generator_behavior() {
    Engine engine;
    SyntheticSource source(engine.registry(), engine.create_channel("waves"));
    source.configure({240, 8, 42});
    engine.start(); source.start();
    bool presence_on = false, presence_off = false, pulse_on = false, pulse_off = false;
    bool random_changed = false, noise_changed = false;
    std::optional<double> previous_random, previous_noise;
    const auto deadline = std::chrono::steady_clock::now() + 600ms;
    while (std::chrono::steady_clock::now() < deadline) {
        const auto state = engine.registry().snapshot();
        if (state[7].updates) {
            const bool presence = std::get<bool>(state[7].sample.value);
            presence_on |= presence; presence_off |= !presence;
            const bool pulse = std::get<bool>(state[5].sample.value);
            pulse_on |= pulse; pulse_off |= !pulse;
            const auto xy = std::get<Vec2>(*state[6].sample.raw_value);
            check(std::abs(xy.x * xy.x + xy.y * xy.y - 1) < 1e-10, "XY is not a unit circle");
            // Compare only samples from the same acquisition tick (snapshots may
            // legitimately observe the dispatcher part way through a tick).
            if (state[0].sample.timestamp == state[6].sample.timestamp)
                check(std::abs(std::get<double>(*state[0].sample.raw_value) - xy.y) < 1e-10, "sine disagrees with circle");
            const auto saw = std::get<double>(state[2].sample.value);
            if (state[1].sample.timestamp == state[2].sample.timestamp)
                check(std::abs(std::get<double>(state[1].sample.value) - (1 - 2 * std::abs(saw - 0.5))) < 1e-10, "triangle shape incorrect");
            const auto random = std::get<double>(state[3].sample.value);
            const auto noise = std::get<double>(state[4].sample.value);
            random_changed |= previous_random && *previous_random != random;
            noise_changed |= previous_noise && *previous_noise != noise;
            previous_random = random; previous_noise = noise;
        }
        std::this_thread::sleep_for(2ms);
    }
    const auto status = source.status();
    source.stop(); engine.stop();
    check(presence_on && presence_off && pulse_on && pulse_off, "boolean generators did not transition");
    check(random_changed && noise_changed, "random generators did not change");
    check(status.update_hz > 0 && status.last_update > 0 && !status.latency_ms, "source health incomplete");
    check(engine.registry().events_since(0).events.size() >= 3, "trigger did not repeat");
}
void selected_data(){
    Engine engine;auto channel=engine.create_channel("filter");channel->connected=true;
    const auto wanted=engine.registry().register_signal({"/ih/v1/source/filter/wanted","Wanted","filter"});
    const auto ignored=engine.registry().register_signal({"/ih/v1/source/filter/ignored","Ignored","filter"});
    engine.select_signals({"/ih/v1/source/filter/wanted","/ih/v1/event/filter/dynamic"},true);engine.start();
    auto now=Clock::now();channel->publish(wanted,{.2,.02,now,true,1});channel->publish(ignored,{.4,{},now,true,1});
    eventually([&]{return engine.registry().find(wanted)->updates>0;});check(engine.registry().find(ignored)->updates==0,"unselected data was scanned/published");
    const auto event=engine.registry().register_signal({"/ih/v1/event/filter/dynamic","Dynamic","filter",SignalType::Event,DataLevel::Events});
    const auto original=Clock::now()-1'000'000;channel->publish(event,{1.,{},original,true,1});
    eventually([&]{return !engine.registry().events_since(0).events.empty();});check(engine.registry().events_since(0).events[0].original.timestamp==original,"filtered late event time changed");
    engine.select_signals({},true);check(!engine.registry().find(wanted)->sample.valid&&std::get<double>(*engine.registry().find(wanted)->sample.raw_value)==.02&&engine.registry().find(wanted)->sample.timestamp==now,"selection overwrote raw sample/time");
    engine.select_signals({},false);channel->publish(ignored,{.4,{},Clock::now(),true,1});eventually([&]{return engine.registry().find(ignored)->sample.valid;});engine.stop();check(channel->dropped==0,"intentional filtering counted as drop");
}
int main() {
    const std::pair<const char*, std::function<void()>> tests[]{
        {"100k updates and namespace", registry_stress}, {"validity confidence raw and types", validity_and_types},
        {"nonblocking recording tap", recording_tap},{"per-data peak capture independent of screen and recording",peak_capture},{"selected data and late discovery",selected_data},
        {"timestamped events and overflow", event_journal}, {"SPSC order and backpressure", queue_concurrency},
        {"concurrent runtime discovery", concurrent_registry}, {"independent sources disconnect reconnect", source_lifecycle},
        {"interruptible RAII shutdown", interruptible_shutdown}, {"all generator behavior and source health", generator_behavior}};
    int failures = 0;
    for (const auto& [name, test] : tests) {
        try { test(); std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& error) { ++failures; std::cerr << "FAIL " << name << ": " << error.what() << '\n'; }
    }
    return failures ? 1 : 0;
}
