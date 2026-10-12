#pragma once
#include "inputhub/routing/routing.hpp"
#include <QHostAddress>
#include <QTcpServer>
#include <QUdpSocket>
#include <condition_variable>
#include <deque>

namespace inputhub::outputs {
QByteArray osc_encode(const std::string& address,const Value& value);
class OscDestination final:public routing::Destination {
public:
    OscDestination(QString host,quint16 port);
    ~OscDestination() override;
    void start();
    void stop();
    bool enqueue(const routing::RoutePacket& packet)override;
    routing::DestinationStatus status()const override;
    QString host() const { return host_; }
    quint16 port() const { return port_; }
private:
    void run(std::stop_token stop);
    QString host_;quint16 port_;
    mutable std::mutex mutex_;std::condition_variable_any wake_;
    std::deque<routing::RoutePacket> queue_;
    routing::DestinationStatus status_;
    std::jthread worker_;
    std::atomic<bool> accepting_{false};
};
class OscQueryServer final {
public:
    OscQueryServer(const Registry& registry,quint16 osc_port,quint16 http_port=5678);
    bool start();
    void stop();
    quint16 port()const;
private:
    QByteArray response(const QString& path)const;
    const Registry& registry_;quint16 osc_port_,http_port_;
    QTcpServer server_;
};
}
