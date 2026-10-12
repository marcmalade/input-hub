#include "inputhub/ui/diagnostics.hpp"
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQmlContext>
#include <QQmlComponent>
#include <QQuickWindow>
#include <QQuickItem>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace inputhub;
void require(bool v,const char* message){if(!v)throw std::runtime_error(message);}
void settle(int steps=8){for(int i=0;i<steps;++i){QCoreApplication::processEvents();std::this_thread::sleep_for(std::chrono::milliseconds(2));}}
class FixtureSource final:public Source {
public:
    FixtureSource(std::string id,std::string type){state_.id=std::move(id);state_.type=std::move(type);}
    void configure(SourceConfig)override{}void start()override{state_.running=true;}void stop()override{state_.running=false;}
    void reconnect()override{start();}SourceStatus status()const override{return state_;}
private:SourceStatus state_;
};
class FixtureDestination final:public routing::Destination {
public:bool enqueue(const routing::RoutePacket&)override{return true;}
    routing::DestinationStatus status()const override{return {true,"ready"};}
};
int main(int argc,char** argv){QGuiApplication app(argc,argv);try{
    LiveRows rows("id");int resets=0;
    QObject::connect(&rows,&QAbstractItemModel::modelReset,[&]{++resets;});
    QVariantList values;for(int i=0;i<120;++i)values.append(QVariantMap{{"id",QString::number(i)},{"value",i}});
    rows.updateRows(values);
    QQmlEngine qml;qml.rootContext()->setContextProperty("liveRows",&rows);
    QQmlComponent component(&qml);component.setData(R"(
        import QtQuick
        ListView { width: 240; height: 160; model: liveRows
            delegate: Rectangle { required property var modelData; width: 240; height: 40; property int observedValue: modelData.value }
        })",QUrl());
    std::unique_ptr<QObject> object(component.create());
    if(!object)std::cerr<<component.errors().value(0).toString().toStdString()<<'\n';
    require(bool(object),"list creation");
    QQuickWindow window;auto* item=qobject_cast<QQuickItem*>(object.get());item->setParentItem(window.contentItem());window.resize(240,160);window.show();settle();
    object->setProperty("contentY",1600.);settle();
    auto* delegate=object->property("currentItem").value<QObject*>();require(delegate,"current delegate missing");
    const auto position=object->property("contentY").toDouble();require(position>1000,"scroll setup");
    for(int tick=0;tick<60;++tick){for(auto& value:values){auto row=value.toMap();row["value"]=tick;value=row;}rows.updateRows(values);settle(2);}
    require(object->property("contentY").toDouble()==position,"live updates reset scroll");
    require(object->property("currentItem").value<QObject*>()==delegate,"live updates recreated delegate");
    require(delegate->property("observedValue").toInt()==59,"delegate did not receive live data");
    values.append(QVariantMap{{"id","new"},{"value",121}});rows.updateRows(values);settle();
    require(object->property("contentY").toDouble()==position,"signal discovery reset scroll");
    auto reordered=values;reordered.move(20,0);rows.updateRows(reordered);require(rows.data(rows.index(0),Qt::UserRole).toMap().value("id")=="20","keyed reorder");
    rows.updateRows(values.mid(0,10));require(rows.rowCount()==10&&resets==0,"filter used model reset");
    Engine engine;SyntheticSource first(engine.registry(),engine.create_channel("a"));SyntheticSource second(engine.registry(),engine.create_channel("b"));
    Diagnostics diagnostics(engine,{&first,&second});diagnostics.setFilter("");
    require(diagnostics.sourceModel()->rowCount()==2,"sources missing");
    auto source=diagnostics.sourceModel()->data(diagnostics.sourceModel()->index(0,0),Qt::UserRole).toMap();
    require(source.value("label").toString()=="Test generator / a"&&source.value("sourceIndex")==0,"source label/index");
    diagnostics.setViewFilter("b","sine");require(diagnostics.signalModel()->rowCount()==1,"source/search filter");
    require(diagnostics.signalRows().size()==18,"view filter destroyed inspector data");
    FixtureSource gamepad("gamepad","gamepad"),leap("orion","leap_orion"),osc("udp","osc"),midi("midi","midi"),
        camera("camera","video"),video("video_analysis","perception"),audio("microphone","audio");
    Diagnostics ordered(engine,{&gamepad,&leap,&osc,&midi,&camera,&video,&audio});
    const QStringList expected{"microphone","video_analysis","camera","midi","udp","orion","gamepad"};
    for(int i=0;i<expected.size();++i)require(ordered.sources()[i].toMap().value("id")==expected[i],"requested input order");
    ordered.toggleSource(ordered.sources()[0].toMap().value("sourceIndex").toInt());
    require(audio.status().running&&!gamepad.status().running,"sorted toggle started wrong source");
    ordered.setSourcesFolded(true);require(ordered.sourceModel()->rowCount()==1,"fold did not keep enabled sources");
    require(ordered.sources().size()==7,"fold destroyed full source catalogue");
    audio.stop();ordered.setSourcesFolded(true);require(ordered.sourceModel()->rowCount()==0,"disabled source remains in folded list");
    ordered.setSourcesFolded(false);require(ordered.sourceModel()->rowCount()==7,"unfold did not restore sources");
    routing::Engine routing(engine.registry());routing.set_hold_last(true);
    auto destination=std::make_shared<FixtureDestination>();
    const std::string path="/ih/v1/source/synthetic/a/sine";
    const auto sample=engine.registry().find(path);require(bool(sample),"plot fixture missing");
    engine.registry().publish(sample->id,{.4,.4,Clock::now(),true,1});
    require(routing.add({"plateau",path,"/out",{},destination}),"plot route setup");routing.start();
    for(int i=0;i<100&&!routing.monitors().front().output;++i)std::this_thread::sleep_for(std::chrono::milliseconds(2));
    routing.stop();Diagnostics output_monitor(engine,{},&routing);output_monitor.setFilter("");
    require(output_monitor.routeRows().front().toMap().value("hasOutput").toBool(),"plot has no delivered value");
    routing.clear();require(routing.add({"plateau",path,"/out",{},destination}),"plot route reload");
    output_monitor.setFilter("");auto reloaded=output_monitor.routeRows().front().toMap();
    require(!reloaded.value("hasOutput").toBool(),"plot invented a new delivery");
    require(std::abs(reloaded.value("history").toList().last().toDouble()-.4)<1e-8,"route reload broke plotted plateau");
    require(routing.add({"new_route",path,"/other",{},destination}),"fresh plot route setup");output_monitor.setFilter("");
    require(!output_monitor.routeRows().last().toMap().value("history").toList().last().isValid(),"fresh plot invented zero");
    output_monitor.setSelectedData({QString::fromStdString(path)},true);require(output_monitor.signalModel()->rowCount()==1&&output_monitor.routeModel()->rowCount()==2,"selected-only did not filter data models");
    output_monitor.setSelectedData({},true);require(output_monitor.signalModel()->rowCount()==0&&output_monitor.routeModel()->rowCount()==0,"empty selection did not hide all data");
    require(output_monitor.signalRows().size()==18&&output_monitor.routeRows().size()==2,"view filter destroyed underlying monitor data");
    output_monitor.setSelectedData({},false);require(output_monitor.signalModel()->rowCount()==18&&output_monitor.routeModel()->rowCount()==2,"full catalogue not restored");
    settle(60);for(const auto& entry:output_monitor.signalRows()){const auto row=entry.toMap();if(!row.value("updates").toULongLong())require(row.value("history").toList().isEmpty(),"never-acquired catalogue fabricated history");}
    std::cout<<"PASS live delegate identity, scrolling, discovery, filtering and reorder without resets\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
