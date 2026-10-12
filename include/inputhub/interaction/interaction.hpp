#pragma once
#include "inputhub/core/engine.hpp"
#include <shared_mutex>

namespace inputhub::interaction {
enum class Selection { Manual, Preferred, LatestValid, HighestConfidence, Maximum, Minimum, Average, WeightedBlend };
struct Candidate { std::string path; double weight{1.0}; };
struct Policy {
    Selection selection{Selection::Preferred};
    std::vector<Candidate> candidates;
    Timestamp maximum_age_ns{500'000'000};
};
struct Decision {
    bool valid{};
    double value{};
    double confidence{};
    Timestamp source_time{};
    std::vector<std::string> selected_paths;
};
Decision evaluate(const Policy& policy, const std::vector<SignalSnapshot>& snapshots,
                  Timestamp now);
const std::vector<std::string>& vocabulary();
std::map<std::string, Policy> default_policies();

// A downstream producer: it only reads the registry, never blocks acquisition.
class Engine final {
public:
    explicit Engine(inputhub::Engine& runtime);
    ~Engine();
    void start();
    void stop();
    bool set_policy(const std::string& name, Policy policy);
    std::map<std::string, Policy> policies() const;
    std::map<std::string, Decision> decisions() const;
private:
    void run(std::stop_token stop);
    inputhub::Engine& runtime_;
    std::shared_ptr<Channel> channel_;
    std::map<std::string, SignalId> ids_;
    mutable std::shared_mutex mutex_;
    std::map<std::string, Policy> policies_;
    std::map<std::string, Decision> decisions_;
    std::jthread worker_;
};
}
