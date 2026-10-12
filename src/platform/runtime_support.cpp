#include "inputhub/platform/runtime_support.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <atomic>
#include <csignal>
#include <ctime>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <DbgHelp.h>
#include <Psapi.h>
#include <crtdbg.h>
#endif

namespace inputhub::platform {
bool RuntimeSupport::hasConsoleWindow(){
#ifdef _WIN32
    return GetConsoleWindow()!=nullptr;
#else
    return false;
#endif
}
namespace {
std::atomic<bool> stopping{false};
RuntimeSupport* active{};
void signalHandler(int){stopping.store(true,std::memory_order_relaxed);}
void qtMessage(QtMsgType type,const QMessageLogContext&,const QString& message){
    if(active)active->log(QString::number(int(type))+" "+message.left(4096));
    if(type==QtFatalMsg){const auto bytes=message.toUtf8();std::fprintf(stderr,"QT_FATAL %s\n",bytes.constData());std::fflush(stderr);}
}
#ifdef _WIN32
wchar_t dump_path[32768]{};
BOOL WINAPI consoleHandler(DWORD kind){
    if(kind==CTRL_C_EVENT||kind==CTRL_BREAK_EVENT||kind==CTRL_CLOSE_EVENT){stopping=true;return TRUE;}return FALSE;
}
LONG WINAPI crashHandler(EXCEPTION_POINTERS* exception){
    const auto file=CreateFileW(dump_path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file!=INVALID_HANDLE_VALUE){
        MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(),exception,FALSE};
        MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),file,MiniDumpNormal,&info,nullptr,nullptr);CloseHandle(file);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif
}
struct RuntimeSupport::Impl {
    QString path;
    std::mutex mutex;
    std::deque<QString> queue;
    std::atomic<std::uint64_t> dropped{0};
    std::jthread writer;
    QtMessageHandler previous{};
};
RuntimeSupport::RuntimeSupport():impl_(std::make_unique<Impl>()){}
RuntimeSupport::~RuntimeSupport(){
    qInstallMessageHandler(impl_->previous);active=nullptr;
    if(impl_->writer.joinable()){impl_->writer.request_stop();impl_->writer.join();}
#ifdef _WIN32
    SetConsoleCtrlHandler(consoleHandler,FALSE);SetUnhandledExceptionFilter(nullptr);
#endif
}
void RuntimeSupport::start(const QStringList& args){
#ifdef _WIN32
    // Desktop never allocates a terminal. Headless can reuse the caller's
    // existing console for Ctrl+C without creating another window.
    if(args.contains("--headless")&&!GetConsoleWindow())AttachConsole(ATTACH_PARENT_PROCESS);
#endif
    QString directory=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/logs";
    const int option=args.indexOf("--log-dir");if(option>=0&&option+1<args.size())directory=args[option+1];
    QDir().mkpath(directory);impl_->path=QDir(directory).absoluteFilePath("inputhub.log");
    impl_->writer=std::jthread([this](std::stop_token stop){
        QFile file(impl_->path);
        if(file.size()>8*1024*1024){QFile::remove(impl_->path+".previous");file.rename(impl_->path+".previous");file.setFileName(impl_->path);}
        if(!file.open(QIODevice::WriteOnly|QIODevice::Append))return;
        while(true){
            std::deque<QString> batch;{std::lock_guard lock(impl_->mutex);batch.swap(impl_->queue);}
            for(const auto& line:batch)file.write(line.toUtf8()+"\n");
            if(const auto dropped=impl_->dropped.exchange(0);dropped)file.write("LOG_QUEUE_DROPS "+QByteArray::number(dropped)+"\n");
            file.flush();
            if(file.size()>8*1024*1024){file.close();QFile::remove(impl_->path+".previous");file.rename(impl_->path+".previous");file.setFileName(impl_->path);file.open(QIODevice::WriteOnly);}
            if(stop.stop_requested()){std::lock_guard lock(impl_->mutex);if(impl_->queue.empty())break;}
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    });
    stopping=false;std::signal(SIGINT,signalHandler);std::signal(SIGTERM,signalHandler);
#ifdef _WIN32
    const auto dump=QDir(directory).absoluteFilePath("inputhub-"+QString::number(QCoreApplication::applicationPid())+".dmp").toStdWString();
    wcsncpy_s(dump_path,dump.c_str(),_TRUNCATE);
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    _set_abort_behavior(0,_WRITE_ABORT_MSG|_CALL_REPORTFAULT);
#ifdef _DEBUG
    _CrtSetReportMode(_CRT_ASSERT,_CRTDBG_MODE_FILE);_CrtSetReportFile(_CRT_ASSERT,_CRTDBG_FILE_STDERR);
#endif
    SetUnhandledExceptionFilter(crashHandler);SetConsoleCtrlHandler(consoleHandler,TRUE);
#endif
    active=this;impl_->previous=qInstallMessageHandler(qtMessage);
    log("START version="+QCoreApplication::applicationVersion()+" pid="+QString::number(QCoreApplication::applicationPid()));
}
void RuntimeSupport::log(QString message){
    std::unique_lock lock(impl_->mutex,std::try_to_lock);
    if(!lock.owns_lock()||impl_->queue.size()>=256){++impl_->dropped;return;}
    impl_->queue.push_back(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)+" "+message.left(4096));
}
bool RuntimeSupport::shutdownRequested()const{return stopping;}
QString RuntimeSupport::logPath()const{return impl_->path;}
double RuntimeSupport::cpuSeconds(){
#ifdef _WIN32
    FILETIME creation,exit,kernel,user;if(!GetProcessTimes(GetCurrentProcess(),&creation,&exit,&kernel,&user))return 0;
    ULARGE_INTEGER k,u;k.LowPart=kernel.dwLowDateTime;k.HighPart=kernel.dwHighDateTime;u.LowPart=user.dwLowDateTime;u.HighPart=user.dwHighDateTime;
    return double(k.QuadPart+u.QuadPart)/1e7;
#else
    return double(std::clock())/CLOCKS_PER_SEC;
#endif
}
std::uint64_t RuntimeSupport::ramBytes(){
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS p{};if(GetProcessMemoryInfo(GetCurrentProcess(),&p,sizeof(p)))return p.WorkingSetSize;
#endif
    return 0;
}
}
