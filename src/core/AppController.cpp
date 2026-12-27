#include "AppController.h"
#include "SettingsManager.h"
#include "../platform/IPlatformWindow.h"
#include "../platform/IFullscreenDetector.h"
#include "../platform/IGlobalShortcuts.h"

#include <QCursor>
#include <QDateTime>
#include <QGuiApplication>
#include <QRect>
#include <QScreen>
#include <QWindow>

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
            if (key == "hotkeyToggle" || key == "hotkeyPassThrough")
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
    if (m_islandState == "Hidden")
        return m_islandState;
    if (m_fullscreenActive && m_settings && m_settings->hideInFullscreen() && m_islandState != "Expanded")
        return QStringLiteral("Hidden");
    return m_islandState;
}

bool AppController::isExpanded() const { return islandState() == QStringLiteral("Expanded"); }
bool AppController::isHidden() const { return islandState() == QStringLiteral("Hidden"); }

QString AppController::effectiveCollapsedStyle() const
{
    if (!m_settings)
        return QStringLiteral("Notch");
    if (m_maximizedActive && m_settings->indicatorOnMaximized() && !m_alertActive)
        return QStringLiteral("Indicator");
    return m_settings->collapsedStyle();
}

QString AppController::activePageId() const { return m_activePageId; }

void AppController::setActivePageId(const QString &pageId)
{
    if (m_activePageId == pageId && !m_settingsOpen)
        return;
    m_activePageId = pageId;
    m_settingsOpen = false;
    emit activePageChanged();
}

bool AppController::settingsOpen() const { return m_settingsOpen; }

void AppController::setSettingsOpen(bool open)
{
    if (m_settingsOpen == open)
        return;
    m_settingsOpen = open;
    emit activePageChanged();
}

bool AppController::keyboardFocused() const { return m_keyboardFocused; }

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
    if (prof == "Saver")
        return isExpanded() ? 2000 : 5000;
    if (prof == "Smooth")
        return isExpanded() ? 500 : 1000;
    return isExpanded() ? 1000 : 2500;
}

bool AppController::alertActive() const { return m_alertActive; }
QString AppController::alertTitle() const { return m_alertTitle; }
QString AppController::alertBody() const { return m_alertBody; }
QString AppController::alertSeverity() const { return m_alertSeverity; }
QString AppController::alertActionId() const { return m_alertActionId; }
QString AppController::alertTargetPage() const { return m_alertTargetPage; }
QVariantList AppController::alertButtons() const { return m_alertButtons; }

void AppController::expand(bool viaShortcut)
{
    m_islandState = QStringLiteral("Expanded");
    m_keyboardFocused = viaShortcut;
    emit islandStateChanged();
    emit keyboardFocusedChanged();
    emit passThroughChanged();
    emit resourceProfileChanged();
    syncPlatformWindow();
    if (viaShortcut && m_window) {
        m_window->requestActivate();
    }
}

void AppController::collapse()
{
    if (m_islandState == QStringLiteral("Collapsed") && !m_keyboardFocused)
        return;
    m_islandState = QStringLiteral("Collapsed");
    m_keyboardFocused = false;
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
    emit activePageChanged();
    expand(viaShortcut);
}

void AppController::openSettings()
{
    m_settingsOpen = true;
    emit activePageChanged();
    expand(false);
}

void AppController::cycleCollapsedStyle()
{
    if (!m_settings)
        return;
    const QString cur = m_settings->collapsedStyle();
    if (cur == "Notch")
        m_settings->setCollapsedStyle("Capsule");
    else if (cur == "Capsule")
        m_settings->setCollapsedStyle("Indicator");
    else
        m_settings->setCollapsedStyle("Notch");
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
    return globalRect.adjusted(-6, -6, 6, 6).contains(globalPos);
}

void AppController::showAlert(const QString &title,
                              const QString &body,
                              const QString &severity,
                              int durationMs,
                              const QString &targetPage,
                              const QString &actionId,
                              const QVariantList &buttons)
{
    m_alertActive = true;
    m_alertTitle = title;
    m_alertBody = body;
    m_alertSeverity = severity;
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
    const QString t = now.toString(QStringLiteral("HH:mm"));
    const QString d = now.toString(QStringLiteral("ddd, MMM d"));
    if (t != m_clockTime || d != m_clockDate) {
        m_clockTime = t;
        m_clockDate = d;
        emit clockTicked();
    }
}

void AppController::activateWindow()
{
    if (m_window)
        m_window->requestActivate();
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

    if (!m_settings->customPosition()) {
        m_settings->saveCustomPosition(m_liveDragX, m_liveDragY);
    }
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
