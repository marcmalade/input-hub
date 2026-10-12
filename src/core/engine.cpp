#include "inputhub/core/engine.hpp"
#include <stdexcept>

namespace inputhub {
Engine::~Engine() { stop(); }
std::shared_ptr<Channel> Engine::create_channel(std::string source_id) {
    std::lock_guard lock(lifecycle_);
    if (worker_.joinable()) throw std::logic_error("Attach sources before engine start");
    if (source_id.empty()) throw std::invalid_argument("Source id required");
    for (const auto& channel : channels_) if (channel->source_id == source_id)
        throw std::invalid_argument("Duplicate source id");
    auto channel = std::make_shared<Channel>(std::move(source_id));
    channels_.push_back(channel);
    return channel;
}
void Engine::start() {
    std::lock_guard lock(lifecycle_);
    if (worker_.joinable()) return;
    worker_ = std::jthread([this](std::stop_token stop) {
        while (!stop.stop_requested()) {
            drain();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        drain();
    });
}
void Engine::stop() {
    std::lock_guard lock(lifecycle_);
    if (worker_.joinable()) { worker_.request_stop(); worker_.join(); }
}
void Engine::drain() {
    std::lock_guard drain_lock(drain_mutex_);
    if(restricted_&&selection_count_!=registry_.size())update_selection();
    for (auto& channel : channels_) {
        // Connected is read before draining: a concurrent reconnect cannot invalidate
        // its new samples after publication. Recheck before marking invalid below.
        const bool connected = channel->connected.load(std::memory_order_acquire);
        if (connected) channel->invalidated = false;
        Update update;
        std::size_t budget = 2048; // fairness even when another producer floods
        while (budget-- && channel->queue.try_pop(update))
            if (channel->wanted(update.signal)&&!registry_.publish(update.signal, update.sample)) { ++rejected_; ++channel->rejected; }
        if (!connected && !channel->invalidated && !channel->connected.load(std::memory_order_acquire)) {
            registry_.invalidate_source(channel->source_id);
            channel->invalidated = true;
        }
    }
}
void Engine::synchronize() { drain(); }
void Engine::select_signals(const std::vector<std::string>& paths,bool restricted){
    std::lock_guard lock(drain_mutex_);
    selected_paths_=paths;restricted_=restricted;update_selection();
}
void Engine::update_selection(){
    auto selected=std::make_shared<SignalSelection>();selected->known_count=registry_.size();selection_count_=selected->known_count;
    for(const auto& path:selected_paths_)if(const auto s=registry_.find(path))selected->ids.insert(s->id);
    for(auto& channel:channels_)channel->selection.store(restricted_?selected:nullptr);
    if(restricted_)for(const auto& s:registry_.snapshot())if(!selected->ids.contains(s.id)&&s.sample.valid){
        registry_.invalidate_signal(s.id);
    }
}
std::map<std::string,std::uint64_t> Engine::rejected_by_source() const {
    std::map<std::string,std::uint64_t> result;
    for(const auto& channel:channels_)result[channel->source_id]=channel->rejected.load();
    return result;
}
}
