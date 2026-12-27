#include "SystemMonitorModule.h"
#include "../core/AppController.h"
#include "../core/SettingsManager.h"

#include <QMetaObject>
#include <QPointer>
#include <QProcess>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace Atoll {

SystemMonitorModule::SystemMonitorModule(SettingsManager *settings,
                                         AppController *controller,
                                         std::unique_ptr<ISystemStatsProvider> provider,
                                         QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
    , m_provider(std::move(provider))
{
    connect(&m_timer, &QTimer::timeout, this, &SystemMonitorModule::tick);
    if (m_controller) {
        connect(m_controller, &AppController::islandStateChanged, this, &SystemMonitorModule::updateTimerInterval);
        connect(m_controller, &AppController::activePageChanged, this, &SystemMonitorModule::updateTimerInterval);
        connect(m_controller, &AppController::resourceProfileChanged, this, &SystemMonitorModule::updateTimerInterval);
    }
    updateTimerInterval();
    tick();
}

void SystemMonitorModule::updateTimerInterval()
{
    if (!m_controller) {
        m_timer.start(1500);
        return;
    }
    if (m_controller->isHidden()) {
        m_timer.stop();
        return;
    }
    const bool monitorPageOpen = m_controller->isExpanded() && !m_controller->settingsOpen()
        && m_controller->activePageId() == QStringLiteral("monitor");
    const bool collapsedMonitorOn = m_settings && (m_settings->collapsedSlots().contains(QStringLiteral("monitor"))
                                                   || m_settings->collapsedSlots().contains(QStringLiteral("cpu"))
                                                   || m_settings->collapsedSlots().contains(QStringLiteral("mem"))
                                                   || m_settings->collapsedSlots().contains(QStringLiteral("apps")));

    if (!monitorPageOpen && !collapsedMonitorOn) {
        m_timer.stop();
        return;
    }
    const int interval = monitorPageOpen ? m_controller->pollMultiplierMs() : std::max(2000, m_controller->pollMultiplierMs());
    m_timer.start(interval);
    if (monitorPageOpen)
        tick();
}

void SystemMonitorModule::refreshNow() { tick(); }

void SystemMonitorModule::tick()
{
    if (!m_provider || m_sampling)
        return;

    const bool monitorPageOpen = m_controller && m_controller->isExpanded()
        && !m_controller->settingsOpen() && m_controller->activePageId() == QStringLiteral("monitor");
    const bool wantTemps = m_settings && m_settings->showTemperatures() && monitorPageOpen;

    m_sampling = true;
    auto *prov = m_provider.get();
    QPointer<SystemMonitorModule> self(this);

    (void)QtConcurrent::run([prov, monitorPageOpen, wantTemps, self]() {
        SystemSnapshot snap = prov->sample(monitorPageOpen, wantTemps, monitorPageOpen);
        QMetaObject::invokeMethod(self, [self, snap = std::move(snap)]() mutable {
            if (!self) return;
            self->m_sampling = false;
            self->m_snapshot = std::move(snap);

            self->m_cpuHistory.append(self->m_snapshot.cpuTotalPercent);
            if (self->m_cpuHistory.size() > 60) self->m_cpuHistory.removeFirst();
            self->m_netDownHistory.append(self->m_snapshot.netDownKBps);
            if (self->m_netDownHistory.size() > 60) self->m_netDownHistory.removeFirst();
            self->m_netUpHistory.append(self->m_snapshot.netUpKBps);
            if (self->m_netUpHistory.size() > 60) self->m_netUpHistory.removeFirst();

            if (self->m_selectedGpuIndex >= self->m_snapshot.gpus.size())
                self->m_selectedGpuIndex = 0;

            emit self->updated();
        }, Qt::QueuedConnection);
    });
}

QString SystemMonitorModule::formatSpeed(double kbps)
{
    if (kbps >= 1024.0)
        return QStringLiteral("%1 MB/s").arg(kbps / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 KB/s").arg(kbps, 0, 'f', 0);
}

double SystemMonitorModule::cpuPercent() const { return m_snapshot.cpuTotalPercent; }

QVariantList SystemMonitorModule::cpuPerCore() const
{
    QVariantList out;
    out.reserve(m_snapshot.cpuPerCore.size());
    for (double v : m_snapshot.cpuPerCore)
        out.append(v);
    return out;
}

double SystemMonitorModule::cpuTempC() const { return m_snapshot.cpuTempC; }
QString SystemMonitorModule::cpuTempSource() const { return m_snapshot.cpuTempSource; }

QVariantList SystemMonitorModule::gpus() const
{
    QVariantList out;
    for (const auto &g : m_snapshot.gpus) {
        QVariantMap m;
        m["name"] = g.name;
        m["usage"] = g.usagePercent;
        m["memUsedMB"] = g.memUsedMB;
        m["memTotalMB"] = g.memTotalMB;
        m["tempC"] = g.tempC;
        m["powerWatts"] = g.powerWatts;
        out.append(m);
    }
    return out;
}

int SystemMonitorModule::selectedGpuIndex() const { return m_selectedGpuIndex; }

void SystemMonitorModule::setSelectedGpuIndex(int idx)
{
    if (m_snapshot.gpus.isEmpty()) return;
    m_selectedGpuIndex = std::clamp(idx, 0, static_cast<int>(m_snapshot.gpus.size()) - 1);
    emit updated();
}

void SystemMonitorModule::cycleGpu()
{
    if (m_snapshot.gpus.size() <= 1) return;
    m_selectedGpuIndex = (m_selectedGpuIndex + 1) % m_snapshot.gpus.size();
    emit updated();
}

QVariantMap SystemMonitorModule::selectedGpu() const
{
    if (m_snapshot.gpus.isEmpty())
        return {};
    const auto &g = m_snapshot.gpus[std::clamp(m_selectedGpuIndex, 0, static_cast<int>(m_snapshot.gpus.size()) - 1)];
    QVariantMap m;
    m["name"] = g.name;
    m["usage"] = g.usagePercent;
    m["memUsedMB"] = g.memUsedMB;
    m["memTotalMB"] = g.memTotalMB;
    m["tempC"] = g.tempC;
    m["powerWatts"] = g.powerWatts;
    return m;
}

double SystemMonitorModule::memUsedGB() const { return m_snapshot.memUsedGB; }
double SystemMonitorModule::memTotalGB() const { return m_snapshot.memTotalGB; }
double SystemMonitorModule::memCachedGB() const { return m_snapshot.memCachedGB; }
double SystemMonitorModule::memPercent() const { return m_snapshot.memPercent; }

double SystemMonitorModule::netDownKBps() const { return m_snapshot.netDownKBps; }
double SystemMonitorModule::netUpKBps() const { return m_snapshot.netUpKBps; }
QString SystemMonitorModule::netDownText() const { return formatSpeed(m_snapshot.netDownKBps); }
QString SystemMonitorModule::netUpText() const { return formatSpeed(m_snapshot.netUpKBps); }
double SystemMonitorModule::netDownTotalGB() const { return m_snapshot.netDownTotalGB; }
double SystemMonitorModule::netUpTotalGB() const { return m_snapshot.netUpTotalGB; }

double SystemMonitorModule::systemPowerWatts() const { return m_snapshot.systemPowerWatts; }
QString SystemMonitorModule::powerSource() const { return m_snapshot.powerSource; }
bool SystemMonitorModule::hasBattery() const { return m_snapshot.hasBattery; }
int SystemMonitorModule::batteryPercent() const { return m_snapshot.batteryPercent; }
bool SystemMonitorModule::batteryCharging() const { return m_snapshot.batteryCharging; }
bool SystemMonitorModule::batteryPluggedIn() const { return m_snapshot.batteryPluggedIn; }
QString SystemMonitorModule::batteryTimeText() const { return m_snapshot.batteryTimeText; }

QVariantList SystemMonitorModule::drives() const
{
    QVariantList out;
    for (const auto &d : m_snapshot.drives) {
        QVariantMap m;
        m["name"] = d.name;
        m["mountPoint"] = d.mountPoint;
        m["readMBps"] = d.readMBps;
        m["writeMBps"] = d.writeMBps;
        m["usedPercent"] = d.usedPercent;
        m["usedGB"] = d.usedGB;
        m["totalGB"] = d.totalGB;
        m["activityPercent"] = d.activityPercent;
        m["tempC"] = d.tempC;
        out.append(m);
    }
    return out;
}

QVariantList SystemMonitorModule::processes() const
{
    auto sorted = m_snapshot.processes;
    if (m_processSortBy == "mem") {
        std::sort(sorted.begin(), sorted.end(), [](const ProcessStat &a, const ProcessStat &b) {
            return a.memoryMB > b.memoryMB;
        });
    } else if (m_processSortBy == "gpu") {
        std::sort(sorted.begin(), sorted.end(), [](const ProcessStat &a, const ProcessStat &b) {
            return a.gpuPercent > b.gpuPercent;
        });
    } else {
        std::sort(sorted.begin(), sorted.end(), [](const ProcessStat &a, const ProcessStat &b) {
            return a.cpuPercent > b.cpuPercent;
        });
    }

    // Map PIDs and lower-case app names to open windows so processes can also be focused directly
    QHash<int, quint64> pidToWin;
    QHash<QString, quint64> appToWin;
    for (const auto &w : m_snapshot.openWindows) {
        if (w.pid > 0 && !pidToWin.contains(w.pid))
            pidToWin.insert(w.pid, w.windowId);
        const QString key = w.appName.toLower();
        if (!key.isEmpty() && !appToWin.contains(key))
            appToWin.insert(key, w.windowId);
    }

    const QString flt = m_processFilter.trimmed().toLower();
    QVariantList out;
    for (const auto &p : sorted) {
        if (!flt.isEmpty() && !p.name.toLower().contains(flt))
            continue;
        quint64 wid = pidToWin.value(p.pid, 0);
        if (wid == 0)
            wid = appToWin.value(p.name.toLower(), 0);
        QVariantMap m;
        m["pid"] = p.pid;
        m["name"] = p.name;
        m["cpuPercent"] = p.cpuPercent;
        m["memoryMB"] = p.memoryMB;
        m["gpuPercent"] = p.gpuPercent;
        m["hasWindow"] = (wid != 0);
        m["windowId"] = wid != 0 ? QString::number(wid) : QString();
        out.append(m);
        if (out.size() >= 18)
            break;
    }
    return out;
}

QVariantList SystemMonitorModule::openWindows() const
{
    const QString flt = m_processFilter.trimmed().toLower();
    QVariantList out;
    for (const auto &w : m_snapshot.openWindows) {
        if (!flt.isEmpty()
            && !w.title.toLower().contains(flt)
            && !w.appName.toLower().contains(flt))
            continue;
        QVariantMap m;
        m["windowId"] = QString::number(w.windowId);
        m["pid"] = w.pid;
        m["title"] = w.title;
        m["appName"] = w.appName;
        m["active"] = w.active;
        m["minimized"] = w.minimized;
        out.append(m);
    }
    return out;
}

int SystemMonitorModule::openWindowCount() const
{
    return static_cast<int>(m_snapshot.openWindows.size());
}

QString SystemMonitorModule::processSortBy() const { return m_processSortBy; }

void SystemMonitorModule::setProcessSortBy(const QString &sortBy)
{
    if (m_processSortBy == sortBy) return;
    m_processSortBy = sortBy;
    emit updated();
}

QString SystemMonitorModule::processFilter() const { return m_processFilter; }

void SystemMonitorModule::setProcessFilter(const QString &filter)
{
    if (m_processFilter == filter) return;
    m_processFilter = filter;
    emit updated();
}

bool SystemMonitorModule::focusWindow(const QString &windowIdStr)
{
    if (!m_provider) return false;
    bool ok = false;
    const quint64 wid = windowIdStr.toULongLong(&ok);
    if (!ok || wid == 0) return false;
    const bool focused = m_provider->focusWindow(wid);
    if (focused && m_controller)
        m_controller->collapse();
    return focused;
}

bool SystemMonitorModule::closeWindow(const QString &windowIdStr)
{
    if (!m_provider) return false;
    bool ok = false;
    const quint64 wid = windowIdStr.toULongLong(&ok);
    if (!ok || wid == 0) return false;
    const bool closed = m_provider->closeWindow(wid);
    if (closed)
        QTimer::singleShot(280, this, &SystemMonitorModule::tick);
    return closed;
}

bool SystemMonitorModule::killProcess(int pid, bool force)
{
    if (!m_provider || pid <= 1) return false;
    const bool ok = m_provider->killProcess(pid, force);
    if (ok) {
        if (m_controller) {
            m_controller->showAlert(QStringLiteral("Task ended"),
                                    QStringLiteral("PID %1 (%2)").arg(pid).arg(force ? QStringLiteral("SIGKILL") : QStringLiteral("SIGTERM")),
                                    QStringLiteral("info"), 2500);
        }
        QTimer::singleShot(280, this, &SystemMonitorModule::tick);
    }
    return ok;
}

bool SystemMonitorModule::killProcessByName(const QString &name, bool force)
{
    if (!m_provider || name.trimmed().isEmpty()) return false;
    const bool ok = m_provider->killProcessByName(name, force);
    if (ok) {
        if (m_controller) {
            m_controller->showAlert(QStringLiteral("Task killed"),
                                    QStringLiteral("%1 (%2)").arg(name, force ? QStringLiteral("Force") : QStringLiteral("End")),
                                    QStringLiteral("warning"), 2800);
        }
        QTimer::singleShot(280, this, &SystemMonitorModule::tick);
    }
    return ok;
}

bool SystemMonitorModule::focusProcess(int pid)
{
    for (const auto &w : m_snapshot.openWindows) {
        if (w.pid == pid && w.windowId != 0)
            return focusWindow(QString::number(w.windowId));
    }
    return false;
}

bool SystemMonitorModule::launchCommand(const QString &command)
{
    const QString trimmed = command.trimmed();
    if (trimmed.isEmpty()) return false;
    QStringList parts = QProcess::splitCommand(trimmed);
    if (parts.isEmpty()) return false;
    const QString program = parts.takeFirst();
    const bool ok = QProcess::startDetached(program, parts);
    if (ok && m_controller)
        m_controller->collapse();
    return ok;
}

QVariantList SystemMonitorModule::cpuHistory() const
{
    QVariantList out;
    for (double v : m_cpuHistory) out.append(v);
    return out;
}

QVariantList SystemMonitorModule::netDownHistory() const
{
    QVariantList out;
    for (double v : m_netDownHistory) out.append(v);
    return out;
}

QVariantList SystemMonitorModule::netUpHistory() const
{
    QVariantList out;
    for (double v : m_netUpHistory) out.append(v);
    return out;
}

} // namespace Atoll
