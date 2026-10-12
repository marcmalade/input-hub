#include "inputhub/sources/synthetic.hpp"
#include <iostream>

int main() {
    inputhub::Engine engine;
    inputhub::SyntheticSource source(engine.registry(), engine.create_channel("test"));
    source.configure({120, 4, 42});
    engine.start();
    source.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(800));
    const auto live = engine.registry().snapshot();
    const auto events = engine.registry().events_since(0);
    source.stop();
    engine.stop();
    bool passed = live.size() == 9 && !events.events.empty() && engine.rejected() == 0;
    for (const auto& signal : live) passed = passed && signal.updates > 0 && signal.sample.valid;
    for (const auto& signal : engine.registry().snapshot()) passed = passed && !signal.sample.valid;
    std::cout << "signals=" << live.size() << " events=" << events.events.size()
              << " drops=" << source.status().dropped << " result=" << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? 0 : 1;
}
