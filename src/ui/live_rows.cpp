#include "inputhub/ui/live_rows.hpp"
#include <QSet>

namespace inputhub {
void LiveRows::updateRows(const QVariantList& incoming){
    auto key=[&](const QVariant& row){return row.toMap().value(key_).toString();};
    const auto previous=rows_.size();
    QSet<QString> wanted;for(const auto& row:incoming)wanted.insert(key(row));
    for(int i=int(rows_.size())-1;i>=0;--i)if(!wanted.contains(key(rows_[i]))){
        beginRemoveRows({},i,i);rows_.removeAt(i);endRemoveRows();
    }
    for(int i=0;i<incoming.size();++i){
        const auto id=key(incoming[i]);
        if(i>=rows_.size()||key(rows_[i])!=id){
            int found=i+1;while(found<rows_.size()&&key(rows_[found])!=id)++found;
            if(found<rows_.size()){
                beginMoveRows({},found,found,{},i);rows_.move(found,i);endMoveRows();
            }else{beginInsertRows({},i,i);rows_.insert(i,incoming[i]);endInsertRows();}
        }
        if(rows_[i]!=incoming[i]){rows_[i]=incoming[i];emit dataChanged(index(i),index(i),{Qt::UserRole});}
    }
    if(previous!=rows_.size())emit countChanged();
}
}
