#pragma once
#include "queue.hpp"
#include "registry.hpp"
#include <atomic>
#include <memory>
#include <thread>
#include <unordered_set>

namespace inputhub {
struct Update { SignalId signal{}; Sample sample; };
struct SignalSelection {std::unordered_set<SignalId> ids;std::size_t known_count{};};
struct Channel {
    explicit Channel(std::string id) : source_id(std::move(id)) {}
    const std::string source_id;
    SpscQueue<Update, 2048> queue;
    std::atomic<std::uint64_t> dropped{0};
    std::atomic<std::uint64_t> rejected{0};
    // Producer sets this after stopping. Engine invalidates only after draining.
    std::atomic<bool> connected{false};
    bool invalidated{false}; // Consumer-owned; invalidate once per disconnect.
    std::atomic<std::shared_ptr<const SignalSelection>> selection{nullptr};
    bool wanted(SignalId id) const noexcept {const auto s=selection.load();return !s||id>=s->known_count||s->ids.contains(id);}
    bool publish(SignalId id, const Sample& sample) noexcept {
        if(!wanted(id))return true;
        if (queue.try_push({id, sample})) return true;
        dropped.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
};
class Engine {
public:
    ~Engine();
    Registry& registry() noexcept { return registry_; }
    const Registry& registry() const noexcept { return registry_; }
    std::shared_ptr<Channel> create_channel(std::string source_id);
    void start();
    // Stop producers first; stop drains all queued samples before returning.
    void stop();
    // Producers must be stopped first. Drain pending samples/invalidation before replay.
    void synchronize();
    void select_signals(const std::vector<std::string>& paths,bool restricted);
    std::uint64_t rejected() const noexcept { return rejected_.load(); }
    std::map<std::string,std::uint64_t> rejected_by_source() const;
private:
    void drain();
    void update_selection();
    Registry registry_;
    std::vector<std::shared_ptr<Channel>> channels_;
    std::mutex lifecycle_;
    std::mutex drain_mutex_;
    std::jthread worker_;
    std::atomic<std::uint64_t> rejected_{0};
    std::vector<std::string> selected_paths_;
    bool restricted_{};
    std::size_t selection_count_{};
};
}
