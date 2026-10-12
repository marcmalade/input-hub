#include "inputhub/analysis/perception.hpp"
#include "inputhub/analysis/face_inference.hpp"
#include "inputhub/sources/synthetic.hpp"
#include <QGuiApplication>
#include <QPainter>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>
using namespace inputhub;
using namespace std::chrono_literals;
void require(bool b,const char* message){if(!b)throw std::runtime_error(message);}
template<class F> void waitFor(F test,int timeout=3000){const auto until=Clock::now()+timeout*1'000'000LL;while(!test()){
    if(Clock::now()>until)throw std::runtime_error("Timed out waiting for analysis");QCoreApplication::processEvents();std::this_thread::sleep_for(5ms);}}
void infrared_test(){
    Engine engine;VideoSource video(engine.registry(),engine.create_channel("camera"));AudioSource audio(engine.registry(),engine.create_channel("microphone"));
    std::atomic<std::shared_ptr<const StereoInfraredFrame>> input;std::atomic<int> reads{};
    Perception perception(engine,video,audio,{},[&]{++reads;return input.load();});
    const QString root="/ih/v1/source/leap/orion/infrared/";
    require(engine.registry().find((root+"a/motion/energy").toStdString()).has_value()&&engine.registry().find((root+"b/scene/luminance").toStdString()).has_value(),"IR data catalogue unavailable before source startup");
    perception.selectData({root+"a/motion/x",root+"b/motion/x",root+"a/grid/0/0/energy"},true);
    perception.setPreviewStreams({"leap_ir_a","leap_ir_b","leap_ir_a_motion","leap_ir_a_grid"});perception.setProfile(0);
    engine.start();auto workers=perception.sources();for(auto* w:workers)if(w->status().id.starts_with("leap_ir_"))w->start();
    std::uint64_t sequence=0;
    auto feed=[&](bool bright){auto f=std::make_shared<StereoInfraredFrame>();f->timestamp=Clock::now();f->sequence=++sequence;f->source_time_ns=123456;
        for(int side=0;side<2;++side){f->images[side]=QImage(160,80,QImage::Format_Grayscale8);f->images[side].fill(0);if(bright){QPainter p(&f->images[side]);p.fillRect(side?20:110,side?15:50,24,16,Qt::white);}}
        input.store(f);QCoreApplication::processEvents();std::this_thread::sleep_for(65ms);};
    auto signal=[&](const QString& path){return engine.registry().find(path.toStdString());};
    for(int i=0;i<6;++i)feed(i%2);
    auto a=signal(root+"a/motion/x"),b=signal(root+"b/motion/x");
    require(a&&b&&a->sample.valid&&b->sample.valid&&std::get<double>(a->sample.value)>.65&&std::get<double>(b->sample.value)<.3,"independent stereo IR motion positions");
    const auto raw=input.load();auto image=perception.imageWithTime("leap_ir_a");
    require(image.first==raw->images[0]&&image.second==raw->timestamp,"IR RAW pixels or source timestamp altered");
    require(!perception.image("leap_ir_a_grid").isNull()&&!perception.image("leap_ir_a_motion").isNull(),"IR data previews missing");
    perception.setImageFlip("leap_ir_a",true,true);image=perception.imageWithTime("leap_ir_a");
    require(image.first==raw->images[0].mirrored(true,true)&&input.load()->images[0]==raw->images[0],"IR flip changed RAW image");
    for(int i=0;i<6;++i)feed(i%2);
    a=signal(root+"a/motion/x");b=signal(root+"b/motion/x");
    require(a->sample.valid&&std::get<double>(a->sample.value)<.3&&std::get<double>(b->sample.value)<.3,"IR analysis did not follow independent horizontal flip");
    require(a->sample.timestamp<=input.load()->timestamp&&a->sample.timestamp>raw->timestamp,"IR analysis re-timed or reused old frames");
    auto vertical=signal(root+"a/motion/y");require(vertical&&vertical->sample.valid&&std::get<double>(vertical->sample.value)<.4,"IR vertical analysis flip ineffective");
    perception.setPersistenceSeconds(2.5);perception.setPersistenceSeconds(0);require(perception.persistenceSeconds()==2.5,"persistence bounds ineffective");
    input.store(nullptr);waitFor([&]{return !signal(root+"a/motion/x")->sample.valid&&perception.image("leap_ir_a").isNull();});
    for(int i=0;i<4;++i)feed(i%2);require(signal(root+"a/motion/x")->sample.valid,"IR recovery failed");
    perception.selectData({},true);perception.setPreviewStreams({});waitFor([&]{return perception.image("leap_ir_a").isNull();});
    const auto count=reads.load();const auto updates=signal(root+"a/motion/x")->updates;for(int i=0;i<3;++i)feed(i%2);
    require(reads==count&&signal(root+"a/motion/x")->updates==updates,"unselected IR still scanned or published");
    for(auto* w:workers)w->stop();engine.stop();require(engine.rejected()==0,"IR timestamps rejected");
    std::cout<<"PASS stereo IR data, raw ownership/timestamps, independent flips, demand stop and software loss/recovery\n";
}
void still_image_test(){
    QTemporaryDir dir;require(dir.isValid(),"image fixture directory");
    QImage original(160,80,QImage::Format_RGB32);original.fill(Qt::black);{QPainter painter(&original);painter.fillRect(0,0,80,40,Qt::white);}
    const auto path=dir.filePath("asymmetric.png");require(original.save(path),"save PNG input");
    Engine engine;VideoSource video(engine.registry(),engine.create_channel("camera"));AudioSource audio(engine.registry(),engine.create_channel("microphone"));
    video.configure({{"file_path",path.toStdString()}});Perception perception(engine,video,audio);
    perception.selectData({"/ih/v1/source/video/camera/grid/0/0/luminance"},true);perception.setPreviewStreams({"camera"});perception.setProfile(0);
    engine.start();video.start();auto workers=perception.sources();workers[0]->start();
    auto cell=[&]{return engine.registry().find("/ih/v1/source/video/camera/grid/0/0/luminance");};
    waitFor([&]{return cell()&&cell()->sample.valid&&std::get<double>(cell()->sample.value)>.9;});
    const auto raw=video.frames().latest();require(raw&&raw->still&&raw->image==original&&!video.playback().available,"static image RAW or transport changed");
    const auto updates=cell()->updates;std::this_thread::sleep_for(650ms);QCoreApplication::processEvents();
    require(cell()->sample.valid&&cell()->updates==updates&&video.frames().size()==1,"still image expired or acquired invented frames");
    const auto events=engine.registry().events_since(0).latest_sequence;
    perception.setImageFlip("camera",true,true);waitFor([&]{return cell()->updates>updates&&std::get<double>(cell()->sample.value)<.1;});
    require(video.frames().latest()->image==original&&cell()->sample.timestamp==raw->timestamp&&engine.registry().events_since(0).latest_sequence==events,"static flip changed RAW, time or invented events");
    perception.setImageFlip("camera",false,false);waitFor([&]{return std::get<double>(cell()->sample.value)>.9;});
    perception.setGrid(3,3);waitFor([&]{return cell()->sample.valid;});
    workers[0]->stop();video.stop();engine.stop();require(engine.rejected()==0,"static image timestamp rejected");
    std::cout<<"PASS loaded static PNG, no fake FPS, reactive flips, raw timestamp and no invented events\n";
}
int main(int argc,char** argv){QGuiApplication app(argc,argv);try{
    if(app.arguments().contains("--video-budget")){
        Engine engine;VideoSource video(engine.registry(),engine.create_channel("camera"));AudioSource audio(engine.registry(),engine.create_channel("microphone"));
        Perception perception(engine,video,audio);perception.setProfile(0);perception.selectData({"/ih/v1/source/video/camera/motion/energy"},true);perception.setPreviewStreams({});
        auto config=video.configuration();config["file_path"]=app.arguments().value(app.arguments().indexOf("--video-budget")+1).toStdString();config["file_loop"]=true;video.configure(config);
        engine.start();video.start();auto workers=perception.sources();for(auto* worker:workers)if(worker->status().id=="video_analysis")worker->start();
        waitFor([&]{return video.status().update_hz>18&&engine.registry().find("/ih/v1/source/video/camera/motion/energy")->updates>25;},6000);
        auto measure=[&]{const auto input=video.frames().latest()->sequence;const auto output=engine.registry().find("/ih/v1/source/video/camera/motion/energy")->updates;const auto until=Clock::now()+1'200'000'000;
            while(Clock::now()<until){QCoreApplication::processEvents();std::this_thread::sleep_for(2ms);}return std::pair{video.frames().latest()->sequence-input,engine.registry().find("/ih/v1/source/video/camera/motion/energy")->updates-output};};
        const auto full=measure();require(full.first>=20&&full.second>=full.first*.85&&full.second<=full.first+2,"input-follow mode changed the source cadence");
        perception.setFollowInput(false);const auto settle=Clock::now()+350'000'000;while(Clock::now()<settle){QCoreApplication::processEvents();std::this_thread::sleep_for(2ms);}
        const auto limited=measure();require(limited.first>=20&&limited.second>=12&&limited.second<=20&&limited.second<=limited.first*.85,"ECO budget did not cap analysis independently");
        for(auto* worker:workers)worker->stop();video.stop();engine.stop();require(engine.rejected()==0,"cadence test rejected timestamps");
        std::cout<<"PASS VIDEO BUDGET input_follow="<<full.first<<" analyzed_follow="<<full.second<<" input_limited="<<limited.first<<" analyzed_limited="<<limited.second<<" rejected=0\n";return 0;
    }
    Engine engine;VideoSource video(engine.registry(),engine.create_channel("camera"));AudioSource audio(engine.registry(),engine.create_channel("microphone"));
    SyntheticSource peer(engine.registry(),engine.create_channel("peer"));
    std::atomic<std::shared_ptr<const analysis::HandFrame>> hand;
    Perception perception(engine,video,audio,[&]()->std::optional<analysis::HandFrame>{auto p=hand.load();return p?std::optional(*p):std::nullopt;});
    auto workers=perception.sources();engine.start();peer.start();for(auto* w:workers)w->start();
    std::uint64_t sequence=0;
    auto feed=[&]{QImage image(160,90,QImage::Format_RGB888);image.fill(Qt::black);QPainter p(&image);p.fillRect(20+sequence%30,20,20,20,Qt::white);p.end();
        const auto time=Clock::now();video.frames().try_push({image,time,++sequence});
        auto f=std::make_shared<analysis::HandFrame>();f->time=time;f->hands[0].present=true;f->hands[0].tracking_id=1;f->hands[0].confidence=1;f->hands[0].position={0,250,0};hand.store(f);
    };
    auto has=[&](const std::string& path,bool valid=true){for(auto& s:engine.registry().snapshot())if(s.descriptor.path==path)return s.updates>0&&s.sample.valid==valid;return false;};
    perception.setProfile(0);perception.setGrid(8,4);
    waitFor([&]{feed();return has("/ih/v1/source/video/camera/grid/3/7/energy")&&has("/ih/v1/source/leap/orion/semantic/a/x");});
    require(!perception.image("motion").isNull(),"analysis preview available");
    require(perception.image("motion").width()==160&&perception.image("motion").height()==90,"ECO did not choose the reduced analysis image");
    perception.setDetailedData(false);
    waitFor([&]{feed();return has("/ih/v1/source/video/camera/grid/3/7/energy",false);});
    const auto grid_updates=engine.registry().find("/ih/v1/source/video/camera/grid/3/7/energy")->updates;
    for(int i=0;i<12;++i){feed();QCoreApplication::processEvents();std::this_thread::sleep_for(20ms);}
    require(engine.registry().find("/ih/v1/source/video/camera/grid/3/7/energy")->updates==grid_updates,"essential data kept publishing grid");
    require(perception.image("grid").isNull()&&has("/ih/v1/source/video/camera/motion/energy"),"essential mode lost core motion or kept grid preview");
    perception.setDetailedData(true);
    waitFor([&]{feed();return has("/ih/v1/source/video/camera/grid/3/7/energy");});
    perception.setGrid(3,3);waitFor([&]{feed();return has("/ih/v1/source/video/camera/grid/3/7/energy",false);});
    perception.setProfile(2);perception.setFlowEnabled(true);perception.learnBackground();
    for(int i=0;i<25;++i){feed();QCoreApplication::processEvents();std::this_thread::sleep_for(40ms);}
    waitFor([&]{feed();auto s=engine.registry().find("/ih/v1/source/video/camera/background/ready");
        return s&&s->sample.valid&&std::get<bool>(s->sample.value);},7000);
    const auto room=perception.exportBackground();require(!room.isEmpty(),"room calibration exported");
    require(!perception.importBackground(QByteArray("bad")),"corrupt room calibration rejected");
    perception.setThreshold(.09);require(perception.importBackground(room),"room calibration imported");
    waitFor([&]{feed();auto s=engine.registry().find("/ih/v1/source/video/camera/background/ready");
        return s&&s->sample.valid&&std::get<bool>(s->sample.value);},3000);
    require(!perception.image("flow").isNull(),"optical flow preview available");
    auto peerUpdates=[&]{for(const auto& s:engine.registry().snapshot())if(s.descriptor.source_id=="peer")return s.updates;return std::uint64_t{0};};
    const auto before=peerUpdates();
    video.frames().clear();hand.store(nullptr);
    waitFor([&]{return has("/ih/v1/source/video/camera/scene/red",false)&&has("/ih/v1/source/leap/orion/semantic/a/x",false);});
    waitFor([&]{return peerUpdates()>before;});
    waitFor([&]{feed();return has("/ih/v1/source/video/camera/scene/red")&&has("/ih/v1/source/leap/orion/semantic/a/x");});
    for(auto* w:workers)w->stop();peer.stop();engine.stop();
    for(const auto& s:engine.registry().snapshot())require(!s.sample.valid,"shutdown invalidates all data");
    require(engine.rejected()==0,"analysis published rejected sample");
    std::cout<<"PASS asynchronous perception, profile/grid changes, stale data, restart and safe shutdown\n";
    infrared_test();
    still_image_test();
    bool missing=false;try{analysis::FaceInference absent("C:/inputhub-nonexistent-model-directory");}catch(const std::exception&){missing=true;}require(missing,"missing optional models reported");
    if(app.arguments().contains("--face-models")){
        analysis::FaceInference inference(INPUTHUB_FACE_MODEL_DIR);QImage blank(640,480,QImage::Format_RGB888);blank.fill(Qt::black);
        require(!inference.infer(blank).present,"blank image must not become a face");std::cout<<"PASS optional ONNX CPU models and blank-frame negative\n";
    }
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
