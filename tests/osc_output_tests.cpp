#include "inputhub/outputs/osc.hpp"
#include <QCoreApplication>
#include <QUdpSocket>
#include <QTcpSocket>
#include <QElapsedTimer>
#include <thread>
#include <bit>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>

int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    QUdpSocket first,second;
    assert(first.bind(QHostAddress::LocalHost,0));
    assert(second.bind(QHostAddress::LocalHost,0));
    inputhub::outputs::OscDestination a("127.0.0.1",first.localPort());
    inputhub::outputs::OscDestination b("127.0.0.1",second.localPort());
    a.start();b.start();
    const double value=.123456789012345;
    assert(a.enqueue({"a","/ih/v1/interaction/focus_x",value,inputhub::Clock::now(),1,false}));
    assert(b.enqueue({"b","/custom/precision",value,inputhub::Clock::now(),1,false}));
    assert(first.waitForReadyRead(2000));assert(second.waitForReadyRead(2000));
    auto check=[&](QUdpSocket& socket,const QByteArray& expected){
        QByteArray bytes;bytes.resize(socket.pendingDatagramSize());socket.readDatagram(bytes.data(),bytes.size());
        assert(bytes.startsWith(expected));assert(bytes.contains(",d"));assert(bytes.size()>=8);
        std::uint64_t bits=0;for(int i=bytes.size()-8;i<bytes.size();++i)bits=(bits<<8)|static_cast<unsigned char>(bytes[i]);
        assert(std::bit_cast<double>(bits)==value);
    };
    check(first,"/ih/v1/interaction/focus_x");check(second,"/custom/precision");
    // A destination can disappear; its peer continues and a new receiver recovers.
    const auto first_port=first.localPort();first.close();
    assert(a.enqueue({"a","/lost",value,inputhub::Clock::now(),1,false}));
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    assert(b.enqueue({"b","/peer",value,inputhub::Clock::now(),1,false}));
    assert(second.waitForReadyRead(2000));check(second,"/peer");
    assert(first.bind(QHostAddress::LocalHost,first_port));
    assert(a.enqueue({"a","/recovered",value,inputhub::Clock::now(),1,false}));
    assert(first.waitForReadyRead(2000));check(first,"/recovered");
    a.stop();b.stop();
    assert(a.status().sent>=2&&b.status().sent==2);
    inputhub::Registry registry;
    inputhub::outputs::OscQueryServer query(registry,9000,0);assert(query.start());
    QTcpSocket client;client.connectToHost(QHostAddress::LocalHost,query.port());
    auto pump=[&](int milliseconds){QElapsedTimer timer;timer.start();while(timer.elapsed()<milliseconds){QCoreApplication::processEvents();std::this_thread::sleep_for(std::chrono::milliseconds(1));}};
    pump(30);assert(client.state()==QTcpSocket::ConnectedState);
    client.write("GET /?HOST_INFO HTTP/1.1\r\nHost: local");pump(30);assert(client.bytesAvailable()==0);
    client.write("host\r\n\r\n");pump(50);assert(client.readAll().contains("INPUT HUB"));
    QTcpSocket flood;flood.connectToHost(QHostAddress::LocalHost,query.port());pump(30);
    flood.write(QByteArray(10000,'x'));pump(60);assert(flood.state()==QTcpSocket::UnconnectedState);
    query.stop();
    std::cout<<"PASS two independent OSC destinations with 64-bit precision\n";
    std::cout<<"PASS receiver close/reopen and bounded fragmented OSCQuery requests\n";
}
