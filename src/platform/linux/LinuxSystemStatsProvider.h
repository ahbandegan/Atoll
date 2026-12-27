#pragma once

#include "../ISystemStatsProvider.h"
#include <QElapsedTimer>
#include <QHash>
#include <QVector>

namespace Atoll {

class LinuxSystemStatsProvider : public ISystemStatsProvider {
public:
    LinuxSystemStatsProvider();
    ~LinuxSystemStatsProvider() override = default;

    SystemSnapshot sample(bool includeProcesses, bool includeTemperatures, bool includeDrives) override;
    QVector<OpenWindowInfo> listOpenWindows() override;
    bool focusWindow(quint64 windowId) override;
    bool closeWindow(quint64 windowId) override;
    bool killProcess(int pid, bool force) override;
    bool killProcessByName(const QString &name, bool force) override;

private:
    struct CpuTicks {
        quint64 total = 0;
        quint64 idle = 0;
    };
    struct DiskCounters {
        quint64 sectorsRead = 0;
        quint64 sectorsWritten = 0;
        quint64 ioMs = 0;
    };
    struct ProcTicks {
        quint64 ticks = 0;
    };

    void readCpu(SystemSnapshot &snap);
    void readMemory(SystemSnapshot &snap);
    void readNetwork(SystemSnapshot &snap, double dtSec);
    void readDrives(SystemSnapshot &snap, double dtSec, bool includeTemps);
    void readPowerAndBattery(SystemSnapshot &snap);
    void readTemperatures(SystemSnapshot &snap);
    void readGpus(SystemSnapshot &snap, bool includeTemps);
    void readProcesses(SystemSnapshot &snap, double dtSec);

    QElapsedTimer m_elapsed;
    bool m_hasPrev = false;

    CpuTicks m_prevTotalCpu;
    QVector<CpuTicks> m_prevCoreCpu;

    quint64 m_prevNetRx = 0;
    quint64 m_prevNetTx = 0;
    bool m_hasPrevNet = false;

    QHash<QString, DiskCounters> m_prevDisks;
    QHash<int, ProcTicks> m_prevProcs;
    quint64 m_prevTotalJiffies = 0;
    quint64 m_prevRaplEnergyUj = 0;
    bool m_hasPrevRapl = false;
};

} // namespace Atoll
