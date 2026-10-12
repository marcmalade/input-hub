#include "inputhub/session/controller.hpp"
#include "inputhub/sources/synthetic.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QUdpSocket>
#include <QtEndian>
#include <bit>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace inputhub;
using namespace std::chrono_literals;
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void wait(int milliseconds){const auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(milliseconds);
    while(std::chrono::steady_clock::now()<end){QCoreApplication::processEvents();std::this_thread::sleep_for(2ms);}}
QByteArray read(const QString& path){QFile f(path);check(f.open(QIODevice::ReadOnly),"read fixture");return f.readAll();}
void write(const QString& path,const QByteArray& bytes){QFile f(path);check(f.open(QIODevice::WriteOnly),"write fixture");check(f.write(bytes)==bytes.size(),"write fixture bytes");}
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    try{
        QTemporaryDir dir(QDir::current().filePath("session-tests-XXXXXX"));check(dir.isValid(),"temporary directory");
        Engine engine;SyntheticSource first(engine.registry(),engine.create_channel("a"));
        SyntheticSource second(engine.registry(),engine.create_channel("b"));
        VideoSource video(engine.registry(),engine.create_channel("camera"));
        AudioSource audio(engine.registry(),engine.create_channel("microphone"));
        Perception perception(engine,video,audio);interaction::Engine interaction(engine);routing::Engine routing(engine.registry());
        auto replay=engine.create_channel("replay");
        std::vector<Source*> sources{&first,&second,&video,&audio};
        const auto analysis=perception.sources();sources.insert(sources.end(),analysis.begin(),analysis.end());
        std::vector<std::shared_ptr<outputs::OscDestination>> osc;
#ifdef _WIN32
        std::vector<std::shared_ptr<outputs::MidiDestination>> midi;
#endif
        SessionController session(engine,replay,{},perception,interaction,routing,sources,osc
#ifdef _WIN32
            ,midi
#endif
        );
        engine.start();interaction.start();routing.start();session.startDemo();wait(120);
        session.setSourceEnabled("a",false);wait(20);check(!first.status().running&&second.status().running,"source ID toggle affected peer");
        session.setSourceEnabled("a",true);session.setPreviewFps(15);perception.setDetailedData(false);perception.setProfile(0);
        const auto project=dir.filePath("roundtrip.ihub"),bad=dir.filePath("bad.ihub"),recording=dir.filePath("session.ihrec");
        check(session.saveProject(project),"save project");
        const auto original=QJsonDocument::fromJson(read(project)).object();
        session.setPreviewFps(30);perception.setDetailedData(true);perception.setProfile(2);
        check(session.loadProject(project),"load saved project");
        check(session.previewFps()==15&&!perception.detailedData()&&perception.profile()==0,"input budget settings not restored");
        auto invalid_budget=original;auto ui=invalid_budget.value("ui").toObject();ui.insert("preview_fps",1000);invalid_budget.insert("ui",ui);
        write(bad,QJsonDocument(invalid_budget).toJson());check(!session.loadProject(bad)&&session.previewFps()==15,"invalid preview budget accepted or mutated session");
        auto legacy=original;auto legacy_ui=legacy.value("ui").toObject();legacy_ui.remove("preview_fps");legacy.insert("ui",legacy_ui);
        auto legacy_perception=legacy.value("perception").toObject();legacy_perception.remove("detailed_data");legacy.insert("perception",legacy_perception);
        write(bad,QJsonDocument(legacy).toJson());check(session.loadProject(bad)&&session.previewFps()==30&&perception.detailedData(),"existing v1 project compatibility");
        check(session.loadProject(project),"restore new input settings");
        check(first.status().running&&!video.status().running,"project source state");
        auto old=original;old.insert("version",0);write(bad,QJsonDocument(old).toJson());
        check(!session.loadProject(bad),"old version accepted");
        auto corrupt=original;auto routes=corrupt.value("routes").toArray();auto route=routes[0].toObject();
        route.insert("output",QJsonObject{{"kind","osc"},{"host","127.0.0.1"},{"port",-1}});routes[0]=route;corrupt.insert("routes",routes);
        write(bad,QJsonDocument(corrupt).toJson());check(!session.loadProject(bad),"invalid output accepted");
        check(routing.configs().size()==1&&first.status().running,"failed load mutated active session");
        corrupt=original;auto inputs=corrupt.value("sources").toArray();auto source=inputs[0].toObject();
        source.insert("configuration",QJsonObject{{"update_hz",QJsonObject{{"kind","double"},{"value",-10}}}});inputs[0]=source;corrupt.insert("sources",inputs);
        write(bad,QJsonDocument(corrupt).toJson());check(!session.loadProject(bad)&&first.status().running,"invalid source changed live state");
        // Valid but unavailable devices must fail independently, including an audio-device change.
        auto absent=original;inputs=absent.value("sources").toArray();
        for(int i=0;i<inputs.size();++i){auto x=inputs[i].toObject();if(x.value("id")=="camera"||x.value("id")=="microphone"){
            x.insert("running",true);x.insert("configuration",QJsonObject{{"device_id",QJsonObject{{"kind","string"},{"value","__absent_phase6__"}}}});inputs[i]=x;}}
        absent.insert("sources",inputs);write(bad,QJsonDocument(absent).toJson());
        check(session.loadProject(bad),"unavailable hardware project rejected");
        for(int i=0;i<40&&(video.status().error.empty()||audio.status().error.empty());++i)wait(50);
        check(!video.status().connected&&!audio.status().connected&&first.status().connected,"failed hardware affected synthetic peer");
        check(!video.status().error.empty()&&!audio.status().error.empty(),"missing hardware not visible");
        check(session.loadProject(project),"restore after absent devices");
        // Record while the presentation event loop is intentionally stalled.
        session.startRecording(recording);check(session.recording(),"record start");
        std::this_thread::sleep_for(650ms);session.stopRecording();
        const auto bytes=read(recording);check(bytes.contains("\"dropped\":\"0\""),"recording lost samples while UI blocked");
        check(session.loadRecording(recording),"recording reload");session.setLoop(true);session.play();
        std::this_thread::sleep_for(250ms);
        auto value=engine.registry().find("/ih/v1/source/synthetic/a/sine");
        check(value&&value->sample.valid&&!first.status().running,"replay invalidated by stopped live adapter");
        auto before=value->updates;std::this_thread::sleep_for(150ms);
        check(engine.registry().find(value->descriptor.path)->updates>before,"UI stall blocked replay");
        session.pause();engine.synchronize();before=engine.registry().find(value->descriptor.path)->updates;
        std::this_thread::sleep_for(80ms);check(engine.registry().find(value->descriptor.path)->updates==before,"pause did not stop replay");
        const auto events_before_seek=engine.registry().events_since(0).latest_sequence;
        session.seek(.1);wait(80);check(engine.registry().find(value->descriptor.path)->updates>before,"paused seek did not restore controls");
        check(engine.registry().events_since(0).latest_sequence==events_before_seek,"paused seek recreated discrete events");
        session.setSpeed(2);check(session.speed()==2,"replay speed state not reactive");session.pause();std::this_thread::sleep_for(400ms);
        check(session.playing()&&engine.registry().find(value->descriptor.path)->sample.valid,"loop/speed replay failed");
        session.stopReplay();check(!engine.registry().find(value->descriptor.path)->sample.valid&&session.position()==0,"replay stop left valid data or did not rewind");
        auto interrupted=bytes.left(bytes.lastIndexOf("{\"dropped\""));
        // End objects use sorted JSON keys; retain complete lines and add a torn last write.
        if(interrupted.isEmpty())interrupted=bytes.left(bytes.lastIndexOf('\n',bytes.size()-2)+1);
        interrupted+="{\"kind\":\"sam";write(dir.filePath("interrupted.ihrec"),interrupted);
        check(session.loadRecording(dir.filePath("interrupted.ihrec")),"interrupted recording recovery failed");
        check(session.message().contains("interrupted"),"recovery warning missing");
        write(dir.filePath("invalid.ihrec"),"{\"kind\":\"sample\"}\n");
        check(!session.loadRecording(dir.filePath("invalid.ihrec")),"headerless recording accepted");
        session.startRecording(dir.filePath("absent/fail.ihrec"));check(!session.recording(),"unwritable recording claims success");
        session.startDemo();wait(80);
        const auto start=engine.registry().find("/ih/v1/source/synthetic/b/sine")->updates;
        for(int i=0;i<5;++i){first.stop();engine.synchronize();first.start();wait(15);}
        check(engine.registry().find("/ih/v1/source/synthetic/b/sine")->updates>start,"source restart stopped peer");
        session.stopAllSources();check(!first.status().running&&!second.status().running,"all-off left sources running");
        routing.clear();session.checkGroup("/ih/v1/",false);session.setSelective(true);
        QUdpSocket receiver;check(receiver.bind(QHostAddress(QHostAddress::LocalHost),quint16(0)),"OSC test bind");
        const QStringList selected{"/ih/v1/source/audio/microphone/peak","/ih/v1/source/video/camera/motion/energy","/ih/v1/source/video/camera/grid/0/0/energy"};
        for(const auto& path:selected){check(engine.registry().find(path.toStdString()).has_value(),"input data unavailable before source startup");session.checkData(path,true);}
        session.addCheckedOscRoutes("127.0.0.1",receiver.localPort());session.addCheckedOscRoutes("127.0.0.1",receiver.localPort());
        check(routing.configs().size()==3,"multi-source routing duplicated or missed data");
        check(routing.configs()[0].destination==routing.configs()[1].destination&&routing.configs()[1].destination==routing.configs()[2].destination,"OSC batch spawned redundant senders");
        session.selectSignal(selected[1]);session.setRange(0,.04);
        const double values[]{.4,.02,.8};for(int i=0;i<3;++i){const auto signal=engine.registry().find(selected[i].toStdString());check(engine.registry().publish(signal->id,{values[i],values[i],Clock::now(),true,1}),"fixture publish");}
        wait(150);QMap<QString,double> received;
        while(receiver.hasPendingDatagrams()){QByteArray bytes;bytes.resize(receiver.pendingDatagramSize());receiver.readDatagram(bytes.data(),bytes.size());const int null=bytes.indexOf('\0');const auto address=QString::fromUtf8(bytes.left(null));const auto bits=qFromBigEndian<quint64>(reinterpret_cast<const uchar*>(bytes.constData()+bytes.size()-8));received[address]=std::bit_cast<double>(bits);}
        check(received.size()==3&&std::abs(received[selected[1]]-.5)<1e-8,"active normalization or three-source OSC delivery failed");
        for(const auto value:received)check(value>=0&&value<=1,"outbound data outside unit range");
        check(std::get<double>(*engine.registry().find(selected[1].toStdString())->sample.raw_value)==.02,"normalization overwrote original raw data");
        session.normalizeSignal();wait(100);
        bool normalized_now=false;for(const auto& r:routing.monitors())if(r.source_path==selected[1].toStdString()&&r.output)normalized_now=std::abs(std::get<double>(*r.output)-1.)<1e-8;
        check(normalized_now,"Normalize click did not rescale and send the retained input immediately");
        check(std::get<double>(*engine.registry().find(selected[1].toStdString())->sample.raw_value)==.02,"Normalize click rewrote RAW");
        auto outputFor=[&](const QString& path){for(const auto& r:routing.monitors())if(r.source_path==path.toStdString()&&r.output)return std::get<double>(*r.output);return -999.;};
        session.setRange(0,.08);session.setCurve(.5);wait(90);check(std::abs(outputFor(selected[1])-.5)<1e-8,"individual curve did not boost low values");
        check(std::abs(outputFor(selected[0])-.4)<1e-8&&std::abs(outputFor(selected[2])-.8)<1e-8,"shaping changed peer data");
        session.setGain(2);wait(90);check(std::abs(outputFor(selected[1])-std::sqrt(.5))<1e-8,"individual gain failed");
        session.setInvert(true);wait(90);check(std::abs(outputFor(selected[1])-(1-std::sqrt(.5)))<1e-8,"individual inversion failed");
        session.setGate(true,.4);wait(90);check(outputFor(selected[1])==0,"noise gate did not send a valid zero");
        session.setInvert(false);session.setGate(false,.4);session.setSmooth(.2);
        session.checkData(selected[2],false);const auto paused_count=routing.monitors()[2].updates;wait(150);
        check(!routing.monitors()[2].enabled&&routing.monitors()[2].updates==paused_count,"unchecked data kept sending");session.checkData(selected[2],true);
        session.setDataFolded(true);perception.setFollowInput(false);
        session.setSourcesFolded(true);
        session.setPreview("spectrum",false);session.setPreview("grid",true);session.movePreview("grid",-1);session.floatPreview("motion",true);session.setOutputHz(20);
        session.storePreviewRect("motion",300,120,420,240);const auto order=session.previewStreams();check(session.saveProject(project),"selection/preview save");session.checkGroup("/ih/v1/",false);session.setPreview("camera",false);session.floatPreview("motion",false);
        check(session.loadProject(project)&&session.checkedPaths()==selected&&session.previewStreams()==order&&session.floatingStreams().contains("motion")&&session.outputHz()==20,"selected data/preview layout persistence");
        check(session.previewRect("motion").value("width").toInt()==420&&session.sourcesFolded(),"floating window geometry/source folding not restored");
        session.selectSignal(selected[1]);check(session.dataFolded()&&!perception.followInput()&&session.selected().value("gain")==2&&session.selected().value("curve")==.5&&session.selected().value("smooth")==.2,"individual shaping / cadence / view not restored");
        auto invalid_control=QJsonDocument::fromJson(read(project)).object();auto settings=invalid_control.value("signal_settings").toObject();auto control=settings.value(selected[1]).toObject();control.insert("curve",0);settings.insert(selected[1],control);invalid_control.insert("signal_settings",settings);write(bad,QJsonDocument(invalid_control).toJson());check(!session.loadProject(bad)&&session.selected().value("curve")==.5,"invalid curve mutated project");
        session.selectSignal("/ih/v1/source/video/camera/motion/balance_x");session.addOscRoute("127.0.0.1",receiver.localPort(),{});const auto signed_signal=engine.registry().find(session.selectedPath().toStdString());
        check(engine.registry().publish(signed_signal->id,{-.6,-.6,Clock::now(),true,1}),"signed fixture");wait(100);
        bool signed_ok=false;for(const auto& m:routing.monitors())if(m.source_path==session.selectedPath().toStdString()&&m.output)signed_ok=std::abs(std::get<double>(*m.output)+.6)<1e-8;check(signed_ok,"signed output was clamped to zero");
        session.normalizeSignal();wait(100);signed_ok=false;
        for(const auto& m:routing.monitors())if(m.source_path==session.selectedPath().toStdString()&&m.output)signed_ok=std::abs(std::get<double>(*m.output)+1)<1e-8;
        check(signed_ok&&std::get<double>(*engine.registry().find(signed_signal->id)->sample.raw_value)==-.6,"signed Normalize did not react or rewrote RAW");
        session.setGain(.25);session.setCurve(.5);wait(100);check(std::abs(outputFor(session.selectedPath())+.5)<1e-8,"signed curve lost direction");
        session.setGain(1);session.setCurve(1);session.setSignedRange(false);session.setRange(-1,1);wait(100);
        check(!session.selected().value("signed").toBool()&&std::abs(outputFor(session.selectedPath())-.2)<1e-8,"input range replaced the chosen unit output range");
        session.setSignedRange(true);session.setRange(-1,1);wait(100);
        check(session.selected().value("signed").toBool()&&std::abs(outputFor(session.selectedPath())+.6)<1e-8,"input range replaced the chosen signed output range");
        session.selectSignal(selected[0]);session.resetShaping();session.setRange(0,1);session.toggleAutoHighest();
        check(session.selected().value("autoLearning").toBool(),"Auto first click did not begin capture");
        session.selectSignal(selected[2]);session.toggleAutoHighest();
        auto publish=[&](const QString& path,double value,bool valid=true){const auto s=engine.registry().find(path.toStdString());check(s&&engine.registry().publish(s->id,{value,value,Clock::now(),valid,valid?1.:0.}),"Auto fixture publish");};
        // No UI event processing between peak and the following smaller value.
        publish(selected[0],.075);publish(selected[0],.002);publish(selected[0],9.,false);
        publish(selected[2],.9);publish(selected[2],.1);
        session.toggleAutoHighest();check(std::abs(session.selected().value("rangeMax").toDouble()-.9)<1e-10,"peer Auto captured another data's peak");
        session.selectSignal(selected[0]);session.toggleAutoHighest();
        check(!session.selected().value("autoLearning").toBool()&&std::abs(session.selected().value("highestValue").toDouble()-.075)<1e-10,"Auto lost brief peak between UI updates or included invalid data");
        check(std::get<double>(*engine.registry().find(selected[0].toStdString())->sample.raw_value)==9.,"Auto rewrote invalid RAW sample");
        publish(selected[0],.0375);wait(100);check(std::abs(outputFor(selected[0])-.5)<1e-8,"Auto calibration did not apply to active output");
        session.toggleAutoHighest();publish(selected[0],0);session.toggleAutoHighest();
        check(std::abs(session.selected().value("rangeMax").toDouble()-.075)<1e-10,"zero Auto destroyed previous calibration");
        session.toggleAutoHighest();session.toggleAutoHighest();check(std::abs(session.selected().value("rangeMax").toDouble()-.075)<1e-10,"empty Auto destroyed previous calibration");
        session.selectSignal("/ih/v1/source/video/camera/motion/balance_x");session.setSignedRange(false);session.toggleAutoHighest();
        publish(session.selectedPath(),-.8);publish(session.selectedPath(),.3);session.toggleAutoHighest();
        check(session.selected().value("rangeMin").toDouble()==-.8&&session.selected().value("rangeMax").toDouble()==.8&&!session.selected().value("signed").toBool(),"signed Auto lost amplitude or chosen output range");
        perception.setImageFlip("camera",true,true);perception.setImageFlip("leap_ir_b",false,true);perception.setPersistenceSeconds(3.25);
        session.setPreview("leap_ir_a",true);session.setPreview("leap_ir_b_grid",true);check(session.saveProject(project),"round5 settings save");
        perception.setImageFlip("camera",false,false);perception.setPersistenceSeconds(.7);session.setPreview("leap_ir_a",false);
        check(session.loadProject(project)&&perception.persistenceSeconds()==3.25&&perception.imageFlips().value("camera").toMap().value("horizontal").toBool()&&perception.imageFlips().value("leap_ir_b").toMap().value("vertical").toBool()&&session.previewStreams().contains("leap_ir_a"),"round5 project persistence");
        session.selectSignal(selected[0]);check(session.selected().value("highestValue").toDouble()==.075,"Auto highest not restored");
        auto malformed=QJsonDocument::fromJson(read(project)).object();auto options=malformed.value("perception").toObject();options["persistence_seconds"]=0;malformed["perception"]=options;write(bad,QJsonDocument(malformed).toJson());
        check(!session.loadProject(bad)&&perception.persistenceSeconds()==3.25,"bad persistence destructively changed session");
        options["persistence_seconds"]=3.25;options["image_flips"]=QJsonObject{{"camera",QJsonObject{{"horizontal",2},{"vertical",false}}}};malformed["perception"]=options;write(bad,QJsonDocument(malformed).toJson());
        check(!session.loadProject(bad)&&perception.imageFlips().value("camera").toMap().value("horizontal").toBool(),"bad flip destructively changed session");
        check(session.helpText("grid").contains("Grid")&&session.helpText("flow").contains("Optical Flow"),"offline help not available");
        session.stopReplay();routing.stop();for(auto& output:osc)output->stop();interaction.stop();
        for(auto it=sources.rbegin();it!=sources.rend();++it)(*it)->stop();engine.stop();
        std::cout<<"PASS project validation, unavailable hardware, independent record/replay, interruption and shutdown\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
