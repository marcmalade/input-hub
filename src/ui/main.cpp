#include "inputhub/ui/diagnostics.hpp"
#include "inputhub/ui/creative.hpp"
#include "inputhub/ui/route_config.hpp"
#include "inputhub/analysis/perception.hpp"
#include "inputhub/interaction/interaction.hpp"
#include "inputhub/routing/routing.hpp"
#include "inputhub/outputs/osc.hpp"
#ifdef INPUTHUB_HAS_SPOUT
#include "inputhub/outputs/spout.hpp"
#endif
#include "inputhub/sources/video_source.hpp"
#include "inputhub/sources/audio_source.hpp"
#include "inputhub/sources/osc_source.hpp"
#ifdef _WIN32
#include "inputhub/sources/midi_source.hpp"
#include "inputhub/sources/gamepad_source.hpp"
#include "inputhub/outputs/midi.hpp"
#endif
#ifdef INPUTHUB_HAS_LEAP_ORION
#include "inputhub/sources/leap_orion_source.hpp"
#endif
#ifdef INPUTHUB_HAS_LEAP_LEGACY
#include "inputhub/sources/leap_legacy_gesture_source.hpp"
#endif
#include <QGuiApplication>
#include <QFontDatabase>
#include <QStandardPaths>
#include "inputhub/platform/runtime_support.hpp"
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickImageProvider>
#include <QMediaDevices>
#include <QCameraDevice>
#include <QVideoFrameFormat>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QPointer>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>

namespace {
class PerceptionPreview final : public QQuickImageProvider {
public:
    explicit PerceptionPreview(const inputhub::Perception& p):QQuickImageProvider(QQuickImageProvider::Image),p_(p){}
    QImage requestImage(const QString& id,QSize* size,const QSize& requested) override {
        auto image=p_.image(id.section('?',0,0));
        if(image.isNull()){image=QImage(240,135,QImage::Format_RGB32);image.fill(QColor("#111111"));}
        if(size)*size=image.size();return requested.isValid()?image.scaled(requested,Qt::KeepAspectRatio):image;
    }
private:const inputhub::Perception& p_;
};
class VideoPreview final : public QQuickImageProvider {
public:
    VideoPreview(const inputhub::VideoSource& source,const inputhub::Perception& perception) : QQuickImageProvider(QQuickImageProvider::Image), source_(source),perception_(perception) {}
    QImage requestImage(const QString&, QSize* size, const QSize& requestedSize) override {
        const auto frame = source_.frames().latest();
        if (!frame){QImage placeholder(240,135,QImage::Format_RGB32);placeholder.fill(QColor("#111111"));
            if(size)*size=placeholder.size();return placeholder;}
        if (size) *size = frame->image.size();
        return perception_.orientImage("camera",requestedSize.isValid() ? frame->image.scaled(requestedSize, Qt::KeepAspectRatio) : frame->image);
    }
private:
    const inputhub::VideoSource& source_;
    const inputhub::Perception& perception_;
};
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    // The Windows backend supports the Q2n-4K's compressed USB modes. Respect overrides.
    if(qEnvironmentVariableIsEmpty("QT_MEDIA_BACKEND"))qputenv("QT_MEDIA_BACKEND","windows");
#endif
    bool headless=false;
    for(int i=1;i<argc;++i)if(std::string_view(argv[i])=="--headless")headless=true;
    // Image/annotation and Qt Multimedia services require the GUI platform even
    // without a window. The offscreen platform creates no visible native UI.
    if(headless&&qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))qputenv("QT_QPA_PLATFORM","offscreen");
    auto application=std::make_unique<QGuiApplication>(argc,argv);
    auto& app=*application;
#ifdef _WIN32
    // Qt's offscreen backend does not enumerate Windows fonts. Read the user's
    // installed font for image annotations; no system font is redistributed.
    if(qEnvironmentVariable("QT_QPA_PLATFORM").startsWith("offscreen")){
        const auto font=QDir(QStandardPaths::writableLocation(QStandardPaths::FontsLocation)).filePath("segoeui.ttf");
        const int id=QFontDatabase::addApplicationFont(font);
        const auto families=QFontDatabase::applicationFontFamilies(id);
        if(!families.isEmpty())app.setFont(QFont(families.first()));
    }
#endif
    app.setApplicationName("INPUT HUB");
    app.setOrganizationName("Seventh Moon Labs");
    app.setApplicationVersion("1.0.0");
    inputhub::platform::RuntimeSupport support;
    support.start(app.arguments());
    if(app.arguments().contains("--help")){
        std::cout<<"INPUT HUB 1.0.0\n  (no arguments: choose project inputs; all sources off)\n  --demo [--project FILE.ihub]\n  --live (start all sources for diagnostics)\n  --headless FILE.ihub [--run-seconds N] [--log-dir DIR]\n  --list-devices [--list-device-modes]\n  --version\n";return 0;
    }
    if(app.arguments().contains("--version")){std::cout<<"INPUT HUB 1.0.0\n";return 0;}
    QString project_path;
    const auto project_option=app.arguments().indexOf(headless?"--headless":"--project");
    if(project_option>=0){
        if(project_option+1>=app.arguments().size()||app.arguments()[project_option+1].startsWith("--")){
            std::cerr<<"A project path is required.\n";return 2;}
        project_path=app.arguments()[project_option+1];
    }
    if(!headless){QQuickStyle::setStyle("Basic");qmlRegisterType<inputhub::HistoryTrace>("InputHub.Diagnostics",1,0,"HistoryTrace");}
    if (app.arguments().contains("--list-devices")) {
        for (const auto& video : inputhub::VideoSource::enumerate()) {
            std::cout << "VIDEO " << video.id << " " << video.description << " (" << video.modes.size() << " modes)\n";
            if (app.arguments().contains("--list-device-modes"))
                for (const auto& device : QMediaDevices::videoInputs())
                    if (device.id().toHex().toStdString() == video.id)
                        for (const auto& mode : device.videoFormats())
                            std::cout << "  MODE " << mode.resolution().width() << 'x'
                                << mode.resolution().height() << " fps="
                                << mode.minFrameRate() << '-' << mode.maxFrameRate()
                                << " pixel=" << QVideoFrameFormat::pixelFormatToString(mode.pixelFormat()).toStdString() << '\n';
        }
        for (const auto& audio : inputhub::AudioSource::enumerate())
            std::cout << "AUDIO " << audio.id << " " << audio.description << " (" << audio.preferred_rate << " Hz, " << audio.preferred_channels << " ch)\n";
#ifdef _WIN32
        for (const auto& midi : inputhub::MidiSource::enumerate())
            std::cout << "MIDI " << midi.index << " " << midi.name << '\n';
        for (const auto& midi : inputhub::outputs::midi_output_ports())
            std::cout << "MIDI OUT " << midi.index << " " << midi.name << '\n';
        for (const auto& gamepad : inputhub::GamepadSource::enumerate())
            std::cout << "GAMEPAD " << gamepad.id << " (" << gamepad.axes << " axes, "
                      << gamepad.buttons << " buttons)\n";
#endif
        return 0;
    }
    inputhub::Engine runtime;
    inputhub::SyntheticSource first(runtime.registry(), runtime.create_channel("a"));
    inputhub::SyntheticSource second(runtime.registry(), runtime.create_channel("b"));
    inputhub::VideoSource video(runtime.registry(), runtime.create_channel("camera"));
    inputhub::AudioSource audio(runtime.registry(), runtime.create_channel("microphone"));
    inputhub::OscSource osc(runtime.registry(), runtime.create_channel("udp"));
#ifdef _WIN32
    inputhub::MidiSource midi(runtime.registry(), runtime.create_channel("midi"));
    inputhub::GamepadSource gamepad(runtime.registry(), runtime.create_channel("gamepad"));
#endif
#ifdef INPUTHUB_HAS_LEAP_ORION
    inputhub::LeapOrionSource leap(runtime.registry(), runtime.create_channel("orion"));
    const auto configuredDll = qEnvironmentVariable("INPUTHUB_LEAPC_DLL").toStdString();
    const bool simulated_ir=app.arguments().contains("--round5-probe")&&!app.arguments().contains("--real-ir");
    // A software image fixture must not acquire the physical SDK/controller.
    leap.configure({{"dll_path",simulated_ir?QDir(app.applicationDirPath()).filePath("__software_ir_fixture_no_sdk__.dll").toStdString():configuredDll.empty()?QDir(app.applicationDirPath()).filePath("LeapC.dll").toStdString():configuredDll}});
#endif
#ifdef INPUTHUB_HAS_LEAP_LEGACY
    inputhub::LeapLegacyGestureSource leap_gestures(runtime.registry(), runtime.create_channel("legacy"));
#endif
    first.configure({120, 2, 42}); second.configure({30, 1, 43});
    inputhub::SourceConfig camera_config;
    for (const auto* key : {"width", "height"}) {
        const auto value = qEnvironmentVariable(QByteArray("INPUTHUB_CAMERA_") + QByteArray(key).toUpper().constData());
        if (value.isEmpty()) continue;
        bool ok = false;
        const auto parsed = value.toLongLong(&ok);
        if (!ok || parsed <= 0) { std::cerr << "Invalid camera " << key << "\n"; return 2; }
        camera_config[key] = static_cast<std::int64_t>(parsed);
    }
    const auto camera_fps = qEnvironmentVariable("INPUTHUB_CAMERA_FPS");
    if (!camera_fps.isEmpty()) {
        bool ok = false;
        const auto parsed = camera_fps.toDouble(&ok);
        if (!ok || parsed <= 0) { std::cerr << "Invalid camera fps\n"; return 2; }
        camera_config["fps"] = parsed;
    }
    if (!camera_config.empty()) video.configure(std::move(camera_config));
    std::function<std::optional<inputhub::analysis::HandFrame>()> hand_reader;
#ifdef INPUTHUB_HAS_LEAP_ORION
    hand_reader=[&]() -> std::optional<inputhub::analysis::HandFrame> {
        const auto raw=leap.latest_native_frame();if(!raw||!leap.status().connected)return {};
        inputhub::analysis::HandFrame frame;frame.time=raw->received;
        auto vec=[](LEAP_VECTOR v){return inputhub::Vec3{v.x,v.y,v.z};};
        for(size_t i=0;i<2;++i)if(raw->hands[i]){const auto& h=*raw->hands[i];auto& out=frame.hands[i];
            out.present=true;out.tracking_id=h.id;out.confidence=h.confidence;out.position=vec(h.palm.position);out.velocity=vec(h.palm.velocity);
            out.normal=vec(h.palm.normal);out.direction=vec(h.palm.direction);out.pinch=h.pinch_strength;out.grab=h.grab_strength;
            out.orientation={h.palm.orientation.x,h.palm.orientation.y,h.palm.orientation.z,h.palm.orientation.w};
            for(size_t d=0;d<5;++d){out.extended[d]=h.digits[d].is_extended!=0;out.tips[d]=vec(h.digits[d].distal.next_joint);
                auto direction=inputhub::analysis::sub(out.tips[d],vec(h.digits[d].distal.prev_joint));const auto length=inputhub::analysis::length(direction);
                out.finger_directions[d]=length>0?inputhub::analysis::scale(direction,1/length):inputhub::Vec3{};}
        }return frame;
    };
#endif
    std::function<std::shared_ptr<const inputhub::StereoInfraredFrame>()> infrared_reader;
#ifdef INPUTHUB_HAS_LEAP_ORION
    std::mutex infrared_reader_mutex;
    std::shared_ptr<const inputhub::StereoInfraredFrame> infrared_cache;
    infrared_reader=[&]() -> std::shared_ptr<const inputhub::StereoInfraredFrame> {
        if(!leap.status().running||!leap.images_enabled())return {};
        const auto raw=leap.latest_native_image();if(!raw)return {};
        std::lock_guard lock(infrared_reader_mutex);
        if(infrared_cache&&infrared_cache->timestamp==raw->received)return infrared_cache;
        const auto& props=raw->properties;const auto count=std::uint64_t(props.width)*props.height;
        if(props.bpp!=1||!count||count>8*1024*1024||raw->infrared[0].size()!=count||raw->infrared[1].size()!=count)return {};
        auto frame=std::make_shared<inputhub::StereoInfraredFrame>();frame->timestamp=raw->received;frame->sequence=raw->frame_id;frame->source_time_ns=raw->service_timestamp_us*1000;
        for(int side=0;side<2;++side){
            auto* owner=new std::shared_ptr<const inputhub::LeapNativeImage>(raw);
            frame->images[side]=QImage(raw->infrared[side].data(),props.width,props.height,props.width,QImage::Format_Grayscale8,
                [](void* pointer){delete static_cast<std::shared_ptr<const inputhub::LeapNativeImage>*>(pointer);},owner);
        }
        infrared_cache=frame;return frame;
    };
#endif
    std::atomic<std::shared_ptr<const inputhub::StereoInfraredFrame>> infrared_fixture;
    if(app.arguments().contains("--round5-probe")&&!app.arguments().contains("--real-ir")){
        infrared_reader=[&]{return infrared_fixture.load();};
        auto* timer=new QTimer(&app);timer->setInterval(50);
        QObject::connect(timer,&QTimer::timeout,&app,[&,sequence=std::uint64_t{}]()mutable{
            auto frame=std::make_shared<inputhub::StereoInfraredFrame>();frame->timestamp=inputhub::Clock::now();frame->sequence=++sequence;frame->source_time_ns=sequence*50'000'000;
            for(int side=0;side<2;++side){frame->images[side]=QImage(640,240,QImage::Format_Grayscale8);frame->images[side].fill(20);
                QPainter paint(&frame->images[side]);paint.fillRect((side?70:390)+(sequence*12)%70,50,90,130,Qt::white);}
            infrared_fixture.store(frame);
        });timer->start();
    }
    inputhub::Perception perception(runtime,video,audio,std::move(hand_reader),std::move(infrared_reader));
    inputhub::interaction::Engine interaction(runtime);
    inputhub::routing::Engine routing(runtime.registry());
    auto video_osc=std::make_shared<inputhub::outputs::OscDestination>("127.0.0.1",9010);
    auto focus_osc=std::make_shared<inputhub::outputs::OscDestination>("127.0.0.1",9011);
    std::vector<std::shared_ptr<inputhub::outputs::OscDestination>> osc_outputs{video_osc,focus_osc};
    const bool default_routes=!app.arguments().contains("--no-default-routes")
        &&!app.arguments().contains("--demo")&&project_path.isEmpty()
        &&(app.arguments().contains("--live")||app.arguments().contains("--routing-probe"));
    if(default_routes){
        routing.add({"webcam_motion_osc","/ih/v1/source/video/camera/motion/energy",
            "/ih/v1/source/video/camera/motion/energy",{},video_osc});
        routing.add({"interaction_focus_osc","/ih/v1/interaction/focus_x",
            "/ih/v1/interaction/focus_x",{},focus_osc});
    }
#ifdef _WIN32
    auto midi_port=qEnvironmentVariable("INPUTHUB_MIDI_OUT_PORT").toStdString();
    if(midi_port.empty())for(const auto& port:inputhub::outputs::midi_output_ports())
        if(port.name.find("Loopback")!=std::string::npos||port.name.find("loopMIDI")!=std::string::npos){midi_port=port.name;break;}
    if(midi_port.empty())midi_port="__configure_INPUTHUB_MIDI_OUT_PORT__";
    auto midi_out=std::make_shared<inputhub::outputs::MidiDestination>(midi_port);
    std::vector<std::shared_ptr<inputhub::outputs::MidiDestination>> midi_outputs{midi_out};
    midi_out->set_target("leap_pinch_midi",{inputhub::outputs::MidiOutputKind::Note,0,60,100,100});
    if(default_routes)routing.add({"leap_pinch_midi","/ih/v1/event/leap/orion/semantic/a/pinch_on","",
        {{inputhub::routing::Operation::RateLimit,.3}},midi_out});
#endif
    inputhub::outputs::OscQueryServer oscquery(runtime.registry(),9010);
    const auto config_index=app.arguments().indexOf("--routing-config");
    const auto config_path=config_index>=0&&config_index+1<app.arguments().size()
        ?app.arguments()[config_index+1]:qEnvironmentVariable("INPUTHUB_ROUTING_CONFIG");
    if(!config_path.isEmpty()){
        QString error;
        if(!inputhub::load_routing_config(config_path,interaction,routing,osc_outputs,
#ifdef _WIN32
            midi_outputs,
#endif
            error)){
            std::cerr<<"Routing configuration: "<<error.toStdString()<<'\n';return 2;
        }
    }
    if(app.arguments().contains("--validate-routing-config")){
        const auto policies=interaction.policies();const auto monitors=routing.monitors();
        std::cout<<"ROUTING_CONFIG_VALID policies="<<policies.size()<<" routes="<<monitors.size()<<'\n';
        return !config_path.isEmpty()&&policies.size()==inputhub::interaction::vocabulary().size()
            &&!monitors.empty()?0:2;
    }
#ifdef INPUTHUB_HAS_SPOUT
    inputhub::outputs::SpoutOutput spout(video,perception);
#endif
    if(app.arguments().contains("--face"))perception.setFaceEnabled(true);
    const int profile_index=app.arguments().indexOf("--profile");
    if(profile_index>=0&&profile_index+1<app.arguments().size())perception.setProfile(app.arguments()[profile_index+1].toInt());
    std::vector<inputhub::Source*> sources{&first, &second, &video, &audio, &osc};
#ifdef _WIN32
    sources.push_back(&midi);
    sources.push_back(&gamepad);
#endif
#ifdef INPUTHUB_HAS_LEAP_ORION
    sources.push_back(&leap);
#endif
#ifdef INPUTHUB_HAS_LEAP_LEGACY
    sources.push_back(&leap_gestures);
#endif
    const auto analysis_sources=perception.sources();sources.insert(sources.end(),analysis_sources.begin(),analysis_sources.end());
    auto replay_channel=runtime.create_channel("replay");
    std::shared_ptr<inputhub::Channel> learn_osc_channel,learn_midi_channel;
    inputhub::SignalId learn_osc_id{},learn_midi_id{};
    if(app.arguments().contains("--phase5-probe")){
        learn_osc_channel=runtime.create_channel("probe_osc");
        learn_midi_channel=runtime.create_channel("probe_midi");
        learn_osc_id=runtime.registry().register_signal({"/ih/v1/source/osc/probe/fader",
            "Learn test fader","probe_osc",inputhub::SignalType::Continuous,inputhub::DataLevel::Raw});
        learn_midi_id=runtime.registry().register_signal({"/ih/v1/source/midi/probe/cc_20",
            "Learn test CC","probe_midi",inputhub::SignalType::Continuous,inputhub::DataLevel::Raw});
        learn_osc_channel->connected=true;learn_midi_channel->connected=true;
    }
    runtime.start();
    const bool demo_requested=app.arguments().contains("--demo");
    const bool live_requested=app.arguments().contains("--live")||app.arguments().contains("--perception-probe")
        ||app.arguments().contains("--routing-probe");
    for (auto* source : sources) if(project_path.isEmpty()&&((demo_requested&&source->status().type=="synthetic")||(!demo_requested&&live_requested)))source->start();
    interaction.start();for(auto& output:osc_outputs)if(default_routes||!config_path.isEmpty())output->start();
#ifdef _WIN32
    for(auto& output:midi_outputs)if(default_routes||!config_path.isEmpty())output->start();
#endif
    routing.start();if(!oscquery.start())std::cerr<<"OSCQuery could not bind localhost:5678\n";
#ifdef INPUTHUB_HAS_SPOUT
    if(!demo_requested&&project_path.isEmpty()&&live_requested)spout.start();
#endif
    std::unique_ptr<inputhub::Diagnostics> diagnostics;
    if(!headless){
        diagnostics=std::make_unique<inputhub::Diagnostics>(runtime,sources,&routing,&interaction
#ifdef INPUTHUB_HAS_SPOUT
            ,&spout
#endif
        );diagnostics->setFilter("");
    }
    inputhub::CreativeController creative(runtime,replay_channel,
        [&]{return diagnostics?diagnostics->signalRows():QVariantList{};},perception,interaction,routing,sources,osc_outputs
#ifdef _WIN32
        ,midi_outputs
#endif
        );
    if(demo_requested&&project_path.isEmpty())creative.startDemo();
    if(project_path.isEmpty()&&!demo_requested&&!live_requested){creative.setPreviewFps(15);creative.setSelective(true);}
    const auto video_input_index=app.arguments().indexOf("--video-input");
    if(video_input_index>=0&&video_input_index+1<app.arguments().size())if(!creative.loadVideo(app.arguments()[video_input_index+1]))return 2;
    if(!project_path.isEmpty()&&!creative.loadProject(project_path)){
        std::cerr<<creative.message().toStdString()<<'\n';return 2;
    }
#ifdef INPUTHUB_HAS_SPOUT
    auto mediaInputActive=[&]{return video.status().running||creative.leapIrEnabled();};
    if(!project_path.isEmpty()&&mediaInputActive()&&live_requested)spout.start();
    // Follow source changes after a project load or a transition out of demo.
    QTimer media_lifecycle;
    QObject::connect(&media_lifecycle,&QTimer::timeout,&app,[&]{
        if(mediaInputActive()&&live_requested)spout.start();else spout.stop();
    });media_lifecycle.start(250);
#endif
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [&] {
        creative.stopRecording();creative.stopReplay();
#ifdef INPUTHUB_HAS_SPOUT
        media_lifecycle.stop();
        spout.stop();
#endif
        oscquery.stop();routing.stop();for(auto& output:osc_outputs)output->stop();
#ifdef _WIN32
        for(auto& output:midi_outputs)output->stop();
#endif
        interaction.stop();
        for (auto it = sources.rbegin(); it != sources.rend(); ++it) (*it)->stop();
        runtime.stop();
    });
    QTimer shutdown_poll;
    QObject::connect(&shutdown_poll,&QTimer::timeout,&app,[&]{if(support.shutdownRequested())app.quit();});shutdown_poll.start(100);
    if(headless){
        const int duration_index=app.arguments().indexOf("--run-seconds");
        if(duration_index>=0){
            bool ok=false;const int seconds=app.arguments().value(duration_index+1).toInt(&ok);
            if(!ok||seconds<1||seconds>86400){std::cerr<<"Invalid --run-seconds (1..86400)\n";return 2;}
            QTimer::singleShot(seconds*1000,&app,&QCoreApplication::quit);
        }
        QTimer health;
        auto report=[&]{
            auto emit_line=[&](const std::string& line){std::cout<<line<<'\n';support.log(QString::fromStdString(line));};
            std::ostringstream summary;
            summary<<"HEALTH ram_mb="<<support.ramBytes()/1048576<<" cpu_seconds="<<support.cpuSeconds()<<" signals="<<runtime.registry().snapshot().size()<<" rejected="<<runtime.rejected();emit_line(summary.str());
            for(const auto* source:sources){const auto state=source->status();std::ostringstream row;
                row<<"SOURCE "<<state.id<<" running="<<state.running<<" connected="<<state.connected<<" hz="<<state.update_hz<<" drops="<<state.dropped;
                if(state.latency_ms)row<<" latency_ms="<<*state.latency_ms;
                row<<" error="<<state.error;emit_line(row.str());}
            for(const auto& route:routing.monitors()){std::ostringstream row;
                row<<"ROUTE "<<route.id<<" updates="<<route.updates<<" drops="<<route.drops<<" errors="<<route.errors<<" sent="<<route.destination.sent<<" status="<<route.destination.detail;emit_line(row.str());}
#ifdef INPUTHUB_HAS_SPOUT
            for(const auto& state:spout.statuses()){std::ostringstream row;row<<"MEDIA "<<state.stream<<" connected="<<state.connected<<" hz="<<state.hz<<" frames="<<state.frames<<" failures="<<state.failures<<" error="<<state.error;emit_line(row.str());}
#endif
            std::cout.flush();
        };
        QObject::connect(&health,&QTimer::timeout,&app,report);health.start(5000);
        std::cout<<"HEADLESS_READY project="<<project_path.toStdString()<<" log="<<support.logPath().toStdString()<<'\n';std::cout.flush();
        const auto result=app.exec();report();support.log("HEADLESS_STOPPED");std::cout<<"HEADLESS_STOPPED\n";return result;
    }
    QQmlApplicationEngine view;
    auto update_selection=[&]{diagnostics->setSelectedData(creative.checkedPaths(),creative.dataFolded());};
    QObject::connect(&creative,&inputhub::SessionController::changed,&app,update_selection);update_selection();
    view.addImageProvider("video", new VideoPreview(video,perception));
    view.addImageProvider("perception",new PerceptionPreview(perception));
    view.rootContext()->setContextProperty("diagnostics", diagnostics.get());
    view.rootContext()->setContextProperty("perception", &perception);
    view.rootContext()->setContextProperty("creative", &creative);
    QObject::connect(&view, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    view.loadFromModule("InputHub", "Main");
    if (view.rootObjects().isEmpty()) return 1;
    if(app.arguments().contains("--routes")){
        view.rootObjects().first()->setProperty("creativeMode",false);
        view.rootObjects().first()->setProperty("showRoutes",true);
    }
    bool smoke_ok = true;
    if(app.arguments().contains("--round5-probe")){
        std::cout<<"ROUND5_BEGIN\n"<<std::flush;
        struct Probe {bool ok{true};double highest{};};auto probe=std::make_shared<Probe>();
        auto find=[&](const char* name)->QObject*{
            auto* root=view.rootObjects().first();if(auto* object=root->findChild<QObject*>(name))return object;
            std::function<QQuickItem*(QQuickItem*)> visit=[&](QQuickItem* item)->QQuickItem*{if(item->objectName()==name)return item;for(auto* child:item->childItems())if(auto* result=visit(child))return result;return nullptr;};
            if(auto* window=qobject_cast<QQuickWindow*>(root))if(auto* result=visit(window->contentItem()))return result;
            for(auto* window:root->findChildren<QQuickWindow*>())if(auto* result=visit(window->contentItem()))return result;return nullptr;
        };
        auto click=[find](const char* name){auto* button=find(name);return button&&button->property("enabled").toBool()&&QMetaObject::invokeMethod(button,"clicked");};
        auto save=[&](const QString& name,QQuickWindow* window=nullptr){const auto folder=qEnvironmentVariable("INPUTHUB_SCREENSHOT_DIR");if(folder.isEmpty())return;if(!window)window=qobject_cast<QQuickWindow*>(view.rootObjects().first());QDir().mkpath(folder);if(window)window->grabWindow().save(QDir(folder).filePath("round5-"+name+".png"));};
        const QString peak="/ih/v1/source/audio/microphone/peak";
        QTimer::singleShot(300,&app,[&,probe,click,peak,find]{
            std::cout<<"ROUND5_STEP auto-start\n"<<std::flush;
            if(auto* p=find("inputSetup"))QMetaObject::invokeMethod(p,"close");
            creative.checkGroup("/ih/v1/",false);creative.checkData(peak,true);creative.selectSignal(peak);
            probe->ok=!inputhub::platform::RuntimeSupport::hasConsoleWindow()&&click("editDataButton")&&click("editorAutoButton");
            if(auto s=runtime.registry().find(peak.toStdString())){runtime.registry().publish(s->id,{.12,.12,inputhub::Clock::now(),true,1});runtime.registry().publish(s->id,{.01,.01,inputhub::Clock::now(),true,1});}
        });
        QTimer::singleShot(650,&app,[&,probe,click,peak]{
            std::cout<<"ROUND5_STEP auto-stop\n"<<std::flush;
            probe->ok=creative.selected().value("autoLearning").toBool()&&click("editorAutoButton")&&probe->ok;
            probe->highest=creative.selected().value("highestValue").toDouble();probe->ok=std::abs(probe->highest-.12)<1e-10&&probe->ok;
            const auto raw=runtime.registry().find(peak.toStdString());probe->ok=raw&&std::get<double>(*raw->sample.raw_value)==.01&&probe->ok;
        });
        QTimer::singleShot(1000,&app,[&,save,find]{save("auto",qobject_cast<QQuickWindow*>(find("signalEditor")));if(auto* w=qobject_cast<QQuickWindow*>(find("signalEditor")))w->close();if(auto* p=find("inputSetup")){p->setProperty("tab",1);QMetaObject::invokeMethod(p,"open");}});
        QTimer::singleShot(1300,&app,[&,probe,click,find]{
            std::cout<<"ROUND5_STEP orientation\n"<<std::flush;
            probe->ok=click("flipH_camera")&&click("flipV_camera")&&probe->ok;
            if(auto* slider=find("persistenceSlider")){slider->setProperty("value",2.4);probe->ok=QMetaObject::invokeMethod(slider,"moved")&&probe->ok;}else probe->ok=false;
            probe->ok=perception.imageFlips().value("camera").toMap().value("horizontal").toBool()&&perception.imageFlips().value("camera").toMap().value("vertical").toBool()&&std::abs(perception.persistenceSeconds()-2.4)<1e-8&&probe->ok;
        });
        QTimer::singleShot(1650,&app,[&,save,find]{save("analysis");if(auto* p=find("inputSetup"))p->setProperty("tab",0);});
        QTimer::singleShot(1950,&app,[&,probe,click]{std::cout<<"ROUND5_STEP infrared\n"<<std::flush;probe->ok=click("irMotionSelect")&&probe->ok;for(const auto& stream:{"camera","motion","spectrum"})creative.setPreview(stream,false);creative.setPreview("leap_ir_a",true);creative.setPreview("leap_ir_b",true);creative.setPreview("leap_ir_a_motion",true);std::cout<<"ROUND5_STEP infrared-ready\n"<<std::flush;});
        QTimer::singleShot(2400,&app,[&,save,find,peak]{save("inputs");if(auto* p=find("inputSetup"))QMetaObject::invokeMethod(p,"close");creative.checkData(peak,false);creative.setSourceFilter("leap");creative.selectSignal("/ih/v1/source/leap/orion/infrared/a/motion/energy");creative.setDataFolded(true);});
        QTimer::singleShot(5000,&app,[&,probe,save]{
            std::cout<<"ROUND5_STEP verify\n"<<std::flush;
            save("infrared");const auto a=runtime.registry().find("/ih/v1/source/leap/orion/infrared/a/motion/energy"),b=runtime.registry().find("/ih/v1/source/leap/orion/infrared/b/motion/energy");
            const auto first=perception.imageWithTime("leap_ir_a"),second=perception.imageWithTime("leap_ir_b");
            probe->ok=a&&b&&a->sample.valid&&b->sample.valid&&a->updates>5&&b->updates>5&&!first.first.isNull()&&!second.first.isNull()&&runtime.rejected()==0&&probe->ok;
            std::cout<<(probe->ok?"ROUND5_UI_PASS":"ROUND5_UI_FAIL")<<" highest="<<probe->highest<<" persistence="<<perception.persistenceSeconds()<<" console="<<inputhub::platform::RuntimeSupport::hasConsoleWindow()<<" IR="<<(app.arguments().contains("--real-ir")?"native":"fixture")<<" a_updates="<<(a?a->updates:0)<<" b_updates="<<(b?b->updates:0)<<" rejected="<<runtime.rejected()<<'\n';app.exit(probe->ok?0:3);
        });
    }
    if(app.arguments().contains("--round4-probe")){
        struct Probe {bool ok{true};inputhub::Timestamp original{};};auto probe=std::make_shared<Probe>();
        const QString peak="/ih/v1/source/audio/microphone/peak",grid="/ih/v1/source/video/camera/grid/0/0/energy",axis="/ih/v1/source/video/camera/motion/balance_x";
        auto find=[&](const char* name)->QObject* {
            auto* root=view.rootObjects().first();
            if(auto* object=root->findChild<QObject*>(name))return object;
            // Repeater delegates belong to the visual tree rather than the root's QObject tree.
            std::function<QQuickItem*(QQuickItem*)> visit=[&](QQuickItem* item)->QQuickItem* {
                if(item->objectName()==name)return item;
                for(auto* child:item->childItems())if(auto* result=visit(child))return result;
                return nullptr;
            };
            if(auto* window=qobject_cast<QQuickWindow*>(root))if(auto* result=visit(window->contentItem()))return result;
            for(auto* window:root->findChildren<QQuickWindow*>())if(auto* result=visit(window->contentItem()))return result;
            return nullptr;
        };
        auto click=[find,&creative](const char* name){auto* button=find(name);const bool ok=button&&button->property("enabled").toBool()&&QMetaObject::invokeMethod(button,"clicked");std::cout<<"ROUND4_CLICK "<<name<<" ok="<<ok<<" selected_only="<<creative.dataFolded()<<'\n';return ok;};
        auto move=[find](const char* name,double value){auto* slider=find(name);if(!slider||!slider->property("enabled").toBool())return false;slider->setProperty("value",value);return QMetaObject::invokeMethod(slider,"moved");};
        auto output=[&](const QString& path){for(const auto& r:routing.monitors())if(r.source_path==path.toStdString()&&r.output)return std::get<double>(*r.output);return -999.;};
        const auto capture_index=app.arguments().indexOf("--capture");const QString capture=capture_index>=0?app.arguments().value(capture_index+1):QString{};
        auto save=[&,capture](const QString& tag,QQuickWindow* target=nullptr){if(capture.isEmpty())return;auto* window=target?target:qobject_cast<QQuickWindow*>(view.rootObjects().first());if(window)window->grabWindow().save(capture+"-"+tag+".png");};
        QTimer::singleShot(200,&app,[&,probe,peak,grid,axis,click]{
            if(auto* popup=view.rootObjects().first()->findChild<QObject*>("inputSetup"))QMetaObject::invokeMethod(popup,"close");
            creative.checkGroup("/ih/v1/",false);creative.setSourceFilter("");creative.setDataFolded(true);
            const QStringList paths{peak,grid,axis};const double values[]{.02,.4,-.2};probe->original=inputhub::Clock::now();
            for(int i=0;i<3;++i){creative.checkData(paths[i],true);if(video_input_index<0||i==0)if(auto s=runtime.registry().find(paths[i].toStdString()))runtime.registry().publish(s->id,{values[i],values[i],probe->original,true,1});}
            creative.addCheckedOscRoutes("127.0.0.1",9234);creative.selectSignal(peak);probe->ok=click("editDataButton")&&click("monitorOutButton")&&probe->ok;
        });
        QTimer::singleShot(600,&app,[&,probe,click]{probe->ok=diagnostics->signalModel()->rowCount()==3&&diagnostics->routeModel()->rowCount()==3&&click("editorNormalizeButton")&&probe->ok;});
        QTimer::singleShot(850,&app,[&,probe,peak,click,move,output]{
            probe->ok=std::abs(output(peak)-1)<1e-8&&probe->ok;
            auto* lo=view.rootObjects().first()->findChild<QObject*>("editorRangeMin");auto* hi=view.rootObjects().first()->findChild<QObject*>("editorRangeMax");
            if(lo&&hi){lo->setProperty("text","0");hi->setProperty("text","0.08");}else probe->ok=false;
            probe->ok=click("editorSetRange")&&move("curveSlider",.5)&&probe->ok;
        });
        QTimer::singleShot(1100,&app,[&,probe,peak,grid,axis,move,output]{
            probe->ok=std::abs(output(peak)-.5)<1e-8&&probe->ok;
            if(video_input_index<0)probe->ok=std::abs(output(grid)-.4)<1e-8&&std::abs(output(axis)+.2)<1e-8&&probe->ok;
            probe->ok=move("gainSlider",2)&&probe->ok;
        });
        QTimer::singleShot(1300,&app,[&,probe,peak,click,move,output]{probe->ok=std::abs(output(peak)-std::sqrt(.5))<1e-8&&click("gateButton")&&move("gateSlider",.8)&&probe->ok;});
        QTimer::singleShot(1600,&app,[&,probe,peak,grid,save,output]{probe->ok=output(peak)==0&&probe->ok;save("editor",view.rootObjects().first()->findChild<QQuickWindow*>("signalEditor"));creative.setGate(false,.8);creative.checkData(grid,false);});
        QTimer::singleShot(1900,&app,[&,probe,grid,click]{
            bool paused=false;for(const auto& r:routing.monitors())if(r.source_path==grid.toStdString())paused=!r.enabled;
            probe->ok=paused&&diagnostics->signalModel()->rowCount()==2&&diagnostics->routeModel()->rowCount()==2&&click("selectedDataButton")&&probe->ok;
        });
        QTimer::singleShot(2150,&app,[&,probe,click]{probe->ok=diagnostics->signalModel()->rowCount()>3&&diagnostics->routeModel()->rowCount()==3&&click("outputSelectedOnly")&&probe->ok;});
        QTimer::singleShot(2400,&app,[&,probe,save]{probe->ok=diagnostics->signalModel()->rowCount()==2&&diagnostics->routeModel()->rowCount()==2&&probe->ok;save("outputs",view.rootObjects().first()->findChild<QQuickWindow*>("outputMonitor"));
            if(auto* editor=view.rootObjects().first()->findChild<QQuickWindow*>("signalEditor"))editor->close();
            if(auto* monitor=view.rootObjects().first()->findChild<QQuickWindow*>("outputMonitor"))monitor->close();
            creative.setPreview("spectrum",false);creative.setPreview("grid",true);perception.setFlowEnabled(true);creative.setPreview("flow",true);perception.setProfile(0);
            if(auto* popup=view.rootObjects().first()->findChild<QObject*>("inputSetup")){popup->setProperty("tab",0);QMetaObject::invokeMethod(popup,"open");}
        });
        QTimer::singleShot(2750,&app,[&,probe,save,click,find]{
            save("inputs");auto* button=find("family_camera");
            probe->ok=button&&button->property("text").toString()==(video_input_index>=0?"ON":"OFF")&&probe->ok;
            if(video_input_index>=0)probe->ok=click("family_camera")&&!video.status().running&&probe->ok;
        });
        QTimer::singleShot(2950,&app,[&,probe,click]{if(video_input_index>=0)probe->ok=click("family_camera")&&video.status().running&&probe->ok;if(auto* p=view.rootObjects().first()->findChild<QObject*>("inputSetup"))p->setProperty("tab",1);});
        QTimer::singleShot(3150,&app,[&,probe,save,click]{save("analysis");probe->ok=click("followInputButton")&&!perception.followInput()&&click("followInputButton")&&perception.followInput()&&probe->ok;if(auto* p=view.rootObjects().first()->findChild<QObject*>("inputSetup"))p->setProperty("tab",2);});
        QTimer::singleShot(3500,&app,[&,save]{save("selection");if(auto* p=view.rootObjects().first()->findChild<QObject*>("inputSetup"))QMetaObject::invokeMethod(p,"close");view.rootObjects().first()->setProperty("creativeMode",false);});
        QTimer::singleShot(3800,&app,[&,probe,save]{probe->ok=diagnostics->signalModel()->rowCount()==2&&probe->ok;save("advanced");view.rootObjects().first()->setProperty("creativeMode",true);});
        QTimer::singleShot(4150,&app,[&,probe,save,click]{save("workspace");probe->ok=click("helpButton")&&probe->ok;for(auto* w:view.rootObjects().first()->findChildren<QQuickWindow*>("helpWindow"))if(w->isVisible())QMetaObject::invokeMethod(w,"openTopic",Q_ARG(QVariant,QVariant("grid")));});
        QTimer::singleShot(4700,&app,[&,probe,peak,save]{
            bool help_visible=false;for(auto* w:view.rootObjects().first()->findChildren<QQuickWindow*>("helpWindow"))if(w->isVisible()){help_visible=true;save("help",w);}
            const auto raw=runtime.registry().find(peak.toStdString());probe->ok=help_visible&&creative.helpText("grid").contains("Grid")&&raw&&raw->sample.timestamp==probe->original&&std::get<double>(*raw->sample.raw_value)==.02&&runtime.rejected()==0&&probe->ok;
            std::cout<<(probe->ok?"ROUND4_UI_PASS":"ROUND4_UI_FAIL")<<" selected="<<creative.checkedPaths().size()<<" visible_signals="<<diagnostics->signalModel()->rowCount()<<" visible_routes="<<diagnostics->routeModel()->rowCount()<<" rejected="<<runtime.rejected()<<'\n';app.exit(probe->ok?0:3);
        });
    }
    if(app.arguments().contains("--round3-probe")){
        struct Probe {bool ok{true};inputhub::Timestamp original{};};auto probe=std::make_shared<Probe>();
        auto click=[&](const char* name){auto* button=view.rootObjects().first()->findChild<QObject*>(name);if(!button)return false;
            if(button->property("checkable").toBool())button->setProperty("checked",!button->property("checked").toBool());return QMetaObject::invokeMethod(button,"clicked");};
        QTimer::singleShot(200,&app,[&,probe,click]{
            if(auto* popup=view.rootObjects().first()->findChild<QObject*>("inputSetup"))QMetaObject::invokeMethod(popup,"close");
            const QStringList paths{"/ih/v1/source/audio/microphone/peak","/ih/v1/source/video/camera/grid/0/0/energy","/ih/v1/source/video/camera/motion/balance_x"};
            const double values[]{.02,.4,-.2};probe->original=inputhub::Clock::now();
            for(int i=0;i<paths.size();++i){creative.checkData(paths[i],true);if(auto s=runtime.registry().find(paths[i].toStdString())){
                // With a real decoded clip, only the inactive audio fixture is
                // injected. Video analysis owns its original timestamps.
                if(video_input_index<0||i==0)runtime.registry().publish(s->id,{values[i],values[i],probe->original,true,1});
            }else probe->ok=false;}
            creative.addCheckedOscRoutes("127.0.0.1",9233);creative.selectSignal(paths[0]);
            probe->ok=click("normalizeButton")&&click("monitorOutButton")&&click("foldSourcesButton")&&probe->ok;
        });
        if(video_input_index>=0){
            QTimer::singleShot(900,&app,[&,probe,click]{probe->ok=creative.duration()>3&&creative.playing()&&click("playButton")&&probe->ok;});
            QTimer::singleShot(1200,&app,[&,probe]{probe->ok=creative.paused()&&probe->ok;creative.seek(1.5);});
            QTimer::singleShot(1500,&app,[probe,click]{probe->ok=click("speedButton")&&probe->ok;});
            QTimer::singleShot(1800,&app,[&,probe,click]{probe->ok=std::abs(creative.speed()-2)<.01&&std::abs(creative.position()-1.5)<.2&&click("speedButton")&&click("playButton")&&probe->ok;});
            QTimer::singleShot(2300,&app,[&,probe,click]{probe->ok=std::abs(creative.speed()-3)<.01&&!creative.paused()&&click("stopButton")&&probe->ok;});
            QTimer::singleShot(2600,&app,[&,probe,click]{probe->ok=!creative.playing()&&creative.position()<.05&&click("playButton")&&probe->ok;});
            QTimer::singleShot(2900,&app,[&,probe,click]{probe->ok=creative.playing()&&click("loopButton")&&probe->ok;});
            QTimer::singleShot(3200,&app,[&,probe,click]{probe->ok=!creative.loop()&&click("loopButton")&&probe->ok;});
            QTimer::singleShot(3400,&app,[&,probe]{const auto capture=app.arguments().indexOf("--capture");
                if(capture>=0&&capture+1<app.arguments().size()){const auto path=app.arguments()[capture+1]+".ihub";probe->ok=creative.saveProject(path)&&creative.loadProject(path)&&probe->ok;}});
        }
        QTimer::singleShot(3800,&app,[&,probe]{
            auto* monitor=view.rootObjects().first()->findChild<QQuickWindow*>("outputMonitor");
            probe->ok=monitor&&monitor->isVisible()&&creative.sourcesFolded()&&probe->ok;
            bool peak_ok=false;for(const auto& row:diagnostics->routeRows()){const auto r=row.toMap();if(r.value("source").toString()=="/ih/v1/source/audio/microphone/peak"){
                peak_ok=r.value("hasOutput").toBool()&&r.value("held").toBool()&&std::abs(r.value("outputNumeric").toDouble()-1)<1e-8;
                const auto history=r.value("history").toList();for(int i=3;i<history.size();++i)peak_ok=peak_ok&&history[i].isValid()&&!history[i].isNull();}}
            probe->ok=probe->ok&&peak_ok;
            for(int i=0;i<diagnostics->sourceModel()->rowCount();++i)probe->ok=probe->ok&&diagnostics->sourceModel()->data(diagnostics->sourceModel()->index(i,0),Qt::UserRole).toMap().value("running").toBool();
            const auto input=runtime.registry().find("/ih/v1/source/audio/microphone/peak");probe->ok=probe->ok&&input&&input->sample.timestamp==probe->original&&std::abs(std::get<double>(*input->sample.raw_value)-.02)<1e-8;
            if(video_input_index>=0)probe->ok=probe->ok&&creative.loop()&&creative.playing();
            probe->ok=probe->ok&&runtime.rejected()==0;
            const auto capture=app.arguments().indexOf("--capture");if(capture>=0&&capture+1<app.arguments().size()){
                if(auto* window=qobject_cast<QQuickWindow*>(view.rootObjects().first()))window->grabWindow().save(app.arguments()[capture+1]);
                if(monitor)monitor->grabWindow().save(app.arguments()[capture+1]+".out.png");}
            std::cout<<(probe->ok?"ROUND3_UI_PASS":"ROUND3_UI_FAIL")<<" routes="<<diagnostics->routeModel()->rowCount()<<" held_normalized="<<peak_ok<<" video_controls="<<(video_input_index>=0)<<'\n';app.exit(probe->ok?0:3);
        });
    }
    if(app.arguments().contains("--round2-probe")){
        auto alive=std::make_shared<int>(0);auto toggles=std::make_shared<int>(0);
        auto* heartbeat=new QTimer(&app);QObject::connect(heartbeat,&QTimer::timeout,&app,[alive]{++*alive;});heartbeat->start(20);
        QTimer::singleShot(200,&app,[&]{if(auto* popup=view.rootObjects().first()->findChild<QObject*>("inputSetup"))QMetaObject::invokeMethod(popup,"close");
            creative.checkData("/ih/v1/source/audio/microphone/peak",true);creative.checkGroup("/ih/v1/source/video/camera/grid/",true);
            creative.setPreview("spectrum",false);creative.setPreview("grid",true);creative.movePreview("grid",-1);creative.floatPreview("motion",true);
        });
        auto* toggle=new QTimer(&app);QObject::connect(toggle,&QTimer::timeout,&app,[&,toggles,toggle]{if(*toggles>=40){toggle->stop();return;}const bool active=*toggles%2==0;
            for(auto* source:sources)if(source->status().type=="leap_orion"||source->status().type=="leap_gestures")creative.setSourceEnabled(QString::fromStdString(source->status().id),active);++*toggles;
        });toggle->start(70);
        QTimer::singleShot(3200,&app,[&]{if(auto* window=view.rootObjects().first()->findChild<QQuickWindow*>("preview_motion"))window->close();});
        QTimer::singleShot(3500,&app,[&]{creative.setPreview("motion",true);});
        QTimer::singleShot(4200,&app,[&,alive,toggles]{const auto frame=video.frames().latest();bool ok=*alive>100&&*toggles==40&&creative.floatingStreams().contains("motion")&&creative.previewStreams().contains("grid");
            if(video_input_index>=0)ok=ok&&frame&&frame->sequence>15;
            const auto capture=app.arguments().indexOf("--capture");if(capture>=0&&capture+1<app.arguments().size())if(auto* window=qobject_cast<QQuickWindow*>(view.rootObjects().first()))window->grabWindow().save(app.arguments()[capture+1]);
            std::cout<<(ok?"ROUND2_UI_PASS":"ROUND2_UI_FAIL")<<" ui_ticks="<<*alive<<" leap_transitions="<<*toggles<<" media_frames="<<(frame?frame->sequence:0)<<'\n';app.exit(ok?0:3);
        });
    }
    if(app.arguments().contains("--corrections-probe")){
        struct Probe {bool ok{true};QPointer<QObject> sources,signal_list;double source_y{},signal_y{};};
        auto probe=std::make_shared<Probe>();
        for(const auto* source:sources)probe->ok=probe->ok&&!source->status().running;
        const auto capture_index=app.arguments().indexOf("--capture");
        const auto capture=capture_index>=0&&capture_index+1<app.arguments().size()?app.arguments()[capture_index+1]:QString{};
        QTimer::singleShot(300,&app,[&,probe,capture]{
            auto* window=view.rootObjects().first();auto* popup=window->findChild<QObject*>("inputSetup");
            probe->ok=probe->ok&&popup&&popup->property("visible").toBool();
            if(!capture.isEmpty())if(auto* quick=qobject_cast<QQuickWindow*>(window))quick->grabWindow().save(capture);
            if(popup)QMetaObject::invokeMethod(popup,"close");
            creative.setDataFolded(false);creative.setSourceEnabled("a",true);creative.setSourceEnabled("b",true);creative.setSourceFilter("");
        });
        QTimer::singleShot(700,&app,[&,probe]{
            auto* window=view.rootObjects().first();probe->sources=window->findChild<QObject*>("sourceList");probe->signal_list=window->findChild<QObject*>("signalList");
            if(!probe->sources||!probe->signal_list){probe->ok=false;return;}
            probe->sources->setProperty("contentY",140.);probe->signal_list->setProperty("contentY",140.);
        });
        QTimer::singleShot(900,&app,[probe]{
            if(!probe->sources||!probe->signal_list){probe->ok=false;return;}
            probe->source_y=probe->sources->property("contentY").toDouble();probe->signal_y=probe->signal_list->property("contentY").toDouble();
            probe->ok=probe->ok&&probe->source_y>50&&probe->signal_y>50;
        });
        QTimer::singleShot(2200,&app,[&,probe,capture]{
            if(!probe->sources||!probe->signal_list)probe->ok=false;
            else probe->ok=probe->ok&&std::abs(probe->sources->property("contentY").toDouble()-probe->source_y)<1
                &&std::abs(probe->signal_list->property("contentY").toDouble()-probe->signal_y)<1;
            if(!capture.isEmpty())if(auto* quick=qobject_cast<QQuickWindow*>(view.rootObjects().first()))quick->grabWindow().save(capture+".workspace.png");
            std::cout<<(probe->ok?"CORRECTIONS_UI_PASS":"CORRECTIONS_UI_FAIL")<<" source_scroll="<<probe->source_y<<" signal_scroll="<<probe->signal_y<<'\n';
            app.exit(probe->ok?0:3);
        });
    }
    if(app.arguments().contains("--perception-probe")){
        const auto cpu_start=support.cpuSeconds();const auto start=inputhub::Clock::now();
        QTimer::singleShot(2000,&app,[&]{perception.learnBackground();});
        QTimer::singleShot(15000,&app,[&,cpu_start,start]{
            const auto seconds=(inputhub::Clock::now()-start)/1e9;
            std::cout<<"PROFILE "<<perception.profile()<<" CPU_one_core_percent "<<(support.cpuSeconds()-cpu_start)/seconds*100<<" logical_cpus "<<std::thread::hardware_concurrency()<<'\n';
            for(auto* source:sources){const auto s=source->status();std::cout<<"SOURCE "<<s.id<<" connected="<<s.connected<<" hz="<<s.update_hz<<" drops="<<s.dropped<<" error="<<s.error<<'\n';}
            for(const auto& s:runtime.registry().snapshot())if(s.descriptor.metadata.contains("analysis")&&(s.descriptor.path.ends_with("/rms")||s.descriptor.path.ends_with("/presence")||s.descriptor.path.ends_with("/50ms/actual_delay")))
                std::cout<<"SIGNAL "<<s.descriptor.path<<" valid="<<s.sample.valid<<" updates="<<s.updates<<" confidence="<<s.sample.confidence<<'\n';
            std::cout<<"REJECTED "<<runtime.rejected()<<'\n';
            for(auto [id,count]:runtime.rejected_by_source())if(count)std::cout<<"REJECTED_SOURCE "<<id<<" "<<count<<'\n';
            const auto index=app.arguments().indexOf("--capture");
            if(index>=0&&index+1<app.arguments().size())if(auto* window=qobject_cast<QQuickWindow*>(view.rootObjects().first()))window->grabWindow().save(app.arguments()[index+1]);
            app.quit();
        });
    }
    if (app.arguments().contains("--smoke-test")) {
        QTimer::singleShot(700, &app, [&] {
            view.rootObjects().first()->setProperty("showRoutes",true);
            smoke_ok = runtime.registry().snapshot()[0].updates > 5;
            diagnostics->toggleSource(0);
        });
        QTimer::singleShot(1000, &app, [&] {
            if(!app.arguments().contains("--routes"))view.rootObjects().first()->setProperty("showRoutes",false);
            const auto snapshot = runtime.registry().snapshot();
            smoke_ok = smoke_ok && !snapshot[0].sample.valid && snapshot[9].sample.valid;
            diagnostics->reconnectSource(0);
        });
        QTimer::singleShot(1800, &app, [&] {
            const auto snapshot = runtime.registry().snapshot();
            smoke_ok = smoke_ok && snapshot[0].sample.valid && !runtime.registry().events_since(0).events.empty();
            const auto index = app.arguments().indexOf("--capture");
            if (index >= 0 && index + 1 < app.arguments().size()) {
                auto* window = qobject_cast<QQuickWindow*>(view.rootObjects().first());
                smoke_ok = smoke_ok && window && window->grabWindow().save(app.arguments()[index + 1]);
            }
            if (auto* window = qobject_cast<QQuickWindow*>(view.rootObjects().first())) window->close();
            else app.exit(1);
        });
    }
    if(app.arguments().contains("--routing-probe")){
        const auto index=app.arguments().indexOf("--probe-seconds");
        const auto seconds=index>=0&&index+1<app.arguments().size()?std::clamp(app.arguments()[index+1].toInt(),2,120):15;
        QTimer::singleShot(seconds*1000,&app,[&]{
            for(const auto& m:routing.monitors())std::cout<<"ROUTE "<<m.id<<" updates="<<m.updates
                <<" drops="<<m.drops<<" errors="<<m.errors<<" hz="<<m.hz
                <<" destination="<<m.destination.detail<<" sent="<<m.destination.sent<<'\n';
            for(const auto* source:sources){const auto s=source->status();
                if(s.id=="camera"||s.id=="orion"||s.id=="legacy"||s.id=="leap_analysis"||s.id=="midi")
                    std::cout<<"PROBE_SOURCE "<<s.id<<" connected="<<s.connected<<" hz="<<s.update_hz
                        <<" dropped="<<s.dropped<<" error="<<s.error<<'\n';}
#ifdef INPUTHUB_HAS_SPOUT
            for(const auto& m:spout.statuses())std::cout<<"MEDIA "<<m.stream<<" frames="<<m.frames
                <<" failures="<<m.failures<<" connected="<<m.connected<<" hz="<<m.hz<<" error="<<m.error<<'\n';
#endif
            for(const auto& s:runtime.registry().snapshot())if(s.descriptor.path=="/ih/v1/source/video/camera/motion/energy"
                ||s.descriptor.path=="/ih/v1/interaction/focus_x"
                ||s.descriptor.path=="/ih/v1/event/leap/orion/semantic/a/pinch_on"
                ||(s.descriptor.path.starts_with("/ih/v1/event/midi/")&&
                    (s.descriptor.path.ends_with("/channel/0/note_on")||s.descriptor.path.ends_with("/channel/0/note_off"))))
                std::cout<<"PROBE_SIGNAL "<<s.descriptor.path<<" updates="<<s.updates<<" valid="<<s.sample.valid<<'\n';
            std::cout<<"REJECTED "<<runtime.rejected()<<'\n';app.quit();
        });
    }
    bool phase5_ok=true;
    std::unique_ptr<QTemporaryDir> phase5_dir;
    if(app.arguments().contains("--phase5-probe")){
        phase5_dir=std::make_unique<QTemporaryDir>(QDir::current().filePath("phase5-probe-XXXXXX"));
        phase5_ok=phase5_dir->isValid();
        const auto project=phase5_dir->path()+"/probe.ihub";
        const auto recording=phase5_dir->path()+"/probe.ihrec";
        QTimer::singleShot(100,&app,[&]{
            creative.beginLearn("osc");
            learn_osc_channel->publish(learn_osc_id,{.7,{},inputhub::Clock::now(),true,1});
        });
        QTimer::singleShot(600,&app,[&]{
            if(creative.selectedPath()!="/ih/v1/source/osc/probe/fader")
                std::cerr<<"OSC Learn selected "<<creative.selectedPath().toStdString()<<'\n';
            phase5_ok=phase5_ok&&creative.selectedPath()=="/ih/v1/source/osc/probe/fader";
            creative.beginLearn("midi");
            learn_midi_channel->publish(learn_midi_id,{.5,{},inputhub::Clock::now(),true,1});
        });
        QTimer::singleShot(1100,&app,[&]{
            if(creative.selectedPath()!="/ih/v1/source/midi/probe/cc_20")
                std::cerr<<"MIDI Learn selected "<<creative.selectedPath().toStdString()<<'\n';
            phase5_ok=phase5_ok&&creative.selectedPath()=="/ih/v1/source/midi/probe/cc_20";
        });
        QTimer::singleShot(1200,&app,[&,project,recording]{
            creative.selectSignal("/ih/v1/source/synthetic/a/sine");
            creative.renameSignal("Performance pulse");creative.setRole("energy");
            creative.setNormalize(true);creative.setInvert(true);creative.setSmooth(.05);
            creative.addOscRoute("127.0.0.1",9012,"/ih/v1/demo/pulse");
            const auto saved=creative.saveProject(project);
            if(!saved)std::cerr<<"Phase 5 project save failed: "<<creative.message().toStdString()<<" path="<<project.toStdString()<<'\n';
            phase5_ok=phase5_ok&&saved;
            creative.startRecording(recording);
            if(!creative.recording())std::cerr<<"Phase 5 recording start failed: "<<creative.message().toStdString()<<" path="<<recording.toStdString()<<'\n';
        });
        QTimer::singleShot(2500,&app,[&,project,recording]{
            creative.stopRecording();
            QFile recorded(recording);phase5_ok=phase5_ok&&recorded.open(QIODevice::ReadOnly);
            if(recorded.isOpen()){
                const auto bytes=recorded.readAll();
                phase5_ok=phase5_ok&&bytes.contains("input-hub-recording")&&bytes.contains("\"kind\":\"sample\"")
                    &&bytes.contains("/ih/v1/event/synthetic/a/trigger")&&bytes.contains("\"dropped\":\"0\"");
            }
            if(!phase5_ok)std::cerr<<"Phase 5 recording validation failed\n";
            const auto project_loaded=creative.loadProject(project);
            const auto recording_loaded=creative.loadRecording(recording);
            if(!project_loaded||!recording_loaded)std::cerr<<"Phase 5 reload failed: project="<<project_loaded<<" recording="<<recording_loaded<<'\n';
            phase5_ok=phase5_ok&&project_loaded&&recording_loaded;
            creative.play();
        });
        QTimer::singleShot(2800,&app,[&]{
            creative.pause();creative.seek(.2);creative.setSpeed(2);creative.setLoop(true);creative.pause();
        });
        QTimer::singleShot(4000,&app,[&]{
            const auto signal=runtime.registry().find("/ih/v1/source/synthetic/a/sine");
            if(!signal||signal->updates<=100)std::cerr<<"Phase 5 signal update count="<<(signal?signal->updates:0)<<'\n';
            phase5_ok=phase5_ok&&signal&&signal->updates>100;
            bool routed=false;for(const auto& m:routing.monitors())
                if(m.id=="synthetic_demo_osc"&&m.updates>0)routed=true;
            if(!routed)std::cerr<<"Phase 5 demo route inactive\n";
            phase5_ok=phase5_ok&&routed;
            bool restored_route=false;for(const auto& config:routing.configs())
                if(config.address=="/ih/v1/demo/pulse"&&config.processors.size()>=3)
                    if(auto out=std::dynamic_pointer_cast<inputhub::outputs::OscDestination>(config.destination))
                        restored_route=out->host()=="127.0.0.1"&&out->port()==9012;
            if(!restored_route)std::cerr<<"Phase 5 saved route was not restored\n";
            if(!creative.playing())std::cerr<<"Phase 5 replay stopped unexpectedly\n";
            phase5_ok=phase5_ok&&restored_route&&creative.playing();
            const auto policies=interaction.policies();const auto role=policies.find("energy");
            if(role==policies.end()||role->second.candidates.empty()||role->second.candidates.front().path!="/ih/v1/source/synthetic/a/sine")
                std::cerr<<"Phase 5 semantic role was not restored\n";
            phase5_ok=phase5_ok&&role!=policies.end()&&!role->second.candidates.empty()
                &&role->second.candidates.front().path=="/ih/v1/source/synthetic/a/sine";
            creative.setLoop(false);creative.stopReplay();app.quit();
        });
    }
    const int result = app.exec();
    if (app.arguments().contains("--smoke-test")) {
        for (const auto& signal : runtime.registry().snapshot()) smoke_ok = smoke_ok && !signal.sample.valid;
        std::cout << "QML lifecycle smoke: " << (smoke_ok ? "PASS" : "FAIL") << '\n';
    }
    if(app.arguments().contains("--phase5-probe"))
        std::cout<<"Phase 5 synthetic workflow: "<<(phase5_ok?"PASS":"FAIL")<<'\n';
    return smoke_ok&&phase5_ok?result:2;
}

