#pragma once
#include "inputhub/sources/synthetic.hpp"
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <vector>
#include <unordered_map>
#include <QQuickPaintedItem>
#include "inputhub/ui/live_rows.hpp"
#include "inputhub/routing/routing.hpp"
#include "inputhub/interaction/interaction.hpp"
#ifdef INPUTHUB_HAS_SPOUT
#include "inputhub/outputs/spout.hpp"
#endif

namespace inputhub {
class HistoryTrace:public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList samples READ samples WRITE setSamples)
    Q_PROPERTY(bool autoRange READ autoRange WRITE setAutoRange)
    Q_PROPERTY(double minimum READ minimum WRITE setMinimum)
    Q_PROPERTY(double maximum READ maximum WRITE setMaximum)
public:
    using QQuickPaintedItem::QQuickPaintedItem;
    QVariantList samples()const{return samples_;}
    void setSamples(QVariantList values){samples_=std::move(values);update();}
    void paint(QPainter* painter)override;
    bool autoRange()const{return auto_range_;}void setAutoRange(bool v){auto_range_=v;update();}
    double minimum()const{return minimum_;}void setMinimum(double v){minimum_=v;update();}
    double maximum()const{return maximum_;}void setMaximum(double v){maximum_=v;update();}
private:QVariantList samples_;bool auto_range_{true};double minimum_{},maximum_{1};
};
// Presentation adapter borrows the runtime; it never owns acquisition objects.
class Diagnostics final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList signalRows READ signalRows NOTIFY changed)
    Q_PROPERTY(QVariantList sources READ sources NOTIFY changed)
    Q_PROPERTY(QVariantList routeRows READ routeRows NOTIFY changed)
    Q_PROPERTY(QVariantList mediaRows READ mediaRows NOTIFY changed)
    Q_PROPERTY(QVariantList policyRows READ policyRows NOTIFY changed)
    Q_PROPERTY(QAbstractItemModel* sourceModel READ sourceModel CONSTANT)
    Q_PROPERTY(QAbstractItemModel* signalModel READ signalModel CONSTANT)
    Q_PROPERTY(QAbstractItemModel* routeModel READ routeModel CONSTANT)
    Q_PROPERTY(QAbstractItemModel* policyModel READ policyModel CONSTANT)
    Q_PROPERTY(QString eventSummary READ eventSummary NOTIFY changed)
    Q_PROPERTY(QString engineSummary READ engineSummary NOTIFY changed)
public:
    Diagnostics(Engine& engine, std::vector<Source*> sources,
        routing::Engine* routing=nullptr,interaction::Engine* interaction=nullptr
#ifdef INPUTHUB_HAS_SPOUT
        ,outputs::SpoutOutput* media=nullptr
#endif
        );
    QVariantList signalRows() const { return signals_; }
    QVariantList sources() const { return sources_; }
    QVariantList routeRows() const { return routes_; }
    QVariantList mediaRows() const { return media_; }
    QVariantList policyRows() const { return policies_; }
    QAbstractItemModel* sourceModel() {return &source_model_;}
    QAbstractItemModel* signalModel() {return &signal_model_;}
    QAbstractItemModel* routeModel() {return &route_model_;}
    QAbstractItemModel* policyModel() {return &policy_model_;}
    QString eventSummary() const { return event_summary_; }
    QString engineSummary() const { return engine_summary_; }
    Q_INVOKABLE void toggleSource(int index);
    Q_INVOKABLE void reconnectSource(int index);
    Q_INVOKABLE void setFilter(QString filter);
    Q_INVOKABLE void setViewFilter(QString source,QString search);
    Q_INVOKABLE void setRelevant(bool enabled){relevant_=enabled;refresh();}
    Q_INVOKABLE void setSourcesFolded(bool enabled){sources_folded_=enabled;refresh();}
    void setSelectedData(const QStringList& paths,bool only);
    Q_INVOKABLE void nextPolicy(QString name);
    Q_INVOKABLE void nextCandidate(QString name);
signals:
    void changed();
private:
    void refresh();
    Engine& engine_;
    std::vector<Source*> source_refs_;
    routing::Engine* routing_{};interaction::Engine* interaction_{};
#ifdef INPUTHUB_HAS_SPOUT
    outputs::SpoutOutput* media_output_{};
#endif
    QTimer timer_;
    QVariantList signals_, sources_,routes_,media_,policies_;
    QString event_summary_{"Waiting for a timestamped trigger"}, engine_summary_;
    std::uint64_t cursor_{}, missed_{};
    struct History { std::uint64_t updates{}; Timestamp timestamp{}, rate_time{}; std::uint64_t rate_updates{}; double hz{}; QVariantList values;QVariant last; };
    std::unordered_map<SignalId,History> histories_;
    QString filter_{"video_analysis"};
    QString view_source_,view_search_;
    bool relevant_{};
    bool sources_folded_{};
    bool selected_only_{};QStringList selected_paths_;
    std::unordered_map<std::string,QVariantList> output_histories_;
    std::unordered_map<std::string,std::uint64_t> output_last_counts_;
    LiveRows source_model_{"id"},signal_model_{"path"},route_model_{"id"},policy_model_{"name"};
};
}
