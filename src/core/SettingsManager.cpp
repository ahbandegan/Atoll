#include "SettingsManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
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
    obj["expandedWidth"] = 760;
    obj["expandedHeight"] = 380;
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
        QStringLiteral("planner"),
        QStringLiteral("focus"),
        QStringLiteral("monitor"),
        QStringLiteral("devices"),
        QStringLiteral("clipboard"),
        QStringLiteral("notices"),
        QStringLiteral("weather"),
        QStringLiteral("translate"),
        QStringLiteral("atena")
    };
    obj["pageOrder"] = defaultPages;
    obj["enabledPages"] = defaultPages;

    QJsonArray defaultSlotOrder = {
        QStringLiteral("quota"),
        QStringLiteral("media"),
        QStringLiteral("timer"),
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
        QStringLiteral("timer"),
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

    // Bilingual
    obj["language"] = QStringLiteral("en");               // en | fa
    obj["persianDigits"] = true;

    // Solar Hijri Calendar & Iranian Planner (Orbit parity)
    obj["calendarType"] = QStringLiteral("solar");        // solar | gregorian
    obj["weekStartDay"] = QStringLiteral("saturday");     // saturday | monday | sunday
    obj["solarDualDate"] = true;
    obj["solarFridayRed"] = true;
    obj["solarHolidays"] = true;
    obj["solarEvents"] = true;
    obj["solarNowruz"] = true;
    obj["solarNextHoliday"] = true;

    // Solar Extras: Live Alerts, Privacy Indicators & Skydive Yield
    obj["solarExtrasEnabled"] = true;
    obj["alertVolume"] = true;
    obj["alertBrightness"] = true;
    obj["alertCharger"] = true;
    obj["alertUsb"] = true;
    obj["alertHeadset"] = true;
    obj["alertCapsLock"] = true;
    obj["alertKeyboardLayout"] = true;
    obj["alertCopy"] = true;
    obj["alertMicMute"] = true;
    obj["alertCameraPrivacy"] = true;
    obj["alertMicPrivacy"] = true;
    obj["alertPlayback"] = true;
    obj["alertDurationMs"] = 2000;
    obj["skydiveYieldEnabled"] = true;
    obj["doNotDisturb"] = false;
    obj["keepAwake"] = false;

    // Local Music Library & Playback (Orbit parity)
    obj["localMusicFolders"] = QJsonArray{};
    obj["localMusicRecursive"] = true;
    obj["localMusicDedupe"] = true;
    obj["localMusicSkipShort"] = false;
    obj["localMusicGapless"] = true;
    obj["localMusicCrossfadeSec"] = 0;
    obj["localMusicNormalize"] = false;
    obj["localMusicPauseOnUnplug"] = true;
    obj["localMusicPauseOnOtherApp"] = true;
    obj["localMusicSmartShuffle"] = true;
    obj["localMusicResumeState"] = true;

    // Focus / Pomodoro
    obj["pomodoroFocusMin"] = 25;
    obj["pomodoroShortMin"] = 5;
    obj["pomodoroLongMin"] = 15;
    obj["pomodoroDnd"] = false;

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
    // Ensure new v1.0.0 pages/slots are present for upgraded users
    auto ensureInArray = [&](const QString &key, const QString &val) {
        QJsonArray arr = m_data.value(key).toArray();
        for (const auto &v : arr)
            if (v.toString() == val) return;
        arr.append(val);
        m_data.insert(key, arr);
    };
    ensureInArray(QStringLiteral("pageOrder"), QStringLiteral("focus"));
    ensureInArray(QStringLiteral("enabledPages"), QStringLiteral("focus"));
    const bool hadTranslate = m_data.value(QStringLiteral("pageOrder")).toArray().contains(QStringLiteral("translate"));
    ensureInArray(QStringLiteral("pageOrder"), QStringLiteral("translate"));
    if (!hadTranslate)
        ensureInArray(QStringLiteral("enabledPages"), QStringLiteral("translate"));
    const bool hadAtena = m_data.value(QStringLiteral("pageOrder")).toArray().contains(QStringLiteral("atena"));
    ensureInArray(QStringLiteral("pageOrder"), QStringLiteral("atena"));
    if (!hadAtena)
        ensureInArray(QStringLiteral("enabledPages"), QStringLiteral("atena"));
    ensureInArray(QStringLiteral("collapsedSlotOrder"), QStringLiteral("timer"));
    ensureInArray(QStringLiteral("collapsedSlots"), QStringLiteral("timer"));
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

QString SettingsManager::exportBackup() const
{
    const QString outPath = m_dataDir + QStringLiteral("/atoll-settings-backup.json");
    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    f.write(QJsonDocument(m_data).toJson(QJsonDocument::Indented));
    return outPath;
}

bool SettingsManager::importBackup(const QString &filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return false;
    m_data = defaults();
    const auto loaded = doc.object();
    for (auto it = loaded.constBegin(); it != loaded.constEnd(); ++it)
        m_data.insert(it.key(), it.value());
    save();
    syncAutostart();
    emit settingsChanged();
    return true;
}

bool SettingsManager::importBackupDialog()
{
    const bool fa = language() == QStringLiteral("fa");
    const QString path = QFileDialog::getOpenFileName(
        nullptr,
        fa ? QStringLiteral("انتخاب فایل پشتیبان تنظیمات") : QStringLiteral("Import Settings Backup"),
        m_dataDir,
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty())
        return false;
    return importBackup(path);
}

void SettingsManager::applyPreset(const QString &presetId)
{
    if (presetId == QStringLiteral("minimal")) {
        m_data.insert("collapsedStyle", QStringLiteral("Capsule"));
        m_data.insert("collapsedSlots", QJsonArray{ QStringLiteral("media"), QStringLiteral("timer"), QStringLiteral("clock") });
        m_data.insert("indicatorOnMaximized", false);
        m_data.insert("showDate", false);
    } else if (presetId == QStringLiteral("solar")) {
        m_data.insert("collapsedStyle", QStringLiteral("Notch"));
        m_data.insert("calendarType", QStringLiteral("solar"));
        m_data.insert("weekStartDay", QStringLiteral("saturday"));
        m_data.insert("solarDualDate", true);
        m_data.insert("solarFridayRed", true);
        m_data.insert("solarHolidays", true);
        m_data.insert("solarEvents", true);
        m_data.insert("solarNowruz", true);
        m_data.insert("solarNextHoliday", true);
        m_data.insert("solarExtrasEnabled", true);
        m_data.insert("showDate", true);
    } else if (presetId == QStringLiteral("music")) {
        m_data.insert("collapsedStyle", QStringLiteral("Capsule"));
        m_data.insert("collapsedSlots", QJsonArray{ QStringLiteral("media"), QStringLiteral("devices"), QStringLiteral("clock") });
        m_data.insert("expandedWidth", 780);
        m_data.insert("expandedHeight", 400);
    } else if (presetId == QStringLiteral("productivity")) {
        m_data.insert("collapsedStyle", QStringLiteral("Notch"));
        m_data.insert("collapsedSlots", QJsonArray{
            QStringLiteral("quota"), QStringLiteral("timer"), QStringLiteral("cpu"),
            QStringLiteral("mem"), QStringLiteral("notices"), QStringLiteral("agenda"), QStringLiteral("clock")
        });
        m_data.insert("pomodoroDnd", true);
    }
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
void SettingsManager::setCollapsedStyle(const QString &v)
{
    m_data.insert("collapsedStyle", v);
    // If user explicitly chooses Notch or Capsule, don't let a stale indicatorOnMaximized override it
    if (v != QStringLiteral("Indicator") && m_data.value("indicatorOnMaximized").toBool(false))
        m_data.insert("indicatorOnMaximized", false);
    save();
    emit settingUpdated("collapsedStyle");
    emit settingsChanged();
}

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

int SettingsManager::collapsedWidth() const { return qBound(140, m_data.value("collapsedWidth").toInt(300), 960); }
void SettingsManager::setCollapsedWidth(int v) { setValue("collapsedWidth", qBound(140, v, 960)); }

int SettingsManager::expandedWidth() const { return qBound(420, m_data.value("expandedWidth").toInt(760), 1280); }
void SettingsManager::setExpandedWidth(int v) { setValue("expandedWidth", qBound(420, v, 1280)); }

int SettingsManager::expandedHeight() const { return qBound(260, m_data.value("expandedHeight").toInt(380), 780); }
void SettingsManager::setExpandedHeight(int v) { setValue("expandedHeight", qBound(260, v, 780)); }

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
        QStringLiteral("quota"), QStringLiteral("media"), QStringLiteral("timer"), QStringLiteral("cpu"),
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

QString SettingsManager::language() const { return m_data.value("language").toString("en"); }
void SettingsManager::setLanguage(const QString &v) { setValue("language", v == QStringLiteral("fa") ? QStringLiteral("fa") : QStringLiteral("en")); }

bool SettingsManager::persianDigits() const { return m_data.value("persianDigits").toBool(true); }
void SettingsManager::setPersianDigits(bool v) { setValue("persianDigits", v); }

QString SettingsManager::calendarType() const { return m_data.value("calendarType").toString("solar"); }
void SettingsManager::setCalendarType(const QString &v) { setValue("calendarType", v); }

QString SettingsManager::weekStartDay() const { return m_data.value("weekStartDay").toString("saturday"); }
void SettingsManager::setWeekStartDay(const QString &v) { setValue("weekStartDay", v); }

bool SettingsManager::solarDualDate() const { return m_data.value("solarDualDate").toBool(true); }
void SettingsManager::setSolarDualDate(bool v) { setValue("solarDualDate", v); }

bool SettingsManager::solarFridayRed() const { return m_data.value("solarFridayRed").toBool(true); }
void SettingsManager::setSolarFridayRed(bool v) { setValue("solarFridayRed", v); }

bool SettingsManager::solarHolidays() const { return m_data.value("solarHolidays").toBool(true); }
void SettingsManager::setSolarHolidays(bool v) { setValue("solarHolidays", v); }

bool SettingsManager::solarEvents() const { return m_data.value("solarEvents").toBool(true); }
void SettingsManager::setSolarEvents(bool v) { setValue("solarEvents", v); }

bool SettingsManager::solarNowruz() const { return m_data.value("solarNowruz").toBool(true); }
void SettingsManager::setSolarNowruz(bool v) { setValue("solarNowruz", v); }

bool SettingsManager::solarNextHoliday() const { return m_data.value("solarNextHoliday").toBool(true); }
void SettingsManager::setSolarNextHoliday(bool v) { setValue("solarNextHoliday", v); }

bool SettingsManager::solarExtrasEnabled() const { return m_data.value("solarExtrasEnabled").toBool(true); }
void SettingsManager::setSolarExtrasEnabled(bool v) { setValue("solarExtrasEnabled", v); }

bool SettingsManager::alertVolume() const { return m_data.value("alertVolume").toBool(true); }
void SettingsManager::setAlertVolume(bool v) { setValue("alertVolume", v); }

bool SettingsManager::alertBrightness() const { return m_data.value("alertBrightness").toBool(true); }
void SettingsManager::setAlertBrightness(bool v) { setValue("alertBrightness", v); }

bool SettingsManager::alertCharger() const { return m_data.value("alertCharger").toBool(true); }
void SettingsManager::setAlertCharger(bool v) { setValue("alertCharger", v); }

bool SettingsManager::alertUsb() const { return m_data.value("alertUsb").toBool(true); }
void SettingsManager::setAlertUsb(bool v) { setValue("alertUsb", v); }

bool SettingsManager::alertHeadset() const { return m_data.value("alertHeadset").toBool(true); }
void SettingsManager::setAlertHeadset(bool v) { setValue("alertHeadset", v); }

bool SettingsManager::alertCapsLock() const { return m_data.value("alertCapsLock").toBool(true); }
void SettingsManager::setAlertCapsLock(bool v) { setValue("alertCapsLock", v); }

bool SettingsManager::alertKeyboardLayout() const { return m_data.value("alertKeyboardLayout").toBool(true); }
void SettingsManager::setAlertKeyboardLayout(bool v) { setValue("alertKeyboardLayout", v); }

bool SettingsManager::alertCopy() const { return m_data.value("alertCopy").toBool(true); }
void SettingsManager::setAlertCopy(bool v) { setValue("alertCopy", v); }

bool SettingsManager::alertMicMute() const { return m_data.value("alertMicMute").toBool(true); }
void SettingsManager::setAlertMicMute(bool v) { setValue("alertMicMute", v); }

bool SettingsManager::alertCameraPrivacy() const { return m_data.value("alertCameraPrivacy").toBool(true); }
void SettingsManager::setAlertCameraPrivacy(bool v) { setValue("alertCameraPrivacy", v); }

bool SettingsManager::alertMicPrivacy() const { return m_data.value("alertMicPrivacy").toBool(true); }
void SettingsManager::setAlertMicPrivacy(bool v) { setValue("alertMicPrivacy", v); }

bool SettingsManager::alertPlayback() const { return m_data.value("alertPlayback").toBool(true); }
void SettingsManager::setAlertPlayback(bool v) { setValue("alertPlayback", v); }

int SettingsManager::alertDurationMs() const { return qBound(800, m_data.value("alertDurationMs").toInt(2000), 5000); }
void SettingsManager::setAlertDurationMs(int v) { setValue("alertDurationMs", qBound(800, v, 5000)); }

bool SettingsManager::skydiveYieldEnabled() const { return m_data.value("skydiveYieldEnabled").toBool(true); }
void SettingsManager::setSkydiveYieldEnabled(bool v) { setValue("skydiveYieldEnabled", v); }

bool SettingsManager::doNotDisturb() const { return m_data.value("doNotDisturb").toBool(false); }
void SettingsManager::setDoNotDisturb(bool v) { setValue("doNotDisturb", v); }

bool SettingsManager::keepAwake() const { return m_data.value("keepAwake").toBool(false); }
void SettingsManager::setKeepAwake(bool v) { setValue("keepAwake", v); }

QStringList SettingsManager::localMusicFolders() const { return toStringList(m_data.value("localMusicFolders")); }
void SettingsManager::setLocalMusicFolders(const QStringList &v)
{
    m_data.insert("localMusicFolders", fromStringList(v));
    save();
    emit settingUpdated("localMusicFolders");
    emit settingsChanged();
}

bool SettingsManager::localMusicRecursive() const { return m_data.value("localMusicRecursive").toBool(true); }
void SettingsManager::setLocalMusicRecursive(bool v) { setValue("localMusicRecursive", v); }

bool SettingsManager::localMusicDedupe() const { return m_data.value("localMusicDedupe").toBool(true); }
void SettingsManager::setLocalMusicDedupe(bool v) { setValue("localMusicDedupe", v); }

bool SettingsManager::localMusicSkipShort() const { return m_data.value("localMusicSkipShort").toBool(false); }
void SettingsManager::setLocalMusicSkipShort(bool v) { setValue("localMusicSkipShort", v); }

bool SettingsManager::localMusicGapless() const { return m_data.value("localMusicGapless").toBool(true); }
void SettingsManager::setLocalMusicGapless(bool v) { setValue("localMusicGapless", v); }

int SettingsManager::localMusicCrossfadeSec() const { return qBound(0, m_data.value("localMusicCrossfadeSec").toInt(0), 12); }
void SettingsManager::setLocalMusicCrossfadeSec(int v) { setValue("localMusicCrossfadeSec", qBound(0, v, 12)); }

bool SettingsManager::localMusicNormalize() const { return m_data.value("localMusicNormalize").toBool(false); }
void SettingsManager::setLocalMusicNormalize(bool v) { setValue("localMusicNormalize", v); }

bool SettingsManager::localMusicPauseOnUnplug() const { return m_data.value("localMusicPauseOnUnplug").toBool(true); }
void SettingsManager::setLocalMusicPauseOnUnplug(bool v) { setValue("localMusicPauseOnUnplug", v); }

bool SettingsManager::localMusicPauseOnOtherApp() const { return m_data.value("localMusicPauseOnOtherApp").toBool(true); }
void SettingsManager::setLocalMusicPauseOnOtherApp(bool v) { setValue("localMusicPauseOnOtherApp", v); }

bool SettingsManager::localMusicSmartShuffle() const { return m_data.value("localMusicSmartShuffle").toBool(true); }
void SettingsManager::setLocalMusicSmartShuffle(bool v) { setValue("localMusicSmartShuffle", v); }

bool SettingsManager::localMusicResumeState() const { return m_data.value("localMusicResumeState").toBool(true); }
void SettingsManager::setLocalMusicResumeState(bool v) { setValue("localMusicResumeState", v); }

int SettingsManager::pomodoroFocusMin() const { return qBound(5, m_data.value("pomodoroFocusMin").toInt(25), 90); }
void SettingsManager::setPomodoroFocusMin(int v) { setValue("pomodoroFocusMin", qBound(5, v, 90)); }

int SettingsManager::pomodoroShortMin() const { return qBound(1, m_data.value("pomodoroShortMin").toInt(5), 30); }
void SettingsManager::setPomodoroShortMin(int v) { setValue("pomodoroShortMin", qBound(1, v, 30)); }

int SettingsManager::pomodoroLongMin() const { return qBound(5, m_data.value("pomodoroLongMin").toInt(15), 60); }
void SettingsManager::setPomodoroLongMin(int v) { setValue("pomodoroLongMin", qBound(5, v, 60)); }

bool SettingsManager::pomodoroDnd() const { return m_data.value("pomodoroDnd").toBool(false); }
void SettingsManager::setPomodoroDnd(bool v) { setValue("pomodoroDnd", v); }

} // namespace Atoll
