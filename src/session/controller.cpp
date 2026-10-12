#include "inputhub/session/controller.hpp"
#include <QFile>
#include <QSaveFile>
#include "inputhub/session/project_validation.hpp"
#include "inputhub/platform/runtime_support.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QUrl>
#include <QFileInfo>
#include <QImageReader>
#include <QCoreApplication>
#include <QDir>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>

namespace inputhub {
namespace {
QString localPath(QString path){
    if(path.startsWith("file:"))return QUrl(path).toLocalFile();
    return path;
}
QString helpPath(){
    const auto installed=QDir(QCoreApplication::applicationDirPath()).filePath("docs/TUTORIAL.html");
    if(QFileInfo::exists(installed))return installed;
    return QStringLiteral(INPUTHUB_DOCS_DIR "/TUTORIAL.html");
}
QJsonObject valueJson(const Value& v){
    return std::visit([](auto x)->QJsonObject{
        using T=decltype(x);
        if constexpr(std::is_same_v<T,double>)return {{"kind","double"},{"value",x}};
        else if constexpr(std::is_same_v<T,bool>)return {{"kind","bool"},{"value",x}};
        else if constexpr(std::is_same_v<T,std::int64_t>)return {{"kind","int64"},{"value",QString::number(x)}};
        else if constexpr(std::is_same_v<T,Vec2>)return {{"kind","vec2"},{"x",x.x},{"y",x.y}};
        else if constexpr(std::is_same_v<T,Vec3>)return {{"kind","vec3"},{"x",x.x},{"y",x.y},{"z",x.z}};
        else return {{"kind","text"},{"value",x?QString::fromStdString(*x):QString()}};
    },v);
}
std::optional<Value> jsonValue(const QJsonObject& x){
    const auto kind=x.value("kind").toString();
    if(kind=="double"&&x.value("value").isDouble())return Value{x.value("value").toDouble()};
    if(kind=="bool"&&x.value("value").isBool())return Value{x.value("value").toBool()};
    if(kind=="int64"){bool ok=false;auto v=x.value("value").toString().toLongLong(&ok);if(ok)return Value{std::int64_t(v)};return {};}
    if(kind=="vec2"&&x.value("x").isDouble()&&x.value("y").isDouble())return Value{Vec2{x.value("x").toDouble(),x.value("y").toDouble()}};
    if(kind=="vec3"&&x.value("x").isDouble()&&x.value("y").isDouble()&&x.value("z").isDouble())return Value{Vec3{x.value("x").toDouble(),x.value("y").toDouble(),x.value("z").toDouble()}};
    if(kind=="text"&&x.value("value").isString())return Value{std::make_shared<const std::string>(x.value("value").toString().toStdString())};
    return {};
}
QJsonObject sampleJson(const Sample& s){
    QJsonObject x{{"time_ns",QString::number(s.timestamp)},{"valid",s.valid},
        {"confidence",s.confidence},{"value",valueJson(s.value)}};
    if(s.raw_value)x.insert("raw",valueJson(*s.raw_value));return x;
}
std::optional<Sample> jsonSample(const QJsonObject& x){
    auto value=jsonValue(x.value("value").toObject());if(!value)return {};
    Sample s;s.value=*value;bool time_ok=false;s.timestamp=x.value("time_ns").toString().toLongLong(&time_ok);
    if(!time_ok||s.timestamp<0||s.timestamp>std::numeric_limits<Timestamp>::max()/2||!x.value("valid").isBool()||!x.value("confidence").isDouble())return {};
    s.valid=x.value("valid").toBool();s.confidence=x.value("confidence").toDouble();
    if(!finite_value(s.value)||!std::isfinite(s.confidence)||s.confidence<0||s.confidence>1)return {};
    if(x.contains("raw")){auto raw=jsonValue(x.value("raw").toObject());if(!raw)return {};s.raw_value=*raw;}
    return s;
}
QJsonObject rangeJson(const std::optional<Range>& r){return r?QJsonObject{{"min",r->minimum},{"max",r->maximum}}:QJsonObject{};}
std::optional<Range> jsonRange(const QJsonValue& v){
    if(!v.isObject()||v.toObject().isEmpty())return {};const auto x=v.toObject();return Range{x.value("min").toDouble(),x.value("max").toDouble()};
}
QJsonObject descriptorJson(const SignalDescriptor& d){
    QJsonObject meta;for(const auto& [k,v]:d.metadata)meta.insert(QString::fromStdString(k),QString::fromStdString(v));
    return {{"path",QString::fromStdString(d.path)},{"name",QString::fromStdString(d.name)},
        {"source",QString::fromStdString(d.source_id)},{"type",int(d.type)},{"level",int(d.level)},
        {"unit",QString::fromStdString(d.unit)},{"physical_range",rangeJson(d.physical_range)},
        {"normalized_range",rangeJson(d.normalized_range)},{"metadata",meta}};
}
SignalDescriptor jsonDescriptor(const QJsonObject& x){
    SignalDescriptor d;d.path=x.value("path").toString().toStdString();
    d.name=x.value("name").toString().toStdString();d.source_id=x.value("source").toString().toStdString();
    d.type=static_cast<SignalType>(x.value("type").toInt());d.level=static_cast<DataLevel>(x.value("level").toInt());
    d.unit=x.value("unit").toString().toStdString();d.physical_range=jsonRange(x.value("physical_range"));
    d.normalized_range=jsonRange(x.value("normalized_range"));
    const auto meta=x.value("metadata").toObject();for(auto it=meta.begin();it!=meta.end();++it)d.metadata[it.key().toStdString()]=it.value().toString().toStdString();
    return d;
}
std::optional<double> scalar(const Value& v){
    if(auto x=std::get_if<double>(&v))return *x;
    if(auto x=std::get_if<std::int64_t>(&v))return double(*x);
    if(auto x=std::get_if<bool>(&v))return *x?1.:0.;return {};
}
std::optional<Range> routingRange(const SignalDescriptor& d){
    if(d.normalized_range)return d.normalized_range;if(d.physical_range)return d.physical_range;
    if(d.unit=="radian")return Range{-std::numbers::pi,std::numbers::pi};
    if(d.unit=="Hz")return Range{0,24000};
    const auto& path=d.path;const bool signed_axis=path.ends_with("/vx")||path.ends_with("/vy")||path.ends_with("/vz")||path.ends_with("/direction_x")||path.ends_with("/direction_y")||path.ends_with("/direction_z")||path.ends_with("/expansion_velocity")||path.ends_with("/flow/x")||path.ends_with("/flow/y")||path.ends_with("/rotation");
    if(d.unit=="mm/s")return Range{signed_axis?-2000.:0.,2000};
    if(d.unit=="frame/s")return Range{signed_axis?-2.:0.,2};
    if(d.unit=="1/s")return Range{signed_axis?-10.:0.,10};
    if(d.unit=="mm/s2")return Range{0,20000};if(d.unit=="mm/s3")return Range{0,200000};
    if(d.unit=="mm")return Range{0,800};if(d.unit=="s")return Range{0,10};
    if(path.ends_with("/finger_count"))return Range{0,5};if(d.unit=="ratio")return Range{0,20};return {};
}
QJsonObject processorJson(const routing::Processor& p){
    QJsonArray inputs;for(const auto& [path,w]:p.inputs)inputs.append(QJsonObject{{"path",QString::fromStdString(path)},{"weight",w}});
    return {{"op",int(p.operation)},{"a",p.a},{"b",p.b},{"c",p.c},{"d",p.d},{"inputs",inputs}};
}
routing::Processor jsonProcessor(const QJsonObject& x){
    routing::Processor p;p.operation=static_cast<routing::Operation>(x.value("op").toInt());
    p.a=x.value("a").toDouble();p.b=x.value("b").toDouble(1);p.c=x.value("c").toDouble();p.d=x.value("d").toDouble(1);
    for(const auto& v:x.value("inputs").toArray()){const auto i=v.toObject();p.inputs.emplace_back(i.value("path").toString().toStdString(),i.value("weight").toDouble(1));}
    return p;
}
QJsonObject configJson(const SourceConfig& config){
    QJsonObject result;
    for(const auto& [key,value]:config){
        const auto encoded=std::visit([](auto x)->QJsonObject{
            using T=decltype(x);
            if constexpr(std::is_same_v<T,double>)return {{"kind","double"},{"value",x}};
            else if constexpr(std::is_same_v<T,bool>)return {{"kind","bool"},{"value",x}};
            else if constexpr(std::is_same_v<T,std::int64_t>)return {{"kind","int64"},{"value",QString::number(x)}};
            else return {{"kind","string"},{"value",QString::fromStdString(x)}};
        },value);
        result.insert(QString::fromStdString(key),encoded);
    }
    return result;
}
std::optional<SourceConfig> jsonConfig(const QJsonObject& object){
    SourceConfig result;
    for(auto it=object.begin();it!=object.end();++it){
        const auto x=it.value().toObject();const auto kind=x.value("kind").toString();
        if(kind=="double")result[it.key().toStdString()]=x.value("value").toDouble();
        else if(kind=="bool")result[it.key().toStdString()]=x.value("value").toBool();
        else if(kind=="int64")result[it.key().toStdString()]=std::int64_t(x.value("value").toString().toLongLong());
        else if(kind=="string")result[it.key().toStdString()]=x.value("value").toString().toStdString();
        else return {};
    }
    return result;
}
}

SessionController::SessionController(Engine& runtime,std::shared_ptr<Channel> replay_channel,std::function<QVariantList()> signal_rows,Perception& perception,
    interaction::Engine& interaction,routing::Engine& routing,std::vector<Source*> sources,
    std::vector<std::shared_ptr<outputs::OscDestination>>& osc_outputs
#ifdef _WIN32
    ,std::vector<std::shared_ptr<outputs::MidiDestination>>& midi_outputs
#endif
    ):runtime_(runtime),signal_rows_(std::move(signal_rows)),perception_(perception),interaction_(interaction),
      routing_(routing),sources_(std::move(sources)),osc_outputs_(osc_outputs)
#ifdef _WIN32
      ,midi_outputs_(midi_outputs)
#endif
    {
    replay_channel_=std::move(replay_channel);
    event_cursor_=runtime_.registry().events_since(std::numeric_limits<std::uint64_t>::max()).latest_sequence;
    connect(&timer_,&QTimer::timeout,this,&SessionController::tick);timer_.start(100);
    routing_.set_output_policy(true,30);
    routing_.set_hold_last(true);
    status("Choose a source, inspect a signal, then send it to OSC or MIDI.");
}
SessionController::~SessionController(){cancelAutoCaptures();stopRecording();stopRecordedReplay();if(auto* video=transportVideo())video->stopFile();}
void SessionController::status(QString value){message_=std::move(value);emit changed();}
void SessionController::selectSignal(QString path){
    selected_path_=std::move(path);ui_state_.insert("selected_signal",selected_path_);refreshSelected();emit changed();
}
void SessionController::setSourceFilter(QString filter){
    source_filter_=std::move(filter);ui_state_.insert("source_filter",source_filter_);emit changed();
}
QStringList SessionController::checkedPaths()const{QStringList result;for(const auto& p:ui_state_.value("enabled_data").toArray())result.append(p.toString());return result;}
VideoSource* SessionController::transportVideo()const{if(video_transport_)for(auto* source:sources_)if(auto* video=dynamic_cast<VideoSource*>(source))return video;return nullptr;}
bool SessionController::playing()const{if(auto* v=transportVideo())return v->playback().playing;return playing_;}
bool SessionController::paused()const{if(auto* v=transportVideo())return v->playback().paused;return paused_;}
double SessionController::position()const{if(auto* v=transportVideo())return v->playback().position;return position_s_;}
double SessionController::duration()const{if(auto* v=transportVideo())return v->playback().duration;return duration_s_;}
double SessionController::speed()const{if(auto* v=transportVideo())return v->playback().speed;return speed_;}
bool SessionController::loop()const{if(auto* v=transportVideo())return v->playback().loop;return loop_;}
void SessionController::setSourcesFolded(bool enabled){ui_state_.insert("sources_folded",enabled);emit changed();}
void SessionController::setDataFolded(bool enabled){ui_state_.insert("selected_view",enabled);emit changed();}
QString SessionController::analysisSummary()const{
    const auto b=analysis::budget(static_cast<analysis::Profile>(perception_.profile()));double input=0,output=0;
    for(auto* source:sources_){const auto s=source->status();if(s.id=="camera")input=s.update_hz;if(s.id=="video_analysis")output=s.update_hz;}
    return QString("Input %1 Hz → analysis %2 Hz · %3×%4 · %5").arg(input,0,'f',1).arg(output,0,'f',1).arg(b.width).arg(b.height)
        .arg(perception_.followInput()?"input cadence":QString("budget ceiling %1 Hz").arg(b.video_hz));
}
QString SessionController::helpBaseUrl()const{return QUrl::fromLocalFile(helpPath()).toString();}
QString SessionController::helpText(QString topic)const{
    QFile file(helpPath());if(!file.open(QIODevice::ReadOnly)||file.size()>2*1024*1024)return "<h2>Help unavailable</h2><p>The packaged docs/TUTORIAL.html file is missing.</p>";
    auto text=QString::fromUtf8(file.readAll());const auto body=text.indexOf("<body>");if(body>=0)text=text.mid(body+6,text.indexOf("</body>")-body-6);
    if(topic!="all"){const auto marker="<!-- IHHELP "+topic+" -->";const auto begin=text.indexOf(marker);if(begin>=0){const auto end=text.indexOf("<!-- IHHELP ",begin+marker.size());text=text.mid(begin,end<0?-1:end-begin);}}
    text.replace("href=\"#","href=\"ihhelp:");return text;
}
QStringList SessionController::previewStreams()const{
    if(!ui_state_.contains("previews"))return {"camera","motion","spectrum"};
    QStringList result;for(const auto& p:ui_state_.value("previews").toArray())result.append(p.toString());return result;
}
QStringList SessionController::floatingStreams()const{QStringList result;for(const auto& p:ui_state_.value("floating_previews").toArray())result.append(p.toString());return result;}
void SessionController::setOutputHz(int hz){if(hz!=10&&hz!=20&&hz!=30&&hz!=60)return;ui_state_.insert("output_hz",hz);routing_.set_output_policy(true,hz);emit changed();}
void SessionController::refreshDemand(){
    QStringList paths=checkedPaths();
    for(const auto& [path,id]:auto_captures_)paths.append(path);
    for(const auto& route:routing_.configs())if(route.enabled){paths.append(QString::fromStdString(route.source_path));for(const auto& p:route.processors)for(const auto& [path,w]:p.inputs)paths.append(QString::fromStdString(path));}
    for(const auto& [name,policy]:interaction_.policies())if(paths.contains(QString::fromStdString("/ih/v1/interaction/"+name)))for(const auto& c:policy.candidates)paths.append(QString::fromStdString(c.path));
    paths.removeDuplicates();std::vector<std::string> interest;for(const auto& path:paths)interest.push_back(path.toStdString());
    runtime_.select_signals(interest,selective()&&!playing_&&learn_kind_.isEmpty());
    perception_.selectData(paths,selective()&&!playing_);
    perception_.setPreviewStreams(previewStreams());
    const auto streams=previewStreams();
    const bool infrared=!selective()||std::any_of(paths.begin(),paths.end(),[](const auto& p){return p.contains("/leap/orion/infrared/");})
        ||std::any_of(streams.begin(),streams.end(),[](const auto& stream){return stream.startsWith("leap_ir_");});
    for(auto* source:sources_)if(source->status().type=="leap_orion")source->set_image_demand(infrared);
}
void SessionController::setSelective(bool enabled){ui_state_.insert("selected_only",enabled);refreshDemand();emit changed();}
void SessionController::checkData(QString path,bool enabled){
    auto paths=checkedPaths();if(enabled&&!paths.contains(path))paths.append(path);if(!enabled)paths.removeAll(path);
    ui_state_.insert("enabled_data",QJsonArray::fromStringList(paths));
    routing_.set_source_enabled(path.toStdString(),enabled);
    if(enabled&&path.contains("/grid/"))perception_.setDetailedData(true);
    if(enabled&&path.contains("/flow/"))perception_.setFlowEnabled(true);
    if(enabled&&path.contains("/face/"))perception_.setFaceEnabled(true);
    refreshDemand();emit changed();
}
void SessionController::checkGroup(QString prefix,bool enabled){
    auto paths=checkedPaths();
    if(enabled&&prefix.endsWith("/grid/"))for(int y=0;y<perception_.gridRows();++y)for(int x=0;x<perception_.gridColumns();++x){const auto p=prefix+QString::number(y)+"/"+QString::number(x)+"/energy";if(!paths.contains(p))paths.append(p);routing_.set_source_enabled(p.toStdString(),true);}
    for(const auto& s:runtime_.registry().snapshot())if(QString::fromStdString(s.descriptor.path).startsWith(prefix)){
        const auto path=QString::fromStdString(s.descriptor.path);if(enabled&&prefix.contains("/grid/")&&!path.endsWith("/energy"))continue;
        if(enabled&&prefix.contains("/grid/")){const auto cell=path.mid(prefix.size()).split('/');if(cell.size()<3||cell[0].toInt()>=perception_.gridRows()||cell[1].toInt()>=perception_.gridColumns())continue;}
        if(enabled&&!paths.contains(path))paths.append(path);if(!enabled)paths.removeAll(path);routing_.set_source_enabled(path.toStdString(),enabled);}
    if(!enabled){for(const auto& p:checkedPaths())if(p.startsWith(prefix)){paths.removeAll(p);routing_.set_source_enabled(p.toStdString(),false);}for(const auto& r:routing_.configs())if(QString::fromStdString(r.source_path).startsWith(prefix))routing_.set_source_enabled(r.source_path,false);}
    ui_state_.insert("enabled_data",QJsonArray::fromStringList(paths));if(enabled&&prefix.contains("/grid/"))perception_.setDetailedData(true);refreshDemand();emit changed();
}
void SessionController::setPreview(QString stream,bool enabled){
    auto streams=previewStreams();if(enabled&&!streams.contains(stream))streams.append(stream);if(!enabled)streams.removeAll(stream);
    ui_state_.insert("previews",QJsonArray::fromStringList(streams));refreshDemand();emit previewsChanged();emit changed();
}
void SessionController::movePreview(QString stream,int offset){auto streams=previewStreams();const int index=streams.indexOf(stream),target=index+offset;if(index<0||target<0||target>=streams.size())return;streams.move(index,target);ui_state_.insert("previews",QJsonArray::fromStringList(streams));emit previewsChanged();emit changed();}
void SessionController::floatPreview(QString stream,bool floating){auto streams=floatingStreams();if(floating&&!streams.contains(stream))streams.append(stream);if(!floating)streams.removeAll(stream);ui_state_.insert("floating_previews",QJsonArray::fromStringList(streams));emit previewsChanged();emit changed();}
QVariantMap SessionController::previewRect(QString stream)const{return ui_state_.value("preview_geometry").toObject().value(stream).toObject().toVariantMap();}
void SessionController::storePreviewRect(QString stream,int x,int y,int width,int height){auto geometry=ui_state_.value("preview_geometry").toObject();geometry.insert(stream,QJsonObject{{"x",std::clamp(x,-32000,32000)},{"y",std::clamp(y,-32000,32000)},{"width",std::clamp(width,200,4096)},{"height",std::clamp(height,140,4096)}});ui_state_.insert("preview_geometry",geometry);}
QVariantList SessionController::cameraModes()const{
    QVariantList result{QVariantMap{{"label","Automatic / input cadence"},{"width",0},{"height",0},{"fps",0.}}};
    const auto devices=VideoSource::enumerate();for(const auto& device:devices)if(device.is_default||devices.size()==1){for(const auto& m:device.modes){
        QVariantMap row{{"label",QString("%1 × %2 · %3 fps").arg(m.width).arg(m.height).arg(m.maximum_fps,0,'f',1)},{"width",m.width},{"height",m.height},{"fps",m.maximum_fps}};
        if(!result.contains(row))result.append(row);}break;}return result;
}
bool SessionController::loadFile(QString path){path=localPath(path);const auto suffix=QFileInfo(path).suffix().toLower();if(suffix=="ihub")return loadProject(path);if(suffix=="ihrec")return loadRecording(path);return loadVideo(path);}
bool SessionController::loadVideo(QString path){
    path=localPath(path);if(!QFileInfo(path).isFile()){status("Video / image file does not exist: "+path);return false;}const bool still=QImageReader(path).canRead();
    stopRecordedReplay();for(auto* source:sources_)if(auto* video=dynamic_cast<VideoSource*>(source)){
        setSourceEnabled("video_analysis",false);setSourceEnabled("face_analysis",false);video->stop();auto config=video->configuration();config["file_path"]=path.toStdString();config["fps"]=0.;config["width"]=std::int64_t(0);config["height"]=std::int64_t(0);
        video->configure(config);video_transport_=!still;video->start();checkData(still?"/ih/v1/source/video/camera/scene/luminance":"/ih/v1/source/video/camera/motion/energy",true);setSourceEnabled("video_analysis",true);setSourceFilter("camera");status(still?"Image input: "+path+" · static brightness / color / Grid; orientation in Project inputs":"Video input: "+path+" · Play / Stop / seek / speed / Loop control this file");return true;}return false;
}
void SessionController::setCameraMode(int width,int height,double fps){
    if(playing_)return;video_transport_=false;for(auto* source:sources_)if(auto* video=dynamic_cast<VideoSource*>(source)){
        const bool running=video->status().running;video->stop();auto config=video->configuration();config["file_path"]=std::string{};config["width"]=std::int64_t(width);config["height"]=std::int64_t(height);config["fps"]=fps;video->configure(config);if(running)video->start();status("Camera mode selected; analysis follows the frames received.");return;}
}
void SessionController::setRange(double minimum,double maximum){if(selected_path_.isEmpty()||!std::isfinite(minimum)||!std::isfinite(maximum)||maximum<=minimum)return;auto settings=signal_settings_.value(selected_path_).toObject();settings.insert("learned_range",QJsonObject{{"min",minimum},{"max",maximum}});settings.insert("normalize",true);if(!settings.contains("signed"))if(auto s=runtime_.registry().find(selected_path_.toStdString())){const auto range=routingRange(s->descriptor);settings.insert("signed",minimum<0||(range&&range->minimum<0));}signal_settings_.insert(selected_path_,settings);updateShaping();}
void SessionController::updateShaping(){routing_.set_processors(selected_path_.toStdString(),selectedProcessors());shaping_previews_.erase(selected_path_);refreshDemand();refreshSelected();emit changed();}
void SessionController::setPreviewFps(int fps){
    if(fps!=5&&fps!=15&&fps!=30)return;
    ui_state_.insert("preview_fps",fps);emit changed();
}
void SessionController::setSourceEnabled(QString id,bool enabled){
    if(enabled&&playing_){status("Stop replay before enabling live inputs.");return;}
    for(auto* source:sources_)if(QString::fromStdString(source->status().id)==id){
        try{if(enabled)source->start();else source->stop();}
        catch(const std::exception& e){status("Source change failed: "+QString::fromUtf8(e.what()));return;}
        status(id+(enabled?" enabled.":" disabled."));return;
    }
}
void SessionController::stopAllSources(){
    for(auto it=sources_.rbegin();it!=sources_.rend();++it)(*it)->stop();
    status("All inputs and analyses are off. Choose only those needed for this project.");
}
void SessionController::setAdvanced(bool shown){
    advanced_=shown;ui_state_.insert("advanced_details",advanced_);emit changed();
}
QString SessionController::displayName(QString path,QString fallback)const{
    return signal_settings_.value(path).toObject().value("alias").toString(fallback);
}
void SessionController::refreshSelected(){
    selected_.clear();if(selected_path_.isEmpty())return;
    for(const auto& value:(signal_rows_?signal_rows_():QVariantList{})){
        const auto row=value.toMap();if(row.value("path").toString()==selected_path_){selected_=row;break;}
    }
    if(const auto s=runtime_.registry().find(selected_path_.toStdString())){
        auto type=QStringList{"CONTINUOUS","STATE","EVENT","BOOLEAN","INTEGER","VECTOR 2","VECTOR 3","TEXT"};
        selected_["type"]=type.value(int(s->descriptor.type));
        selected_["event"]=s->descriptor.type==SignalType::Event;
        selected_["level"]=QStringList{"RAW","NORMALIZED","SEMANTIC","EVENT","INTERACTION"}.value(int(s->descriptor.level));
        if(s->descriptor.physical_range)selected_["range"]=QString("%1 … %2").arg(s->descriptor.physical_range->minimum).arg(s->descriptor.physical_range->maximum);
        else if(s->descriptor.normalized_range)selected_["range"]=QString("%1 … %2").arg(s->descriptor.normalized_range->minimum).arg(s->descriptor.normalized_range->maximum);
        else selected_["range"]="Unspecified";
        const auto meta=s->descriptor.metadata;auto description=meta.find("description");
        selected_["explanation"]=description!=meta.end()?QString::fromStdString(description->second):
            s->descriptor.type==SignalType::Event?"A momentary action with its original source time.":
            s->descriptor.level==DataLevel::Semantic?"A measured feature inferred from the source.":
            "A live value reported by the source.";
    }
    const auto settings=signal_settings_.value(selected_path_).toObject();
    selected_["friendlyName"]=settings.value("alias").toString(selected_.value("name").toString());
    selected_["role"]=settings.value("role").toString();
    selected_["normalize"]=settings.value("normalize").toBool(true);
    selected_["invert"]=settings.value("invert").toBool();
    selected_["smooth"]=settings.value("smooth").toDouble();
    selected_["gain"]=settings.value("gain").toDouble(1);selected_["curve"]=settings.value("curve").toDouble(1);
    selected_["gate"]=settings.value("gate").toBool();selected_["gateThreshold"]=settings.value("gate_threshold").toDouble(.05);
    const auto descriptor=runtime_.registry().find(selected_path_.toStdString());const auto declared=descriptor?routingRange(descriptor->descriptor):std::optional<Range>{};
    selected_["signed"]=settings.value("signed").toBool(declared&&declared->minimum<0);
    selected_["scalar"]=descriptor&&scalar(descriptor->sample.value).has_value();
    auto range=settings.value("learned_range").toObject();
    if(range.isEmpty())if(auto snap=runtime_.registry().find(selected_path_.toStdString()))range=rangeJson(routingRange(snap->descriptor));
    selected_["rangeMin"]=range.value("min").toDouble();selected_["rangeMax"]=range.value("max").toDouble(1);
    selected_["autoEligible"]=descriptor&&(descriptor->descriptor.type==SignalType::Continuous||descriptor->descriptor.type==SignalType::Integer);
    selected_["autoLearning"]=auto_captures_.contains(selected_path_);
    selected_["highestValue"]=selected_["rangeMax"];
    if(auto it=auto_captures_.find(selected_path_);it!=auto_captures_.end())if(auto peak=runtime_.registry().peak_capture(it->second)){
        selected_["autoPeak"]=peak->amplitude;selected_["autoSamples"]=qulonglong(peak->samples);
    }
    auto& preview=shaping_previews_.try_emplace(selected_path_,PreviewState{routing::Pipeline(selectedProcessors())}).first->second;
    if(auto snap=runtime_.registry().find(selected_path_.toStdString());snap&&snap->sample.valid&&snap->updates!=preview.updates)if(auto value=scalar(snap->sample.value)){
        preview.updates=snap->updates;preview.value=preview.pipeline.process(*value,snap->sample.timestamp,snap->descriptor.type==SignalType::Event,{});}
    if(preview.value)selected_["outputValue"]=*preview.value;
    selected_["outputHeld"]=selected_.value("held").toBool();
    for(const auto& route:routing_.monitors())if(route.source_path==selected_path_.toStdString()&&route.output){if(auto value=scalar(*route.output))selected_["outputValue"]=*value;selected_["outputHeld"]=route.held;break;}
}
void SessionController::beginLearn(QString kind){
    if(kind!="osc"&&kind!="midi"){status("Choose OSC or MIDI Learn.");return;}
    learn_kind_=kind;learned_updates_.clear();
    refreshDemand();
    for(const auto& s:runtime_.registry().snapshot())learned_updates_[s.descriptor.path]=s.updates;
    status("Listening for the next "+kind.toUpper()+" control. Move or press it now.");
}
void SessionController::renameSignal(QString name){
    if(selected_path_.isEmpty())return;auto s=signal_settings_.value(selected_path_).toObject();
    s.insert("alias",name.trimmed());signal_settings_.insert(selected_path_,s);refreshSelected();emit changed();
}
void SessionController::setRole(QString role){
    if(selected_path_.isEmpty())return;auto s=signal_settings_.value(selected_path_).toObject();
    s.insert("role",role.trimmed());signal_settings_.insert(selected_path_,s);refreshSelected();emit changed();
    const auto name=role.trimmed().toStdString();
    const auto& allowed=interaction::vocabulary();
    if(std::find(allowed.begin(),allowed.end(),name)!=allowed.end()){
        interaction::Policy policy;policy.selection=interaction::Selection::Manual;
        policy.candidates.push_back({selected_path_.toStdString(),1});
        if(interaction_.set_policy(name,std::move(policy)))
            status("Interaction role "+role+" now follows "+selected_path_);
    }
}
void SessionController::setNormalize(bool enabled){
    if(selected_path_.isEmpty())return;auto s=signal_settings_.value(selected_path_).toObject();
    s.insert("normalize",enabled);signal_settings_.insert(selected_path_,s);updateShaping();
}
void SessionController::setInvert(bool enabled){
    if(selected_path_.isEmpty())return;auto s=signal_settings_.value(selected_path_).toObject();
    s.insert("invert",enabled);signal_settings_.insert(selected_path_,s);updateShaping();
}
void SessionController::normalizeSignal(){
    const auto snap=runtime_.registry().find(selected_path_.toStdString());if(!snap)return;
    auto settings=signal_settings_.value(selected_path_).toObject();const auto known=routingRange(snap->descriptor);
    bool signed_value=settings.value("signed").toBool(known&&known->minimum<0);double peak=0;
    const auto history=selected_.value("history").toList();
    for(const auto& point:history)if(point.isValid()&&!point.isNull()&&std::isfinite(point.toDouble())){const double value=point.toDouble();if(!known&&!settings.contains("signed"))signed_value|=value<0;peak=std::max(peak,std::abs(value));}
    if(snap->sample.valid)if(auto value=scalar(snap->sample.value)){if(!known&&!settings.contains("signed"))signed_value|=*value<0;peak=std::max(peak,std::abs(*value));}
    // Binary/state/event controls retain their meaning. Continuous amplitudes
    // use a zero-centred observed peak, never an offset at rest.
    if(snap->descriptor.type!=SignalType::Continuous&&snap->descriptor.type!=SignalType::Integer)peak=known?std::max(std::abs(known->minimum),std::abs(known->maximum)):1.;
    if(peak<=1e-9)peak=known?std::max(std::abs(known->minimum),std::abs(known->maximum)):1.;
    peak=std::max(peak,1e-9);settings.insert("normalize",true);settings.insert("signed",signed_value);
    settings.insert("learned_range",QJsonObject{{"min",signed_value?-peak:0.},{"max",peak}});signal_settings_.insert(selected_path_,settings);
    updateShaping();status(QString("Normalized now: %1 … %2 → %3 … 1. Set range or Learn range to refine.").arg(signed_value?-peak:0.).arg(peak).arg(signed_value?-1:0));
}
void SessionController::setSmooth(double seconds){
    if(selected_path_.isEmpty()||!std::isfinite(seconds))return;auto s=signal_settings_.value(selected_path_).toObject();
    s.insert("smooth",std::clamp(seconds,0.,5.));signal_settings_.insert(selected_path_,s);updateShaping();
}
void SessionController::setGain(double value){if(selected_path_.isEmpty()||!std::isfinite(value))return;auto s=signal_settings_.value(selected_path_).toObject();s.insert("gain",std::clamp(value,0.,4.));signal_settings_.insert(selected_path_,s);updateShaping();}
void SessionController::setCurve(double value){if(selected_path_.isEmpty()||!std::isfinite(value))return;auto s=signal_settings_.value(selected_path_).toObject();s.insert("curve",std::clamp(value,.25,4.));signal_settings_.insert(selected_path_,s);updateShaping();}
void SessionController::setGate(bool enabled,double value){if(selected_path_.isEmpty()||!std::isfinite(value))return;auto s=signal_settings_.value(selected_path_).toObject();s.insert("gate",enabled);s.insert("gate_threshold",std::clamp(value,0.,1.));signal_settings_.insert(selected_path_,s);updateShaping();}
void SessionController::setSignedRange(bool enabled){if(selected_path_.isEmpty())return;auto s=signal_settings_.value(selected_path_).toObject();s.insert("signed",enabled);signal_settings_.insert(selected_path_,s);updateShaping();}
void SessionController::resetShaping(){if(selected_path_.isEmpty())return;if(auto it=auto_captures_.find(selected_path_);it!=auto_captures_.end()){runtime_.registry().end_peak_capture(it->second);auto_captures_.erase(it);refreshDemand();}auto s=signal_settings_.value(selected_path_).toObject();for(const auto* key:{"normalize","learned_range","signed","invert","smooth","gain","curve","gate","gate_threshold","highest_value"})s.remove(key);signal_settings_.insert(selected_path_,s);updateShaping();}
void SessionController::cancelAutoCaptures(){
    for(const auto& [path,id]:auto_captures_)runtime_.registry().end_peak_capture(id);
    auto_captures_.clear();
}
void SessionController::toggleAutoHighest(){
    const auto snap=runtime_.registry().find(selected_path_.toStdString());
    if(!snap){status("Select a numeric data channel first.");return;}
    if(auto it=auto_captures_.find(selected_path_);it!=auto_captures_.end()){
        const auto peak=runtime_.registry().end_peak_capture(it->second);auto_captures_.erase(it);refreshDemand();
        if(!peak||!peak->samples||peak->amplitude<=1e-12||peak->amplitude>1e12){
            refreshSelected();status("Auto stopped: no usable nonzero samples; previous range kept.");return;
        }
        auto settings=signal_settings_.value(selected_path_).toObject();const auto range=routingRange(snap->descriptor);
        const bool bipolar=(range&&range->minimum<0)||peak->minimum<0;
        const double highest=bipolar?peak->amplitude:peak->maximum;
        settings.insert("highest_value",highest);settings.insert("learned_range",QJsonObject{{"min",bipolar?-highest:0.},{"max",highest}});
        if(!settings.contains("signed"))settings.insert("signed",bipolar);
        settings.insert("normalize",true);signal_settings_.insert(selected_path_,settings);updateShaping();
        status(QString("Auto kept highest %1 · %2 samples · %3").arg(highest,0,'g',6).arg(peak->samples).arg(selected_path_));
    }else{
        if(!runtime_.registry().begin_peak_capture(snap->id)){status("Auto needs a continuous or integer data channel; events are not calibrated.");return;}
        auto_captures_.emplace(selected_path_,snap->id);refreshDemand();refreshSelected();
        status("Auto learning highest for "+selected_path_+". Perform, then click Auto again to keep the maximum.");
    }
}
bool SessionController::leapIrEnabled()const{
    for(auto* source:sources_)if(source->status().type=="leap_orion"){
        const auto config=source->configuration();const auto it=config.find("infrared");
        return it!=config.end()&&std::holds_alternative<bool>(it->second)&&std::get<bool>(it->second);
    }return false;
}
void SessionController::setLeapIrEnabled(bool enabled){
    for(auto* source:sources_)if(source->status().type=="leap_orion"){
        const bool running=source->status().running;auto config=source->configuration();config["infrared"]=enabled;
        source->stop();try{source->configure(config);if(running||enabled)source->start();}
        catch(const std::exception& error){if(running)source->start();status(QString::fromUtf8(error.what()));return;}
        for(const auto& id:{"leap_ir_a_analysis","leap_ir_b_analysis"})setSourceEnabled(id,enabled);
        status(enabled?"Leap IR A / B enabled. Select IR data or open an IR preview.":"Leap IR cameras disabled.");return;
    }status("Leap IR needs the optional Orion adapter / package.");
}
void SessionController::learnRange(){
    if(selected_path_.isEmpty()){status("Select a scalar signal first.");return;}
    const auto s=runtime_.registry().find(selected_path_.toStdString());
    if(!s||!scalar(s->sample.value)){status("Range learning needs a numeric or on/off signal.");return;}
    range_path_=selected_path_;range_min_=std::numeric_limits<double>::infinity();range_max_=-range_min_;
    range_until_=Clock::now()+3'000'000'000LL;status("Move the control through its full range for three seconds.");
}
void SessionController::calibrate(QString kind){
    if(kind=="camera"){
        perception_.learnBackground();calibration_.insert("camera",QJsonObject{{"learn_background",true},{"requested_ns",QString::number(Clock::now())}});
        status("Room learning started. Keep the space still while 20 frames are collected.");
    }else if(kind=="microphone"){
        selectSignal("/ih/v1/source/audio/microphone/rms");learnRange();status("Keep the room quiet for three seconds; the maximum observed RMS becomes the noise floor.");
    }else if(kind=="leap"){
        if(!selected_path_.contains("/leap/")){status("Select a Leap position signal, then move across your interaction area.");return;}
        learnRange();status("Move the selected Leap coordinate across your interaction area for three seconds.");
    }
}
std::vector<routing::Processor> SessionController::selectedProcessors(QString path)const{
    if(path.isEmpty())path=selected_path_;
    std::vector<routing::Processor> steps;const auto s=signal_settings_.value(path).toObject();
    const auto snap=runtime_.registry().find(path.toStdString());
    auto source_range=snap?routingRange(snap->descriptor):std::optional<Range>{};
    const double lower=s.value("signed").toBool(source_range&&source_range->minimum<0)?-1.:0.;
    if(path=="/ih/v1/source/audio/microphone/rms"){
        const auto floor=calibration_.value("microphone").toObject().value("noise_floor_rms").toDouble();
        if(floor>0)steps.push_back({routing::Operation::DeadZone,0,floor});
    }
    if(s.value("normalize").toBool(true)){
        auto r=s.value("learned_range").toObject();
        if(r.isEmpty())if(snap){
            if(source_range)r=rangeJson(source_range);
        }
        const double lo=r.value("min").toDouble(),hi=r.value("max").toDouble(1);
        if(hi>lo)steps.push_back({routing::Operation::Remap,lo,hi,lower,1});
    }
    steps.push_back({routing::Operation::Clamp,lower,1});
    const bool event=snap&&snap->descriptor.type==SignalType::Event;
    if(!event){const double gain=s.value("gain").toDouble(1),curve=s.value("curve").toDouble(1);
        if(gain!=1)steps.push_back({routing::Operation::Remap,0,1,0,gain});
        steps.push_back({routing::Operation::Clamp,lower,1});
        if(curve!=1)steps.push_back({routing::Operation::Curve,0,curve});}
    if(s.value("invert").toBool())steps.push_back({routing::Operation::Invert,lower,1});
    if(const double smooth=s.value("smooth").toDouble();smooth>0)steps.push_back({routing::Operation::Smooth,0,smooth});
    if(!event&&s.value("gate").toBool())steps.push_back({routing::Operation::DeadZone,0,s.value("gate_threshold").toDouble(.05)});
    steps.push_back({routing::Operation::Clamp,lower,1});return steps;
}
void SessionController::addOscRoute(QString host,int port,QString address){
    if(selected_path_.isEmpty()||port<1||port>65535){status("Select a signal and a valid OSC port.");return;}
    if(address.isEmpty())address=selected_path_;
    if(!address.startsWith('/')||address.contains(' ')){status("OSC address must start with / and contain no spaces.");return;}
    if(host.trimmed().isEmpty())host="127.0.0.1";
    std::shared_ptr<outputs::OscDestination> out;
    for(const auto& existing:osc_outputs_)if(existing->host()==host&&existing->port()==port){out=existing;break;}
    if(!out){out=std::make_shared<outputs::OscDestination>(host,quint16(port));osc_outputs_.push_back(out);}out->start();
    checkData(selected_path_,true);
    for(const auto& route:routing_.configs())if(route.source_path==selected_path_.toStdString()&&route.address==address.toStdString()&&route.destination==out){status("This OSC route already exists.");return;}
    const auto id=QString("creative_osc_%1").arg(Clock::now());
    if(!routing_.add({id.toStdString(),selected_path_.toStdString(),address.toStdString(),selectedProcessors(),out})){
        out->stop();status("Could not add OSC route.");return;}
    refreshDemand();status("Routing "+selected_path_+" to OSC "+host+":"+QString::number(port)+address);
}
void SessionController::addCheckedOscRoutes(QString host,int port){const auto previous=selected_path_;for(const auto& path:checkedPaths()){selected_path_=path;addOscRoute(host,port,{});}selected_path_=previous;refreshSelected();status(QString("%1 selected data routed to OSC %2:%3").arg(checkedPaths().size()).arg(host).arg(port));}
void SessionController::addMidiRoute(QString port,int channel,int cc){
#ifdef _WIN32
    if(selected_path_.isEmpty()||channel<1||channel>16||cc<0||cc>127){status("Select a signal, MIDI channel 1–16 and CC 0–127.");return;}
    const auto id=QString("creative_midi_%1").arg(Clock::now());
    checkData(selected_path_,true);
    auto out=std::make_shared<outputs::MidiDestination>(port.toStdString());
    if(!out->set_target(id.toStdString(),{outputs::MidiOutputKind::ControlChange,channel-1,cc,100,100})){
        status("Invalid MIDI output mapping.");return;}
    out->start();if(!routing_.add({id.toStdString(),selected_path_.toStdString(),"",selectedProcessors(),out})){
        out->stop();status("Could not add MIDI route.");return;}
    midi_outputs_.push_back(out);refreshDemand();status("Routing "+selected_path_+" to MIDI CC "+QString::number(cc));
#else
    Q_UNUSED(port);Q_UNUSED(channel);Q_UNUSED(cc);status("MIDI output is available on Windows builds.");
#endif
}
void SessionController::removeRoute(QString id){
    if(routing_.remove(id.toStdString())){pruneOutputs();refreshDemand();status("Route removed: "+id);}
}
void SessionController::pruneOutputs(){
    const auto active=routing_.configs();
    auto used=[&](const auto& output){return std::any_of(active.begin(),active.end(),[&](const auto& r){return r.destination==output;});};
    std::erase_if(osc_outputs_,[&](const auto& output){if(used(output))return false;output->stop();return true;});
#ifdef _WIN32
    std::erase_if(midi_outputs_,[&](const auto& output){if(used(output))return false;output->stop();return true;});
#endif
}
QJsonObject SessionController::projectObject()const{
    QJsonArray sources;for(const auto* source:sources_){const auto s=source->status();
        sources.append(QJsonObject{{"id",QString::fromStdString(s.id)},{"type",QString::fromStdString(s.type)},
            {"running",s.running},{"configuration",configJson(source->configuration())}});
    }
    QJsonObject policies;for(const auto& [name,policy]:interaction_.policies()){
        QJsonArray candidates;for(const auto& c:policy.candidates)candidates.append(QJsonObject{{"path",QString::fromStdString(c.path)},{"weight",c.weight}});
        policies.insert(QString::fromStdString(name),QJsonObject{{"selection",int(policy.selection)},
            {"maximum_age_ns",QString::number(policy.maximum_age_ns)},{"candidates",candidates}});
    }
    QJsonArray routes;for(const auto& route:routing_.configs()){
        QJsonArray processors;for(const auto& p:route.processors)processors.append(processorJson(p));
        QJsonObject output;
        if(auto osc=std::dynamic_pointer_cast<outputs::OscDestination>(route.destination))
            output={{"kind","osc"},{"host",osc->host()},{"port",osc->port()}};
#ifdef _WIN32
        else if(auto midi=std::dynamic_pointer_cast<outputs::MidiDestination>(route.destination)){
            const auto target=midi->target(route.id);if(!target)continue;
            output={{"kind","midi"},{"port_name",QString::fromStdString(midi->port_name())},
                {"message",int(target->kind)},{"channel",target->channel},{"number",target->number},
                {"velocity",target->velocity},{"note_ms",target->note_ms}};
        }
#endif
        else continue;
        routes.append(QJsonObject{{"id",QString::fromStdString(route.id)},{"source",QString::fromStdString(route.source_path)},
            {"address",QString::fromStdString(route.address)},{"enabled",route.enabled},
            {"processors",processors},{"output",output}});
    }
    QJsonObject perception{{"profile",perception_.profile()},{"face",perception_.faceEnabled()},
        {"detailed_data",perception_.detailedData()},{"follow_input",perception_.followInput()},
        {"flow",perception_.flowEnabled()},{"grid_columns",perception_.gridColumns()},
        {"grid_rows",perception_.gridRows()},{"threshold",perception_.threshold()},
        {"persistence_seconds",perception_.persistenceSeconds()},{"image_flips",QJsonObject::fromVariantMap(perception_.imageFlips())}};
    QJsonObject calibration=calibration_;
    if(const auto background=perception_.exportBackground();!background.isEmpty()){
        auto camera=calibration.value("camera").toObject();
        camera.insert("background_zlib_base64",QString::fromLatin1(background.toBase64()));
        calibration.insert("camera",camera);
    }
    return {{"format","input-hub-project"},{"version",1},{"sources",sources},
        {"signal_settings",signal_settings_},{"calibration",calibration},
        {"interaction_policies",policies},{"routes",routes},
        {"perception",perception},{"ui",ui_state_}};
}
bool SessionController::saveProject(QString path){
    path=localPath(path);if(path.isEmpty()){status("Choose a project path.");return false;}
    if(!path.endsWith(".ihub",Qt::CaseInsensitive))path+=".ihub";
    QSaveFile file(path);if(!file.open(QIODevice::WriteOnly)){
        status("Cannot save project: "+file.errorString());return false;}
    const auto data=QJsonDocument(projectObject()).toJson(QJsonDocument::Indented);
    if(file.write(data)!=data.size()){status("Project write failed: "+file.errorString());return false;}
    if(!file.commit()){status("Project commit failed: "+file.errorString());return false;}
    project_path_=path;status("Project saved: "+path);return true;
}
bool SessionController::applyProject(const QJsonObject& root){
    QString validation_error;
    if(!validateProject(root,validation_error)){status(validation_error);return false;}
    const auto saved_camera=root.value("calibration").toObject().value("camera").toObject();
    if(saved_camera.contains("background_zlib_base64")&&!perception_.importBackground(
        QByteArray::fromBase64(saved_camera.value("background_zlib_base64").toString().toLatin1()),true))return false;
    // Parse and validate every route before replacing the running configuration.
    std::vector<routing::RouteConfig> incoming;
    std::vector<std::shared_ptr<outputs::OscDestination>> osc_new;
#ifdef _WIN32
    std::vector<std::shared_ptr<outputs::MidiDestination>> midi_new;
#endif
    struct IncomingSource {Source* source;SourceConfig config;bool running;};
    std::vector<IncomingSource> incoming_sources;
    for(auto* source:sources_)incoming_sources.push_back({source,source->configuration(),false});
    for(const auto& v:root.value("sources").toArray()){
        const auto x=v.toObject();auto config=jsonConfig(x.value("configuration").toObject());
        if(!config)return false;
        for(auto& item:incoming_sources)if(QString::fromStdString(item.source->status().id)==x.value("id").toString()){
            if(QString::fromStdString(item.source->status().type)!=x.value("type").toString())return false;
            item.config=*config;item.running=x.value("running").toBool();
        }
    }
    std::set<std::string> route_ids;
    for(const auto& v:root.value("routes").toArray()){
        const auto x=v.toObject();routing::RouteConfig r;
        r.id=x.value("id").toString().toStdString();r.source_path=x.value("source").toString().toStdString();
        r.address=x.value("address").toString().toStdString();r.enabled=x.value("enabled").toBool(true);
        if(r.id.empty()||!route_ids.insert(r.id).second||!r.source_path.starts_with("/ih/v1/"))return false;
        for(const auto& p:x.value("processors").toArray()){
            const auto o=p.toObject();const int kind=o.value("op").toInt(-1);
            if(kind<0||kind>int(routing::Operation::WeightedMix))return false;
            r.processors.push_back(jsonProcessor(o));
        }
        const auto output=x.value("output").toObject();const auto kind=output.value("kind").toString();
        if(kind=="osc"){
            const int port=output.value("port").toInt();if(port<1||port>65535)return false;
            std::shared_ptr<outputs::OscDestination> d;for(const auto& existing:osc_new)if(existing->host()==output.value("host").toString()&&existing->port()==port){d=existing;break;}
            if(!d){d=std::make_shared<outputs::OscDestination>(output.value("host").toString(),quint16(port));osc_new.push_back(d);}r.destination=d;
        }
#ifdef _WIN32
        else if(kind=="midi"){
            auto d=std::make_shared<outputs::MidiDestination>(output.value("port_name").toString().toStdString());
            outputs::MidiTarget t;t.kind=static_cast<outputs::MidiOutputKind>(output.value("message").toInt());
            t.channel=output.value("channel").toInt();t.number=output.value("number").toInt();
            t.velocity=output.value("velocity").toInt(100);t.note_ms=output.value("note_ms").toInt(100);
            if(!d->set_target(r.id,t))return false;r.destination=d;midi_new.push_back(d);
        }
#endif
        else return false;
        incoming.push_back(std::move(r));
    }
    // Configuration changes are applied before committing routes/policies. Roll back
    // source settings if an adapter rejects its configuration.
    std::vector<IncomingSource> previous;
    for(auto* source:sources_)previous.push_back({source,source->configuration(),source->status().running});
    auto apply_sources=[](const auto& list){
        for(const auto& item:list){
            if(item.source->configuration()!=item.config){
                if(item.source->status().running)item.source->stop();
                item.source->configure(item.config);
            }
            if(item.running&&!item.source->status().running)item.source->start();
            else if(!item.running&&item.source->status().running)item.source->stop();
        }
    };
    stopRecordedReplay();
    try{apply_sources(incoming_sources);}catch(const std::exception&){
        try{apply_sources(previous);}catch(const std::exception&){status("Source configuration rollback failed; inspect source health.");}
        return false;
    }
    cancelAutoCaptures();
    routing_.clear();
    for(auto& o:osc_new){o->start();osc_outputs_.push_back(o);}
#ifdef _WIN32
    for(auto& o:midi_new){o->start();midi_outputs_.push_back(o);}
#endif
    for(auto& r:incoming)if(!routing_.add(std::move(r)))return false;
    pruneOutputs();
    const auto policies=root.value("interaction_policies").toObject();
    for(auto it=policies.begin();it!=policies.end();++it){
        const auto x=it.value().toObject();interaction::Policy p;
        p.selection=static_cast<interaction::Selection>(x.value("selection").toInt());
        p.maximum_age_ns=x.value("maximum_age_ns").toString().toLongLong();
        for(const auto& v:x.value("candidates").toArray()){
            const auto c=v.toObject();p.candidates.push_back({c.value("path").toString().toStdString(),c.value("weight").toDouble(1)});
        }
        interaction_.set_policy(it.key().toStdString(),std::move(p));
    }
    signal_settings_=root.value("signal_settings").toObject();calibration_=root.value("calibration").toObject();
    ui_state_=root.value("ui").toObject();selected_path_=ui_state_.value("selected_signal").toString();
    auto retained=checkedPaths();for(const auto& route:routing_.configs())if(route.enabled&&!retained.contains(QString::fromStdString(route.source_path)))retained.append(QString::fromStdString(route.source_path));
    ui_state_.insert("enabled_data",QJsonArray::fromStringList(retained));
    source_filter_=ui_state_.value("source_filter").toString();
    advanced_=ui_state_.value("advanced_details").toBool();
    const auto perception=root.value("perception").toObject();
    perception_.setProfile(perception.value("profile").toInt(1));
    perception_.setDetailedData(perception.value("detailed_data").toBool(true));
    perception_.setFollowInput(perception.value("follow_input").toBool(true));
    perception_.setFaceEnabled(perception.value("face").toBool());perception_.setFlowEnabled(perception.value("flow").toBool());
    perception_.setGrid(perception.value("grid_columns").toInt(4),perception.value("grid_rows").toInt(4));
    perception_.setThreshold(perception.value("threshold").toDouble(.08));
    perception_.setPersistenceSeconds(perception.value("persistence_seconds").toDouble(.7));
    const auto flips=perception.value("image_flips").toObject();
    for(const auto& input:{"camera","leap_ir_a","leap_ir_b"}){const auto flags=flips.value(input).toObject();perception_.setImageFlip(input,flags.value("horizontal").toBool(),flags.value("vertical").toBool());}
    const auto camera=calibration_.value("camera").toObject();
    if(camera.contains("background_zlib_base64")){
        if(!perception_.importBackground(QByteArray::fromBase64(camera.value("background_zlib_base64").toString().toLatin1())))return false;
    }else if(camera.value("learn_background").toBool())perception_.learnBackground();
    video_transport_=false;for(auto* source:sources_)if(auto* video=dynamic_cast<VideoSource*>(source)){
        const auto config=video->configuration();if(auto p=config.find("file_path");p!=config.end())if(auto name=std::get_if<std::string>(&p->second);name&&!name->empty())video_transport_=!QImageReader(QString::fromStdString(*name)).canRead();}
    shaping_previews_.clear();routing_.set_output_policy(true,outputHz());refreshDemand();refreshSelected();emit previewsChanged();return true;
}
bool SessionController::loadProject(QString path){
    path=localPath(path);QFile file(path);if(!file.open(QIODevice::ReadOnly)){status("Cannot open project: "+file.errorString());return false;}
    if(file.size()>16*1024*1024){status("Project exceeds the 16 MiB size limit.");return false;}
    QJsonParseError e;const auto doc=QJsonDocument::fromJson(file.readAll(),&e);
    if(e.error!=QJsonParseError::NoError||!doc.isObject()||!applyProject(doc.object())){
        status("Invalid or unsupported .ihub project.");return false;}
    project_path_=path;status("Project opened: "+path);return true;
}
void SessionController::startRecording(QString path){
    if(recording_)stopRecording();stopRecordedReplay();
    path=localPath(path);if(path.isEmpty()){status("Choose a recording path.");return;}
    if(!path.endsWith(".ihrec",Qt::CaseInsensitive))path+=".ihrec";
    QFile probe(path);if(!probe.open(QIODevice::WriteOnly|QIODevice::Truncate)){
        status("Cannot record: "+probe.errorString());return;}
    probe.close();tap_=std::make_unique<RecordingTap>();
    auto* tap=tap_.get();auto* registry=&runtime_.registry();
    record_failed_=false;
    record_worker_=std::jthread([this,path,tap,registry](std::stop_token stop){
        QFile file(path);if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate)){record_failed_=true;return;}
        auto write=[&](QJsonObject x){const auto bytes=QJsonDocument(x).toJson(QJsonDocument::Compact)+"\n";
            if(file.write(bytes)!=bytes.size())record_failed_=true;};
        write({{"kind","input-hub-recording"},{"version",1},{"clock","monotonic-nanoseconds-relative"}});
        std::map<SignalId,std::string> names;RecordedUpdate update;
        while(true){
            if(!tap->queue.try_pop(update)){
                if(stop.stop_requested())break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));continue;
            }
            auto it=names.find(update.signal);
            if(it==names.end()){
                const auto found=registry->find(update.signal);
                if(!found)continue;
                it=names.emplace(update.signal,found->descriptor.path).first;
                write({{"kind","signal"},{"descriptor",descriptorJson(found->descriptor)}});
            }
            write({{"kind","sample"},{"path",QString::fromStdString(it->second)},{"sample",sampleJson(update.sample)}});
        }
        write({{"kind","end"},{"dropped",QString::number(tap->dropped.load())}});
        if(!file.flush())record_failed_=true;file.close();
    });
    registry->set_recording_tap(tap);recording_=true;
    status("Recording every accepted signal and event to "+path);
}
void SessionController::stopRecording(){
    if(!recording_)return;
    runtime_.registry().set_recording_tap(nullptr);
    if(record_worker_.joinable()){record_worker_.request_stop();record_worker_.join();}
    const auto lost=tap_?tap_->dropped.load():0;tap_.reset();recording_=false;
    status(record_failed_?"Recording failed while writing. The file may be incomplete.":QString("Recording saved. Capture queue drops: %1").arg(lost));
}
bool SessionController::loadRecording(QString path){
    stopRecording();stopReplay();stopRecordedReplay();path=localPath(path);QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){status("Cannot open recording: "+file.errorString());return false;}
    if(file.size()>256*1024*1024){status("Recording exceeds the 256 MiB replay limit.");return false;}
    std::map<std::string,SignalDescriptor> descriptors;std::map<std::string,SignalId> checked_ids;
    Registry checked;std::vector<ReplayItem> items;
    bool header=false,ended=false,recovered=false;std::uint64_t dropped=0;
    while(!file.atEnd()){
        const auto line=file.readLine(1024*1024+1);
        if(line.size()>1024*1024){status("Recording line exceeds 1 MiB.");return false;}
        QJsonParseError e;const auto doc=QJsonDocument::fromJson(line,&e);
        if(e.error!=QJsonParseError::NoError||!doc.isObject()){
            if(file.atEnd()&&!line.endsWith('\n')&&header&&!items.empty()){recovered=true;break;}
            status("Invalid recording line.");return false;
        }
        const auto x=doc.object();const auto kind=x.value("kind").toString();
        if(ended){status("Data after recording end marker.");return false;}
        if(kind=="input-hub-recording"){
            if(header||x.value("version").toInt()!=1){status("Unsupported recording header/version.");return false;}header=true;
        }else if(!header){status("Recording header is missing.");return false;}
        else if(kind=="signal"){
            auto d=jsonDescriptor(x.value("descriptor").toObject());
            try{checked_ids[d.path]=checked.register_signal(d);}catch(const std::exception&){status("Invalid recording descriptor.");return false;}
            if(auto current=runtime_.registry().find(d.path);current&&(current->descriptor.type!=d.type||current->descriptor.source_id!=d.source_id||current->descriptor.level!=d.level)){
                status("Recording descriptor conflicts with the current session.");return false;
            }
            descriptors[d.path]=std::move(d);
        }else if(kind=="sample"){
            auto sample=jsonSample(x.value("sample").toObject());const auto name=x.value("path").toString().toStdString();
            if(!sample||!descriptors.contains(name)){status("Recording contains an unknown or invalid sample.");return false;}
            auto probe=*sample;probe.timestamp=0;
            if(!checked.publish(checked_ids.at(name),probe)){status("Invalid recording sample type/value.");return false;}
            // Interaction is recomputed using the current mapping policy during replay.
            if(descriptors.at(name).level==DataLevel::Interaction)continue;
            if(items.size()>=1'000'000){status("Recording exceeds the 1,000,000-sample replay limit.");return false;}
            items.push_back({name,*sample,sample->timestamp});
        }else if(kind=="end"){
            bool ok=false;dropped=x.value("dropped").toString().toULongLong(&ok);
            if(!ok){status("Invalid recording drop count.");return false;}ended=true;
        }else{status("Unknown recording entry.");return false;}
    }
    if(!header||items.empty()){status("Recording has no playable signals.");return false;}
    std::map<std::string,SignalId> ids;
    for(const auto& [path,descriptor]:descriptors){
        if(descriptor.level==DataLevel::Interaction)continue;
        if(auto current=runtime_.registry().find(path))ids[path]=current->id;
        else try{ids[path]=runtime_.registry().register_signal(descriptor);}
            catch(const std::exception&){status("Recording exceeds registry capacity.");return false;}
    }
    std::stable_sort(items.begin(),items.end(),[](const auto& a,const auto& b){return a.recorded_time<b.recorded_time;});
    video_transport_=false;replay_ids_=std::move(ids);replay_=std::move(items);replay_index_=0;position_s_=0;
    replay_states_.clear();seek_states_.clear();seek_state_index_=0;
    for(std::size_t i=0;i<replay_.size();++i)if(descriptors.at(replay_[i].path).type!=SignalType::Event)replay_states_[replay_[i].path].push_back(i);
    duration_s_=double(replay_.back().recorded_time-replay_.front().recorded_time)/1e9;
    status(QString("Recording loaded: %1 samples, %2 seconds, %3 capture drops.%4")
        .arg(replay_.size()).arg(duration_s_,0,'f',1).arg(dropped)
        .arg(!ended||recovered?" Recovered complete entries from an interrupted recording; final loss is unknown.":""));return true;
}
void SessionController::stopLiveSources(){
    for(auto it=sources_.rbegin();it!=sources_.rend();++it)if((*it)->status().running)(*it)->stop();
}
void SessionController::play(){
    if(auto* video=transportVideo()){if(!video->status().running)video->start();video->playFile();status("Playing video input.");return;}
    if(replay_.empty()){status("Load an .ihrec recording first.");return;}
    if(playing_){paused_=false;seek(position_s_);return;}
    if(recording_)stopRecording();
    if(replay_worker_.joinable())replay_worker_.join();
    stopLiveSources();runtime_.synchronize();
    demo_=false;playing_=true;paused_=false;replay_channel_->connected=true;
    refreshDemand();
    seek(position_s_>=duration_s_?0:position_s_.load());
    replay_worker_=std::jthread([this](std::stop_token stop){
        while(!stop.stop_requested()&&playing_){replayTick();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    });
    status("Playing through the live signal paths. Hardware sources are stopped in software.");
}
void SessionController::pause(){
    if(auto* video=transportVideo()){if(video->playback().paused)video->playFile();else video->pauseFile();emit changed();return;}
    if(!playing_)return;
    std::lock_guard lock(replay_mutex_);
    if(paused_){paused_=false;replay_epoch_=Clock::now();replay_offset_=replay_.front().recorded_time+Timestamp(position_s_*1e9);}
    else paused_=true;
    emit changed();
}
void SessionController::stopReplay(){
    if(auto* video=transportVideo()){video->stopFile();status("Video stopped at the beginning. Play to restart.");return;}
    stopRecordedReplay();
}
void SessionController::stopRecordedReplay(){
    const bool active=playing_.exchange(false);
    if(replay_worker_.joinable()){replay_worker_.request_stop();replay_worker_.join();}
    paused_=false;replay_channel_->connected=false;
    seek_states_.clear();seek_state_index_=0;
    position_s_=0;replay_index_=0;
    if(!active)return;
    runtime_.synchronize();
    std::set<std::string> sources;
    for(const auto& [path,id]:replay_ids_)if(auto s=runtime_.registry().find(id))sources.insert(s->descriptor.source_id);
    for(const auto& source:sources)runtime_.registry().invalidate_source(source);
    refreshDemand();
    status("Replay stopped. Sources can be started individually from SOURCES.");
}
void SessionController::seek(double seconds){
    if(auto* video=transportVideo()){video->seekFile(seconds);emit changed();return;}
    if(replay_.empty()||!std::isfinite(seconds))return;
    {std::lock_guard lock(replay_mutex_);
    position_s_=std::clamp(seconds,0.,duration_s_);
    replay_offset_=replay_.front().recorded_time+Timestamp(position_s_*1e9);
    replay_epoch_=Clock::now();
    replay_index_=std::lower_bound(replay_.begin(),replay_.end(),replay_offset_,
        [](const ReplayItem& item,Timestamp t){return item.recorded_time<t;})-replay_.begin();
    if(playing_&&paused_){
        seek_states_.clear();seek_state_index_=0;
        for(const auto& [path,indices]:replay_states_){const auto found=std::upper_bound(indices.begin(),indices.end(),replay_offset_,[&](Timestamp t,std::size_t i){return t<replay_[i].recorded_time;});
            if(found==indices.begin())continue;auto sample=replay_[*std::prev(found)].sample;sample.timestamp=replay_epoch_;seek_states_.push_back({replay_ids_.at(path),sample});}
    }}
    emit changed();
}
void SessionController::setSpeed(double speed){
    if(!std::isfinite(speed)||speed<.25||speed>4)return;
    if(auto* video=transportVideo()){video->setFileSpeed(speed);emit changed();return;}
    {std::lock_guard lock(replay_mutex_);const auto now=Clock::now();
    if(playing_&&!paused_&&!replay_.empty())position_s_=std::clamp(double(replay_offset_+Timestamp((now-replay_epoch_)*speed_)-replay_.front().recorded_time)/1e9,0.,duration_s_);
    if(!replay_.empty())replay_offset_=replay_.front().recorded_time+Timestamp(position_s_*1e9);
    replay_epoch_=now;speed_=speed;}emit changed();
}
void SessionController::setLoop(bool enabled){if(auto* video=transportVideo())video->setFileLoop(enabled);else loop_=enabled;emit changed();}
void SessionController::replayTick(){
    std::lock_guard lock(replay_mutex_);
    if(!playing_||replay_.empty())return;
    unsigned restore_budget=256;
    while(restore_budget--&&seek_state_index_<seek_states_.size()){
        const auto& item=seek_states_[seek_state_index_];if(!replay_channel_->publish(item.signal,item.sample))return;++seek_state_index_;}
    if(seek_state_index_<seek_states_.size()||paused_)return;
    const auto elapsed=Clock::now()-replay_epoch_;
    const auto due=replay_offset_+Timestamp(elapsed*speed_);
    position_s_=std::clamp(double(due-replay_.front().recorded_time)/1e9,0.,duration_s_);
    unsigned budget=256;
    while(budget--&&replay_index_<replay_.size()&&replay_[replay_index_].recorded_time<=due){
        const auto& item=replay_[replay_index_];auto sample=item.sample;
        sample.timestamp=replay_epoch_+Timestamp(double(item.recorded_time-replay_offset_)/speed_);
        sample.timestamp=std::min(sample.timestamp,Clock::now());
        if(!replay_channel_->publish(replay_ids_.at(item.path),sample))break;
        ++replay_index_;
    }
    if(replay_index_>=replay_.size()){
        if(loop_){position_s_=0;replay_index_=0;replay_offset_=replay_.front().recorded_time;replay_epoch_=Clock::now();}
        else{
            playing_=false;replay_channel_->connected=false;runtime_.synchronize();
            std::set<std::string> sources;
            for(const auto& [path,id]:replay_ids_)if(auto s=runtime_.registry().find(id))sources.insert(s->descriptor.source_id);
            for(const auto& source:sources)runtime_.registry().invalidate_source(source);
        }
    }
}
void SessionController::startDemo(){
    setSelective(false);
    stopRecordedReplay();if(recording_)stopRecording();
    for(auto* source:sources_){const auto s=source->status();
        if(s.type=="synthetic"){if(!s.running)source->start();}
        else if(s.running)source->stop();
    }
    video_transport_=false;demo_=true;setSourceFilter("a");selectSignal("/ih/v1/source/synthetic/a/sine");
    const auto routes=routing_.configs();
    if(std::none_of(routes.begin(),routes.end(),[](const auto& r){return r.id=="synthetic_demo_osc";})){
        auto output=std::make_shared<outputs::OscDestination>("127.0.0.1",9010);
        output->start();
        routing_.add({"synthetic_demo_osc","/ih/v1/source/synthetic/a/sine",
            "/ih/v1/source/synthetic/a/sine",{},output});
        osc_outputs_.push_back(output);
    }
    status("Hardware-free demo: the synthetic signal is moving. Select it and add an OSC route.");
}
void SessionController::tick(){

    const auto now=Clock::now();
    if(!perf_time_||now-perf_time_>500'000'000){
        const auto seconds=platform::RuntimeSupport::cpuSeconds();std::uint64_t sent=0;
        for(const auto& out:osc_outputs_)sent+=out->status().sent;
        if(perf_time_){const auto dt=double(now-perf_time_)/1e9;
            cpu_=std::max(0.,(seconds-perf_cpu_seconds_)/dt*100);
            osc_send_hz_=double(sent>=perf_osc_sent_?sent-perf_osc_sent_:0)/dt;
        }
        perf_time_=now;perf_cpu_seconds_=seconds;perf_osc_sent_=sent;
    }
    if(!learn_kind_.isEmpty()){
        for(const auto& s:runtime_.registry().snapshot()){
            const auto& path=s.descriptor.path;
            const bool match=learn_kind_=="osc"?path.starts_with("/ih/v1/source/osc/")||path.starts_with("/ih/v1/event/osc/"):
                path.starts_with("/ih/v1/source/midi/")||path.starts_with("/ih/v1/event/midi/");
            if(match&&s.sample.valid&&s.updates>learned_updates_[path]){
                learn_kind_.clear();checkData(QString::fromStdString(path),true);selectSignal(QString::fromStdString(path));
                status("Learned "+selected_path_+". Set its range and route it.");break;
            }
        }
    }
    if(range_until_){
        if(const auto s=runtime_.registry().find(range_path_.toStdString());s&&s->sample.valid)
            if(const auto value=scalar(s->sample.value)){
                range_min_=std::min(range_min_,*value);range_max_=std::max(range_max_,*value);
            }
        if(Clock::now()>=range_until_){
            if(range_max_>range_min_){
                auto settings=signal_settings_.value(range_path_).toObject();
                settings.insert("learned_range",QJsonObject{{"min",range_min_},{"max",range_max_}});
                settings.insert("normalize",true);if(range_min_<0&&!settings.contains("signed"))settings.insert("signed",true);
                signal_settings_.insert(range_path_,settings);
                shaping_previews_.erase(range_path_);
                routing_.set_processors(range_path_.toStdString(),selectedProcessors(range_path_));
                if(range_path_=="/ih/v1/source/audio/microphone/rms")
                    calibration_.insert("microphone",QJsonObject{{"noise_floor_rms",range_max_}});
                else if(range_path_.contains("/leap/"))
                    calibration_.insert("leap",QJsonObject{{"path",range_path_},{"minimum",range_min_},{"maximum",range_max_}});
                status(QString("Learned range %1 … %2 for %3").arg(range_min_).arg(range_max_).arg(range_path_));
            }else status("No changing valid samples were seen; try learning again.");
            range_until_=0;range_path_.clear();
        }
    }
    const auto batch=runtime_.registry().events_since(event_cursor_);event_cursor_=batch.latest_sequence;
    for(const auto& event:batch.events){
        const auto s=runtime_.registry().find(event.signal);
        if(!s)continue;
        activity_.prepend(QVariantMap{{"name",QString::fromStdString(s->descriptor.name).toUpper()},
            {"source",QString::fromStdString(s->descriptor.source_id)},
            {"time",double(event.original.timestamp)/1e9}});
        while(activity_.size()>8)activity_.removeLast();
    }
    refreshSelected();emit changed();
}
}
