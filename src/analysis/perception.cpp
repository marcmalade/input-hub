#include "inputhub/analysis/perception.hpp"
#include "inputhub/analysis/video.hpp"
#include "inputhub/analysis/audio.hpp"
#include "inputhub/analysis/face_inference.hpp"
#include <QPainter>
#include <QDataStream>
#include <QIODevice>
#include <QCoreApplication>
#include <QDir>
#include <cstring>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace inputhub {
namespace {
class AnalysisWorker final:public Source {
public:
    AnalysisWorker(Engine& engine,std::string id,std::string root,std::string event_root)
        :registry_(engine.registry()),metrics_(id,"perception",engine.create_channel(id)),root_(std::move(root)),event_root_(std::move(event_root)){}
    ~AnalysisWorker() override{stop();}
    std::function<void(AnalysisWorker&)> step;
    const std::atomic<bool>* detailed_data{};
    void configure(SourceConfig) override{}
    void start() override {
        if(worker_.joinable())return;
        worker_=std::jthread([this](std::stop_token token){
            while(!token.stop_requested()){
                try {step(*this);}catch(const std::exception& e){metrics_.error(e.what());metrics_.connected(false);}
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }metrics_.connected(false);
        });
    }
    void stop() override{if(worker_.joinable()){worker_.request_stop();worker_.join();}metrics_.connected(false);}
    void reconnect() override{stop();start();}
    SourceStatus status() const override{auto s=metrics_.status();s.running=worker_.joinable();return s;}
    void unavailable(const std::string& reason){metrics_.connected(false);metrics_.error(reason);if(!previous_.empty()){registry_.invalidate_source(metrics_.id());previous_.clear();}}
    void drop(std::uint64_t n){metrics_.drop(n);}
    void discover(const analysis::Result& result){
        for(const auto& f:result.features){const auto path=root_+f.path;if(ids_.contains(path))continue;
            SignalDescriptor d;d.path=path;d.name=f.path;d.source_id=metrics_.id();d.level=DataLevel::Semantic;
            d.type=std::holds_alternative<bool>(f.value)?SignalType::Boolean:SignalType::Continuous;
            d.unit=f.unit;d.physical_range=f.range;d.metadata={{"analysis","true"}};
            if(f.range&&(f.range->minimum==0||f.range->minimum==-1)&&f.range->maximum==1)d.normalized_range=f.range;ids_.emplace(path,registry_.register_signal(std::move(d)));
        }
    }
    void publish(const analysis::Result& result){
        if(result.features.empty())return;
        discover(result);
        metrics_.connected(true);metrics_.clear_error();
        std::unordered_set<SignalId> current;
        for(const auto& f:result.features){
            if(detailed_data&&!detailed_data->load()&&(f.path.starts_with("grid/")||f.path.starts_with("blob/")))continue;
            const auto path=root_+f.path;
            auto found=ids_.find(path);
            if(found==ids_.end()){
                SignalDescriptor d;d.path=path;d.name=f.path;d.source_id=metrics_.id();d.level=DataLevel::Semantic;
                d.type=std::holds_alternative<bool>(f.value)?SignalType::Boolean:SignalType::Continuous;
                d.unit=f.unit;d.physical_range=f.range;d.metadata={{"analysis","true"},{"method","empirical CPU descriptor"}};
                if(f.range&&f.range->minimum==0&&f.range->maximum==1)d.normalized_range=f.range;
                found=ids_.emplace(path,registry_.register_signal(std::move(d))).first;
            }
            metrics_.channel()->publish(found->second,{f.value,f.raw,result.time,f.valid,f.valid?f.confidence:0});
            current.insert(found->second);previous_[found->second]={f.value,f.raw,result.time,false,0};
        }
        for(auto it=previous_.begin();it!=previous_.end();)if(!current.contains(it->first)){
            it->second.timestamp=result.time;metrics_.channel()->publish(it->first,it->second);it=previous_.erase(it);
        }else ++it;
        for(const auto& event:result.events){const auto path=event_root_+event.path;auto found=ids_.find(path);
            if(found==ids_.end()){
                SignalDescriptor d;d.path=path;d.name=event.path;d.source_id=metrics_.id();d.type=SignalType::Event;d.level=DataLevel::Events;
                d.metadata={{"analysis","true"}};found=ids_.emplace(path,registry_.register_signal(std::move(d))).first;
            }
            metrics_.channel()->publish(found->second,{event.value,{},event.time,true,event.confidence});
        }
        metrics_.tick(result.time);metrics_.latency_ms((Clock::now()-result.time)/1e6);
    }
private:
    Registry& registry_;SourceMetrics metrics_;std::string root_,event_root_;
    std::unordered_map<std::string,SignalId> ids_;std::jthread worker_;
    std::unordered_map<SignalId,Sample> previous_;
};
analysis::RgbFrame resized(const VideoFrame& f,analysis::Budget b,int flips=0){
    auto image=f.image.scaled(b.width,b.height,Qt::KeepAspectRatio,Qt::FastTransformation).convertToFormat(QImage::Format_RGB888);
    if(flips)image=image.mirrored(flips&1,flips&2);
    analysis::RgbFrame result{image.width(),image.height(),f.timestamp,f.sequence,{}};
    result.rgb.resize(image.width()*image.height()*3);
    for(int y=0;y<image.height();++y)std::memcpy(result.rgb.data()+y*image.width()*3,image.constScanLine(y),image.width()*3);
    return result;
}
QImage plane(const analysis::ImagePlane& p){
    if(p.pixels.empty())return {};
    return QImage(p.pixels.data(),p.width,p.height,p.width,QImage::Format_Grayscale8).copy();
}
struct Pictures{QImage motion,persistence,foreground,spectrum,face,grid,flow,leap;Timestamp time{};};
bool due(Timestamp& deadline,int hz){
    const auto now=Clock::now(),period=1'000'000'000LL/hz;
    if(now<deadline)return false;
    if(!deadline||now-deadline>period)deadline=now;
    deadline+=period;return true;
}
}
struct Perception::Impl {
    VideoSource& video;AudioSource& audio;std::function<std::optional<analysis::HandFrame>()> leap;
    std::function<std::shared_ptr<const StereoInfraredFrame>()> infrared_reader;
    std::vector<std::unique_ptr<AnalysisWorker>> workers;
    std::atomic<int> profile{1},grid{44};std::atomic<bool> face_enabled{false},flow{false},learn{false};
    std::atomic<double> threshold{.08};std::atomic<bool> detailed_data{true},follow_input{true};
    std::atomic<double> persistence_seconds{.7};
    std::array<std::atomic<int>,3> image_flips{};
    struct Demand {bool restricted{};QStringList paths;QStringList streams{"camera","motion","persistence","foreground","grid","flow","spectrum","leap","face"};};
    std::atomic<std::shared_ptr<const Demand>> demand{std::make_shared<Demand>()};
    bool needed(const QString& prefix)const{const auto d=demand.load();return !d->restricted||std::any_of(d->paths.begin(),d->paths.end(),[&](const auto& p){return p.startsWith(prefix);});}
    bool preview(const QString& name)const{const auto d=demand.load();return d->streams.contains(name);}
    std::atomic<std::shared_ptr<const Pictures>> audio_pictures{nullptr},face_pictures{nullptr};
    std::atomic<std::shared_ptr<const Pictures>> leap_pictures{nullptr};
    struct VideoState {
        analysis::VideoAnalyzer analyzer;
        mutable std::mutex mutex;
        std::optional<analysis::VideoAnalyzer::Background> background;
        Timestamp time{},due{};
        int profile{-1},grid{};bool flow{},detail{true},blobs{true};double threshold{};
        std::array<bool,5> windows{};bool colors{},periodic{},foreground{};
        std::atomic<std::shared_ptr<const Pictures>> pictures{nullptr};
        std::atomic<bool> reprocess_still{false};
    };
    VideoState camera_state;
    std::array<VideoState,2> ir_states;
    std::array<TemporalVideoBuffer,2> ir_buffers;
    analysis::AudioAnalyzer audio_analyzer;analysis::LeapAnalyzer leap_analyzer;analysis::FaceGeometry geometry;
    std::unique_ptr<analysis::FaceInference> inference;
    std::deque<analysis::Result> pending_audio;
    Timestamp leap_time{},face_time{},last_face_attempt{};std::uint64_t audio_cursor{};
    Timestamp leap_due{},face_due{};
    Impl(Engine& engine,VideoSource& v,AudioSource& a,std::function<std::optional<analysis::HandFrame>()> l,
         std::function<std::shared_ptr<const StereoInfraredFrame>()> ir):video(v),audio(a),leap(std::move(l)),infrared_reader(std::move(ir)){
        auto add=[&](std::string id,std::string root,std::string events,auto callback){
            auto w=std::make_unique<AnalysisWorker>(engine,std::move(id),std::move(root),std::move(events));w->step=callback;w->detailed_data=&detailed_data;workers.push_back(std::move(w));};
        add("video_analysis","/ih/v1/source/video/camera/","/ih/v1/event/video/camera/",[this](auto& w){video_step(w);});
        add("audio_analysis","/ih/v1/source/audio/microphone/","/ih/v1/event/audio/microphone/",[this](auto& w){audio_step(w);});
        add("leap_analysis","/ih/v1/source/leap/orion/semantic/","/ih/v1/event/leap/orion/semantic/",[this](auto& w){leap_step(w);});
        add("face_analysis","/ih/v1/source/face/camera/","/ih/v1/event/face/camera/",[this](auto& w){face_step(w);});
        for(int side=0;side<2;++side){const std::string key=side?"b":"a";
            add("leap_ir_"+key+"_analysis","/ih/v1/source/leap/orion/infrared/"+key+"/","/ih/v1/event/leap/orion/infrared/"+key+"/",[this,side](auto& w){infrared_step(w,side);});
        }
        analysis::VideoAnalyzer catalogue;analysis::RgbFrame frame{160,90,1'000'000'000,1,std::vector<std::uint8_t>(160*90*3)};
        const auto video_catalogue=catalogue.process(frame,{}).data;
        workers[0]->discover(video_catalogue);
        workers[4]->discover(video_catalogue);workers[5]->discover(video_catalogue);
        analysis::AudioAnalyzer audio_catalogue;std::vector<float> silent(2048);for(const auto& result:audio_catalogue.process(silent,48000,1'000'000'000))workers[1]->discover(result);
        analysis::HandFrame hand;hand.time=1'000'000'000;analysis::LeapAnalyzer hands;workers[2]->discover(hands.process(hand));
        analysis::FaceGeometry face;workers[3]->discover(face.process({},1'000'000'000));
    }
    ~Impl(){for(auto& w:workers)w->stop();}
    analysis::Budget budget() const{return analysis::budget(static_cast<analysis::Profile>(profile.load()));}
    void video_step(AnalysisWorker& w){
        process_video(w,video.frames(),video.status().update_hz,camera_state,"/ih/v1/source/video/camera/","/ih/v1/event/video/camera/",0,"");
    }
    void infrared_step(AnalysisWorker& w,int side){
        const QString key=side?"b":"a",input="leap_ir_"+key,root="/ih/v1/source/leap/orion/infrared/"+key+"/",events="/ih/v1/event/leap/orion/infrared/"+key+"/";
        auto& buffer=ir_buffers[side];auto& state=ir_states[side];
        const auto streams=demand.load()->streams;
        const bool requested=needed(root)||needed(events)||std::any_of(streams.begin(),streams.end(),[&](const auto& stream){return stream==input||stream.startsWith(input+"_");});
        auto release=[&]{buffer.clear();state.pictures.store(nullptr);if(state.time){std::lock_guard lock(state.mutex);state.analyzer.reset();state.background.reset();state.time=0;state.due=0;}};
        if(!requested){w.unavailable("No selected IR data or preview");release();return;}
        const auto frame=infrared_reader?infrared_reader():nullptr;
        if(!frame||frame->timestamp>Clock::now()||Clock::now()-frame->timestamp>500'000'000||frame->images[side].isNull()){
            w.unavailable("Waiting for fresh Leap IR images");release();return;
        }
        const auto previous=buffer.latest();
        if(!previous||frame->timestamp>previous->timestamp)if(!buffer.try_push({frame->images[side],frame->timestamp,frame->sequence,frame->source_time_ns})){w.drop(1);return;}
        const double rate=previous&&frame->timestamp>previous->timestamp?1e9/double(frame->timestamp-previous->timestamp):w.status().update_hz;
        process_video(w,buffer,rate,state,root,events,side+1,input+"_");
    }
    void process_video(AnalysisWorker& w,const TemporalVideoBuffer& buffer,double rate,VideoState& state,
                       const QString& video_root,const QString& event_root,int input_index,const QString& preview_prefix){
        auto preview=[this,&preview_prefix](const QString& name){return this->preview(preview_prefix+name);};
        auto& video_analyzer=state.analyzer;auto& video_mutex=state.mutex;auto& saved_background=state.background;
        auto& video_time=state.time;auto& video_due=state.due;
        auto& configured_profile=state.profile;auto& configured_grid=state.grid;auto& configured_flow=state.flow;
        auto& configured_detail=state.detail;auto& configured_blobs=state.blobs;auto& configured_threshold=state.threshold;
        auto& configured_windows=state.windows;auto& configured_colors=state.colors;auto& configured_periodic=state.periodic;auto& configured_foreground=state.foreground;
        const bool raw_preview=input_index>0&&this->preview(preview_prefix.left(preview_prefix.size()-1));
        if(!needed(video_root)&&!needed(event_root)&&!raw_preview&&!preview("motion")&&!preview("grid")&&!preview("foreground")&&!preview("persistence")&&!preview("flow")){w.unavailable("No selected video data");state.pictures.store(nullptr);return;}
        const auto f=buffer.latest();
        if(!f||(!f->still&&Clock::now()-f->timestamp>500'000'000)){w.unavailable("Waiting for fresh camera frames");
            {std::lock_guard lock(video_mutex);if(auto b=video_analyzer.background())saved_background=std::move(b);video_analyzer.reset();}
            video_time=0;state.pictures.store(nullptr);return;}
        const auto b=budget();const bool repeat_still=f->still&&state.reprocess_still.exchange(false);
        if(f->timestamp<=video_time&&!repeat_still)return;
        if(repeat_still){std::lock_guard lock(video_mutex);video_analyzer.reset();saved_background.reset();}
        if(!follow_input.load()&&rate>b.video_hz*1.05){if(video_due&&f->timestamp<video_due)return;
            const Timestamp period=1'000'000'000/b.video_hz;
            if(!video_due||f->timestamp-video_due>period*4)video_due=f->timestamp;
            do{video_due+=period;}while(video_due<=f->timestamp);
        }else video_due=0;
        const auto p=profile.load(),g=grid.load();const bool flow_value=flow.load()&&(needed(video_root+"flow/")||preview("flow"));
        const bool detail=detailed_data.load()&&(needed(video_root+"grid/")||needed(video_root+"blob/")||preview("grid"));
        const bool blobs=detailed_data.load()&&needed(video_root+"blob/");const auto t=threshold.load();
        const auto demand_now=demand.load();std::array<bool,5> windows{};
        const bool temporal=!demand_now->restricted||std::any_of(demand_now->paths.begin(),demand_now->paths.end(),[&](const auto& path){return path.startsWith(video_root+"temporal/")&&!path.contains("ms/");})||needed(video_root+"scene/noise")||needed(video_root+"scene/instability");
        const int delays[]{16,33,50,100,250};
        for(int i=0;i<5;++i)windows[i]=!demand_now->restricted||needed(video_root+"temporal/"+QString::number(delays[i])+"ms/");
        if(temporal)windows={true,true,true,true,true};
        windows[2]=windows[2]||flow_value||detail||needed(video_root+"motion/")||needed(event_root)||preview("motion")||preview("grid")||preview("persistence")||preview("foreground")||preview("flow");
        const bool grid_colors=!demand_now->restricted||std::any_of(demand_now->paths.begin(),demand_now->paths.end(),[&](const auto& path){return path.startsWith(video_root+"grid/")&&!path.endsWith("/energy")&&!path.endsWith("/presence")&&!path.endsWith("/persistence");});
        const bool periodic=needed(video_root+"periodic/");const bool foreground=needed(video_root+"foreground/")||preview("foreground");
        {std::lock_guard lock(video_mutex);
        if(p!=configured_profile||g!=configured_grid||flow_value!=configured_flow||detail!=configured_detail||blobs!=configured_blobs||t!=configured_threshold||windows!=configured_windows||grid_colors!=configured_colors||periodic!=configured_periodic||foreground!=configured_foreground){
            analysis::VideoConfig c;c.grid_columns=g/10;c.grid_rows=g%10;c.optical_flow=flow_value;c.difference_threshold=t;c.persistence_seconds=persistence_seconds.load();
            c.spatial_data=detail;
            c.blob_data=blobs;c.temporal_windows=windows;c.grid_colors=grid_colors;c.periodic_data=periodic;c.foreground_data=foreground;auto background=video_analyzer.background();video_analyzer.configure(c);
            if(background)saved_background=std::move(background);
            configured_profile=p;configured_grid=g;configured_flow=flow_value;configured_detail=detail;configured_blobs=blobs;configured_threshold=t;
            configured_windows=windows;configured_colors=grid_colors;configured_periodic=periodic;configured_foreground=foreground;
        }
        if(input_index==0&&learn.exchange(false)){saved_background.reset();video_analyzer.learn_background();}
        video_analyzer.set_persistence_seconds(persistence_seconds.load());
        }
        const int flips=image_flips[input_index].load();
        const auto current=resized(*f,b,flips);std::array<analysis::RgbFrame,5> history;std::array<const analysis::RgbFrame*,5> refs{};
        for(int i=0;i<5;++i)if(windows[i])if(auto old=buffer.historical(f->timestamp-delays[i]*1'000'000LL,f->timestamp)){
            history[i]=resized(*old,b,flips);refs[i]=&history[i];
        }
        analysis::VideoResult result;
        {std::lock_guard lock(video_mutex);
            if(image_flips[input_index].load()!=flips)return;
            if(saved_background&&saved_background->width==current.width&&saved_background->height==current.height)
                video_analyzer.restore_background(*saved_background);
            saved_background.reset();result=video_analyzer.process(current,refs);
        }
        if(f->still)result.data.events.clear();
        w.publish(result.data);video_time=f->timestamp;
        auto images=std::make_shared<Pictures>();images->time=f->timestamp;
        if(preview("motion"))images->motion=plane(result.motion);if(preview("persistence"))images->persistence=plane(result.persistence);if(preview("foreground"))images->foreground=plane(result.foreground);
        if(detail&&preview("grid")){images->grid=QImage(320,180,QImage::Format_RGB32);images->grid.fill(QColor("#111111"));
        QPainter grid_painter(&images->grid);const int columns=g/10,rows=g%10;
        for(int y=0;y<rows;++y)for(int x=0;x<columns;++x){
            const auto path="grid/"+std::to_string(y)+"/"+std::to_string(x)+"/energy";double energy=0;
            for(const auto& feature:result.data.features)if(feature.path==path){energy=std::get<double>(feature.value);break;}
            QRect box(x*320/columns,y*180/rows,320/columns,180/rows);const int shade=int(20+std::min(1.,energy*5)*160);
            grid_painter.fillRect(box,QColor(shade,shade,shade));grid_painter.setPen(QColor("#777777"));grid_painter.drawRect(box);
            grid_painter.setPen(Qt::white);grid_painter.drawText(box,Qt::AlignCenter,QString::number(energy,'f',2));
        }grid_painter.end();}
        if(flow_value&&preview("flow")){images->flow=QImage(320,180,QImage::Format_RGB32);images->flow.fill(QColor("#141414"));
        QPainter flow_painter(&images->flow);
        flow_painter.setPen(QPen(QColor("#999999"),1));
        for(int x=0;x<=320;x+=40)flow_painter.drawLine(x,0,x,180);
        for(int y=0;y<=180;y+=40)flow_painter.drawLine(0,y,320,y);
        double fx=0,fy=0;bool valid=false;
        for(const auto& f:result.data.features){
            if(f.path=="flow/x"&&f.valid){if(auto v=std::get_if<double>(&f.value)){fx=*v;valid=true;}}
            if(f.path=="flow/y"&&f.valid){if(auto v=std::get_if<double>(&f.value))fy=*v;}
        }
        flow_painter.setPen(QPen(Qt::white,3));
        if(valid){const QPointF center(160,90),tip(160+std::clamp(fx*70.,-140.,140.),90+std::clamp(fy*70.,-70.,70.));
            flow_painter.drawLine(center,tip);flow_painter.drawEllipse(tip,3,3);}
        flow_painter.setPen(Qt::white);
        flow_painter.drawText(QRect(8,145,304,27),Qt::AlignLeft|Qt::AlignVCenter,
            valid?QString("FLOW  %1, %2 frame/s").arg(fx,0,'f',2).arg(fy,0,'f',2):"FLOW / ENABLE TO ANALYZE");
        flow_painter.end();}
        state.pictures.store(std::move(images));
    }
    void audio_step(AnalysisWorker& w){
        if(!needed("/ih/v1/source/audio/")&&!needed("/ih/v1/event/audio/")&&!preview("spectrum")){w.unavailable("No selected audio data");audio_pictures.store(nullptr);return;}
        const auto d=demand.load();const bool spectral=!d->restricted||preview("spectrum")||std::any_of(d->paths.begin(),d->paths.end(),[](const auto& path){
            return path.contains("/audio/")&&!path.endsWith("/peak")&&!path.endsWith("/rms")&&!path.endsWith("/energy")&&!path.endsWith("/activity")&&!path.endsWith("/silence");});
        audio_analyzer.setSpectralEnabled(spectral);
        if(!audio.status().connected){w.unavailable("Waiting for microphone PCM");audio_analyzer.reset();pending_audio.clear();audio_pictures.store(nullptr);return;}
        const auto batch=audio.raw_since(audio_cursor);audio_cursor=batch.latest_sequence;
        if(batch.missed){w.drop(batch.missed);audio_analyzer.reset();pending_audio.clear();}
        for(const auto& c:batch.chunks){
            const int bytes=c.format==QAudioFormat::UInt8?1:c.format==QAudioFormat::Int16?2:4;
            if(c.channels<=0||c.sample_rate<=0||c.format==QAudioFormat::Unknown)continue;
            const auto count=c.length/(bytes*c.channels);std::vector<float> mono(count);
            for(size_t i=0;i<count;++i){double sum=0;for(int channel=0;channel<c.channels;++channel){
                const auto* p=c.bytes.data()+(i*c.channels+channel)*bytes;
                if(c.format==QAudioFormat::UInt8)sum+=(std::to_integer<int>(*p)-128)/128.;
                else if(c.format==QAudioFormat::Int16){int16_t value;std::memcpy(&value,p,2);sum+=value/32768.;}
                else if(c.format==QAudioFormat::Int32){int32_t value;std::memcpy(&value,p,4);sum+=value/2147483648.;}
                else {float value;std::memcpy(&value,p,4);sum+=value;}
            }mono[i]=float(sum/c.channels);}
            const auto start=c.first_sample;
            for(auto& result:audio_analyzer.process(mono,c.sample_rate,start))pending_audio.push_back(std::move(result));
        }
        // Small positive clock estimation errors wait here, never in acquisition.
        if(pending_audio.size()>256){w.drop(pending_audio.size());pending_audio.clear();audio_analyzer.reset();}
        while(!pending_audio.empty()&&pending_audio.front().time<=Clock::now()){
            w.publish(pending_audio.front());pending_audio.pop_front();
        }
        if(!batch.chunks.empty()&&preview("spectrum")){
            auto pictures=std::make_shared<Pictures>();pictures->spectrum=QImage(512,128,QImage::Format_RGB32);pictures->spectrum.fill(QColor("#111111"));
            QPainter painter(&pictures->spectrum);painter.setPen(QColor("#cccccc"));const auto& spectrum=audio_analyzer.spectrum();
            for(size_t i=1;i<spectrum.size();++i){const double db=20*std::log10(std::max(spectrum[i],1e-5));const int h=int(std::clamp((db+80)/80,0.,1.)*120);painter.drawLine(int(i),127,int(i),127-h);}
            painter.end();audio_pictures.store(std::move(pictures));
        }
    }
    void leap_step(AnalysisWorker& w){
        if(!needed("/ih/v1/source/leap/orion/semantic/")&&!needed("/ih/v1/event/leap/orion/semantic/")&&!preview("leap")){w.unavailable("No selected Leap data");leap_pictures.store(nullptr);return;}
        const auto frame=leap?leap():std::nullopt;
        if(!frame||Clock::now()-frame->time>300'000'000){w.unavailable("Waiting for Leap tracking");leap_analyzer.reset();leap_time=0;leap_pictures.store(nullptr);return;}
        if(frame->time<=leap_time||!due(leap_due,budget().leap_hz))return;
        w.publish(leap_analyzer.process(*frame));leap_time=frame->time;
        if(!preview("leap")){leap_pictures.store(nullptr);return;}
        auto pictures=std::make_shared<Pictures>();pictures->leap=QImage(320,180,QImage::Format_RGB32);pictures->leap.fill(QColor("#111111"));
        QPainter painter(&pictures->leap);painter.setPen(Qt::white);
        auto point=[](Vec3 v){return QPointF((v.x+300)/600*320,175-(v.y-50)/550*160);};
        for(size_t i=0;i<2;++i){const auto& h=frame->hands[i];
            painter.drawText(8,int(14+i*16),QString("%1 · %2  PINCH %3  GRAB %4").arg(i?"B":"A").arg(h.present?"PRESENT":"ABSENT").arg(h.pinch,0,'f',2).arg(h.grab,0,'f',2));
            if(!h.present)continue;const auto center=point(h.position);painter.drawEllipse(center,4,4);
            for(auto tip:h.tips){painter.drawLine(center,point(tip));painter.drawEllipse(point(tip),2,2);}
        }painter.end();leap_pictures.store(std::move(pictures));
    }
    void face_step(AnalysisWorker& w){
        if(!needed("/ih/v1/source/face/")&&!needed("/ih/v1/event/face/")&&!preview("face")){w.unavailable("No selected face data");face_pictures.store(nullptr);return;}
        if(!face_enabled){w.unavailable("Face geometry disabled (optional)");geometry.reset();face_time=0;face_pictures.store(nullptr);return;}
        const auto f=video.frames().latest();
        if(!f||Clock::now()-f->timestamp>500'000'000){w.unavailable("Waiting for fresh camera frames");geometry.reset();face_pictures.store(nullptr);return;}
        if(f->timestamp<=face_time||!due(face_due,budget().face_hz))return;
        if(!inference){if(Clock::now()-last_face_attempt<2'000'000'000)return;last_face_attempt=Clock::now();
            auto directory=qEnvironmentVariable("INPUTHUB_FACE_MODELS");
            if(directory.isEmpty()){
                directory=QDir(QCoreApplication::applicationDirPath()).filePath("models/face");
                if(!QDir(directory).exists())directory=INPUTHUB_FACE_MODEL_DIR;
            }
            inference=std::make_unique<analysis::FaceInference>(directory);}
        auto input=f->image;const int flips=image_flips[0].load();if(flips)input=input.mirrored(flips&1,flips&2);
        const auto face=inference->infer(input);w.publish(geometry.process(face,f->timestamp));face_time=f->timestamp;
        auto pictures=std::make_shared<Pictures>();pictures->face=input.scaled(480,270,Qt::KeepAspectRatio).convertToFormat(QImage::Format_RGB32);
        if(face.present){QPainter painter(&pictures->face);painter.setPen(QPen(Qt::white,2));for(auto point:face.points)painter.drawPoint(QPointF(point.x*pictures->face.width(),point.y*pictures->face.height()));}
        face_pictures.store(std::move(pictures));
    }
};
Perception::Perception(Engine& e,VideoSource& v,AudioSource& a,std::function<std::optional<analysis::HandFrame>()> l,
    std::function<std::shared_ptr<const StereoInfraredFrame>()> ir):impl_(std::make_unique<Impl>(e,v,a,std::move(l),std::move(ir))){
    connect(this,&Perception::settingsChanged,this,[this]{impl_->camera_state.reprocess_still=true;});
}
Perception::~Perception()=default;
std::vector<Source*> Perception::sources() const{std::vector<Source*> result;for(auto& w:impl_->workers)result.push_back(w.get());return result;}
int Perception::profile()const{return impl_->profile.load();}
void Perception::setProfile(int p){if(p<0||p>2)return;impl_->profile=p;emit settingsChanged();}
bool Perception::faceEnabled()const{return impl_->face_enabled.load();}
void Perception::setFaceEnabled(bool v){impl_->face_enabled=v;emit settingsChanged();}
bool Perception::flowEnabled()const{return impl_->flow.load();}
void Perception::setFlowEnabled(bool v){impl_->flow=v;emit settingsChanged();}
bool Perception::detailedData()const{return impl_->detailed_data.load();}
void Perception::setDetailedData(bool v){impl_->detailed_data=v;emit settingsChanged();}
bool Perception::followInput()const{return impl_->follow_input.load();}
void Perception::setFollowInput(bool v){impl_->follow_input=v;emit settingsChanged();}
void Perception::selectData(const QStringList& paths,bool restricted){auto d=std::make_shared<Impl::Demand>(*impl_->demand.load());if(d->paths==paths&&d->restricted==restricted)return;d->paths=paths;d->restricted=restricted;impl_->demand.store(d);impl_->camera_state.reprocess_still=true;}
void Perception::setPreviewStreams(const QStringList& streams){auto d=std::make_shared<Impl::Demand>(*impl_->demand.load());if(d->streams==streams)return;d->streams=streams;impl_->demand.store(d);impl_->camera_state.reprocess_still=true;}
void Perception::learnBackground(){impl_->learn=true;}
void Perception::setGrid(int c,int r){if(((c==3&&r==3)||(c==4&&r==4)||(c==8&&r==4))&&impl_->grid!=c*10+r){impl_->grid=c*10+r;emit settingsChanged();}}
void Perception::setThreshold(double v){if(std::isfinite(v)&&v>=.01&&v<=.5)impl_->threshold=v;}
int Perception::gridColumns()const{return impl_->grid.load()/10;}
int Perception::gridRows()const{return impl_->grid.load()%10;}
double Perception::threshold()const{return impl_->threshold.load();}
double Perception::persistenceSeconds()const{return impl_->persistence_seconds.load();}
void Perception::setPersistenceSeconds(double seconds){if(!std::isfinite(seconds)||seconds<.05||seconds>10)return;impl_->persistence_seconds=seconds;emit settingsChanged();}
QVariantMap Perception::imageFlips()const{
    QVariantMap result;const QStringList names{"camera","leap_ir_a","leap_ir_b"};
    for(int i=0;i<3;++i){const auto flags=impl_->image_flips[i].load();result[names[i]]=QVariantMap{{"horizontal",bool(flags&1)},{"vertical",bool(flags&2)}};}return result;
}
void Perception::setImageFlip(QString input,bool horizontal,bool vertical){
    const int index=QStringList{"camera","leap_ir_a","leap_ir_b"}.indexOf(input);if(index<0)return;
    const int flags=(horizontal?1:0)|(vertical?2:0);auto& state=index?impl_->ir_states[index-1]:impl_->camera_state;
    {std::lock_guard lock(state.mutex);if(impl_->image_flips[index].exchange(flags)==flags)return;
        state.analyzer.reset();state.background.reset();state.pictures.store(nullptr);state.reprocess_still=true;}
    emit settingsChanged();
}
QImage Perception::orientImage(const QString& input,QImage image)const{
    const int index=QStringList{"camera","leap_ir_a","leap_ir_b"}.indexOf(input);if(index<0)return image;
    const int flags=impl_->image_flips[index].load();return flags?image.mirrored(flags&1,flags&2):image;
}
QByteArray Perception::exportBackground()const{
    std::lock_guard lock(impl_->camera_state.mutex);
    auto b=impl_->camera_state.analyzer.background();if(!b)b=impl_->camera_state.background;
    if(!b)return {};
    QByteArray bytes;QDataStream stream(&bytes,QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_8);
    stream<<qint32(b->width)<<qint32(b->height)<<qint32(b->frames);
    for(double value:b->mean)stream<<value;
    for(double value:b->variance)stream<<value;
    return qCompress(bytes,6);
}
bool Perception::importBackground(const QByteArray& data,bool validate_only){
    if(data.size()<4||data.size()>16'000'000)return false;
    const auto* prefix=reinterpret_cast<const unsigned char*>(data.constData());
    const auto expanded=(std::uint32_t(prefix[0])<<24)|(std::uint32_t(prefix[1])<<16)
        |(std::uint32_t(prefix[2])<<8)|std::uint32_t(prefix[3]);
    if(expanded>16'000'000)return false;
    const auto bytes=qUncompress(data);if(bytes.size()<12||bytes.size()>16'000'000)return false;
    QDataStream stream(bytes);stream.setVersion(QDataStream::Qt_6_8);
    qint32 width,height,frames;stream>>width>>height>>frames;
    const auto count=std::int64_t(width)*height;
    if(width<=0||height<=0||count>1'000'000||frames<20||bytes.size()!=12+count*16)return false;
    analysis::VideoAnalyzer::Background b;b.width=width;b.height=height;b.frames=frames;
    b.mean.resize(count);b.variance.resize(count);
    for(auto& v:b.mean)stream>>v;for(auto& v:b.variance)stream>>v;
    if(stream.status()!=QDataStream::Ok)return false;
    analysis::VideoAnalyzer validator;if(!validator.restore_background(b))return false;
    if(validate_only)return true;
    std::lock_guard lock(impl_->camera_state.mutex);impl_->camera_state.background=std::move(b);return true;
}
QImage Perception::image(const QString& name)const{
    if(name.startsWith("leap_ir_"))return imageWithTime(name).first;
    const auto v=impl_->camera_state.pictures.load(),a=impl_->audio_pictures.load(),f=impl_->face_pictures.load();
    if(name=="grid")return v?v->grid:QImage{};
    if(name=="flow")return v?v->flow:QImage{};
    if(name=="leap"){const auto l=impl_->leap_pictures.load();return l?l->leap:QImage{};}
    if(name=="motion"||name=="temporal_50ms")return v?v->motion:QImage{};if(name=="persistence")return v?v->persistence:QImage{};
    if(name=="foreground")return v?v->foreground:QImage{};if(name=="spectrum")return a?a->spectrum:QImage{};
    if(name=="face")return f?f->face:QImage{};return {};
}
std::pair<QImage,Timestamp> Perception::imageWithTime(const QString& name)const{
    for(int side=0;side<2;++side){const QString input=side?"leap_ir_b":"leap_ir_a";
        if(name==input){const auto frame=impl_->ir_buffers[side].latest();if(!frame||Clock::now()-frame->timestamp>500'000'000)return {};return {orientImage(input,frame->image),frame->timestamp};}
        if(name.startsWith(input+"_")){const auto pictures=impl_->ir_states[side].pictures.load();if(!pictures)return {};
            const auto key=name.mid(input.size()+1);if(key=="motion")return {pictures->motion,pictures->time};if(key=="persistence")return {pictures->persistence,pictures->time};if(key=="grid")return {pictures->grid,pictures->time};if(key=="flow")return {pictures->flow,pictures->time};if(key=="foreground")return {pictures->foreground,pictures->time};return {};}
    }
    if(name=="motion"||name=="temporal_50ms"||name=="foreground"||name=="persistence"){
        const auto pictures=impl_->camera_state.pictures.load();if(!pictures)return {};
        if(name=="motion"||name=="temporal_50ms")return {pictures->motion,pictures->time};
        if(name=="foreground")return {pictures->foreground,pictures->time};
        return {pictures->persistence,pictures->time};
    }
    return {image(name),Clock::now()};
}
}
