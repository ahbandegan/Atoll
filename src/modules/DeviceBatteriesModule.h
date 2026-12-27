#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <memory>

#include "../platform/IDeviceBatteryProvider.h"

namespace Atoll {

class AppController;
class SettingsManager;
class ThemeManager;

struct DevicePreference {
    QString customName;
    bool showInCollapsed = true;
    bool showOnPage = true;
    int order = 0;
    double learnedDrainPctPerHr = 0.0;
    double learnedChargePctPerHr = 0.0;
};

struct DeviceLastObservation {
    int percent = -1;
    bool charging = false;
    QDateTime observedAt;
    bool warnedLow = false;
    bool warnedCrit = false;
    bool notified80 = false;
};

class DeviceBatteriesModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY updated)
    Q_PROPERTY(QVariantList collapsedDevices READ collapsedDevices NOTIFY updated)
    Q_PROPERTY(QString statusText READ statusText NOTIFY updated)

public:
    explicit DeviceBatteriesModule(SettingsManager *settings,
                                   ThemeManager *theme,
                                   AppController *controller,
                                   std::unique_ptr<IDeviceBatteryProvider> provider,
                                   QObject *parent = nullptr);

    QVariantList devices() const;
    QVariantList collapsedDevices() const;
    QString statusText() const;

    Q_INVOKABLE void refreshNow();
    Q_INVOKABLE void renameDevice(const QString &id, const QString &newName);
    Q_INVOKABLE void toggleCollapsedVisibility(const QString &id);
    Q_INVOKABLE void moveDevice(const QString &id, int delta);

signals:
    void updated();

private:
    void scan();
    void applyScanResults(QVector<PeripheralBatteryInfo> scanned);
    void updateTimer();
    void loadPrefs();
    void savePrefs() const;
    QString estimateTimeText(const PeripheralBatteryInfo &dev, const DevicePreference &pref) const;
    QString stateColorHex(const PeripheralBatteryInfo &dev) const;

    SettingsManager *m_settings = nullptr;
    ThemeManager *m_theme = nullptr;
    AppController *m_controller = nullptr;
    std::unique_ptr<IDeviceBatteryProvider> m_provider;

    QTimer m_timer;
    QVector<PeripheralBatteryInfo> m_devices;
    QHash<QString, DevicePreference> m_prefs;
    QHash<QString, DeviceLastObservation> m_observations;
    bool m_initialScanDone = false;
    bool m_scanning = false;
};

} // namespace Atoll
