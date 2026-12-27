#pragma once

#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace Atoll {

class SettingsManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString configDir READ configDir CONSTANT)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(QString collapsedStyle READ collapsedStyle WRITE setCollapsedStyle NOTIFY settingsChanged)
    Q_PROPERTY(QString edgePlacement READ edgePlacement WRITE setEdgePlacement NOTIFY settingsChanged)
    Q_PROPERTY(QString expandMode READ expandMode WRITE setExpandMode NOTIFY settingsChanged)
    Q_PROPERTY(QString clockStyle READ clockStyle WRITE setClockStyle NOTIFY settingsChanged)
    Q_PROPERTY(bool showClock READ showClock WRITE setShowClock NOTIFY settingsChanged)
    Q_PROPERTY(bool showDate READ showDate WRITE setShowDate NOTIFY settingsChanged)
    Q_PROPERTY(bool autoWidth READ autoWidth WRITE setAutoWidth NOTIFY settingsChanged)
    Q_PROPERTY(int collapsedWidth READ collapsedWidth WRITE setCollapsedWidth NOTIFY settingsChanged)
    Q_PROPERTY(int expandedWidth READ expandedWidth WRITE setExpandedWidth NOTIFY settingsChanged)
    Q_PROPERTY(int expandedHeight READ expandedHeight WRITE setExpandedHeight NOTIFY settingsChanged)
    Q_PROPERTY(bool animationsEnabled READ animationsEnabled WRITE setAnimationsEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool oledPixelShift READ oledPixelShift WRITE setOledPixelShift NOTIFY settingsChanged)
    Q_PROPERTY(QString resourceProfile READ resourceProfile WRITE setResourceProfile NOTIFY settingsChanged)
    Q_PROPERTY(bool hideInFullscreen READ hideInFullscreen WRITE setHideInFullscreen NOTIFY settingsChanged)
    Q_PROPERTY(bool indicatorOnMaximized READ indicatorOnMaximized WRITE setIndicatorOnMaximized NOTIFY settingsChanged)
    Q_PROPERTY(bool mousePassThrough READ mousePassThrough WRITE setMousePassThrough NOTIFY settingsChanged)
    Q_PROPERTY(bool passThroughOnFullscreen READ passThroughOnFullscreen WRITE setPassThroughOnFullscreen NOTIFY settingsChanged)
    Q_PROPERTY(double uiScale READ uiScale WRITE setUiScale NOTIFY settingsChanged)
    Q_PROPERTY(QString themeId READ themeId WRITE setThemeId NOTIFY settingsChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY settingsChanged)
    Q_PROPERTY(double backgroundOpacity READ backgroundOpacity WRITE setBackgroundOpacity NOTIFY settingsChanged)
    Q_PROPERTY(QStringList pageOrder READ pageOrder WRITE setPageOrder NOTIFY settingsChanged)
    Q_PROPERTY(QStringList enabledPages READ enabledPages WRITE setEnabledPages NOTIFY settingsChanged)
    Q_PROPERTY(QStringList collapsedSlots READ collapsedSlots WRITE setCollapsedSlots NOTIFY settingsChanged)
    Q_PROPERTY(QStringList collapsedSlotOrder READ collapsedSlotOrder WRITE setCollapsedSlotOrder NOTIFY settingsChanged)
    Q_PROPERTY(bool launchAtStartup READ launchAtStartup WRITE setLaunchAtStartup NOTIFY settingsChanged)
    Q_PROPERTY(bool customPosition READ customPosition WRITE setCustomPosition NOTIFY settingsChanged)
    Q_PROPERTY(int customX READ customX WRITE setCustomX NOTIFY settingsChanged)
    Q_PROPERTY(int customY READ customY WRITE setCustomY NOTIFY settingsChanged)
    Q_PROPERTY(bool quotaAlertsEnabled READ quotaAlertsEnabled WRITE setQuotaAlertsEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString quotaDisplayMode READ quotaDisplayMode WRITE setQuotaDisplayMode NOTIFY settingsChanged)
    Q_PROPERTY(bool nestedQuotaRings READ nestedQuotaRings WRITE setNestedQuotaRings NOTIFY settingsChanged)
    Q_PROPERTY(QString clipboardRetention READ clipboardRetention WRITE setClipboardRetention NOTIFY settingsChanged)
    Q_PROPERTY(bool clipboardRecordEnabled READ clipboardRecordEnabled WRITE setClipboardRecordEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QStringList clipboardExcludedApps READ clipboardExcludedApps WRITE setClipboardExcludedApps NOTIFY settingsChanged)
    Q_PROPERTY(QString weatherUnit READ weatherUnit WRITE setWeatherUnit NOTIFY settingsChanged)
    Q_PROPERTY(QString weatherStyle READ weatherStyle WRITE setWeatherStyle NOTIFY settingsChanged)
    Q_PROPERTY(QString weatherProvider READ weatherProvider WRITE setWeatherProvider NOTIFY settingsChanged)
    Q_PROPERTY(QString qweatherHost READ qweatherHost WRITE setQweatherHost NOTIFY settingsChanged)
    Q_PROPERTY(int deviceWarnThreshold READ deviceWarnThreshold WRITE setDeviceWarnThreshold NOTIFY settingsChanged)
    Q_PROPERTY(int deviceCritThreshold READ deviceCritThreshold WRITE setDeviceCritThreshold NOTIFY settingsChanged)
    Q_PROPERTY(bool deviceTimeEstimates READ deviceTimeEstimates WRITE setDeviceTimeEstimates NOTIFY settingsChanged)
    Q_PROPERTY(bool showTemperatures READ showTemperatures WRITE setShowTemperatures NOTIFY settingsChanged)
    Q_PROPERTY(QString monitorPalette READ monitorPalette WRITE setMonitorPalette NOTIFY settingsChanged)
    Q_PROPERTY(QString monitorCoreMode READ monitorCoreMode WRITE setMonitorCoreMode NOTIFY settingsChanged)
    Q_PROPERTY(QString hotkeyToggle READ hotkeyToggle WRITE setHotkeyToggle NOTIFY settingsChanged)
    Q_PROPERTY(QString hotkeyPassThrough READ hotkeyPassThrough WRITE setHotkeyPassThrough NOTIFY settingsChanged)
    Q_PROPERTY(QString customAccent READ customAccent WRITE setCustomAccent NOTIFY settingsChanged)
    Q_PROPERTY(int cornerRadius READ cornerRadius WRITE setCornerRadius NOTIFY settingsChanged)
    Q_PROPERTY(double borderWidth READ borderWidth WRITE setBorderWidth NOTIFY settingsChanged)
    Q_PROPERTY(int collapsedHeight READ collapsedHeight WRITE setCollapsedHeight NOTIFY settingsChanged)
    Q_PROPERTY(int hoverExpandDelayMs READ hoverExpandDelayMs WRITE setHoverExpandDelayMs NOTIFY settingsChanged)
    Q_PROPERTY(int autoCollapseDelayMs READ autoCollapseDelayMs WRITE setAutoCollapseDelayMs NOTIFY settingsChanged)

public:
    explicit SettingsManager(QObject *parent = nullptr);

    QString configDir() const;
    QString dataDir() const;

    void load();
    void save();

    Q_INVOKABLE QVariant value(const QString &key, const QVariant &defaultValue = {}) const;
    Q_INVOKABLE void setValue(const QString &key, const QVariant &val);
    Q_INVOKABLE QVariantMap displayProfile(const QString &screenName) const;
    Q_INVOKABLE void setDisplayProfile(const QString &screenName, const QVariantMap &profile);
    Q_INVOKABLE void resetToDefaults();

    // Typed accessors
    QString collapsedStyle() const;
    void setCollapsedStyle(const QString &v);
    QString edgePlacement() const;
    void setEdgePlacement(const QString &v);
    QString expandMode() const;
    void setExpandMode(const QString &v);
    QString clockStyle() const;
    void setClockStyle(const QString &v);
    bool showClock() const;
    void setShowClock(bool v);
    bool showDate() const;
    void setShowDate(bool v);
    bool autoWidth() const;
    void setAutoWidth(bool v);
    int collapsedWidth() const;
    void setCollapsedWidth(int v);
    int expandedWidth() const;
    void setExpandedWidth(int v);
    int expandedHeight() const;
    void setExpandedHeight(int v);
    bool animationsEnabled() const;
    void setAnimationsEnabled(bool v);
    bool oledPixelShift() const;
    void setOledPixelShift(bool v);
    QString resourceProfile() const;
    void setResourceProfile(const QString &v);
    bool hideInFullscreen() const;
    void setHideInFullscreen(bool v);
    bool indicatorOnMaximized() const;
    void setIndicatorOnMaximized(bool v);
    bool mousePassThrough() const;
    void setMousePassThrough(bool v);
    bool passThroughOnFullscreen() const;
    void setPassThroughOnFullscreen(bool v);
    double uiScale() const;
    void setUiScale(double v);
    QString themeId() const;
    void setThemeId(const QString &v);
    QString fontFamily() const;
    void setFontFamily(const QString &v);
    double backgroundOpacity() const;
    void setBackgroundOpacity(double v);
    QStringList pageOrder() const;
    void setPageOrder(const QStringList &v);
    QStringList enabledPages() const;
    void setEnabledPages(const QStringList &v);
    QStringList collapsedSlots() const;
    void setCollapsedSlots(const QStringList &v);
    QStringList collapsedSlotOrder() const;
    void setCollapsedSlotOrder(const QStringList &v);
    bool launchAtStartup() const;
    void setLaunchAtStartup(bool v);
    void syncAutostart() const;
    bool customPosition() const;
    void setCustomPosition(bool v);
    int customX() const;
    void setCustomX(int v);
    int customY() const;
    void setCustomY(int v);
    Q_INVOKABLE void saveCustomPosition(int x, int y);
    bool quotaAlertsEnabled() const;
    void setQuotaAlertsEnabled(bool v);
    QString quotaDisplayMode() const;
    void setQuotaDisplayMode(const QString &v);
    bool nestedQuotaRings() const;
    void setNestedQuotaRings(bool v);
    QString clipboardRetention() const;
    void setClipboardRetention(const QString &v);
    bool clipboardRecordEnabled() const;
    void setClipboardRecordEnabled(bool v);
    QStringList clipboardExcludedApps() const;
    void setClipboardExcludedApps(const QStringList &v);
    QString weatherUnit() const;
    void setWeatherUnit(const QString &v);
    QString weatherStyle() const;
    void setWeatherStyle(const QString &v);
    QString weatherProvider() const;
    void setWeatherProvider(const QString &v);
    QString qweatherHost() const;
    void setQweatherHost(const QString &v);
    int deviceWarnThreshold() const;
    void setDeviceWarnThreshold(int v);
    int deviceCritThreshold() const;
    void setDeviceCritThreshold(int v);
    bool deviceTimeEstimates() const;
    void setDeviceTimeEstimates(bool v);
    bool showTemperatures() const;
    void setShowTemperatures(bool v);
    QString monitorPalette() const;
    void setMonitorPalette(const QString &v);
    QString monitorCoreMode() const;
    void setMonitorCoreMode(const QString &v);
    QString hotkeyToggle() const;
    void setHotkeyToggle(const QString &v);
    QString hotkeyPassThrough() const;
    void setHotkeyPassThrough(const QString &v);
    QString customAccent() const;
    void setCustomAccent(const QString &v);
    int cornerRadius() const;
    void setCornerRadius(int v);
    double borderWidth() const;
    void setBorderWidth(double v);
    int collapsedHeight() const;
    void setCollapsedHeight(int v);
    int hoverExpandDelayMs() const;
    void setHoverExpandDelayMs(int v);
    int autoCollapseDelayMs() const;
    void setAutoCollapseDelayMs(int v);

signals:
    void settingsChanged();
    void settingUpdated(const QString &key);

private:
    QJsonObject defaults() const;
    QString settingsFilePath() const;
    void ensureDirs() const;

    QJsonObject m_data;
    QString m_configDir;
    QString m_dataDir;
};

} // namespace Atoll
