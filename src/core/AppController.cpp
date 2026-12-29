#include "AppController.h"
#include "LocalizationManager.h"
#include "SettingsManager.h"
#include "SolarCalendar.h"
#include "../platform/IPlatformWindow.h"
#include "../platform/IFullscreenDetector.h"
#include "../platform/IGlobalShortcuts.h"

#include <QCursor>
#include <QDateTime>
#include <QGuiApplication>
#include <QRect>
#include <QScreen>
#include <QWindow>
#include <algorithm>

namespace Atoll {

AppController::AppController(SettingsManager *settings,
                             IPlatformWindow *platformWindow,
                             IFullscreenDetector *fullscreenDetector,
                             IGlobalShortcuts *globalShortcuts,
                             QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_platformWindow(platformWindow)
    , m_fullscreenDetector(fullscreenDetector)
    , m_globalShortcuts(globalShortcuts)
{
    if (m_settings) {
        const QStringList en = m_settings->enabledPages();
        if (en.contains(QStringLiteral("media")))
            m_activePageId = QStringLiteral("media");
        else if (!en.isEmpty())
            m_activePageId = en.first();
    }

    updateClock();
    m_clockTimer.setInterval(1000);
    connect(&m_clockTimer, &QTimer::timeout, this, &AppController::updateClock);
    m_clockTimer.start();

    // OLED pixel shift: 1px every 2 minutes
    m_pixelShiftTimer.setInterval(120000);
    connect(&m_pixelShiftTimer, &QTimer::timeout, this, &AppController::stepPixelShift);
    m_pixelShiftTimer.start();

    m_alertTimer.setSingleShot(true);
    connect(&m_alertTimer, &QTimer::timeout, this, &AppController::dismissAlert);

    if (m_settings) {
        connect(m_settings, &SettingsManager::settingsChanged, this, [this]() {
            syncPlatformWindow();
            updateClock();
            emit effectiveStyleChanged();
            emit passThroughChanged();
            emit resourceProfileChanged();
            if (!m_settings->oledPixelShift() && (m_pixelShiftX != 0 || m_pixelShiftY != 0)) {
                m_pixelShiftX = 0;
                m_pixelShiftY = 0;
                emit pixelShiftChanged();
            }
        });
        connect(m_settings, &SettingsManager::settingUpdated, this, [this](const QString &key) {
            if (key == QStringLiteral("hotkeyToggle") || key == QStringLiteral("hotkeyPassThrough"))
                registerHotkeys();
        });
    }

    if (m_fullscreenDetector) {
        connect(m_fullscreenDetector, &IFullscreenDetector::stateChanged,
                this, &AppController::onEnvironmentUpdated);
        m_fullscreenDetector->start();
    }

    registerHotkeys();
}

AppController::~AppController() = default;

void AppController::attachWindow(QWindow *window)
{
    m_window = window;
    if (m_platformWindow && m_window) {
        m_platformWindow->configureOverlayWindow(m_window, m_settings ? m_settings->edgePlacement() : QStringLiteral("Top"));
        syncPlatformWindow();
        connect(m_window, &QWindow::visibleChanged, this, [this](bool vis) {
            if (vis)
                syncPlatformWindow();
        });
    }
}

void AppController::registerHotkeys()
{
    if (!m_globalShortcuts || !m_settings)
        return;
    m_globalShortcuts->unregisterAll();
    m_globalShortcuts->registerShortcut("toggle", m_settings->hotkeyToggle(), [this]() {
        toggleExpand(true);
    });
    m_globalShortcuts->registerShortcut("passthrough", m_settings->hotkeyPassThrough(), [this]() {
        setMousePassThrough(!m_settings->mousePassThrough());
    });
}

QString AppController::islandState() const
{
    if (m_islandState == QStringLiteral("Hidden"))
        return m_islandState;
    if (m_yieldedByOverlay && m_islandState != QStringLiteral("Expanded"))
        return QStringLiteral("Hidden");
    if (m_fullscreenActive && m_settings && m_settings->hideInFullscreen() && m_islandState != QStringLiteral("Expanded"))
        return QStringLiteral("Hidden");
    return m_islandState;
}

bool AppController::isExpanded() const { return islandState() == QStringLiteral("Expanded"); }
bool AppController::isHidden() const { return islandState() == QStringLiteral("Hidden"); }

QString AppController::effectiveCollapsedStyle() const
{
    if (!m_settings)
        return QStringLiteral("Notch");
    // Only collapse to top-bar Indicator on maximized window when docked at Top edge and explicitly enabled
    if (m_maximizedActive
        && m_settings->indicatorOnMaximized()
        && !m_settings->customPosition()
        && m_settings->edgePlacement() == QStringLiteral("Top")
        && !m_alertActive) {
        return QStringLiteral("Indicator");
    }
    return m_settings->collapsedStyle();
}

QString AppController::activePageId() const { return m_activePageId; }

void AppController::setActivePageId(const QString &pageId)
{
    if (m_activePageId == pageId && !m_settingsOpen)
        return;
    m_activePageId = pageId;
    m_settingsOpen = false;
    m_textInputActive = false;
    emit activePageChanged();
    emit keyboardFocusedChanged();
}

bool AppController::settingsOpen() const { return m_settingsOpen; }

void AppController::setSettingsOpen(bool open)
{
    if (m_settingsOpen == open)
        return;
    m_settingsOpen = open;
    m_textInputActive = false;
    emit activePageChanged();
    emit keyboardFocusedChanged();
}

bool AppController::keyboardFocused() const { return m_keyboardFocused || m_textInputActive; }
bool AppController::textInputActive() const { return m_textInputActive; }

void AppController::setTextInputActive(bool active)
{
    if (m_textInputActive == active)
        return;
    m_textInputActive = active;
    if (active)
        activateWindow();
    emit keyboardFocusedChanged();
}

bool AppController::dialogOpen() const { return m_dialogOpen; }

void AppController::setDialogOpen(bool open)
{
    if (m_dialogOpen == open)
        return;
    m_dialogOpen = open;
    emit dialogOpenChanged();
}

bool AppController::effectivePassThrough() const
{
    if (isExpanded())
        return false;
    if (m_tempPassThrough)
        return true;
    if (m_settings && m_settings->mousePassThrough())
        return true;
    if (m_fullscreenActive && m_settings && m_settings->passThroughOnFullscreen())
        return true;
    return false;
}

bool AppController::tempPassThrough() const { return m_tempPassThrough; }
bool AppController::fullscreenActive() const { return m_fullscreenActive; }
bool AppController::maximizedActive() const { return m_maximizedActive; }
QString AppController::activeAppName() const { return m_activeAppName; }
int AppController::pixelShiftX() const { return m_pixelShiftX; }
int AppController::pixelShiftY() const { return m_pixelShiftY; }
QString AppController::clockTime() const { return m_clockTime; }
QString AppController::clockDate() const { return m_clockDate; }

int AppController::pollMultiplierMs() const
{
    const QString prof = m_settings ? m_settings->resourceProfile() : QStringLiteral("Balanced");
    if (prof == QStringLiteral("Saver"))
        return isExpanded() ? 2000 : 5000;
    if (prof == QStringLiteral("Smooth"))
        return isExpanded() ? 500 : 1000;
    return isExpanded() ? 1000 : 2500;
}

bool AppController::alertActive() const { return m_alertActive; }
QString AppController::alertTitle() const { return m_alertTitle; }
QString AppController::alertBody() const { return m_alertBody; }
QString AppController::alertSeverity() const { return m_alertSeverity; }
QString AppController::alertIcon() const { return m_alertIcon; }
int AppController::alertProgress() const { return m_alertProgress; }
QString AppController::alertActionId() const { return m_alertActionId; }
QString AppController::alertTargetPage() const { return m_alertTargetPage; }
QVariantList AppController::alertButtons() const { return m_alertButtons; }
int AppController::privacyDot() const { return m_privacyDot; }
bool AppController::yieldedByOverlay() const { return m_yieldedByOverlay; }

void AppController::setPrivacyDot(int level)
{
    const int clamped = qBound(0, level, 2);
    if (m_privacyDot == clamped)
        return;
    m_privacyDot = clamped;
    emit privacyDotChanged();
}

void AppController::setYieldedByOverlay(bool yielded)
{
    if (m_yieldedByOverlay == yielded)
        return;
    m_yieldedByOverlay = yielded;
    emit islandStateChanged();
    syncPlatformWindow();
}

void AppController::expand(bool viaShortcut)
{
    m_islandState = QStringLiteral("Expanded");
    m_keyboardFocused = viaShortcut;
    emit islandStateChanged();
    emit keyboardFocusedChanged();
    emit passThroughChanged();
    emit resourceProfileChanged();
    syncPlatformWindow();
    if (viaShortcut && m_window)
        m_window->requestActivate();
}

void AppController::collapse()
{
    if (m_dialogOpen)
        return;
    if (m_islandState == QStringLiteral("Collapsed") && !m_keyboardFocused && !m_textInputActive)
        return;
    m_islandState = QStringLiteral("Collapsed");
    m_keyboardFocused = false;
    m_textInputActive = false;
    m_settingsOpen = false;
    emit islandStateChanged();
    emit keyboardFocusedChanged();
    emit activePageChanged();
    emit passThroughChanged();
    emit resourceProfileChanged();
    syncPlatformWindow();
}

void AppController::toggleExpand(bool viaShortcut)
{
    if (isExpanded())
        collapse();
    else
        expand(viaShortcut);
}

void AppController::toggleHidden()
{
    if (m_islandState == QStringLiteral("Hidden"))
        m_islandState = QStringLiteral("Collapsed");
    else
        m_islandState = QStringLiteral("Hidden");
    emit islandStateChanged();
    emit resourceProfileChanged();
    syncPlatformWindow();
}

void AppController::openPage(const QString &pageId, bool viaShortcut)
{
    m_activePageId = pageId;
    m_settingsOpen = false;
    m_textInputActive = false;
    emit activePageChanged();
    expand(viaShortcut);
}

void AppController::openSettings()
{
    m_settingsOpen = true;
    m_textInputActive = false;
    emit activePageChanged();
    expand(false);
}

void AppController::cycleCollapsedStyle()
{
    if (!m_settings)
        return;
    const QString cur = m_settings->collapsedStyle();
    if (cur == QStringLiteral("Notch"))
        m_settings->setCollapsedStyle(QStringLiteral("Capsule"));
    else if (cur == QStringLiteral("Capsule"))
        m_settings->setCollapsedStyle(QStringLiteral("Indicator"));
    else
        m_settings->setCollapsedStyle(QStringLiteral("Notch"));
}

void AppController::setMousePassThrough(bool enabled)
{
    if (m_settings)
        m_settings->setMousePassThrough(enabled);
    emit passThroughChanged();
    syncPlatformWindow();
}

void AppController::setTempPassThrough(bool held)
{
    if (m_tempPassThrough == held)
        return;
    m_tempPassThrough = held;
    emit passThroughChanged();
    syncPlatformWindow();
}

void AppController::updateInputRegion(int x, int y, int width, int height)
{
    if (!m_platformWindow || !m_window)
        return;
    if (effectivePassThrough() || isHidden()) {
        m_platformWindow->setClickThrough(m_window, true);
        m_platformWindow->setInputRegion(m_window, QRect());
    } else {
        m_platformWindow->setClickThrough(m_window, false);
        m_platformWindow->setInputRegion(m_window, QRect(x, y, width, height));
    }
}

bool AppController::isCursorInside(int x, int y, int width, int height) const
{
    if (!m_window)
        return false;
    const QPoint globalPos = QCursor::pos();
    const QRect globalRect(m_window->position().x() + x,
                           m_window->position().y() + y,
                           width,
                           height);
    return globalRect.adjusted(-8, -8, 8, 8).contains(globalPos);
}

void AppController::showAlert(const QString &title,
                              const QString &body,
                              const QString &severity,
                              int durationMs,
                              const QString &targetPage,
                              const QString &actionId,
                              const QVariantList &buttons,
                              const QString &icon,
                              int progress)
{
    const bool isOsd = (icon == QStringLiteral("volume") || icon == QStringLiteral("brightness")
                        || icon == QStringLiteral("caps") || icon == QStringLiteral("layout")
                        || icon == QStringLiteral("camera") || icon == QStringLiteral("mic"));
    if (m_settings && m_settings->doNotDisturb() && severity != QStringLiteral("critical")
        && severity != QStringLiteral("approval") && !isOsd) {
        return;
    }

    m_alertActive = true;
    m_alertTitle = title;
    m_alertBody = body;
    m_alertSeverity = severity;
    m_alertIcon = icon;
    m_alertProgress = progress;
    m_alertTargetPage = targetPage;
    m_alertActionId = actionId;
    m_alertButtons = buttons;
    emit alertChanged();
    emit effectiveStyleChanged();

    if (durationMs > 0)
        m_alertTimer.start(durationMs);
    else
        m_alertTimer.stop();
}

void AppController::dismissAlert()
{
    if (!m_alertActive)
        return;
    m_alertTimer.stop();
    m_alertActive = false;
    m_alertIcon.clear();
    m_alertProgress = -1;
    m_alertButtons.clear();
    emit alertChanged();
    emit effectiveStyleChanged();
}

void AppController::triggerAlertButton(const QString &buttonKey)
{
    const QString actionId = m_alertActionId;
    dismissAlert();
    emit alertButtonClicked(actionId, buttonKey);
}

void AppController::syncPlatformWindow()
{
    if (!m_platformWindow || !m_window)
        return;
    const QString edge = (m_settings && m_settings->customPosition())
        ? QStringLiteral("Free")
        : (m_settings ? m_settings->edgePlacement() : QStringLiteral("Top"));
    m_platformWindow->setEdgePlacement(m_window, edge);
    m_platformWindow->setKeyboardInteractive(m_window, isExpanded());
    m_platformWindow->setClickThrough(m_window, effectivePassThrough() || isHidden());
}

void AppController::updateClock()
{
    const auto now = QDateTime::currentDateTime();
    const bool fa = m_settings && m_settings->language() == QStringLiteral("fa");
    const bool faNum = fa && (!m_settings || m_settings->persianDigits());
    const bool solar = !m_settings || m_settings->calendarType() != QStringLiteral("gregorian");

    QString t = now.toString(QStringLiteral("HH:mm"));
    if (faNum)
        t = LocalizationManager::toPersianDigits(t);
    const QString d = SolarCalendar::formatClockDate(now.date(), solar, fa, faNum);
    if (t != m_clockTime || d != m_clockDate) {
        m_clockTime = t;
        m_clockDate = d;
        emit clockTicked();
    }
}

void AppController::activateWindow()
{
    if (m_window) {
        if (m_platformWindow)
            m_platformWindow->setKeyboardInteractive(m_window, true);
        m_window->requestActivate();
    }
}

bool AppController::draggingIsland() const { return m_draggingIsland; }
int AppController::liveDragX() const { return m_liveDragX; }
int AppController::liveDragY() const { return m_liveDragY; }

void AppController::beginIslandDrag(int shellX, int shellY)
{
    if (!m_window || !m_settings)
        return;
    QScreen *screen = m_window->screen() ? m_window->screen() : QGuiApplication::primaryScreen();
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1360, 768);

    const QPoint shellScreenPos = m_window->position() + QPoint(shellX, shellY);
    const QPoint cursor = QCursor::pos();
    m_dragGrabOffset = cursor - shellScreenPos;

    m_liveDragX = shellScreenPos.x() - avail.x();
    m_liveDragY = shellScreenPos.y() - avail.y();
    m_draggingIsland = true;

    if (!m_settings->customPosition())
        m_settings->saveCustomPosition(m_liveDragX, m_liveDragY);
    emit islandDragChanged();
}

void AppController::updateIslandDrag(int shellW, int shellH)
{
    if (!m_draggingIsland || !m_window)
        return;
    QScreen *screen = m_window->screen() ? m_window->screen() : QGuiApplication::primaryScreen();
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1360, 768);

    const QPoint cursor = QCursor::pos();
    const int nx = std::clamp(cursor.x() - avail.x() - m_dragGrabOffset.x(), 4, std::max(4, avail.width() - shellW - 4));
    const int ny = std::clamp(cursor.y() - avail.y() - m_dragGrabOffset.y(), 4, std::max(4, avail.height() - shellH - 4));
    if (nx != m_liveDragX || ny != m_liveDragY) {
        m_liveDragX = nx;
        m_liveDragY = ny;
        emit islandDragChanged();
    }
}

void AppController::endIslandDrag()
{
    if (!m_draggingIsland)
        return;
    m_draggingIsland = false;
    if (m_settings)
        m_settings->saveCustomPosition(m_liveDragX, m_liveDragY);
    emit islandDragChanged();
}

void AppController::resetCustomPosition()
{
    m_draggingIsland = false;
    if (m_settings) {
        m_settings->setCustomPosition(false);
        m_settings->setCustomX(-1);
        m_settings->setCustomY(-1);
    }
    syncPlatformWindow();
    emit islandDragChanged();
}

void AppController::stepPixelShift()
{
    if (!m_settings || !m_settings->oledPixelShift() || isExpanded())
        return;
    static constexpr int offsets[4][2] = { {1, 0}, {1, 1}, {0, 1}, {0, 0} };
    m_pixelShiftStep = (m_pixelShiftStep + 1) % 4;
    m_pixelShiftX = offsets[m_pixelShiftStep][0];
    m_pixelShiftY = offsets[m_pixelShiftStep][1];
    emit pixelShiftChanged();
}

void AppController::onEnvironmentUpdated(bool fullscreen, bool maximized, const QString &appName)
{
    const bool changed = (fullscreen != m_fullscreenActive || maximized != m_maximizedActive || appName != m_activeAppName);
    if (!changed)
        return;
    m_fullscreenActive = fullscreen;
    m_maximizedActive = maximized;
    m_activeAppName = appName;
    emit windowEnvironmentChanged();
    emit islandStateChanged();
    emit effectiveStyleChanged();
    emit passThroughChanged();
    syncPlatformWindow();
}

} // namespace Atoll
