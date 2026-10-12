#pragma once
#include "inputhub/core/engine.hpp"
#include "inputhub/interaction/interaction.hpp"
#include "inputhub/sources/source.hpp"
#include <QVariantList>
#include <functional>
#include "inputhub/analysis/perception.hpp"
#include "inputhub/outputs/osc.hpp"
#ifdef _WIN32
#include "inputhub/outputs/midi.hpp"
#endif
#include <QJsonObject>
#include <QTimer>
#include <QObject>
#include <atomic>
#include <map>
#include <thread>

namespace inputhub {
// Shared project/session service. No QML or QtQuick dependency. The optional
// observation callback belongs to the desktop presentation adapter.
class SessionController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString selectedPath READ selectedPath NOTIFY changed)
    Q_PROPERTY(QString sourceFilter READ sourceFilter NOTIFY changed)
    Q_PROPERTY(bool advanced READ advanced NOTIFY changed)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString projectPath READ projectPath NOTIFY changed)
    Q_PROPERTY(bool recording READ recording NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(bool demo READ demo NOTIFY changed)
    Q_PROPERTY(double position READ position NOTIFY changed)
    Q_PROPERTY(double duration READ duration NOTIFY changed)
    Q_PROPERTY(QVariantList activity READ activity NOTIFY changed)
    Q_PROPERTY(double cpu READ cpu NOTIFY changed)
    Q_PROPERTY(double oscSendHz READ oscSendHz NOTIFY changed)
    Q_PROPERTY(int previewFps READ previewFps WRITE setPreviewFps NOTIFY changed)
    Q_PROPERTY(QStringList checkedPaths READ checkedPaths NOTIFY changed)
    Q_PROPERTY(bool selective READ selective WRITE setSelective NOTIFY changed)
    Q_PROPERTY(QStringList previewStreams READ previewStreams NOTIFY previewsChanged)
    Q_PROPERTY(QStringList floatingStreams READ floatingStreams NOTIFY previewsChanged)
    Q_PROPERTY(QVariantList cameraModes READ cameraModes CONSTANT)
    Q_PROPERTY(int outputHz READ outputHz WRITE setOutputHz NOTIFY changed)
    Q_PROPERTY(bool sourcesFolded READ sourcesFolded WRITE setSourcesFolded NOTIFY changed)
    Q_PROPERTY(double speed READ speed NOTIFY changed)
    Q_PROPERTY(bool loop READ loop NOTIFY changed)
    Q_PROPERTY(bool hasPlayback READ hasPlayback NOTIFY changed)
    Q_PROPERTY(QString transportLabel READ transportLabel NOTIFY changed)
    Q_PROPERTY(bool dataFolded READ dataFolded WRITE setDataFolded NOTIFY changed)
    Q_PROPERTY(QString analysisSummary READ analysisSummary NOTIFY changed)
    Q_PROPERTY(QString helpBaseUrl READ helpBaseUrl CONSTANT)
    Q_PROPERTY(bool leapIrEnabled READ leapIrEnabled NOTIFY changed)
public:
    SessionController(Engine& runtime,std::shared_ptr<Channel> replay_channel,std::function<QVariantList()> signal_rows,Perception& perception,
        interaction::Engine& interaction,routing::Engine& routing,std::vector<Source*> sources,
        std::vector<std::shared_ptr<outputs::OscDestination>>& osc_outputs
#ifdef _WIN32
        ,std::vector<std::shared_ptr<outputs::MidiDestination>>& midi_outputs
#endif
        );
    ~SessionController() override;
    QString selectedPath() const{return selected_path_;}
    QString sourceFilter() const{return source_filter_;}
    bool advanced() const{return advanced_;}
    QVariantMap selected() const{return selected_;}
    QString message() const{return message_;}
    QString projectPath() const{return project_path_;}
    bool recording() const{return recording_;}
    bool playing() const;
    bool paused() const;
    bool demo() const{return demo_;}
    double position() const;
    double duration() const;
    double speed()const;
    bool loop()const;
    bool hasPlayback()const{return video_transport_||!replay_.empty();}
    QString transportLabel()const{return video_transport_?"VIDEO":"REPLAY";}
    bool sourcesFolded()const{return ui_state_.value("sources_folded").toBool();}
    Q_INVOKABLE void setSourcesFolded(bool enabled);
    QVariantList activity() const{return activity_;}
    double cpu() const{return cpu_;}
    double oscSendHz() const{return osc_send_hz_;}
    int previewFps() const{return ui_state_.value("preview_fps").toInt(30);}
    QStringList checkedPaths() const;
    bool selective() const{return ui_state_.value("selected_only").toBool();}
    bool dataFolded()const{return ui_state_.value("selected_view").toBool(selective());}
    Q_INVOKABLE void setDataFolded(bool enabled);
    QString analysisSummary()const;
    QString helpBaseUrl()const;
    Q_INVOKABLE QString helpText(QString topic="all")const;
    QStringList previewStreams() const;
    QStringList floatingStreams() const;
    QVariantList cameraModes() const;
    int outputHz() const{return ui_state_.value("output_hz").toInt(30);}
    Q_INVOKABLE void setOutputHz(int hz);
    Q_INVOKABLE void setSelective(bool enabled);
    Q_INVOKABLE void checkData(QString path,bool enabled);
    Q_INVOKABLE void checkGroup(QString prefix,bool enabled);
    Q_INVOKABLE void setPreview(QString stream,bool enabled);
    Q_INVOKABLE void movePreview(QString stream,int offset);
    Q_INVOKABLE void floatPreview(QString stream,bool floating);
    Q_INVOKABLE QVariantMap previewRect(QString stream) const;
    Q_INVOKABLE void storePreviewRect(QString stream,int x,int y,int width,int height);
    Q_INVOKABLE bool loadFile(QString path);
    Q_INVOKABLE bool loadVideo(QString path);
    Q_INVOKABLE void setCameraMode(int width,int height,double fps);
    Q_INVOKABLE void setRange(double minimum,double maximum);
    Q_INVOKABLE void addCheckedOscRoutes(QString host,int port);
    Q_INVOKABLE void setPreviewFps(int fps);
    Q_INVOKABLE void setSourceEnabled(QString id,bool enabled);
    Q_INVOKABLE void stopAllSources();
    Q_INVOKABLE void selectSignal(QString path);
    Q_INVOKABLE void setSourceFilter(QString filter);
    Q_INVOKABLE void setAdvanced(bool shown);
    Q_INVOKABLE QString displayName(QString path,QString fallback) const;
    Q_INVOKABLE void beginLearn(QString kind);
    Q_INVOKABLE void renameSignal(QString name);
    Q_INVOKABLE void setRole(QString role);
    Q_INVOKABLE void setNormalize(bool enabled);
    Q_INVOKABLE void normalizeSignal();
    Q_INVOKABLE void toggleAutoHighest();
    bool leapIrEnabled()const;
    Q_INVOKABLE void setLeapIrEnabled(bool enabled);
    Q_INVOKABLE void setInvert(bool enabled);
    Q_INVOKABLE void setSmooth(double seconds);
    Q_INVOKABLE void setGain(double gain);
    Q_INVOKABLE void setCurve(double exponent);
    Q_INVOKABLE void setGate(bool enabled,double threshold);
    Q_INVOKABLE void setSignedRange(bool enabled);
    Q_INVOKABLE void resetShaping();
    Q_INVOKABLE void learnRange();
    Q_INVOKABLE void calibrate(QString kind);
    Q_INVOKABLE void addOscRoute(QString host,int port,QString address);
    Q_INVOKABLE void addMidiRoute(QString port,int channel,int cc);
    Q_INVOKABLE void removeRoute(QString id);
    Q_INVOKABLE bool saveProject(QString path);
    Q_INVOKABLE bool loadProject(QString path);
    Q_INVOKABLE void startRecording(QString path);
    Q_INVOKABLE void stopRecording();
    Q_INVOKABLE bool loadRecording(QString path);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stopReplay();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void setSpeed(double speed);
    Q_INVOKABLE void setLoop(bool enabled);
    Q_INVOKABLE void startDemo();
signals:void changed();void previewsChanged();
private:
    struct ReplayItem {std::string path;Sample sample;Timestamp recorded_time{};};
    void tick();
    void status(QString value);
    void refreshSelected();
    void replayTick();
    void stopRecordedReplay();
    void stopLiveSources();
    void pruneOutputs();
    std::vector<routing::Processor> selectedProcessors(QString path={}) const;
    void refreshDemand();
    void updateShaping();
    void cancelAutoCaptures();
    VideoSource* transportVideo()const;
    QJsonObject projectObject() const;
    bool applyProject(const QJsonObject& root);
    Engine& runtime_;std::function<QVariantList()> signal_rows_;Perception& perception_;
    interaction::Engine& interaction_;routing::Engine& routing_;
    std::vector<Source*> sources_;
    std::vector<std::shared_ptr<outputs::OscDestination>>& osc_outputs_;
#ifdef _WIN32
    std::vector<std::shared_ptr<outputs::MidiDestination>>& midi_outputs_;
#endif
    std::shared_ptr<Channel> replay_channel_;
    QTimer timer_;
    QString selected_path_,source_filter_,message_,project_path_,learn_kind_,range_path_;
    QVariantMap selected_;QVariantList activity_;
    QJsonObject signal_settings_,calibration_,ui_state_;
    std::map<QString,SignalId> auto_captures_;
    bool recording_{},demo_{},advanced_{};
    bool video_transport_{};
    struct PreviewState {routing::Pipeline pipeline;std::uint64_t updates{};std::optional<double> value;};
    std::map<QString,PreviewState> shaping_previews_;
    std::atomic<bool> playing_{false},paused_{false},loop_{false};
    std::atomic<double> speed_{1},position_s_{0};
    double duration_s_{};
    Timestamp range_until_{},replay_epoch_{},replay_offset_{};
    double range_min_{},range_max_{};
    std::unique_ptr<RecordingTap> tap_;
    std::jthread record_worker_,replay_worker_;
    std::mutex replay_mutex_;
    std::atomic<bool> record_failed_{false};
    std::vector<ReplayItem> replay_;
    std::size_t replay_index_{};
    std::map<std::string,SignalId> replay_ids_;
    std::map<std::string,std::vector<std::size_t>> replay_states_;
    std::vector<Update> seek_states_;
    std::size_t seek_state_index_{};
    std::map<std::string,std::uint64_t> learned_updates_;
    std::uint64_t event_cursor_{};
    Timestamp perf_time_{};
    double perf_cpu_seconds_{},cpu_{},osc_send_hz_{};
    std::uint64_t perf_osc_sent_{};
};
}
