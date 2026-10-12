#include "inputhub/outputs/osc.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>
#include <algorithm>
#include <bit>

namespace inputhub::outputs {
namespace {
void padded(QByteArray& result,const std::string& text){result.append(text.data(),static_cast<qsizetype>(text.size()));result.append('\0');while(result.size()%4)result.append('\0');}
void u64(QByteArray& result,std::uint64_t bits){for(int i=7;i>=0;--i)result.append(char((bits>>(i*8))&255));}
QJsonValue value_json(const Value& value){return std::visit([](auto v)->QJsonValue{
    using T=decltype(v);if constexpr(std::is_same_v<T,double>)return v;
    else if constexpr(std::is_same_v<T,bool>)return v;
    else if constexpr(std::is_same_v<T,std::int64_t>)return static_cast<double>(v);
    else if constexpr(std::is_same_v<T,Vec2>)return QJsonArray{v.x,v.y};
    else if constexpr(std::is_same_v<T,Vec3>)return QJsonArray{v.x,v.y,v.z};
    else return v?QString::fromStdString(*v):QString{};
},value);}
QString typetag(const SignalSnapshot& signal){
    const auto type=signal.descriptor.type;
    if(type==SignalType::Event&&signal.updates){
        if(std::holds_alternative<std::int64_t>(signal.sample.value))return "h";
        if(std::holds_alternative<bool>(signal.sample.value))return std::get<bool>(signal.sample.value)?"T":"F";
        if(std::holds_alternative<Text>(signal.sample.value))return "s";
        if(std::holds_alternative<Vec2>(signal.sample.value))return "dd";
        if(std::holds_alternative<Vec3>(signal.sample.value))return "ddd";
    }
    switch(type){
    case SignalType::Continuous:return "d";
    case SignalType::Boolean:return signal.updates&&std::holds_alternative<bool>(signal.sample.value)
        &&!std::get<bool>(signal.sample.value)?"F":"T";
    case SignalType::Integer:case SignalType::State:return "h";
    case SignalType::Vector2:return "dd";case SignalType::Vector3:return "ddd";
    case SignalType::Text:return "s";case SignalType::Event:return "d";
}return "";}
QJsonObject leaf(const SignalSnapshot& signal){
    const auto& d=signal.descriptor;QJsonObject node{{"FULL_PATH",QString::fromStdString(d.path)},
        {"TYPE",typetag(signal)},{"ACCESS",1},{"DESCRIPTION",QString::fromStdString(d.name)},
        {"CONTENTS",QJsonObject{}}};
    if(signal.updates&&signal.sample.valid)node["VALUE"]=QJsonArray{value_json(signal.sample.value)};
    if(d.physical_range)node["RANGE"]=QJsonArray{QJsonObject{{"MIN",d.physical_range->minimum},{"MAX",d.physical_range->maximum}}};
    else if(d.normalized_range)node["RANGE"]=QJsonArray{QJsonObject{{"MIN",d.normalized_range->minimum},{"MAX",d.normalized_range->maximum}}};
    if(!d.unit.empty())node["UNIT"]=QString::fromStdString(d.unit);
    return node;
}
void insert(QJsonObject& node,const QStringList& parts,int index,const SignalSnapshot& signal,const QString& prefix){
    auto content=node.value("CONTENTS").toObject();const auto key=parts[index];
    const auto path=prefix+"/"+key;
    QJsonObject child=content.value(key).toObject();
    if(index==parts.size()-1)child=leaf(signal);
    else {if(child.isEmpty())child=QJsonObject{{"FULL_PATH",path},{"CONTENTS",QJsonObject{}}};
        insert(child,parts,index+1,signal,path);}
    content[key]=child;node["CONTENTS"]=content;
}
QJsonObject traverse(QJsonObject node,const QStringList& parts){
    for(const auto& p:parts){node=node.value("CONTENTS").toObject().value(p).toObject();if(node.isEmpty())break;}
    return node;
}
}
QByteArray osc_encode(const std::string& address,const Value& value){
    if(address.empty()||address.front()!='/')return {};
    QByteArray result;padded(result,address);
    if(auto p=std::get_if<double>(&value)){padded(result,",d");u64(result,std::bit_cast<std::uint64_t>(*p));}
    else if(auto p=std::get_if<std::int64_t>(&value)){padded(result,",h");u64(result,std::bit_cast<std::uint64_t>(*p));}
    else if(auto p=std::get_if<bool>(&value)){padded(result,*p?",T":",F");}
    else return {};
    return result;
}
OscDestination::OscDestination(QString host,quint16 port):host_(std::move(host)),port_(port){status_.detail="stopped";}
OscDestination::~OscDestination(){stop();}
void OscDestination::start(){if(worker_.joinable())return;accepting_=true;worker_=std::jthread([this](std::stop_token s){run(s);});}
void OscDestination::stop(){accepting_=false;if(worker_.joinable()){worker_.request_stop();wake_.notify_all();worker_.join();}}
bool OscDestination::enqueue(const routing::RoutePacket& packet){std::lock_guard lock(mutex_);
    if(!accepting_||queue_.size()>=1024){++status_.dropped;return false;}
    queue_.push_back(packet);wake_.notify_one();return true;}
routing::DestinationStatus OscDestination::status()const{std::lock_guard lock(mutex_);return status_;}
void OscDestination::run(std::stop_token stop){
    QUdpSocket socket;const auto address=QHostAddress(host_);
    {std::lock_guard lock(mutex_);status_.connected=!address.isNull();status_.detail=status_.connected?"UDP ready":"invalid host";}
    while(!stop.stop_requested()){
        routing::RoutePacket packet;
        {std::unique_lock lock(mutex_);wake_.wait_for(lock,std::chrono::milliseconds(50),[&]{return !queue_.empty()||stop.stop_requested();});
            if(queue_.empty())continue;packet=std::move(queue_.front());queue_.pop_front();}
        const auto bytes=osc_encode(packet.address.empty()?packet.route_id:packet.address,packet.value);
        const auto sent=bytes.isEmpty()?-1:socket.writeDatagram(bytes,address,port_);
        std::lock_guard lock(mutex_);
        if(sent==bytes.size()){++status_.sent;status_.connected=true;status_.detail="UDP sent (receiver acknowledgement unavailable)";}
        else{++status_.errors;status_.connected=false;status_.detail=socket.errorString().toStdString();}
    }
    std::lock_guard lock(mutex_);status_.connected=false;status_.detail="stopped";status_.dropped+=queue_.size();queue_.clear();
}
OscQueryServer::OscQueryServer(const Registry& registry,quint16 osc_port,quint16 http_port):registry_(registry),osc_port_(osc_port),http_port_(http_port){
    QObject::connect(&server_,&QTcpServer::newConnection,&server_,[this]{
        while(auto* socket=server_.nextPendingConnection()){
            if(server_.findChildren<QTcpSocket*>(QString(),Qt::FindDirectChildrenOnly).size()>16){socket->abort();socket->deleteLater();continue;}
            socket->setReadBufferSize(8193);
            QTimer::singleShot(2000,socket,[socket]{socket->abort();socket->deleteLater();});
            QObject::connect(socket,&QTcpSocket::readyRead,socket,[this,socket]{
                auto request=socket->property("request").toByteArray()+socket->readAll();
                if(request.size()>8192){socket->abort();return;}
                if(!request.contains("\r\n\r\n")){socket->setProperty("request",request);return;}
                const auto line=request.left(request.indexOf("\r\n"));
                const auto fields=line.split(' ');if(fields.size()<2||fields[0]!="GET"){socket->disconnectFromHost();return;}
                const QByteArray body=response(QString::fromUtf8(fields[1]));
                const QByteArray header="HTTP/1.1 "+QByteArray(body.isEmpty()?"404 Not Found":"200 OK")+"\r\nContent-Type: application/json; charset=utf-8\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: "+QByteArray::number(body.size())+"\r\nConnection: close\r\n\r\n";
                socket->write(header+body);socket->disconnectFromHost();
            });QObject::connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
        }
    });
    server_.setMaxPendingConnections(16);
}
bool OscQueryServer::start(){return server_.listen(QHostAddress::LocalHost,http_port_);}
void OscQueryServer::stop(){server_.close();for(auto* socket:server_.findChildren<QTcpSocket*>()){socket->abort();socket->deleteLater();}}
quint16 OscQueryServer::port()const{return server_.serverPort();}
QByteArray OscQueryServer::response(const QString& request)const{
    if(request=="/?HOST_INFO")return QJsonDocument(QJsonObject{{"NAME","INPUT HUB"},{"OSC_IP","127.0.0.1"},
        {"OSC_PORT",int(osc_port_)},{"OSC_TRANSPORT","UDP"},{"EXTENSIONS",QJsonObject{{"ACCESS",true},{"VALUE",true},{"RANGE",true},{"UNIT",true},{"DESCRIPTION",true}}}}).toJson(QJsonDocument::Compact);
    QJsonObject root{{"FULL_PATH","/"},{"CONTENTS",QJsonObject{}}};
    for(const auto& signal:registry_.snapshot()){
        const auto parts=QString::fromStdString(signal.descriptor.path).split('/',Qt::SkipEmptyParts);
        if(!parts.isEmpty())insert(root,parts,0,signal,"");
    }
    const auto path=request.section('?',0,0);const auto parts=path.split('/',Qt::SkipEmptyParts);
    const auto selected=path=="/"?root:traverse(root,parts);
    return selected.isEmpty()?QByteArray{}:QJsonDocument(selected).toJson(QJsonDocument::Compact);
}
}
