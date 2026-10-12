#pragma once
#include <QStringList>
#include <memory>
#include <cstdint>
namespace inputhub::platform {
// OS services are confined here; no platform handles escape this adapter.
class RuntimeSupport {
public:
    RuntimeSupport();
    ~RuntimeSupport();
    void start(const QStringList& arguments);
    bool shutdownRequested() const;
    QString logPath() const;
    void log(QString message);
    static double cpuSeconds();
    static std::uint64_t ramBytes();
    static bool hasConsoleWindow();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
