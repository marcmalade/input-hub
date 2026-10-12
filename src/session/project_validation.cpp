#include "inputhub/session/project_validation.hpp"
#include "inputhub/interaction/interaction.hpp"
#include "inputhub/routing/routing.hpp"
#include <QJsonArray>
#include <QHostAddress>
#include <QSet>
#include <cmath>
#include <algorithm>
#include <tuple>

namespace inputhub {
namespace {
bool integer(QJsonValue value,int low,int high){return value.isDouble()&&value.toDouble()==value.toInt()&&value.toInt()>=low&&value.toInt()<=high;}
bool number(QJsonValue value,double low,double high){return value.isDouble()&&std::isfinite(value.toDouble())&&value.toDouble()>=low&&value.toDouble()<=high;}
bool path(QJsonValue value){const auto s=value.toString();return s.startsWith("/ih/v1/")&&s.size()<=2048&&!s.contains(' ');}
bool configuration(const QString& type,const QJsonObject& config){
    static const QMap<QString,QMap<QString,QString>> keys{
        {"synthetic",{{"update_hz","double"},{"frequency_hz","double"},{"seed","int64"}}},
        {"video",{{"device_id","string"},{"file_path","string"},{"file_loop","bool"},{"width","int64"},{"height","int64"},{"fps","double"},{"analysis_width","int64"},{"analysis_height","int64"}}},
        {"audio",{{"device_id","string"},{"sample_rate","int64"},{"channels","int64"}}},
        {"osc",{{"port","int64"},{"bind_address","string"}}},
        {"midi",{{"device_index","int64"}}},
        {"leap",{{"dll_path","string"}}},
        {"leap_orion",{{"dll_path","string"},{"infrared","bool"}}},
        {"gamepad",{}},{"perception",{}},{"leap_gestures",{}}
    };
    for(auto it=config.begin();it!=config.end();++it){
        if(!it.value().isObject())return false;
        const auto x=it.value().toObject();const auto kind=x.value("kind").toString();const auto v=x.value("value");
        if(keys.contains(type)&&keys[type].value(it.key())!=kind)return false;
        double n=0;
        if(kind=="double"){if(!v.isDouble()||!std::isfinite(v.toDouble()))return false;n=v.toDouble();}
        else if(kind=="int64"){bool ok=false;n=double(v.toString().toLongLong(&ok));if(!ok)return false;}
        else if(kind=="string"){if(!v.isString()||v.toString().size()>4096)return false;}
        else if(kind=="bool"){if(!v.isBool())return false;}
        else return false;
        const auto key=it.key();
        if((key=="width"||key=="height")&&(n<0||n>16384))return false;
        if((key=="analysis_width"||key=="analysis_height")&&(n<1||n>16384))return false;
        if(key=="fps"&&(n<0||n>1000))return false;
        if(key=="sample_rate"&&(n<0||n>384000))return false;
        if(key=="channels"&&(n<0||n>64))return false;
        if(key=="port"&&(n<1||n>65535))return false;
        if(key=="device_index"&&(n<0||n>65535))return false;
        if(key=="seed"&&(n<0||n>4294967295.))return false;
        if(key=="bind_address"&&QHostAddress(v.toString()).isNull())return false;
    }
    if(type=="synthetic"){
        const auto rate=config.value("update_hz").toObject().value("value").toDouble(120);
        const auto frequency=config.value("frequency_hz").toObject().value("value").toDouble(1);
        if(rate<1||rate>2000||frequency<=0||frequency>rate/4)return false;
    }
    return true;
}
}
bool validateProject(const QJsonObject& root,QString& error){
    auto fail=[&](QString reason){error=std::move(reason);return false;};
    if(root.value("format")!="input-hub-project"||!integer(root.value("version"),1,1))return fail("Unsupported project format/version.");
    if(!root.value("sources").isArray()||!root.value("routes").isArray())return fail("Project sources/routes must be arrays.");
    if(root.value("sources").toArray().size()>128||root.value("routes").toArray().size()>1024)return fail("Project source/route limit exceeded.");
    QSet<QString> ids;
    for(const auto& v:root.value("sources").toArray()){
        const auto x=v.toObject();const auto id=x.value("id").toString();
        if(!v.isObject()||id.isEmpty()||ids.contains(id)||!x.value("type").isString()||!x.value("running").isBool()
            ||!x.value("configuration").isObject()||!configuration(x.value("type").toString(),x.value("configuration").toObject()))return fail("Invalid source configuration.");
        ids.insert(id);
    }
    ids.clear();
    for(const auto& v:root.value("routes").toArray()){
        const auto x=v.toObject();const auto id=x.value("id").toString();
        if(id.isEmpty()||ids.contains(id)||!path(x.value("source"))||!x.value("processors").isArray()
            ||x.value("processors").toArray().size()>64||(x.contains("enabled")&&!x.value("enabled").isBool()))return fail("Invalid route.");
        ids.insert(id);
        for(const auto& value:x.value("processors").toArray()){
            const auto p=value.toObject();
            if(!integer(p.value("op"),0,int(routing::Operation::WeightedMix)))return fail("Invalid processor operation.");
            for(const auto* field:{"a","b","c","d"})if(p.contains(field)&&!number(p.value(field),-1e9,1e9))return fail("Invalid processor parameter.");
            if(p.value("inputs").toArray().size()>64)return fail("Processor input limit exceeded.");
            for(const auto& input:p.value("inputs").toArray())if(!path(input.toObject().value("path"))||!number(input.toObject().value("weight"),0,1e9))return fail("Invalid processor input.");
        }
        const auto out=x.value("output").toObject();
        if(out.value("kind")=="osc"){
            const auto address=x.value("address").toString();
            if(QHostAddress(out.value("host").toString()).isNull()||!integer(out.value("port"),1,65535)
                ||!address.startsWith('/')||address.size()>2048||address.contains(' '))return fail("Invalid OSC destination (use a numeric IP address).");
        }else if(out.value("kind")=="midi"){
            if(!out.value("port_name").isString()||!integer(out.value("message"),0,3)||!integer(out.value("channel"),0,15)
                ||!integer(out.value("number"),0,127)||!integer(out.value("velocity"),0,127)||!integer(out.value("note_ms"),1,60000))return fail("Invalid MIDI destination.");
        }else return fail("Unsupported output adapter.");
    }
    const auto policies=root.value("interaction_policies").toObject();const auto& names=interaction::vocabulary();
    for(auto it=policies.begin();it!=policies.end();++it){
        const auto p=it.value().toObject();bool ok=false;auto age=p.value("maximum_age_ns").toString().toLongLong(&ok);
        if(std::find(names.begin(),names.end(),it.key().toStdString())==names.end()||!integer(p.value("selection"),0,7)||!ok||age<=0||age>60'000'000'000LL
            ||p.value("candidates").toArray().isEmpty()||p.value("candidates").toArray().size()>64)return fail("Invalid interaction policy.");
        for(const auto& c:p.value("candidates").toArray())if(!path(c.toObject().value("path"))||!number(c.toObject().value("weight"),1e-12,1e9))return fail("Invalid interaction candidate.");
    }
    if(root.contains("perception")){
        const auto p=root.value("perception").toObject();
        const int c=p.value("grid_columns").toInt(),r=p.value("grid_rows").toInt();
        if(!integer(p.value("profile"),0,2)||!((c==3&&r==3)||(c==4&&r==4)||(c==8&&r==4))
            ||!number(p.value("threshold"),.01,.5)||!p.value("face").isBool()||!p.value("flow").isBool())return fail("Invalid perception settings.");
        if(p.contains("detailed_data")&&!p.value("detailed_data").isBool())return fail("Invalid data detail setting.");
        if(p.contains("follow_input")&&!p.value("follow_input").isBool())return fail("Invalid input cadence setting.");
        if(p.contains("persistence_seconds")&&!number(p.value("persistence_seconds"),.05,10))return fail("Invalid persistence duration.");
        if(p.contains("image_flips")){
            if(!p.value("image_flips").isObject())return fail("Invalid image flips.");const auto flips=p.value("image_flips").toObject();
            for(auto i=flips.begin();i!=flips.end();++i)if(!QStringList{"camera","leap_ir_a","leap_ir_b"}.contains(i.key())||!i.value().isObject()
                ||!i.value().toObject().value("horizontal").isBool()||!i.value().toObject().value("vertical").isBool())return fail("Invalid image orientation.");
        }
    }
    for(const auto* key:{"signal_settings","calibration","interaction_policies","ui"})
        if(root.contains(key)&&!root.value(key).isObject())return fail("Invalid project metadata.");
    const auto ui=root.value("ui").toObject();
    if(ui.contains("selected_only")&&!ui.value("selected_only").isBool())return fail("Invalid data selection setting.");
    if(ui.contains("sources_folded")&&!ui.value("sources_folded").isBool())return fail("Invalid source folding setting.");
    if(ui.contains("selected_view")&&!ui.value("selected_view").isBool())return fail("Invalid selected view setting.");
    const auto signal_settings=root.value("signal_settings").toObject();
    for(auto it=signal_settings.begin();it!=signal_settings.end();++it){
        if(!path(it.key())||!it.value().isObject())return fail("Invalid signal settings.");const auto s=it.value().toObject();
        for(const auto* key:{"normalize","signed","invert","gate"})if(s.contains(key)&&!s.value(key).isBool())return fail("Invalid per-signal toggle.");
        for(const auto& bounds:std::vector<std::tuple<QString,double,double>>{{"gain",0,4},{"curve",.25,4},{"gate_threshold",0,1},{"smooth",0,5},{"highest_value",1e-12,1e12}}){
            const auto& [key,lo,hi]=bounds;if(s.contains(key)&&!number(s.value(key),lo,hi))return fail("Invalid per-signal control.");}
        if(s.contains("learned_range")){const auto r=s.value("learned_range").toObject();if(!s.value("learned_range").isObject()||!number(r.value("min"),-1e12,1e12)||!number(r.value("max"),-1e12,1e12)||r.value("max").toDouble()<=r.value("min").toDouble())return fail("Invalid per-signal range.");}
    }
    if(ui.contains("enabled_data")){if(!ui.value("enabled_data").isArray()||ui.value("enabled_data").toArray().size()>8192)return fail("Invalid data selection.");for(const auto& p:ui.value("enabled_data").toArray())if(!path(p))return fail("Invalid selected data path.");}
    const QStringList previews{"camera","motion","persistence","foreground","grid","flow","spectrum","leap","face",
        "leap_ir_a","leap_ir_b","leap_ir_a_motion","leap_ir_b_motion","leap_ir_a_persistence","leap_ir_b_persistence","leap_ir_a_grid","leap_ir_b_grid"};
    if(ui.contains("preview_geometry")){if(!ui.value("preview_geometry").isObject())return fail("Invalid preview geometry.");const auto geometry=ui.value("preview_geometry").toObject();for(auto i=geometry.begin();i!=geometry.end();++i){const auto r=i.value().toObject();if(!previews.contains(i.key())||!integer(r.value("x"),-32000,32000)||!integer(r.value("y"),-32000,32000)||!integer(r.value("width"),200,4096)||!integer(r.value("height"),140,4096))return fail("Invalid preview rectangle.");}}
    for(const auto* key:{"previews","floating_previews"})if(ui.contains(key)){
        if(!ui.value(key).isArray()||ui.value(key).toArray().size()>previews.size())return fail("Invalid previews.");QSet<QString> seen;for(const auto& p:ui.value(key).toArray()){if(!previews.contains(p.toString())||seen.contains(p.toString()))return fail("Invalid preview stream.");seen.insert(p.toString());}}
    if(ui.contains("output_hz")&&(!integer(ui.value("output_hz"),10,60)||!QList<int>{10,20,30,60}.contains(ui.value("output_hz").toInt())))return fail("Invalid output frequency.");
    if(ui.contains("preview_fps")&&(!integer(ui.value("preview_fps"),5,30)
        ||(ui.value("preview_fps").toInt()!=5&&ui.value("preview_fps").toInt()!=15&&ui.value("preview_fps").toInt()!=30)))return fail("Invalid preview frame rate.");
    return true;
}
}
