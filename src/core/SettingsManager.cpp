#include "SettingsManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>

namespace Atoll {

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
{
    m_configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    m_dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (m_configDir.isEmpty())
        m_configDir = QDir::homePath() + "/.config/Atoll";
    if (m_dataDir.isEmpty())
        m_dataDir = QDir::homePath() + "/.local/share/Atoll";
    ensureDirs();
    load();
}

QString SettingsManager::configDir() const { return m_configDir; }
QString SettingsManager::dataDir() const { return m_dataDir; }

void SettingsManager::ensureDirs() const
{
    QDir().mkpath(m_configDir);
    QDir().mkpath(m_configDir + "/themes");
    QDir().mkpath(m_dataDir);
    QDir().mkpath(m_dataDir + "/shelf");
}

QString SettingsManager::settingsFilePath() const
{
    return m_configDir + "/settings.json";
}

QJsonObject SettingsManager::defaults() const
{
    QJsonObject obj;
    obj["collapsedStyle"] = QStringLiteral("Notch");      // Notch | Capsule | Indicator
    obj["edgePlacement"] = QStringLiteral("Top");         // Top | Bottom | Left | Right | Taskbar
    obj["expandMode"] = QStringLiteral("Hover");          // Hover | Click
    obj["clockStyle"] = QStringLiteral("Simple");         // Simple | SevenSegment | Serif
    obj["showClock"] = true;
    obj["showDate"] = false;
    obj["autoWidth"] = true;
    obj["collapsedWidth"] = 300;
    obj["expandedWidth"] = 820;
    obj["expandedHeight"] = 316;
    obj["animationsEnabled"] = true;
    obj["oledPixelShift"] = false;
    obj["resourceProfile"] = QStringLiteral("Balanced");  // Saver | Balanced | Smooth
    obj["hideInFullscreen"] = true;
    obj["indicatorOnMaximized"] = false;
    obj["mousePassThrough"] = false;
    obj["passThroughOnFullscreen"] = false;
    obj["uiScale"] = 1.0;
    obj["themeId"] = QStringLiteral("catppuccin-mocha");
    obj["fontFamily"] = QStringLiteral("");
    obj["backgroundOpacity"] = 0.96;

    QJsonArray defaultPages = {
        QStringLiteral("ai"),
        QStringLiteral("media"),
        QStringLiteral("monitor"),
        QStringLiteral("devices"),
        QStringLiteral("clipboard"),
        QStringLiteral("notices"),
        QStringLiteral("planner"),
        QStringLiteral("weather")
    };
    obj["pageOrder"] = defaultPages;
    obj["enabledPages"] = defaultPages;

    QJsonArray defaultSlotOrder = {
        QStringLiteral("quota"),
        QStringLiteral("media"),
        QStringLiteral("cpu"),
        QStringLiteral("mem"),
        QStringLiteral("apps"),
        QStringLiteral("devices"),
        QStringLiteral("files"),
        QStringLiteral("notices"),
        QStringLiteral("agenda"),
        QStringLiteral("weather"),
        QStringLiteral("clock")
    };
    obj["collapsedSlotOrder"] = defaultSlotOrder;
    obj["collapsedSlots"] = QJsonArray{
        QStringLiteral("quota"),
        QStringLiteral("media"),
        QStringLiteral("cpu"),
        QStringLiteral("mem"),
        QStringLiteral("devices"),
        QStringLiteral("files"),
        QStringLiteral("notices"),
        QStringLiteral("agenda"),
        QStringLiteral("weather"),
        QStringLiteral("clock")
    };
    obj["launchAtStartup"] = true;
    obj["customPosition"] = false;
    obj["customX"] = -1;
    obj["customY"] = -1;

    obj["quotaAlertsEnabled"] = true;
    obj["quotaDisplayMode"] = QStringLiteral("used");     // used | remaining
    obj["nestedQuotaRings"] = true;

    obj["clipboardRetention"] = QStringLiteral("clear_on_exit"); // clear_on_exit | 1d | 7d | 30d
    obj["clipboardRecordEnabled"] = true;
    obj["clipboardExcludedApps"] = QJsonArray{
        QStringLiteral("keepassxc"), QStringLiteral("1password"),
        QStringLiteral("bitwarden"), QStringLiteral("KeePass")
    };

    obj["weatherUnit"] = QStringLiteral("C");             // C | F
    obj["weatherStyle"] = QStringLiteral("Classic");      // Classic | DotMatrix
    obj["weatherProvider"] = QStringLiteral("OpenMeteo"); // OpenMeteo | QWeather
    obj["qweatherHost"] = QStringLiteral("devapi.qweather.com");

    obj["deviceWarnThreshold"] = 25;
    obj["deviceCritThreshold"] = 15;
    obj["deviceTimeEstimates"] = false;

    obj["showTemperatures"] = true;
    obj["monitorPalette"] = QStringLiteral("Theme");      // Theme | Sea | Graphite | Warm
    obj["monitorCoreMode"] = QStringLiteral("Auto");      // Auto | Columns | Matrix

    obj["hotkeyToggle"] = QStringLiteral("Alt+Space");
    obj["hotkeyPassThrough"] = QStringLiteral("Ctrl+Alt+P");
    obj["customAccent"] = QStringLiteral("");             // "" = theme default, or "#RRGGBB"
    obj["cornerRadius"] = 20;                             // 8..28 px
    obj["borderWidth"] = 1.0;                             // 0.0..2.5 px
    obj["collapsedHeight"] = 36;                          // 30..48 px
    obj["hoverExpandDelayMs"] = 100;                      // 40..600 ms
    obj["autoCollapseDelayMs"] = 260;                     // 100..1500 ms
    obj["displayProfiles"] = QJsonObject{};
    return obj;
}

void SettingsManager::load()
{
    m_data = defaults();
    QFile file(settingsFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        syncAutostart();
        return;
    }

    const auto doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        syncAutostart();
        return;
    }

    const auto loaded = doc.object();
    for (auto it = loaded.constBegin(); it != loaded.constEnd(); ++it) {
        m_data.insert(it.key(), it.value());
    }
    // Migrate legacy "monitor" slot into individual "cpu" and "mem" customizable slots
    QStringList slotList = collapsedSlots();
    const int monIdx = slotList.indexOf(QStringLiteral("monitor"));
    if (monIdx != -1) {
        slotList.removeAt(monIdx);
        if (!slotList.contains(QStringLiteral("cpu"))) slotList.insert(monIdx, QStringLiteral("cpu"));
        if (!slotList.contains(QStringLiteral("mem"))) slotList.insert(monIdx + 1, QStringLiteral("mem"));
        QJsonArray arr;
        for (const QString &s : slotList) arr.append(s);
        m_data.insert(QStringLiteral("collapsedSlots"), arr);
    }
    syncAutostart();
    emit settingsChanged();
}

void SettingsManager::save()
{
    ensureDirs();
    QFile file(settingsFilePath());
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(m_data).toJson(QJsonDocument::Indented));
    }
}

QVariant SettingsManager::value(const QString &key, const QVariant &defaultValue) const
{
    if (!m_data.contains(key))
        return defaultValue;
    return m_data.value(key).toVariant();
}

void SettingsManager::setValue(const QString &key, const QVariant &val)
{
    const auto jsonVal = QJsonValue::fromVariant(val);
    if (m_data.value(key) == jsonVal)
        return;
    m_data.insert(key, jsonVal);
    save();
    emit settingUpdated(key);
    emit settingsChanged();
}

QVariantMap SettingsManager::displayProfile(const QString &screenName) const
{
    const auto profiles = m_data.value("displayProfiles").toObject();
    return profiles.value(screenName).toObject().toVariantMap();
}

void SettingsManager::setDisplayProfile(const QString &screenName, const QVariantMap &profile)
{
    auto profiles = m_data.value("displayProfiles").toObject();
    profiles.insert(screenName, QJsonObject::fromVariantMap(profile));
    m_data.insert("displayProfiles", profiles);
    save();
    emit settingUpdated("displayProfiles");
    emit settingsChanged();
}

void SettingsManager::resetToDefaults()
{
    m_data = defaults();
    save();
    emit settingsChanged();
}

static QStringList toStringList(const QJsonValue &val)
{
    QStringList out;
    const auto arr = val.toArray();
    for (const auto &item : arr)
        out.append(item.toString());
    return out;
}

static QJsonArray fromStringList(const QStringList &list)
{
    QJsonArray arr;
    for (const auto &s : list)
        arr.append(s);
    return arr;
}

QString SettingsManager::collapsedStyle() const { return m_data.value("collapsedStyle").toString("Notch"); }
void SettingsManager::setCollapsedStyle(const QString &v) { setValue("collapsedStyle", v); }

QString SettingsManager::edgePlacement() const { return m_data.value("edgePlacement").toString("Top"); }
void SettingsManager::setEdgePlacement(const QString &v)
{
    m_data.insert("edgePlacement", v);
    m_data.insert("customPosition", false);
    save();
    emit settingUpdated("edgePlacement");
    emit settingsChanged();
}

QString SettingsManager::expandMode() const { return m_data.value("expandMode").toString("Hover"); }
void SettingsManager::setExpandMode(const QString &v) { setValue("expandMode", v); }

QString SettingsManager::clockStyle() const { return m_data.value("clockStyle").toString("Simple"); }
void SettingsManager::setClockStyle(const QString &v) { setValue("clockStyle", v); }

bool SettingsManager::showClock() const { return m_data.value("showClock").toBool(true); }
void SettingsManager::setShowClock(bool v) { setValue("showClock", v); }

bool SettingsManager::showDate() const { return m_data.value("showDate").toBool(false); }
void SettingsManager::setShowDate(bool v) { setValue("showDate", v); }

bool SettingsManager::autoWidth() const { return m_data.value("autoWidth").toBool(true); }
void SettingsManager::setAutoWidth(bool v) { setValue("autoWidth", v); }

int SettingsManager::collapsedWidth() const { return qBound(180, m_data.value("collapsedWidth").toInt(340), 960); }
void SettingsManager::setCollapsedWidth(int v) { setValue("collapsedWidth", qBound(180, v, 960)); }

int SettingsManager::expandedWidth() const { return qBound(480, m_data.value("expandedWidth").toInt(720), 1200); }
void SettingsManager::setExpandedWidth(int v) { setValue("expandedWidth", qBound(480, v, 1200)); }

int SettingsManager::expandedHeight() const { return qBound(240, m_data.value("expandedHeight").toInt(360), 720); }
void SettingsManager::setExpandedHeight(int v) { setValue("expandedHeight", qBound(240, v, 720)); }

bool SettingsManager::animationsEnabled() const { return m_data.value("animationsEnabled").toBool(true); }
void SettingsManager::setAnimationsEnabled(bool v) { setValue("animationsEnabled", v); }

bool SettingsManager::oledPixelShift() const { return m_data.value("oledPixelShift").toBool(false); }
void SettingsManager::setOledPixelShift(bool v) { setValue("oledPixelShift", v); }

QString SettingsManager::resourceProfile() const { return m_data.value("resourceProfile").toString("Balanced"); }
void SettingsManager::setResourceProfile(const QString &v) { setValue("resourceProfile", v); }

bool SettingsManager::hideInFullscreen() const { return m_data.value("hideInFullscreen").toBool(true); }
void SettingsManager::setHideInFullscreen(bool v) { setValue("hideInFullscreen", v); }

bool SettingsManager::indicatorOnMaximized() const { return m_data.value("indicatorOnMaximized").toBool(false); }
void SettingsManager::setIndicatorOnMaximized(bool v) { setValue("indicatorOnMaximized", v); }

bool SettingsManager::mousePassThrough() const { return m_data.value("mousePassThrough").toBool(false); }
void SettingsManager::setMousePassThrough(bool v) { setValue("mousePassThrough", v); }

bool SettingsManager::passThroughOnFullscreen() const { return m_data.value("passThroughOnFullscreen").toBool(false); }
void SettingsManager::setPassThroughOnFullscreen(bool v) { setValue("passThroughOnFullscreen", v); }

double SettingsManager::uiScale() const { return qBound(0.75, m_data.value("uiScale").toDouble(1.0), 2.0); }
void SettingsManager::setUiScale(double v) { setValue("uiScale", qBound(0.75, v, 2.0)); }

QString SettingsManager::themeId() const { return m_data.value("themeId").toString("catppuccin-mocha"); }
void SettingsManager::setThemeId(const QString &v) { setValue("themeId", v); }

QString SettingsManager::fontFamily() const { return m_data.value("fontFamily").toString(); }
void SettingsManager::setFontFamily(const QString &v) { setValue("fontFamily", v); }

double SettingsManager::backgroundOpacity() const { return qBound(0.55, m_data.value("backgroundOpacity").toDouble(0.96), 1.0); }
void SettingsManager::setBackgroundOpacity(double v) { setValue("backgroundOpacity", qBound(0.55, v, 1.0)); }

QStringList SettingsManager::pageOrder() const { return toStringList(m_data.value("pageOrder")); }
void SettingsManager::setPageOrder(const QStringList &v)
{
    m_data.insert("pageOrder", fromStringList(v));
    save();
    emit settingUpdated("pageOrder");
    emit settingsChanged();
}

QStringList SettingsManager::enabledPages() const { return toStringList(m_data.value("enabledPages")); }
void SettingsManager::setEnabledPages(const QStringList &v)
{
    m_data.insert("enabledPages", fromStringList(v));
    save();
    emit settingUpdated("enabledPages");
    emit settingsChanged();
}

QStringList SettingsManager::collapsedSlots() const { return toStringList(m_data.value("collapsedSlots")); }
void SettingsManager::setCollapsedSlots(const QStringList &v)
{
    m_data.insert("collapsedSlots", fromStringList(v));
    save();
    emit settingUpdated("collapsedSlots");
    emit settingsChanged();
}

QStringList SettingsManager::collapsedSlotOrder() const
{
    QStringList order = toStringList(m_data.value("collapsedSlotOrder"));
    static const QStringList all = {
        QStringLiteral("quota"), QStringLiteral("media"), QStringLiteral("cpu"),
        QStringLiteral("mem"), QStringLiteral("apps"), QStringLiteral("devices"),
        QStringLiteral("files"), QStringLiteral("notices"), QStringLiteral("agenda"),
        QStringLiteral("weather"), QStringLiteral("clock")
    };
    for (const QString &s : all) {
        if (!order.contains(s))
            order.append(s);
    }
    return order;
}

void SettingsManager::setCollapsedSlotOrder(const QStringList &v)
{
    m_data.insert("collapsedSlotOrder", fromStringList(v));
    save();
    emit settingUpdated("collapsedSlotOrder");
    emit settingsChanged();
}

bool SettingsManager::launchAtStartup() const { return m_data.value("launchAtStartup").toBool(true); }

void SettingsManager::setLaunchAtStartup(bool v)
{
    setValue("launchAtStartup", v);
    syncAutostart();
}

void SettingsManager::syncAutostart() const
{
    QString exePath = QCoreApplication::applicationFilePath();
#ifdef Q_OS_LINUX
    // Inside an AppImage, applicationFilePath() points to a temporary FUSE mount
    // (/tmp/.mount_...) that vanishes on reboot; use the actual $APPIMAGE path instead.
    const QString appImagePath = qEnvironmentVariable("APPIMAGE");
    if (!appImagePath.isEmpty() && QFileInfo::exists(appImagePath))
        exePath = appImagePath;
#endif
    if (exePath.isEmpty())
        return;

#ifdef Q_OS_WIN
    QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                  QSettings::NativeFormat);
    if (launchAtStartup())
        reg.setValue(QStringLiteral("Atoll"), QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(exePath)));
    else
        reg.remove(QStringLiteral("Atoll"));
#elif defined(Q_OS_LINUX)
    const QString autostartDir = QDir::homePath() + QStringLiteral("/.config/autostart");
    const QString desktopPath = autostartDir + QStringLiteral("/atoll.desktop");
    const bool hasSystemAutostart = QFileInfo::exists(QStringLiteral("/etc/xdg/autostart/atoll.desktop"));

    if (launchAtStartup()) {
        QDir().mkpath(autostartDir);
        QFile f(desktopPath);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            QTextStream ts(&f);
            ts << "[Desktop Entry]\n"
               << "Type=Application\n"
               << "Name=Atoll\n"
               << "Comment=Dynamic Island & Desktop HUD\n"
               << "Exec=\"" << exePath << "\"\n"
               << "Icon=atoll\n"
               << "Terminal=false\n"
               << "StartupNotify=false\n"
               << "Hidden=false\n"
               << "X-GNOME-Autostart-enabled=true\n"
               << "Categories=Utility;\n";
        }
    } else if (hasSystemAutostart) {
        // Override system-wide /etc/xdg/autostart/atoll.desktop per XDG Autostart spec
        QDir().mkpath(autostartDir);
        QFile f(desktopPath);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            QTextStream ts(&f);
            ts << "[Desktop Entry]\n"
               << "Type=Application\n"
               << "Name=Atoll\n"
               << "Exec=\"" << exePath << "\"\n"
               << "Hidden=true\n"
               << "X-GNOME-Autostart-enabled=false\n";
        }
    } else {
        QFile::remove(desktopPath);
    }
#endif
}

bool SettingsManager::quotaAlertsEnabled() const { return m_data.value("quotaAlertsEnabled").toBool(true); }
void SettingsManager::setQuotaAlertsEnabled(bool v) { setValue("quotaAlertsEnabled", v); }

QString SettingsManager::quotaDisplayMode() const { return m_data.value("quotaDisplayMode").toString("used"); }
void SettingsManager::setQuotaDisplayMode(const QString &v) { setValue("quotaDisplayMode", v); }

bool SettingsManager::nestedQuotaRings() const { return m_data.value("nestedQuotaRings").toBool(true); }
void SettingsManager::setNestedQuotaRings(bool v) { setValue("nestedQuotaRings", v); }

QString SettingsManager::clipboardRetention() const { return m_data.value("clipboardRetention").toString("clear_on_exit"); }
void SettingsManager::setClipboardRetention(const QString &v) { setValue("clipboardRetention", v); }

bool SettingsManager::clipboardRecordEnabled() const { return m_data.value("clipboardRecordEnabled").toBool(true); }
void SettingsManager::setClipboardRecordEnabled(bool v) { setValue("clipboardRecordEnabled", v); }

QStringList SettingsManager::clipboardExcludedApps() const { return toStringList(m_data.value("clipboardExcludedApps")); }
void SettingsManager::setClipboardExcludedApps(const QStringList &v)
{
    m_data.insert("clipboardExcludedApps", fromStringList(v));
    save();
    emit settingUpdated("clipboardExcludedApps");
    emit settingsChanged();
}

QString SettingsManager::weatherUnit() const { return m_data.value("weatherUnit").toString("C"); }
void SettingsManager::setWeatherUnit(const QString &v) { setValue("weatherUnit", v); }

QString SettingsManager::weatherStyle() const { return m_data.value("weatherStyle").toString("Classic"); }
void SettingsManager::setWeatherStyle(const QString &v) { setValue("weatherStyle", v); }

QString SettingsManager::weatherProvider() const { return m_data.value("weatherProvider").toString("OpenMeteo"); }
void SettingsManager::setWeatherProvider(const QString &v) { setValue("weatherProvider", v); }

QString SettingsManager::qweatherHost() const { return m_data.value("qweatherHost").toString("devapi.qweather.com"); }
void SettingsManager::setQweatherHost(const QString &v) { setValue("qweatherHost", v); }

int SettingsManager::deviceWarnThreshold() const { return qBound(5, m_data.value("deviceWarnThreshold").toInt(25), 50); }
void SettingsManager::setDeviceWarnThreshold(int v) { setValue("deviceWarnThreshold", qBound(5, v, 50)); }

int SettingsManager::deviceCritThreshold() const { return qBound(3, m_data.value("deviceCritThreshold").toInt(15), 35); }
void SettingsManager::setDeviceCritThreshold(int v) { setValue("deviceCritThreshold", qBound(3, v, 35)); }

bool SettingsManager::deviceTimeEstimates() const { return m_data.value("deviceTimeEstimates").toBool(false); }
void SettingsManager::setDeviceTimeEstimates(bool v) { setValue("deviceTimeEstimates", v); }

bool SettingsManager::showTemperatures() const { return m_data.value("showTemperatures").toBool(true); }
void SettingsManager::setShowTemperatures(bool v) { setValue("showTemperatures", v); }

QString SettingsManager::monitorPalette() const { return m_data.value("monitorPalette").toString("Theme"); }
void SettingsManager::setMonitorPalette(const QString &v) { setValue("monitorPalette", v); }

QString SettingsManager::monitorCoreMode() const { return m_data.value("monitorCoreMode").toString("Auto"); }
void SettingsManager::setMonitorCoreMode(const QString &v) { setValue("monitorCoreMode", v); }

QString SettingsManager::hotkeyToggle() const { return m_data.value("hotkeyToggle").toString("Alt+Space"); }
void SettingsManager::setHotkeyToggle(const QString &v) { setValue("hotkeyToggle", v); }

QString SettingsManager::hotkeyPassThrough() const { return m_data.value("hotkeyPassThrough").toString("Ctrl+Alt+P"); }
void SettingsManager::setHotkeyPassThrough(const QString &v) { setValue("hotkeyPassThrough", v); }

QString SettingsManager::customAccent() const { return m_data.value("customAccent").toString(); }
void SettingsManager::setCustomAccent(const QString &v) { setValue("customAccent", v.trimmed()); }

int SettingsManager::cornerRadius() const { return qBound(8, m_data.value("cornerRadius").toInt(20), 28); }
void SettingsManager::setCornerRadius(int v) { setValue("cornerRadius", qBound(8, v, 28)); }

double SettingsManager::borderWidth() const { return qBound(0.0, m_data.value("borderWidth").toDouble(1.0), 2.5); }
void SettingsManager::setBorderWidth(double v) { setValue("borderWidth", qBound(0.0, v, 2.5)); }

int SettingsManager::collapsedHeight() const { return qBound(30, m_data.value("collapsedHeight").toInt(36), 48); }
void SettingsManager::setCollapsedHeight(int v) { setValue("collapsedHeight", qBound(30, v, 48)); }

int SettingsManager::hoverExpandDelayMs() const { return qBound(40, m_data.value("hoverExpandDelayMs").toInt(100), 600); }
void SettingsManager::setHoverExpandDelayMs(int v) { setValue("hoverExpandDelayMs", qBound(40, v, 600)); }

int SettingsManager::autoCollapseDelayMs() const { return qBound(100, m_data.value("autoCollapseDelayMs").toInt(260), 1500); }
void SettingsManager::setAutoCollapseDelayMs(int v) { setValue("autoCollapseDelayMs", qBound(100, v, 1500)); }

bool SettingsManager::customPosition() const { return m_data.value("customPosition").toBool(false); }
void SettingsManager::setCustomPosition(bool v) { setValue("customPosition", v); }

int SettingsManager::customX() const { return m_data.value("customX").toInt(-1); }
void SettingsManager::setCustomX(int v) { setValue("customX", v); }

int SettingsManager::customY() const { return m_data.value("customY").toInt(-1); }
void SettingsManager::setCustomY(int v) { setValue("customY", v); }

void SettingsManager::saveCustomPosition(int x, int y)
{
    m_data.insert("customPosition", true);
    m_data.insert("customX", x);
    m_data.insert("customY", y);
    save();
    emit settingUpdated("customPosition");
    emit settingsChanged();
}

} // namespace Atoll
