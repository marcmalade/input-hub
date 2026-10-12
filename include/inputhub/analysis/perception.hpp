#pragma once
#include "inputhub/sources/video_source.hpp"
#include "inputhub/sources/audio_source.hpp"
#include <QObject>
#include <QVariantList>
#include <functional>
#include "leap.hpp"

namespace inputhub {
struct StereoInfraredFrame {
    Timestamp timestamp{};
    std::uint64_t sequence{};
    std::optional<Timestamp> source_time_ns;
    std::array<QImage,2> images;
};
// Analysis workers borrow raw adapters; presentation only changes atomic settings.
class Perception final : public QObject {
    Q_OBJECT
    Q_PROPERTY(int profile READ profile WRITE setProfile NOTIFY settingsChanged)
    Q_PROPERTY(bool faceEnabled READ faceEnabled WRITE setFaceEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool flowEnabled READ flowEnabled WRITE setFlowEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool detailedData READ detailedData WRITE setDetailedData NOTIFY settingsChanged)
    Q_PROPERTY(bool followInput READ followInput WRITE setFollowInput NOTIFY settingsChanged)
    Q_PROPERTY(int gridColumns READ gridColumns NOTIFY settingsChanged)
    Q_PROPERTY(int gridRows READ gridRows NOTIFY settingsChanged)
    Q_PROPERTY(double persistenceSeconds READ persistenceSeconds WRITE setPersistenceSeconds NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap imageFlips READ imageFlips NOTIFY settingsChanged)
public:
    Perception(Engine& engine,VideoSource& video,AudioSource& audio,
        std::function<std::optional<analysis::HandFrame>()> leap = {},
        std::function<std::shared_ptr<const StereoInfraredFrame>()> infrared = {});
    ~Perception() override;
    std::vector<Source*> sources() const;
    int profile() const;
    void setProfile(int value);
    bool faceEnabled() const;
    void setFaceEnabled(bool value);
    bool flowEnabled() const;
    void setFlowEnabled(bool value);
    bool detailedData() const;
    void setDetailedData(bool value);
    bool followInput() const;
    void setFollowInput(bool value);
    void selectData(const QStringList& paths,bool restricted);
    void setPreviewStreams(const QStringList& streams);
    Q_INVOKABLE void learnBackground();
    Q_INVOKABLE void setGrid(int columns,int rows);
    Q_INVOKABLE void setThreshold(double value);
    int gridColumns() const;
    int gridRows() const;
    double threshold() const;
    double persistenceSeconds()const;
    void setPersistenceSeconds(double seconds);
    QVariantMap imageFlips()const;
    Q_INVOKABLE void setImageFlip(QString input,bool horizontal,bool vertical);
    QImage orientImage(const QString& input,QImage image)const;
    QByteArray exportBackground() const;
    bool importBackground(const QByteArray& data,bool validate_only=false);
    QImage image(const QString& name) const;
    std::pair<QImage,Timestamp> imageWithTime(const QString& name) const;
signals:
    void settingsChanged();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
