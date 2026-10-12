#include "inputhub/ui/diagnostics.hpp"
#include <QPainter>
#include <algorithm>

namespace inputhub {
void HistoryTrace::paint(QPainter* painter){
    if(samples_.size()<2)return;double lo=INFINITY,hi=-INFINITY;
    for(const auto& v:samples_)if(v.isValid()&&!v.isNull()){lo=std::min(lo,v.toDouble());hi=std::max(hi,v.toDouble());}
    if(!std::isfinite(lo))return;if(!auto_range_){lo=minimum_;hi=maximum_;}const auto span=std::max(.001,hi-lo);
    painter->setPen(QColor("#bfbfbf"));bool drawing=false;QPointF prior;
    for(qsizetype i=0;i<samples_.size();++i){const auto& v=samples_[i];if(!v.isValid()||v.isNull()){drawing=false;continue;}
        QPointF point(i*width()/(samples_.size()-1),height()-2-(v.toDouble()-lo)/span*(height()-4));
        if(drawing)painter->drawLine(prior,point);prior=point;drawing=true;
    }
}
namespace {
QString formatValue(const Value& value) {
    return std::visit([](auto v) -> QString {
        using T = decltype(v);
        if constexpr (std::is_same_v<T, Vec2>) return QString("(%1, %2)").arg(v.x, 0, 'f', 3).arg(v.y, 0, 'f', 3);
        else if constexpr (std::is_same_v<T, Vec3>) return QString("(%1, %2, %3)").arg(v.x).arg(v.y).arg(v.z);
        else if constexpr (std::is_same_v<T, bool>) return v ? "true" : "false";
        else if constexpr (std::is_same_v<T, double>) return QString::number(v, 'f', 3);
        else if constexpr (std::is_same_v<T, Text>) return v ? QString::fromStdString(*v) : QString{};
        else return QString::number(v);
    }, value);
}
}
Diagnostics::Diagnostics(Engine& engine, std::vector<Source*> sources,
    routing::Engine* routing,interaction::Engine* interaction
#ifdef INPUTHUB_HAS_SPOUT
    ,outputs::SpoutOutput* media
#endif
    )
    : engine_(engine), source_refs_(std::move(sources)),routing_(routing),interaction_(interaction)
#ifdef INPUTHUB_HAS_SPOUT
      ,media_output_(media)
#endif
    {
    connect(&timer_, &QTimer::timeout, this, &Diagnostics::refresh);
    timer_.start(100);
    refresh();
}
void Diagnostics::toggleSource(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= source_refs_.size()) return;
    auto& source = *source_refs_[static_cast<std::size_t>(index)];
    if (source.status().running) source.stop(); else source.start();
    refresh();
}
void Diagnostics::reconnectSource(int index) {
    if (index >= 0 && static_cast<std::size_t>(index) < source_refs_.size()) source_refs_[static_cast<std::size_t>(index)]->reconnect();
    refresh();
}
void Diagnostics::setFilter(QString filter){filter_=std::move(filter);refresh();}
void Diagnostics::setSelectedData(const QStringList& paths,bool only){
    if(selected_paths_==paths&&selected_only_==only)return;selected_paths_=paths;selected_only_=only;refresh();
}
void Diagnostics::setViewFilter(QString source,QString search){
    if(view_source_==source&&view_search_==search.toLower())return;
    view_source_=std::move(source);view_search_=search.toLower();refresh();
}
void Diagnostics::nextPolicy(QString name){
    if(!interaction_)return;auto policies=interaction_->policies();auto it=policies.find(name.toStdString());
    if(it==policies.end())return;auto policy=it->second;
    policy.selection=static_cast<interaction::Selection>((int(policy.selection)+1)%8);
    interaction_->set_policy(it->first,std::move(policy));refresh();
}
void Diagnostics::nextCandidate(QString name){
    if(!interaction_)return;auto policies=interaction_->policies();auto it=policies.find(name.toStdString());
    if(it==policies.end()||it->second.candidates.size()<2)return;auto policy=it->second;
    std::rotate(policy.candidates.begin(),policy.candidates.begin()+1,policy.candidates.end());
    interaction_->set_policy(it->first,std::move(policy));refresh();
}
void Diagnostics::refresh() {
    signals_.clear(); sources_.clear();routes_.clear();media_.clear();policies_.clear();
    const auto snapshot = engine_.registry().snapshot();
    for (const auto& signal : snapshot) {
        const bool event = signal.descriptor.type == SignalType::Event;
        auto& h=histories_[signal.id];
        if(signal.updates!=h.updates){
            if(h.rate_time&&signal.sample.timestamp-h.rate_time>=500'000'000){
                h.hz=(signal.updates-h.rate_updates)*1e9/double(signal.sample.timestamp-h.rate_time);
                h.rate_time=signal.sample.timestamp;h.rate_updates=signal.updates;
            }else if(!h.rate_time){h.rate_time=signal.sample.timestamp;h.rate_updates=signal.updates;}
            QVariant value;
            if(signal.sample.valid)std::visit([&](auto v){using T=decltype(v);if constexpr(std::is_arithmetic_v<T>)value=double(v);},signal.sample.value);
            if(value.isValid())h.last=value;
            if(event)h.values.append(value);
            h.updates=signal.updates;h.timestamp=signal.sample.timestamp;
        }
        // A discoverable, never-acquired channel has no history. Appending
        // missing points would redraw the entire inactive catalogue every tick.
        if(!event&&h.updates)h.values.append(h.last);
        while(h.values.size()>80)h.values.removeFirst();
        const QString source=QString::fromStdString(signal.descriptor.source_id);
        if(!filter_.isEmpty()&&source!=filter_&&!QString::fromStdString(signal.descriptor.path).contains(filter_))continue;
        signals_.append(QVariantMap{
            {"path", QString::fromStdString(signal.descriptor.path)},
            {"name", QString::fromStdString(signal.descriptor.name)},
            {"source", QString::fromStdString(signal.descriptor.source_id)},
            {"value", signal.updates ? formatValue(signal.sample.value) : "--"},
            {"raw", signal.sample.raw_value ? formatValue(*signal.sample.raw_value) : "--"},
            {"valid", signal.sample.valid}, {"confidence", signal.sample.confidence},
            {"age", static_cast<double>(signal.age_ns) / 1e6},
            {"timestamp", static_cast<double>(signal.sample.timestamp) / 1e6},
            {"updates", QVariant::fromValue<qulonglong>(signal.updates)}, {"event", event}});
        auto row=signals_.last().toMap();row.insert("hz",signal.age_ns>1'000'000'000?0:h.hz);row.insert("history",h.values);row.insert("held",!event&&(!signal.sample.valid||signal.age_ns>500'000'000)&&h.last.isValid());row.insert("unit",QString::fromStdString(signal.descriptor.unit));signals_.last()=row;
    }
    for (std::size_t source_index=0;source_index<source_refs_.size();++source_index) {
        const auto* source=source_refs_[source_index];
        const auto state = source->status();
        QString label=QString::fromStdString(state.type),family=label;int order=90;
        if(state.id=="microphone"){label="Audio in";family="Audio";order=0;}
        else if(state.id=="audio_analysis"){label="Audio analysis";family="Audio";order=1;}
        else if(state.id=="video_analysis"){label="Video analysis";family="Video";order=10;}
        else if(state.id=="camera"){label="Camera in";family="Camera";order=20;const auto config=source->configuration();if(auto file=config.find("file_path");file!=config.end())if(auto path=std::get_if<std::string>(&file->second);path&&!path->empty()){label="Video file in";family="Video";order=11;}}
        else if(state.id=="face_analysis"){label="Face analysis (optional)";family="Camera";order=21;}
        else if(state.type=="midi"){label="MIDI / CC in";family="MIDI / CC / OSC";order=30;}
        else if(state.type=="osc"){label="OSC in";family="MIDI / CC / OSC";order=31;}
        else if(state.type=="leap_orion"||state.type=="leap"){label="Leap Motion in";family="Leap Motion";order=40;}
        else if(state.type=="leap_gestures"){label="Leap legacy gestures";family="Leap Motion";order=41;}
        else if(state.id=="leap_analysis"){label="Leap analysis";family="Leap Motion";order=42;}
        else if(state.id=="leap_ir_a_analysis"){label="Leap IR A · image data";family="Leap Motion";order=43;}
        else if(state.id=="leap_ir_b_analysis"){label="Leap IR B · image data";family="Leap Motion";order=44;}
        else if(state.type=="gamepad"){label="Gamepad in";family="Gamepad";order=50;}
        else if(state.type=="synthetic"){label="Test generator / "+QString::fromStdString(state.id);family="Test generators";order=60;}
        sources_.append(QVariantMap{{"id", QString::fromStdString(state.id)},
            {"label",label},{"family",family},{"order",order},{"sourceIndex",int(source_index)},
            {"type", QString::fromStdString(state.type)},
            {"connected", state.connected}, {"hz", state.update_hz},
            {"running", state.running},
            {"drops", QVariant::fromValue<qulonglong>(state.dropped)},
            {"overruns", QVariant::fromValue<qulonglong>(state.overruns)},
            {"age", static_cast<double>(state.age_ns) / 1e6},
            {"latency", state.latency_ms ? *state.latency_ms : -1.0},
            {"error", QString::fromStdString(state.error)}});
    }
    std::unordered_map<std::string,bool> active_routes;
    if(routing_)for(const auto& r:routing_->monitors()){
        active_routes[r.id]=true;auto& history=output_histories_[r.id];QVariant output;
        if(r.output)std::visit([&](auto v){if constexpr(std::is_arithmetic_v<decltype(v)>)output=double(v);},*r.output);
        // Recreating the same route during project load can briefly precede its
        // first delivery. Preserve the plotted control plateau through that gap,
        // while hasOutput still describes the new route's actual delivery state.
        QVariant plotted=output;
        if(!r.event&&!plotted.isValid()&&!history.isEmpty())plotted=history.last();
        history.append(output.isValid()&&r.event&&r.updates==output_last_counts_[r.id]?QVariant(0.):plotted);output_last_counts_[r.id]=r.updates;while(history.size()>80)history.removeFirst();
        routes_.append(QVariantMap{
        {"id",QString::fromStdString(r.id)},{"source",QString::fromStdString(r.source_path)},
        {"address",QString::fromStdString(r.address)},
        {"raw",r.raw?formatValue(*r.raw):QString("--")},
        {"processed",r.processed?formatValue(*r.processed):QString("--")},
        {"output",r.output?formatValue(*r.output):QString("--")},
        {"hz",r.hz},{"updates",QVariant::fromValue<qulonglong>(r.updates)},
        {"errors",QVariant::fromValue<qulonglong>(r.errors+r.destination.errors)},
        {"drops",QVariant::fromValue<qulonglong>(r.drops+r.destination.dropped)},
        {"state",QString::fromStdString(r.destination.detail)},
        {"connected",r.destination.connected},{"error",QString::fromStdString(r.error)},
        {"outputNumeric",output},{"hasOutput",output.isValid()},{"held",r.held},{"event",r.event},{"enabled",r.enabled},{"minimum",r.output_min},{"history",history}});
    }
    std::erase_if(output_histories_,[&](const auto& entry){return !active_routes.contains(entry.first);});
    std::erase_if(output_last_counts_,[&](const auto& entry){return !active_routes.contains(entry.first);});
    if(interaction_){const auto policies=interaction_->policies();const auto decisions=interaction_->decisions();
        for(const auto& [name,policy]:policies){QStringList candidates;
            for(const auto& candidate:policy.candidates)candidates<<QString::fromStdString(candidate.path)+" × "+QString::number(candidate.weight,'f',2);
            auto found=decisions.find(name);policies_.append(QVariantMap{
                {"name",QString::fromStdString(name)},
                {"strategy",QStringList{"manual","preferred","latest valid","highest confidence","maximum","minimum","average","weighted blend"}.at(int(policy.selection))},
                {"candidates",candidates.join("  |  ")},
                {"selected",found!=decisions.end()&&found->second.valid?QString::fromStdString(found->second.selected_paths.front()):QString("--")},
                {"value",found!=decisions.end()&&found->second.valid?QString::number(found->second.value,'f',3):QString("--")}});}
    }
#ifdef INPUTHUB_HAS_SPOUT
    if(media_output_)for(const auto& m:media_output_->statuses())media_.append(QVariantMap{
        {"stream",QString::fromStdString(m.stream)},{"sender",QString::fromStdString(m.sender)},
        {"connected",m.connected},{"frames",QVariant::fromValue<qulonglong>(m.frames)},
        {"hz",m.hz},{"failures",QVariant::fromValue<qulonglong>(m.failures)},
        {"error",QString::fromStdString(m.error)}});
#endif
    const auto batch = engine_.registry().events_since(cursor_);
    cursor_ = batch.latest_sequence; missed_ += batch.missed;
    if (!batch.events.empty()) {
        const Event* selected=nullptr;
        for(auto it=batch.events.rbegin();it!=batch.events.rend()&&!selected;++it)
            for(const auto& s:snapshot)if(s.id==it->signal&&s.descriptor.path.find("/synthetic/")==std::string::npos){selected=&*it;break;}
        if(!selected&&event_summary_.startsWith("Waiting"))selected=&batch.events.back();
        if(selected){
        const auto& event = *selected;
        QString name="event";for(const auto& s:snapshot)if(s.id==event.signal){name=QString::fromStdString(s.descriptor.path);break;}
        event_summary_ = QString("%1  |  %2 ms  |  missed %3")
            .arg(name).arg(static_cast<double>(event.original.timestamp) / 1e6, 0, 'f', 1).arg(missed_);
        }
    }
    engine_summary_ = QString("%1 signals  |  %2 events  |  %3 rejected samples  |  UI observation %4 Hz")
        .arg(snapshot.size()).arg(cursor_).arg(engine_.rejected()).arg(1000/timer_.interval());
    std::stable_sort(sources_.begin(),sources_.end(),[](const auto& a,const auto& b){return a.toMap().value("order").toInt()<b.toMap().value("order").toInt();});
    QVariantList visible_signals;
    for(const auto& value:signals_){const auto row=value.toMap();const auto path=row.value("path").toString();
        if(selected_only_&&!selected_paths_.contains(path))continue;
        if(relevant_&&!selected_paths_.contains(path)&&view_search_.isEmpty()&&(path.endsWith("/actual_delay")||path.endsWith("/frame_sequence")||path.endsWith("/dropped_frames")||path.endsWith("/width")||path.endsWith("/height")||path.contains("/background/")||path.contains("/image/")||path.endsWith("/hand_id")||path.endsWith("/difference")))continue;
        if(!view_source_.isEmpty()&&row.value("source").toString()!=view_source_&&!path.contains("/"+view_source_+"/"))continue;
        if(!view_search_.isEmpty()&&!(path+" "+row.value("name").toString()).toLower().contains(view_search_))continue;
        visible_signals.append(value);
    }
    QVariantList visible_sources;for(const auto& row:sources_)if(!sources_folded_||row.toMap().value("running").toBool())visible_sources.append(row);
    source_model_.updateRows(visible_sources);signal_model_.updateRows(visible_signals);
    QVariantList visible_routes;for(const auto& value:routes_)if(!selected_only_||selected_paths_.contains(value.toMap().value("source").toString()))visible_routes.append(value);
    route_model_.updateRows(visible_routes);policy_model_.updateRows(policies_);
    emit changed();
}
}

