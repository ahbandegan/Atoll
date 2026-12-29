#pragma once

#include <QObject>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class QWindow;

namespace Atoll {

class SettingsManager;
class IPlatformWindow;
class IFullscreenDetector;
class IGlobalShortcuts;

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString islandState READ islandState NOTIFY islandStateChanged)
    Q_PROPERTY(bool isExpanded READ isExpanded NOTIFY islandStateChanged)
    Q_PROPERTY(bool isHidden READ isHidden NOTIFY islandStateChanged)
    Q_PROPERTY(QString effectiveCollapsedStyle READ effectiveCollapsedStyle NOTIFY effectiveStyleChanged)
    Q_PROPERTY(QString activePageId READ activePageId WRITE setActivePageId NOTIFY activePageChanged)
    Q_PROPERTY(bool settingsOpen READ settingsOpen WRITE setSettingsOpen NOTIFY activePageChanged)
    Q_PROPERTY(bool keyboardFocused READ keyboardFocused NOTIFY keyboardFocusedChanged)
    Q_PROPERTY(bool textInputActive READ textInputActive WRITE setTextInputActive NOTIFY keyboardFocusedChanged)
    Q_PROPERTY(bool dialogOpen READ dialogOpen WRITE setDialogOpen NOTIFY dialogOpenChanged)
    Q_PROPERTY(bool effectivePassThrough READ effectivePassThrough NOTIFY passThroughChanged)
    Q_PROPERTY(bool tempPassThrough READ tempPassThrough NOTIFY passThroughChanged)
    Q_PROPERTY(bool fullscreenActive READ fullscreenActive NOTIFY windowEnvironmentChanged)
    Q_PROPERTY(bool maximizedActive READ maximizedActive NOTIFY windowEnvironmentChanged)
    Q_PROPERTY(QString activeAppName READ activeAppName NOTIFY windowEnvironmentChanged)
    Q_PROPERTY(int pixelShiftX READ pixelShiftX NOTIFY pixelShiftChanged)
    Q_PROPERTY(int pixelShiftY READ pixelShiftY NOTIFY pixelShiftChanged)
    Q_PROPERTY(QString clockTime READ clockTime NOTIFY clockTicked)
    Q_PROPERTY(QString clockDate READ clockDate NOTIFY clockTicked)
    Q_PROPERTY(int pollMultiplierMs READ pollMultiplierMs NOTIFY resourceProfileChanged)
    Q_PROPERTY(bool draggingIsland READ draggingIsland NOTIFY islandDragChanged)
    Q_PROPERTY(int liveDragX READ liveDragX NOTIFY islandDragChanged)
    Q_PROPERTY(int liveDragY READ liveDragY NOTIFY islandDragChanged)

    // Transient island banner alert
    Q_PROPERTY(bool alertActive READ alertActive NOTIFY alertChanged)
    Q_PROPERTY(QString alertTitle READ alertTitle NOTIFY alertChanged)
    Q_PROPERTY(QString alertBody READ alertBody NOTIFY alertChanged)
    Q_PROPERTY(QString alertSeverity READ alertSeverity NOTIFY alertChanged) // info | warning | critical | approval
    Q_PROPERTY(QString alertIcon READ alertIcon NOTIFY alertChanged)
    Q_PROPERTY(int alertProgress READ alertProgress NOTIFY alertChanged) // -1 = none, 0..100 = bar
    Q_PROPERTY(QString alertActionId READ alertActionId NOTIFY alertChanged)
    Q_PROPERTY(QString alertTargetPage READ alertTargetPage NOTIFY alertChanged)
    Q_PROPERTY(QVariantList alertButtons READ alertButtons NOTIFY alertChanged)

    // Privacy indicator dot (0 = off, 1 = mic red, 2 = camera green priority) & Skydive overlap yield
    Q_PROPERTY(int privacyDot READ privacyDot NOTIFY privacyDotChanged)
    Q_PROPERTY(bool yieldedByOverlay READ yieldedByOverlay NOTIFY islandStateChanged)

public:
    explicit AppController(SettingsManager *settings,
                           IPlatformWindow *platformWindow,
                           IFullscreenDetector *fullscreenDetector,
                           IGlobalShortcuts *globalShortcuts,
                           QObject *parent = nullptr);
    ~AppController() override;

    void attachWindow(QWindow *window);

    QString islandState() const;
    bool isExpanded() const;
    bool isHidden() const;
    QString effectiveCollapsedStyle() const;
    QString activePageId() const;
    void setActivePageId(const QString &pageId);
    bool settingsOpen() const;
    void setSettingsOpen(bool open);
    bool keyboardFocused() const;
    bool textInputActive() const;
    void setTextInputActive(bool active);
    bool dialogOpen() const;
    void setDialogOpen(bool open);
    bool effectivePassThrough() const;
    bool tempPassThrough() const;
    bool fullscreenActive() const;
    bool maximizedActive() const;
    QString activeAppName() const;
    int pixelShiftX() const;
    int pixelShiftY() const;
    QString clockTime() const;
    QString clockDate() const;
    int pollMultiplierMs() const;
    bool draggingIsland() const;
    int liveDragX() const;
    int liveDragY() const;

    bool alertActive() const;
    QString alertTitle() const;
    QString alertBody() const;
    QString alertSeverity() const;
    QString alertIcon() const;
    int alertProgress() const;
    QString alertActionId() const;
    QString alertTargetPage() const;
    QVariantList alertButtons() const;
    int privacyDot() const;
    void setPrivacyDot(int level);
    bool yieldedByOverlay() const;
    void setYieldedByOverlay(bool yielded);

    Q_INVOKABLE void expand(bool viaShortcut = false);
    Q_INVOKABLE void collapse();
    Q_INVOKABLE void toggleExpand(bool viaShortcut = false);
    Q_INVOKABLE void toggleHidden();
    Q_INVOKABLE void openPage(const QString &pageId, bool viaShortcut = false);
    Q_INVOKABLE void openSettings();
    Q_INVOKABLE void cycleCollapsedStyle();
    Q_INVOKABLE void setMousePassThrough(bool enabled);
    Q_INVOKABLE void setTempPassThrough(bool held);
    Q_INVOKABLE void updateInputRegion(int x, int y, int width, int height);
    Q_INVOKABLE bool isCursorInside(int x, int y, int width, int height) const;
    Q_INVOKABLE void activateWindow();
    Q_INVOKABLE void beginIslandDrag(int shellX, int shellY);
    Q_INVOKABLE void updateIslandDrag(int shellW, int shellH);
    Q_INVOKABLE void endIslandDrag();
    Q_INVOKABLE void resetCustomPosition();
    Q_INVOKABLE void showAlert(const QString &title,
                               const QString &body,
                               const QString &severity = QStringLiteral("info"),
                               int durationMs = 5000,
                               const QString &targetPage = {},
                               const QString &actionId = {},
                               const QVariantList &buttons = {},
                               const QString &icon = {},
                               int progress = -1);
    Q_INVOKABLE void dismissAlert();
    Q_INVOKABLE void triggerAlertButton(const QString &buttonKey);

signals:
    void islandStateChanged();
    void effectiveStyleChanged();
    void activePageChanged();
    void keyboardFocusedChanged();
    void dialogOpenChanged();
    void passThroughChanged();
    void windowEnvironmentChanged();
    void pixelShiftChanged();
    void clockTicked();
    void resourceProfileChanged();
    void alertChanged();
    void privacyDotChanged();
    void alertButtonClicked(const QString &actionId, const QString &buttonKey);
    void islandDragChanged();

private:
    void syncPlatformWindow();
    void updateClock();
    void stepPixelShift();
    void onEnvironmentUpdated(bool fullscreen, bool maximized, const QString &appName);
    void registerHotkeys();

    SettingsManager *m_settings = nullptr;
    IPlatformWindow *m_platformWindow = nullptr;
    IFullscreenDetector *m_fullscreenDetector = nullptr;
    IGlobalShortcuts *m_globalShortcuts = nullptr;
    QWindow *m_window = nullptr;

    QString m_islandState = QStringLiteral("Collapsed"); // Collapsed | Expanded | Hidden
    QString m_activePageId = QStringLiteral("media");
    bool m_settingsOpen = false;
    bool m_keyboardFocused = false;
    bool m_textInputActive = false;
    bool m_dialogOpen = false;
    bool m_tempPassThrough = false;
    bool m_fullscreenActive = false;
    bool m_maximizedActive = false;
    QString m_activeAppName;

    int m_pixelShiftStep = 0;
    int m_pixelShiftX = 0;
    int m_pixelShiftY = 0;

    QString m_clockTime;
    QString m_clockDate;

    bool m_alertActive = false;
    QString m_alertTitle;
    QString m_alertBody;
    QString m_alertSeverity;
    QString m_alertIcon;
    int m_alertProgress = -1;
    QString m_alertActionId;
    QString m_alertTargetPage;
    QVariantList m_alertButtons;
    int m_privacyDot = 0;
    bool m_yieldedByOverlay = false;

    QTimer m_clockTimer;
    QTimer m_pixelShiftTimer;
    QTimer m_alertTimer;

    bool m_draggingIsland = false;
    QPoint m_dragGrabOffset;
    int m_liveDragX = 0;
    int m_liveDragY = 0;
};

} // namespace Atoll
