#pragma once
#include <QAbstractListModel>
#include <QVariantList>

namespace inputhub {
// Live values update existing delegates. Only discovery/filtering changes rows.
class LiveRows final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    explicit LiveRows(QString key, QObject* parent=nullptr):QAbstractListModel(parent),key_(std::move(key)){}
    int rowCount(const QModelIndex& parent={}) const override {return parent.isValid()?0:int(rows_.size());}
    QVariant data(const QModelIndex& index,int role) const override {
        return index.isValid()&&index.row()<rows_.size()&&role==Qt::UserRole?rows_[index.row()]:QVariant{};
    }
    QHash<int,QByteArray> roleNames() const override {return {{Qt::UserRole,"modelData"}};}
    void updateRows(const QVariantList& incoming);
signals:
    void countChanged();
private:
    QString key_;
    QVariantList rows_;
};
}
