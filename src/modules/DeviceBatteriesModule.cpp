#include "DeviceBatteriesModule.h"
#include "../core/AppController.h"
#include "../core/SettingsManager.h"
#include "../core/ThemeManager.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QPointer>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>

namespace Atoll {

DeviceBatteriesModule::DeviceBatteriesModule(SettingsManager *settings,
                                             ThemeManager *theme,
                                             AppController *controller,
                                             std::unique_ptr<IDeviceBatteryProvider> provider,
                                             QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_theme(theme)
    , m_controller(controller)
    , m_provider(std::move(provider))
{
    loadPrefs();
    connect(&m_timer, &QTimer::timeout, this, &DeviceBatteriesModule::scan);
    if (m_controller) {
        connect(m_controller, &AppController::islandStateChanged, this, &DeviceBatteriesModule::updateTimer);
        connect(m_controller, &AppController::activePageChanged, this, &DeviceBatteriesModule::updateTimer);
    }
    updateTimer();
    scan();
}

void DeviceBatteriesModule::updateTimer()
{
    if (!m_controller) {
        m_timer.start(30000);
        return;
    }
    if (m_controller->isHidden()) {
        m_timer.stop();
        return;
    }
    const bool pageOpen = m_controller->isExpanded() && !m_controller->settingsOpen()
        && m_controller->activePageId() == QStringLiteral("devices");
    const bool collapsedOn = m_settings && m_settings->collapsedSlots().contains(QStringLiteral("devices"));
    if (!pageOpen && !collapsedOn) {
        m_timer.stop();
        return;
    }
    m_timer.start(pageOpen ? 10000 : 30000);
}

void DeviceBatteriesModule::refreshNow() { scan(); }

void DeviceBatteriesModule::scan()
{
    if (!m_provider || m_scanning) return;
    m_scanning = true;
    auto *prov = m_provider.get();
    QPointer<DeviceBatteriesModule> self(this);
    (void)QtConcurrent::run([prov, self]() {
        auto scanned = prov->scanDevices();
        QMetaObject::invokeMethod(self, [self, scanned = std::move(scanned)]() mutable {
            if (!self) return;
            self->m_scanning = false;
            self->applyScanResults(std::move(scanned));
        }, Qt::QueuedConnection);
    });
}

void DeviceBatteriesModule::applyScanResults(QVector<PeripheralBatteryInfo> scanned)
{
    const QDateTime now = QDateTime::currentDateTime();
    const int warnTh = m_settings ? m_settings->deviceWarnThreshold() : 25;
    const int critTh = m_settings ? m_settings->deviceCritThreshold() : 15;

    for (const auto &dev : scanned) {
        if (!m_prefs.contains(dev.id)) {
            DevicePreference pref;
            pref.order = m_prefs.size();
            m_prefs.insert(dev.id, pref);
        }

        const QString displayName = m_prefs[dev.id].customName.isEmpty() ? dev.name : m_prefs[dev.id].customName;
        const bool wasSeen = m_observations.contains(dev.id);
        auto &obs = m_observations[dev.id];

        if (!wasSeen && m_initialScanDone && m_controller && dev.percent >= 0) {
            m_controller->showAlert(displayName,
                                    QStringLiteral("Connected · %1%").arg(dev.percent),
                                    QStringLiteral("info"), 4000, QStringLiteral("devices"));
        }

        // Update learned drain / charge pace (EMA 25% step per BrimDeck devices.md)
        if (wasSeen && obs.percent >= 0 && dev.percent >= 0 && !dev.stepped && obs.charging == dev.charging) {
            const double elapsedHours = obs.observedAt.secsTo(now) / 3600.0;
            const int diff = dev.charging ? (dev.percent - obs.percent) : (obs.percent - dev.percent);
            if (diff >= 2 && elapsedHours > 0.02 && elapsedHours < 6.0) {
                const double rate = static_cast<double>(diff) / elapsedHours;
                auto &pref = m_prefs[dev.id];
                if (dev.charging) {
                    pref.learnedChargePctPerHr = pref.learnedChargePctPerHr > 0
                        ? (pref.learnedChargePctPerHr * 0.75 + rate * 0.25) : rate;
                } else {
                    pref.learnedDrainPctPerHr = pref.learnedDrainPctPerHr > 0
                        ? (pref.learnedDrainPctPerHr * 0.75 + rate * 0.25) : rate;
                }
                savePrefs();
            }
        }

        // Threshold notices
        if (m_controller && dev.percent >= 0) {
            if (dev.charging) {
                if (dev.percent >= 80 && !obs.notified80 && obs.percent < 80 && wasSeen) {
                    obs.notified80 = true;
                    m_controller->showAlert(displayName, QStringLiteral("Charged to %1%").arg(dev.percent),
                                            QStringLiteral("info"), 4500, QStringLiteral("devices"));
                }
                obs.warnedLow = false;
                obs.warnedCrit = false;
            } else {
                obs.notified80 = false;
                if (dev.percent <= critTh && !obs.warnedCrit) {
                    obs.warnedCrit = true;
                    obs.warnedLow = true;
                    m_controller->showAlert(QStringLiteral("%1 low battery").arg(displayName),
                                            QStringLiteral("%1% remaining").arg(dev.percent),
                                            QStringLiteral("critical"), 5000, QStringLiteral("devices"));
                } else if (dev.percent <= warnTh && !obs.warnedLow) {
                    obs.warnedLow = true;
                    m_controller->showAlert(QStringLiteral("%1 getting low").arg(displayName),
                                            QStringLiteral("%1% remaining").arg(dev.percent),
                                            QStringLiteral("warning"), 5000, QStringLiteral("devices"));
                }
            }
        }

        if (dev.percent != obs.percent || dev.charging != obs.charging || !wasSeen) {
            obs.percent = dev.percent;
            obs.charging = dev.charging;
            obs.observedAt = now;
        }
    }

    std::sort(scanned.begin(), scanned.end(), [this](const PeripheralBatteryInfo &a, const PeripheralBatteryInfo &b) {
        return m_prefs.value(a.id).order < m_prefs.value(b.id).order;
    });

    m_devices = std::move(scanned);
    m_initialScanDone = true;
    emit updated();
}

QString DeviceBatteriesModule::stateColorHex(const PeripheralBatteryInfo &dev) const
{
    const int warnTh = m_settings ? m_settings->deviceWarnThreshold() : 25;
    const int critTh = m_settings ? m_settings->deviceCritThreshold() : 15;
    if (!m_theme) return QStringLiteral("#A6E3A1");
    if (dev.percent < 0) return m_theme->textTertiary().name();
    if (dev.charging) return m_theme->success().name();
    if (dev.percent <= critTh) return m_theme->criticalColor().name();
    if (dev.percent <= warnTh) return m_theme->warningColor().name();
    return m_theme->success().name();
}

QString DeviceBatteriesModule::estimateTimeText(const PeripheralBatteryInfo &dev, const DevicePreference &pref) const
{
    if (!m_settings || !m_settings->deviceTimeEstimates() || dev.stepped || dev.percent < 0)
        return {};
    if (dev.charging && pref.learnedChargePctPerHr > 0.1 && dev.percent < 100) {
        const double hrs = (100.0 - dev.percent) / pref.learnedChargePctPerHr;
        return QStringLiteral("~%1 h to full").arg(hrs, 0, 'f', 1);
    }
    if (!dev.charging && pref.learnedDrainPctPerHr > 0.05) {
        const double hrs = dev.percent / pref.learnedDrainPctPerHr;
        return QStringLiteral("~%1 h left").arg(qRound(hrs));
    }
    return QStringLiteral("Collecting pace data");
}

QVariantList DeviceBatteriesModule::devices() const
{
    QVariantList out;
    for (const auto &d : m_devices) {
        const auto pref = m_prefs.value(d.id);
        if (!pref.showOnPage) continue;
        QVariantMap m;
        m["id"] = d.id;
        m["name"] = pref.customName.isEmpty() ? d.name : pref.customName;
        m["kind"] = d.kind;
        m["transport"] = d.transport;
        m["percent"] = d.percent;
        m["percentText"] = d.percent >= 0 ? QStringLiteral("%1%").arg(d.percent) : QStringLiteral("No battery reported");
        m["charging"] = d.charging;
        m["stepped"] = d.stepped;
        m["color"] = stateColorHex(d);
        m["showInCollapsed"] = pref.showInCollapsed;
        m["estimateText"] = estimateTimeText(d, pref);
        m["leftPercent"] = d.leftPercent;
        m["rightPercent"] = d.rightPercent;
        m["casePercent"] = d.casePercent;
        out.append(m);
    }
    return out;
}

QVariantList DeviceBatteriesModule::collapsedDevices() const
{
    QVariantList out;
    for (const auto &d : m_devices) {
        const auto pref = m_prefs.value(d.id);
        if (!pref.showInCollapsed || d.percent < 0) continue;
        QVariantMap m;
        m["id"] = d.id;
        m["name"] = pref.customName.isEmpty() ? d.name : pref.customName;
        m["percent"] = d.percent;
        m["charging"] = d.charging;
        m["color"] = stateColorHex(d);
        out.append(m);
    }
    return out;
}

QString DeviceBatteriesModule::statusText() const
{
    if (m_devices.isEmpty())
        return QStringLiteral("No wireless peripherals detected (UPower / BlueZ / HID read-only)");
    return QStringLiteral("%1 connected peripheral%2").arg(m_devices.size()).arg(m_devices.size() == 1 ? "" : "s");
}

void DeviceBatteriesModule::renameDevice(const QString &id, const QString &newName)
{
    m_prefs[id].customName = newName.trimmed();
    savePrefs();
    emit updated();
}

void DeviceBatteriesModule::toggleCollapsedVisibility(const QString &id)
{
    m_prefs[id].showInCollapsed = !m_prefs[id].showInCollapsed;
    savePrefs();
    emit updated();
}

void DeviceBatteriesModule::moveDevice(const QString &id, int delta)
{
    for (int i = 0; i < m_devices.size(); ++i) {
        if (m_devices[i].id == id) {
            const int target = std::clamp(i + delta, 0, static_cast<int>(m_devices.size()) - 1);
            if (target != i) {
                std::swap(m_devices[i], m_devices[target]);
                for (int k = 0; k < m_devices.size(); ++k)
                    m_prefs[m_devices[k].id].order = k;
                savePrefs();
                emit updated();
            }
            return;
        }
    }
}

void DeviceBatteriesModule::loadPrefs()
{
    const QString path = (m_settings ? m_settings->dataDir() : QString()) + "/device-prefs.json";
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto obj = QJsonDocument::fromJson(f.readAll()).object();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        const auto o = it.value().toObject();
        DevicePreference p;
        p.customName = o.value("customName").toString();
        p.showInCollapsed = o.value("showInCollapsed").toBool(true);
        p.showOnPage = o.value("showOnPage").toBool(true);
        p.order = o.value("order").toInt();
        p.learnedDrainPctPerHr = o.value("drain").toDouble();
        p.learnedChargePctPerHr = o.value("charge").toDouble();
        m_prefs.insert(it.key(), p);
    }
}

void DeviceBatteriesModule::savePrefs() const
{
    const QString path = (m_settings ? m_settings->dataDir() : QString()) + "/device-prefs.json";
    QJsonObject root;
    for (auto it = m_prefs.constBegin(); it != m_prefs.constEnd(); ++it) {
        QJsonObject o;
        o["customName"] = it.value().customName;
        o["showInCollapsed"] = it.value().showInCollapsed;
        o["showOnPage"] = it.value().showOnPage;
        o["order"] = it.value().order;
        o["drain"] = it.value().learnedDrainPctPerHr;
        o["charge"] = it.value().learnedChargePctPerHr;
        root.insert(it.key(), o);
    }
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

} // namespace Atoll
