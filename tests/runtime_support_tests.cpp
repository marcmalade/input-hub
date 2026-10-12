#include "inputhub/platform/runtime_support.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <csignal>
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#endif
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    if(app.arguments().contains("--crash")){
        inputhub::platform::RuntimeSupport support;support.start(app.arguments());
#ifdef _WIN32
        RaiseException(EXCEPTION_ACCESS_VIOLATION,EXCEPTION_NONCONTINUABLE,0,nullptr);
#endif
        return 2;
    }
    try{
        QTemporaryDir dir(QDir::current().filePath("runtime-tests-XXXXXX"));check(dir.isValid(),"temp dir");
        QString log;
        {inputhub::platform::RuntimeSupport support;support.start({"test","--log-dir",dir.path()});
            log=support.logPath();support.log("REGRESSION_LOG_FLUSH");qWarning("REGRESSION_QT_MESSAGE");
            std::raise(SIGTERM);check(support.shutdownRequested(),"SIGTERM shutdown request");}
        QFile f(log);check(f.open(QIODevice::ReadOnly),"log readable");auto bytes=f.readAll();
        check(bytes.contains("REGRESSION_LOG_FLUSH")&&bytes.contains("REGRESSION_QT_MESSAGE"),"queued logs lost on stop");
#ifdef _WIN32
        QProcess child;child.start(app.applicationFilePath(),{"--crash","--log-dir",dir.path()});
        check(child.waitForStarted(3000)&&child.waitForFinished(10000),"crash child timeout");
        check(child.exitCode()!=0,"crash child unexpectedly succeeded");
        const auto dumps=QDir(dir.path()).entryInfoList({"*.dmp"},QDir::Files);
        check(dumps.size()==1&&dumps[0].size()>1024,"native minidump missing");
        std::cout<<"PASS isolated native crash dump bytes="<<dumps[0].size()<<'\n';
#endif
        std::cout<<"PASS shutdown request and asynchronous log flush\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
