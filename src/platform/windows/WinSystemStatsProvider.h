#pragma once

#include "../ISystemStatsProvider.h"
#include <QElapsedTimer>

namespace Atoll {

class WinSystemStatsProvider : public ISystemStatsProvider {
public:
    WinSystemStatsProvider();
    ~WinSystemStatsProvider() override = default;

    SystemSnapshot sample(bool includeProcesses, bool includeTemperatures, bool includeDrives) override;
    QVector<OpenWindowInfo> listOpenWindows() override;
    bool focusWindow(quint64 windowId) override;
    bool closeWindow(quint64 windowId) override;
    bool killProcess(int pid, bool force) override;
    bool killProcessByName(const QString &name, bool force) override;

private:
    QElapsedTimer m_elapsed;
    quint64 m_prevIdle = 0;
    quint64 m_prevKernel = 0;
    quint64 m_prevUser = 0;
    quint64 m_prevRx = 0;
    quint64 m_prevTx = 0;
    bool m_hasPrevNet = false;
};

} // namespace Atoll
