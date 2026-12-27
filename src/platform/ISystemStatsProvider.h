#pragma once

#include <QString>
#include <QVector>
#include <QVariantList>

namespace Atoll {

struct DriveStat {
    QString name;
    QString mountPoint;
    double readMBps = 0.0;
    double writeMBps = 0.0;
    double usedPercent = 0.0;
    double usedGB = 0.0;
    double totalGB = 0.0;
    double activityPercent = 0.0;
    double tempC = -1.0;
};

struct ProcessStat {
    int pid = 0;
    QString name;
    double cpuPercent = 0.0;
    double memoryMB = 0.0;
    double gpuPercent = 0.0;
    QString command;
};

struct GpuStat {
    QString name;
    double usagePercent = -1.0;
    double memUsedMB = -1.0;
    double memTotalMB = -1.0;
    double tempC = -1.0;
    double powerWatts = -1.0;
};

struct OpenWindowInfo {
    quint64 windowId = 0;
    int pid = 0;
    QString title;
    QString appName;
    bool active = false;
    bool minimized = false;
};

struct SystemSnapshot {
    double cpuTotalPercent = 0.0;
    QVector<double> cpuPerCore;
    double cpuTempC = -1.0;
    QString cpuTempSource;

    QVector<GpuStat> gpus;

    double memUsedGB = 0.0;
    double memTotalGB = 0.0;
    double memPercent = 0.0;
    double memCachedGB = 0.0;

    double netDownKBps = 0.0;
    double netUpKBps = 0.0;
    double netDownTotalGB = 0.0;
    double netUpTotalGB = 0.0;

    double systemPowerWatts = -1.0;
    QString powerSource;
    bool hasBattery = false;
    int batteryPercent = -1;
    bool batteryCharging = false;
    bool batteryPluggedIn = false;
    QString batteryTimeText;

    QVector<DriveStat> drives;
    QVector<ProcessStat> processes;
    QVector<OpenWindowInfo> openWindows;
};

class ISystemStatsProvider {
public:
    virtual ~ISystemStatsProvider() = default;
    virtual SystemSnapshot sample(bool includeProcesses, bool includeTemperatures, bool includeDrives) = 0;
    virtual QVector<OpenWindowInfo> listOpenWindows() { return {}; }
    virtual bool focusWindow(quint64 windowId) { Q_UNUSED(windowId); return false; }
    virtual bool closeWindow(quint64 windowId) { Q_UNUSED(windowId); return false; }
    virtual bool killProcess(int pid, bool force) { Q_UNUSED(pid); Q_UNUSED(force); return false; }
    virtual bool killProcessByName(const QString &name, bool force) { Q_UNUSED(name); Q_UNUSED(force); return false; }
};

} // namespace Atoll
