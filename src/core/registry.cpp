#include "inputhub/core/registry.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace inputhub {
namespace {
bool valid_path(const std::string& path) {
    const bool family = path.starts_with("/ih/v1/source/") || path.starts_with("/ih/v1/interaction/")
        || path.starts_with("/ih/v1/event/") || path.starts_with("/ih/v1/system/");
    return family && path.back() != '/' && path.find("//") == std::string::npos
        && path.find_first_not_of("/abcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos;
}
bool valid_range(const std::optional<Range>& range) {
    return !range || (std::isfinite(range->minimum) && std::isfinite(range->maximum)
        && range->minimum < range->maximum);
}
bool matches(SignalType type, const Value& value) {
    switch(type) {
    case SignalType::Continuous: return std::holds_alternative<double>(value);
    case SignalType::Boolean: return std::holds_alternative<bool>(value);
    case SignalType::State: case SignalType::Integer: return std::holds_alternative<std::int64_t>(value);
    case SignalType::Vector2: return std::holds_alternative<Vec2>(value);
    case SignalType::Vector3: return std::holds_alternative<Vec3>(value);
    case SignalType::Text: return std::holds_alternative<Text>(value);
    case SignalType::Event: return true;
    }
    return false;
}
}
Registry::Registry(std::size_t event_capacity) : event_capacity_(event_capacity) {
    if (!event_capacity) throw std::invalid_argument("Event capacity must be positive");
}
SignalId Registry::register_signal(SignalDescriptor descriptor) {
    if (!valid_path(descriptor.path) || descriptor.path.size()>2048 || descriptor.name.empty() || descriptor.source_id.empty()
        || int(descriptor.type)<0 || int(descriptor.type)>int(SignalType::Text)
        || int(descriptor.level)<0 || int(descriptor.level)>int(DataLevel::Interaction)
        || !valid_range(descriptor.physical_range) || !valid_range(descriptor.normalized_range))
        throw std::invalid_argument("Invalid signal descriptor");
    if ((descriptor.type == SignalType::Event) != (descriptor.level == DataLevel::Events))
        throw std::invalid_argument("Event signals require Events level");
    std::lock_guard lock(mutex_);
    if (paths_.contains(descriptor.path)) throw std::invalid_argument("Signal path already registered");
    if (signals_.size() >= 65536) throw std::length_error("Registry capacity reached (65536)");
    auto id = static_cast<SignalId>(signals_.size());
    signals_.push_back({id, std::move(descriptor), {}, 0, 0});
    paths_.emplace(signals_.back().descriptor.path, id);
    count_.store(signals_.size());
    return id;
}
bool Registry::publish(SignalId id, const Sample& sample) {
    if (sample.timestamp < 0 || sample.timestamp > Clock::now()
        || !std::isfinite(sample.confidence) || sample.confidence < 0 || sample.confidence > 1
        || !finite_value(sample.value) || (sample.raw_value && !finite_value(*sample.raw_value))) return false;
    std::lock_guard lock(mutex_);
    if (id >= signals_.size()) return false;
    auto& signal = signals_[id];
    if (!matches(signal.descriptor.type, sample.value)) return false;
    const bool event = signal.descriptor.type == SignalType::Event;
    if (!event && signal.updates && sample.timestamp < signal.sample.timestamp) return false;
    if (event) {
        if (!sample.valid) return false;
        events_.push_back({++sequence_, id, sample});
        if (events_.size() > event_capacity_) events_.pop_front();
    }
    // Late events remain in the journal without rewinding the current signal.
    if (!signal.updates || sample.timestamp >= signal.sample.timestamp) signal.sample = sample;
    ++signal.updates;
    if(sample.valid)if(auto capture=peak_captures_.find(id);capture!=peak_captures_.end()){
        const double value=std::holds_alternative<double>(sample.value)?std::get<double>(sample.value):double(std::get<std::int64_t>(sample.value));
        auto& peak=capture->second;
        if(!peak.samples)peak.minimum=peak.maximum=value;
        else {peak.minimum=std::min(peak.minimum,value);peak.maximum=std::max(peak.maximum,value);}
        peak.amplitude=std::max(peak.amplitude,std::abs(value));++peak.samples;
    }
    if (tap_ && !tap_->queue.try_push({id,sample}))
        tap_->dropped.fetch_add(1,std::memory_order_relaxed);
    return true;
}
void Registry::set_recording_tap(RecordingTap* tap){std::lock_guard lock(mutex_);tap_=tap;}
bool Registry::begin_peak_capture(SignalId id){
    std::lock_guard lock(mutex_);
    if(id>=signals_.size()||(signals_[id].descriptor.type!=SignalType::Continuous&&signals_[id].descriptor.type!=SignalType::Integer))return false;
    peak_captures_[id]={};return true;
}
std::optional<PeakCapture> Registry::peak_capture(SignalId id)const{
    std::lock_guard lock(mutex_);const auto it=peak_captures_.find(id);return it==peak_captures_.end()?std::nullopt:std::optional(it->second);
}
std::optional<PeakCapture> Registry::end_peak_capture(SignalId id){
    std::lock_guard lock(mutex_);const auto it=peak_captures_.find(id);if(it==peak_captures_.end())return {};
    const auto result=it->second;peak_captures_.erase(it);return result;
}
void Registry::invalidate_signal(SignalId id){
    std::lock_guard lock(mutex_);if(id>=signals_.size())return;auto& signal=signals_[id];
    if(tap_&&signal.sample.valid&&signal.descriptor.type!=SignalType::Event){auto invalid=signal.sample;invalid.valid=false;invalid.confidence=0;invalid.timestamp=Clock::now();if(!tap_->queue.try_push({id,invalid}))++tap_->dropped;}
    signal.sample.valid=false;signal.sample.confidence=0;
}
void Registry::invalidate_source(const std::string& source_id) {
    std::lock_guard lock(mutex_);
    for (auto& signal : signals_) if (signal.descriptor.source_id == source_id) {
        if(tap_&&signal.sample.valid&&signal.descriptor.type!=SignalType::Event){
            auto invalid=signal.sample;invalid.valid=false;invalid.confidence=0;invalid.timestamp=Clock::now();
            if(!tap_->queue.try_push({signal.id,invalid}))tap_->dropped.fetch_add(1,std::memory_order_relaxed);
        }
        signal.sample.valid = false;
        signal.sample.confidence = 0;
        // Retain the last acquired value, raw value and original timestamp.
    }
}
std::vector<SignalSnapshot> Registry::snapshot() const {
    std::lock_guard lock(mutex_);
    auto result = signals_;
    const auto now = Clock::now();
    for (auto& signal : result) signal.age_ns = signal.updates ? std::max<Timestamp>(0, now - signal.sample.timestamp) : 0;
    return result;
}
std::optional<SignalSnapshot> Registry::find(const std::string& path) const {
    std::lock_guard lock(mutex_);
    const auto it=paths_.find(path);if(it==paths_.end())return {};
    auto result=signals_[it->second];
    result.age_ns=result.updates?std::max<Timestamp>(0,Clock::now()-result.sample.timestamp):0;
    return result;
}
EventBatch Registry::events_since(std::uint64_t cursor) const {
    std::lock_guard lock(mutex_);
    EventBatch result;
    result.latest_sequence = sequence_;
    if (!events_.empty() && cursor < events_.front().sequence - 1)
        result.missed = events_.front().sequence - 1 - cursor;
    for (const auto& event : events_) if (event.sequence > cursor) result.events.push_back(event);
    return result;
}
std::optional<SignalSnapshot> Registry::find(SignalId id) const {
    std::lock_guard lock(mutex_);
    if(id>=signals_.size())return {};
    auto result=signals_[id];
    result.age_ns=result.updates?std::max<Timestamp>(0,Clock::now()-result.sample.timestamp):0;
    return result;
}
}
