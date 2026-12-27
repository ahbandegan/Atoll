#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <memory>

#include "../platform/ISystemStatsProvider.h"

namespace Atoll {

class AppController;
class SettingsManager;

class SystemMonitorModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(double cpuPercent READ cpuPercent NOTIFY updated)
    Q_PROPERTY(QVariantList cpuPerCore READ cpuPerCore NOTIFY updated)
    Q_PROPERTY(double cpuTempC READ cpuTempC NOTIFY updated)
    Q_PROPERTY(QString cpuTempSource READ cpuTempSource NOTIFY updated)

    Q_PROPERTY(QVariantList gpus READ gpus NOTIFY updated)
    Q_PROPERTY(int selectedGpuIndex READ selectedGpuIndex WRITE setSelectedGpuIndex NOTIFY updated)
    Q_PROPERTY(QVariantMap selectedGpu READ selectedGpu NOTIFY updated)

    Q_PROPERTY(double memUsedGB READ memUsedGB NOTIFY updated)
    Q_PROPERTY(double memTotalGB READ memTotalGB NOTIFY updated)
    Q_PROPERTY(double memCachedGB READ memCachedGB NOTIFY updated)
    Q_PROPERTY(double memPercent READ memPercent NOTIFY updated)

    Q_PROPERTY(double netDownKBps READ netDownKBps NOTIFY updated)
    Q_PROPERTY(double netUpKBps READ netUpKBps NOTIFY updated)
    Q_PROPERTY(QString netDownText READ netDownText NOTIFY updated)
    Q_PROPERTY(QString netUpText READ netUpText NOTIFY updated)
    Q_PROPERTY(double netDownTotalGB READ netDownTotalGB NOTIFY updated)
    Q_PROPERTY(double netUpTotalGB READ netUpTotalGB NOTIFY updated)

    Q_PROPERTY(double systemPowerWatts READ systemPowerWatts NOTIFY updated)
    Q_PROPERTY(QString powerSource READ powerSource NOTIFY updated)
    Q_PROPERTY(bool hasBattery READ hasBattery NOTIFY updated)
    Q_PROPERTY(int batteryPercent READ batteryPercent NOTIFY updated)
    Q_PROPERTY(bool batteryCharging READ batteryCharging NOTIFY updated)
    Q_PROPERTY(bool batteryPluggedIn READ batteryPluggedIn NOTIFY updated)
    Q_PROPERTY(QString batteryTimeText READ batteryTimeText NOTIFY updated)

    Q_PROPERTY(QVariantList drives READ drives NOTIFY updated)
    Q_PROPERTY(QVariantList processes READ processes NOTIFY updated)
    Q_PROPERTY(QVariantList openWindows READ openWindows NOTIFY updated)
    Q_PROPERTY(int openWindowCount READ openWindowCount NOTIFY updated)
    Q_PROPERTY(QString processSortBy READ processSortBy WRITE setProcessSortBy NOTIFY updated)
    Q_PROPERTY(QString processFilter READ processFilter WRITE setProcessFilter NOTIFY updated)
    Q_PROPERTY(QVariantList cpuHistory READ cpuHistory NOTIFY updated)
    Q_PROPERTY(QVariantList netDownHistory READ netDownHistory NOTIFY updated)
    Q_PROPERTY(QVariantList netUpHistory READ netUpHistory NOTIFY updated)

public:
    explicit SystemMonitorModule(SettingsManager *settings,
                                 AppController *controller,
                                 std::unique_ptr<ISystemStatsProvider> provider,
                                 QObject *parent = nullptr);

    double cpuPercent() const;
    QVariantList cpuPerCore() const;
    double cpuTempC() const;
    QString cpuTempSource() const;

    QVariantList gpus() const;
    int selectedGpuIndex() const;
    void setSelectedGpuIndex(int idx);
    QVariantMap selectedGpu() const;

    double memUsedGB() const;
    double memTotalGB() const;
    double memCachedGB() const;
    double memPercent() const;

    double netDownKBps() const;
    double netUpKBps() const;
    QString netDownText() const;
    QString netUpText() const;
    double netDownTotalGB() const;
    double netUpTotalGB() const;

    double systemPowerWatts() const;
    QString powerSource() const;
    bool hasBattery() const;
    int batteryPercent() const;
    bool batteryCharging() const;
    bool batteryPluggedIn() const;
    QString batteryTimeText() const;

    QVariantList drives() const;
    QVariantList processes() const;
    QVariantList openWindows() const;
    int openWindowCount() const;
    QString processSortBy() const;
    void setProcessSortBy(const QString &sortBy);
    QString processFilter() const;
    void setProcessFilter(const QString &filter);
    QVariantList cpuHistory() const;
    QVariantList netDownHistory() const;
    QVariantList netUpHistory() const;

    Q_INVOKABLE void cycleGpu();
    Q_INVOKABLE void refreshNow();
    Q_INVOKABLE bool focusWindow(const QString &windowIdStr);
    Q_INVOKABLE bool closeWindow(const QString &windowIdStr);
    Q_INVOKABLE bool killProcess(int pid, bool force = false);
    Q_INVOKABLE bool killProcessByName(const QString &name, bool force = false);
    Q_INVOKABLE bool focusProcess(int pid);
    Q_INVOKABLE bool launchCommand(const QString &command);

signals:
    void updated();

private:
    void tick();
    void updateTimerInterval();
    static QString formatSpeed(double kbps);

    SettingsManager *m_settings = nullptr;
    AppController *m_controller = nullptr;
    std::unique_ptr<ISystemStatsProvider> m_provider;

    QTimer m_timer;
    SystemSnapshot m_snapshot;
    int m_selectedGpuIndex = 0;
    QString m_processSortBy = QStringLiteral("cpu"); // cpu | mem | gpu
    QString m_processFilter;
    QVector<double> m_cpuHistory;
    QVector<double> m_netDownHistory;
    QVector<double> m_netUpHistory;
    bool m_sampling = false;
};

} // namespace Atoll
