#include "inputhub/ui/route_config.hpp"
#include "inputhub/routing/templates.hpp"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace inputhub {
namespace {
std::optional<interaction::Selection> policy_kind(QString key){
    const QStringList names={"manual","preferred","latest_valid","highest_confidence",
        "maximum","minimum","average","weighted_blend"};
    const auto index=names.indexOf(key);if(index<0)return {};
    return static_cast<interaction::Selection>(index);
}
std::optional<routing::Operation> processor_kind(QString key){
    const QStringList names={"remap","invert","clamp","curve","dead_zone","smooth",
        "attack_release","threshold","hysteresis","gate","debounce","hold","rate_limit",
        "slew","quantize","sample_hold","derivative","integrate","minimum","maximum",
        "average","sum","weighted_mix"};
    const auto index=names.indexOf(key);if(index<0)return {};
    return static_cast<routing::Operation>(index);
}
}
bool load_routing_config(const QString& path,interaction::Engine& interaction,
    routing::Engine& routes,std::vector<std::shared_ptr<outputs::OscDestination>>& osc_outputs,
#ifdef _WIN32
    std::vector<std::shared_ptr<outputs::MidiDestination>>& midi_outputs,
#endif
    QString& error){
    QFile file(path);if(!file.open(QIODevice::ReadOnly)){error="Cannot read "+path;return false;}
    QJsonParseError parse_error;const auto document=QJsonDocument::fromJson(file.readAll(),&parse_error);
    if(parse_error.error!=QJsonParseError::NoError||!document.isObject()){
        error="Invalid routing JSON: "+parse_error.errorString();return false;}
    const auto root=document.object();
    const auto policies=root.value("policies").toObject();
    for(auto it=policies.begin();it!=policies.end();++it){
        const auto spec=it.value().toObject();const auto kind=policy_kind(spec.value("selection").toString());
        if(!kind){error="Unknown selection for "+it.key();return false;}
        interaction::Policy policy;policy.selection=*kind;
        policy.maximum_age_ns=static_cast<Timestamp>(spec.value("maximum_age_ms").toDouble(500)*1e6);
        for(const auto item:spec.value("candidates").toArray()){
            const auto c=item.toObject();policy.candidates.push_back({c.value("path").toString().toStdString(),c.value("weight").toDouble(1)});
        }
        if(!interaction.set_policy(it.key().toStdString(),std::move(policy))){
            error="Invalid interaction policy: "+it.key();return false;}
    }
    for(const auto item:root.value("routes").toArray()){
        const auto spec=item.toObject();routing::RouteConfig route;
        route.id=spec.value("id").toString().toStdString();
        route.source_path=spec.value("source").toString().toStdString();
        route.address=spec.value("address").toString().toStdString();
        route.enabled=spec.value("enabled").toBool(true);
        for(const auto step:spec.value("processors").toArray()){
            const auto s=step.toObject();const auto kind=processor_kind(s.value("op").toString());
            if(!kind){error="Unknown processor in route "+QString::fromStdString(route.id);return false;}
            routing::Processor p;p.operation=*kind;p.a=s.value("a").toDouble();p.b=s.value("b").toDouble(1);
            p.c=s.value("c").toDouble();p.d=s.value("d").toDouble(1);
            for(const auto extra:s.value("inputs").toArray()){
                const auto e=extra.toObject();p.inputs.push_back({e.value("path").toString().toStdString(),e.value("weight").toDouble(1)});
            }
            route.processors.push_back(std::move(p));
        }
        const auto target=spec.value("output").toObject();const auto type=target.value("kind").toString();
        if(type=="osc"){
            const auto host=target.value("host").toString("127.0.0.1");
            const auto port=target.value("port").toInt();
            if(port<1||port>65535){error="Invalid OSC port";return false;}
            if(route.address.empty())route.address=route.source_path;
            auto output=std::make_shared<outputs::OscDestination>(host,static_cast<quint16>(port));
            route.destination=output;osc_outputs.push_back(output);
        }
#ifdef _WIN32
        else if(type=="midi"){
            auto output=std::make_shared<outputs::MidiDestination>(target.value("port_name").toString().toStdString());
            outputs::MidiTarget mapping;
            const auto message=target.value("message").toString("cc");
            if(message=="note")mapping.kind=outputs::MidiOutputKind::Note;
            else if(message=="cc")mapping.kind=outputs::MidiOutputKind::ControlChange;
            else if(message=="pitch_bend")mapping.kind=outputs::MidiOutputKind::PitchBend;
            else if(message=="program_change")mapping.kind=outputs::MidiOutputKind::ProgramChange;
            else{error="Unknown MIDI message";return false;}
            mapping.channel=target.value("channel").toInt();mapping.number=target.value("number").toInt();
            mapping.velocity=target.value("velocity").toInt(100);mapping.note_ms=target.value("note_ms").toInt(100);
            if(!output->set_target(route.id,mapping)){error="Invalid MIDI target";return false;}
            route.destination=output;midi_outputs.push_back(output);
        }
#endif
        else{error="Unknown output kind in route "+QString::fromStdString(route.id);return false;}
        if(!routes.add(std::move(route))){error="Invalid or duplicate route";return false;}
    }
    for(const auto item:root.value("templates").toArray()){
        const auto spec=item.toObject();const auto name=spec.value("name").toString().toStdString();
#ifdef _WIN32
        if(name=="ableton_live"||name=="bitwig"){
            auto output=std::make_shared<outputs::MidiDestination>(spec.value("port_name").toString().toStdString());
            try {for(auto& route:routing::make_template(name,output).routes){
                outputs::MidiTarget target;target.channel=spec.value("channel").toInt();
                if(route.id.ends_with("focus_x"))target.number=20;
                else if(route.id.ends_with("focus_y"))target.number=21;
                else if(route.id.ends_with("energy"))target.number=22;
                else{target.kind=outputs::MidiOutputKind::Note;target.number=60;target.note_ms=100;
                    route.source_path="/ih/v1/event/leap/orion/semantic/a/pinch_on";
                    route.processors.push_back({routing::Operation::RateLimit,.3});}
                if(!output->set_target(route.id,target)||!routes.add(std::move(route))){error="Invalid MIDI template route";return false;}
            }}catch(const std::exception& e){error=e.what();return false;}
            midi_outputs.push_back(output);continue;
        }
#endif
        const auto port=spec.value("port").toInt();
        if(port<1||port>65535){error="Invalid template OSC port";return false;}
        auto output=std::make_shared<outputs::OscDestination>(spec.value("host").toString("127.0.0.1"),static_cast<quint16>(port));
        try {for(auto& route:routing::make_template(name,output).routes)if(!routes.add(std::move(route))){error="Duplicate template route";return false;}}
        catch(const std::exception& e){error=e.what();return false;}
        osc_outputs.push_back(output);
    }
    return true;
}
}
