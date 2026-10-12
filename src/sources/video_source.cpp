#include "inputhub/sources/video_source.hpp"
#include <QCamera>
#include <QCameraDevice>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QThread>
#include <QTimer>
#include <QVideoSink>
#include <QVideoFrame>
#include <QMediaPlayer>
#include <QUrl>
#include <QFileInfo>
#include <QImageReader>
#include <algorithm>
#include <stdexcept>

namespace inputhub {
namespace {
struct PlaybackState {
    std::atomic<bool> available{false},playing{false},paused{false},loop{true};
    std::atomic<double> position{0},duration{0},speed{1};
};
class VideoWorker final : public QObject {
public:
    VideoWorker(SourceMetrics& metrics, TemporalVideoBuffer& frames,
                const std::array<SignalId, 4>& ids,PlaybackState& playback)
        : metrics_(metrics), frames_(frames), ids_(ids),playback_(playback) {}
    void open(VideoSource::Settings settings) {
        enabled_ = true; settings_ = std::move(settings);
        if(!settings_.file_path.empty()){
            if(retry_timer_)retry_timer_->stop();
            tear_down();frames_.clear();sequence_=0;previous_frame_=0;pts_origin_=-1;last_pts_=-1;
            QImageReader reader(QString::fromStdString(settings_.file_path));
            if(reader.canRead()){
                const auto size=reader.size();
                if(!size.isValid()||std::int64_t(size.width())*size.height()>16*1024*1024){metrics_.connected(false);metrics_.error("Still image exceeds the bounded image budget");return;}
                auto image=reader.read();const auto time=Clock::now();
                if(image.isNull()||!frames_.try_push({image,time,++sequence_,{},true})){metrics_.connected(false);metrics_.error("Cannot load still image within frame budget");return;}
                metrics_.connected(true);metrics_.clear_error();metrics_.tick(time);
                const auto channel=metrics_.channel();
                channel->publish(ids_[0],{std::int64_t(image.width()),{},time,true,1});channel->publish(ids_[1],{std::int64_t(image.height()),{},time,true,1});
                channel->publish(ids_[2],{std::int64_t(sequence_),{},time,true,1});channel->publish(ids_[3],{std::int64_t(0),{},time,true,1});return;
            }
            sink_=std::make_unique<QVideoSink>();player_=std::make_unique<QMediaPlayer>();
            player_->setVideoSink(sink_.get());player_->setLoops(settings_.file_loop?QMediaPlayer::Infinite:1);
            playback_.available=true;playback_.loop=settings_.file_loop;playback_.speed=1;
            QObject::connect(player_.get(),&QMediaPlayer::positionChanged,this,[this](qint64 ms){playback_.position=ms/1000.;});
            QObject::connect(player_.get(),&QMediaPlayer::durationChanged,this,[this](qint64 ms){playback_.duration=ms/1000.;});
            QObject::connect(player_.get(),&QMediaPlayer::playbackStateChanged,this,[this](QMediaPlayer::PlaybackState state){playback_.playing=state!=QMediaPlayer::StoppedState;playback_.paused=state==QMediaPlayer::PausedState;});
            QObject::connect(player_.get(),&QMediaPlayer::tracksChanged,this,[this]{player_->setActiveAudioTrack(-1);player_->setActiveSubtitleTrack(-1);});
            QObject::connect(sink_.get(),&QVideoSink::videoFrameChanged,this,[this](const QVideoFrame& f){on_frame(f);});
            QObject::connect(player_.get(),&QMediaPlayer::errorOccurred,this,[this](QMediaPlayer::Error,const QString& text){metrics_.error(text.toStdString());metrics_.connected(false);});
            player_->setSource(QUrl::fromLocalFile(QString::fromStdString(settings_.file_path)));player_->play();return;
        }
        if (!devices_) {
            devices_ = std::make_unique<QMediaDevices>();
            QObject::connect(devices_.get(), &QMediaDevices::videoInputsChanged, this, [this] { if (enabled_) retry(); });
        }
        if (!retry_timer_) {
            retry_timer_ = std::make_unique<QTimer>();
            retry_timer_->setInterval(1000);
            QObject::connect(retry_timer_.get(), &QTimer::timeout, this, [this] { retry(); });
        }
        retry_timer_->start(); retry();
    }
    void close() {
        enabled_ = false;
        if (retry_timer_) retry_timer_->stop();
        tear_down();
        frames_.clear();
        metrics_.connected(false);
    }
    void play(){if(player_){reset_time();player_->play();}}
    void pause(){if(player_)player_->pause();}
    void stop(){if(player_){player_->stop();reset_time();metrics_.connected(false);}}
    void seek(double seconds){if(player_){reset_time();player_->setPosition(qint64(std::clamp(seconds,0.,playback_.duration.load())*1000));}}
    void rate(double speed){if(player_){reset_time();player_->setPlaybackRate(speed);playback_.speed=player_->playbackRate();}}
    void loop(bool enabled){settings_.file_loop=enabled;playback_.loop=enabled;if(player_)player_->setLoops(enabled?QMediaPlayer::Infinite:1);}
private:
    void reset_time(){pts_origin_=-1;last_pts_=-1;previous_frame_=0;frames_.clear();}
    void tear_down() {
        if(player_)player_->stop();player_.reset();
        if (camera_) camera_->stop();
        session_.reset(); sink_.reset(); camera_.reset();
        playback_.available=false;playback_.playing=false;playback_.paused=false;playback_.position=0;playback_.duration=0;
    }
    void retry() {
        if (!enabled_||!settings_.file_path.empty()) return;
        const auto available = QMediaDevices::videoInputs();
        QCameraDevice selected;
        for (const auto& device : available)
            if (!settings_.device_id.empty() && device.id().toHex().toStdString() == settings_.device_id) selected = device;
        if (settings_.device_id.empty()) selected = QMediaDevices::defaultVideoInput();
        if (selected.isNull()) { tear_down(); metrics_.connected(false); metrics_.error("Camera unavailable"); return; }
        if (camera_ && camera_->cameraDevice() == selected && camera_->isActive()
            && Clock::now() - last_frame_ < 2'000'000'000) return;
        tear_down(); metrics_.connected(false);
        camera_ = std::make_unique<QCamera>(selected);
        if (settings_.width || settings_.height || settings_.fps) {
            QCameraFormat chosen;
            for (const auto& format : selected.videoFormats()) {
                if (settings_.width && format.resolution().width() != settings_.width) continue;
                if (settings_.height && format.resolution().height() != settings_.height) continue;
                if (settings_.fps && (settings_.fps + 0.5 < format.minFrameRate()
                    || settings_.fps - 0.5 > format.maxFrameRate())) continue;
                if (chosen.isNull()
                    || (format.pixelFormat() == QVideoFrameFormat::Format_Jpeg
                        && chosen.pixelFormat() != QVideoFrameFormat::Format_Jpeg)
                    || (format.pixelFormat() == chosen.pixelFormat()
                        && format.maxFrameRate() < chosen.maxFrameRate())) chosen = format;
            }
            // FPS is a supported-format preference, never an artificial capture clock.
            if(chosen.isNull())for(const auto& format:selected.videoFormats())
                if((!settings_.width||format.resolution().width()==settings_.width)&&(!settings_.height||format.resolution().height()==settings_.height))
                    if(chosen.isNull()||format.maxFrameRate()>chosen.maxFrameRate())chosen=format;
            if (chosen.isNull()) { metrics_.error("Requested camera resolution unavailable"); tear_down(); return; }
            camera_->setCameraFormat(chosen);
        }
        sink_ = std::make_unique<QVideoSink>();
        session_ = std::make_unique<QMediaCaptureSession>();
        session_->setCamera(camera_.get()); session_->setVideoSink(sink_.get());
        QObject::connect(sink_.get(), &QVideoSink::videoFrameChanged, this,
                         [this](const QVideoFrame& frame) { on_frame(frame); });
        QObject::connect(camera_.get(), &QCamera::errorOccurred, this,
                         [this](QCamera::Error, const QString& error) {
                             metrics_.error(error.toStdString()); metrics_.connected(false);
                         });
        last_frame_ = Clock::now(); sequence_ = 0; previous_frame_ = 0;pts_origin_=-1;last_pts_=-1;
        camera_->start();
        if (camera_->error() != QCamera::NoError) metrics_.error(camera_->errorString().toStdString());
    }
    void on_frame(const QVideoFrame& frame) {
        if (!enabled_ || !frame.isValid() || (player_&&player_->playbackState()==QMediaPlayer::StoppedState)) return;
        const auto received = Clock::now();
        const auto pts=frame.startTime();
        if(pts>=0&&pts==last_pts_)return; // backend repeats a presentation frame
        if(pts>=0&&(pts_origin_<0||pts<last_pts_)){pts_origin_=pts;clock_origin_=received;frames_.clear();}
        const double rate=player_?std::max(.25,player_->playbackRate()):1.;
        const auto time=pts>=0?std::min(received,clock_origin_+Timestamp((pts-pts_origin_)*1000/rate)):received;
        last_pts_=pts;
        auto image = frame.toImage();
        if (image.isNull()) { metrics_.drop(); return; }
        ++sequence_;
        const auto actual_fps = camera_ ? camera_->cameraFormat().maxFrameRate() : 0;
        if (previous_frame_ && actual_fps > 0) {
            const auto expected = static_cast<Timestamp>(1e9 / actual_fps);
            if (time - previous_frame_ > expected * 3 / 2)
                metrics_.drop(static_cast<std::uint64_t>((time - previous_frame_) / expected) - 1);
        }
        previous_frame_ = time; last_frame_ = time;
        if (!frames_.try_push({std::move(image), time, sequence_,pts>=0?std::optional<Timestamp>(pts*1000):std::nullopt})) metrics_.drop();
        metrics_.connected(true); metrics_.clear_error(); metrics_.tick(time);
        const auto channel = metrics_.channel();
        const auto size = frame.size();
        channel->publish(ids_[0], {std::int64_t{size.width()}, {}, time, true, 1});
        channel->publish(ids_[1], {std::int64_t{size.height()}, {}, time, true, 1});
        channel->publish(ids_[2], {static_cast<std::int64_t>(sequence_), {}, time, true, 1});
        channel->publish(ids_[3], {static_cast<std::int64_t>(metrics_.status().dropped), {}, time, true, 1});
    }
    SourceMetrics& metrics_;
    TemporalVideoBuffer& frames_;
    const std::array<SignalId, 4>& ids_;
    PlaybackState& playback_;
    VideoSource::Settings settings_;
    std::unique_ptr<QMediaDevices> devices_;
    std::unique_ptr<QTimer> retry_timer_;
    std::unique_ptr<QCamera> camera_;
    std::unique_ptr<QMediaPlayer> player_;
    std::unique_ptr<QVideoSink> sink_;
    std::unique_ptr<QMediaCaptureSession> session_;
    bool enabled_{};
    Timestamp last_frame_{}, previous_frame_{};
    std::uint64_t sequence_{};
    qint64 pts_origin_{-1},last_pts_{-1};Timestamp clock_origin_{};
};
}
struct VideoSource::Impl { QThread thread; VideoWorker* worker{};PlaybackState playback; };
VideoSource::VideoSource(Registry& registry, std::shared_ptr<Channel> channel)
    : impl_(std::make_unique<Impl>()), metrics_(channel->source_id, "video", channel) {
    const auto root = "/ih/v1/source/video/" + metrics_.status().id + "/";
    const char* names[]{"width", "height", "frame_sequence", "dropped_frames"};
    for (std::size_t i = 0; i < ids_.size(); ++i)
        ids_[i] = registry.register_signal({root + names[i], names[i], metrics_.status().id,
            SignalType::Integer, DataLevel::Raw, i < 2 ? "px" : "count", {}, {}, {}});
    impl_->worker = new VideoWorker(metrics_, frames_, ids_,impl_->playback);
    impl_->worker->moveToThread(&impl_->thread);
    impl_->thread.start();
}
VideoSource::~VideoSource() {
    stop();
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker] { delete worker; }, Qt::BlockingQueuedConnection);
    impl_->thread.quit(); impl_->thread.wait();
}
std::vector<VideoDeviceInfo> VideoSource::enumerate() {
    std::vector<VideoDeviceInfo> result;
    for (const auto& device : QMediaDevices::videoInputs()) {
        VideoDeviceInfo info{device.id().toHex().toStdString(), device.description().toStdString(), {}, device.isDefault()};
        for (const auto& mode : device.videoFormats()) info.modes.push_back({mode.resolution().width(), mode.resolution().height(), mode.minFrameRate(), mode.maxFrameRate()});
        result.push_back(std::move(info));
    }
    return result;
}
void VideoSource::configure(SourceConfig config) {
    Settings next;
    for (const auto& [key, value] : config) {
        if (key == "device_id" && std::holds_alternative<std::string>(value)) next.device_id = std::get<std::string>(value);
        else if(key=="file_path"&&std::holds_alternative<std::string>(value))next.file_path=std::get<std::string>(value);
        else if(key=="file_loop"&&std::holds_alternative<bool>(value))next.file_loop=std::get<bool>(value);
        else if (key == "width" && std::holds_alternative<std::int64_t>(value)) {
            const auto requested = std::get<std::int64_t>(value);
            if (requested < 0 || requested > 16384) throw std::invalid_argument("Invalid camera width");
            next.width = static_cast<int>(requested);
        }
        else if (key == "height" && std::holds_alternative<std::int64_t>(value)) {
            const auto requested = std::get<std::int64_t>(value);
            if (requested < 0 || requested > 16384) throw std::invalid_argument("Invalid camera height");
            next.height = static_cast<int>(requested);
        }
        else if (key == "fps" && std::holds_alternative<double>(value)) next.fps = std::get<double>(value);
        else if (key == "analysis_width" && std::holds_alternative<std::int64_t>(value)) {
            const auto requested = std::get<std::int64_t>(value);
            if (requested <= 0 || requested > 16384) throw std::invalid_argument("Invalid analysis width");
            next.analysis_width = static_cast<int>(requested);
        }
        else if (key == "analysis_height" && std::holds_alternative<std::int64_t>(value)) {
            const auto requested = std::get<std::int64_t>(value);
            if (requested <= 0 || requested > 16384) throw std::invalid_argument("Invalid analysis height");
            next.analysis_height = static_cast<int>(requested);
        }
        else throw std::invalid_argument("Unknown video option or wrong type: " + key);
    }
    if (next.width < 0 || next.height < 0 || next.fps < 0 || !std::isfinite(next.fps)
        || next.analysis_width <= 0 || next.analysis_height <= 0) throw std::invalid_argument("Invalid video mode");
    std::lock_guard lock(lifecycle_);
    if (started_) throw std::logic_error("Stop video before configuring");
    settings_ = std::move(next);
}
void VideoSource::start() {
    std::lock_guard lock(lifecycle_);
    if (started_) return;
    started_ = true;
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker, settings = settings_] { worker->open(settings); }, Qt::QueuedConnection);
}
void VideoSource::stop() {
    std::lock_guard lock(lifecycle_);
    if (!started_) return;
    started_ = false;
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker] { worker->close(); }, Qt::BlockingQueuedConnection);
}
void VideoSource::reconnect() { stop(); start(); }
SourceStatus VideoSource::status() const {
    auto result = metrics_.status();
    std::lock_guard lock(lifecycle_); result.running = started_;
    return result;
}
SourceConfig VideoSource::configuration() const {
    std::lock_guard lock(lifecycle_);
    return {{"device_id",settings_.device_id},{"width",std::int64_t(settings_.width)},
        {"file_path",settings_.file_path},{"file_loop",settings_.file_loop},
        {"height",std::int64_t(settings_.height)},{"fps",settings_.fps},
        {"analysis_width",std::int64_t(settings_.analysis_width)},
        {"analysis_height",std::int64_t(settings_.analysis_height)}};
}
VideoSource::Playback VideoSource::playback()const{
    const auto& p=impl_->playback;return {p.available.load(),p.playing.load(),p.paused.load(),p.loop.load(),p.position.load(),p.duration.load(),p.speed.load()};
}
void VideoSource::playFile(){QMetaObject::invokeMethod(impl_->worker,[w=impl_->worker]{w->play();},Qt::QueuedConnection);}
void VideoSource::pauseFile(){QMetaObject::invokeMethod(impl_->worker,[w=impl_->worker]{w->pause();},Qt::QueuedConnection);}
void VideoSource::stopFile(){QMetaObject::invokeMethod(impl_->worker,[w=impl_->worker]{w->stop();},Qt::QueuedConnection);}
void VideoSource::seekFile(double seconds){if(std::isfinite(seconds))QMetaObject::invokeMethod(impl_->worker,[w=impl_->worker,seconds]{w->seek(seconds);},Qt::QueuedConnection);}
void VideoSource::setFileSpeed(double speed){if(std::isfinite(speed)&&speed>=.25&&speed<=4)QMetaObject::invokeMethod(impl_->worker,[w=impl_->worker,speed]{w->rate(speed);},Qt::QueuedConnection);}
void VideoSource::setFileLoop(bool enabled){
    {std::lock_guard lock(lifecycle_);settings_.file_loop=enabled;}
    QMetaObject::invokeMethod(impl_->worker,[w=impl_->worker,enabled]{w->loop(enabled);},Qt::QueuedConnection);
}
}
