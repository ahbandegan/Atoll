#include "WinPlatformWindow.h"

#include <QGuiApplication>
#include <QRegion>
#include <QScreen>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace Atoll {

QString WinPlatformWindow::platformBackendName() const
{
    return QStringLiteral("Win32 Layered Overlay");
}

void WinPlatformWindow::configureOverlayWindow(QWindow *window, const QString &edgePlacement)
{
    if (!window)
        return;

    window->setFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);

#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd) {
        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        exStyle |= WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE;
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
#endif
    setEdgePlacement(window, edgePlacement);
}

void WinPlatformWindow::setEdgePlacement(QWindow *window, const QString &edgePlacement)
{
    if (!window)
        return;
    QScreen *screen = window->screen() ? window->screen() : QGuiApplication::primaryScreen();
    if (!screen)
        return;
    const QRect geom = screen->geometry();
    const QRect avail = screen->availableGeometry();
    const int w = window->width();
    const int h = window->height();

    int x = avail.x() + (avail.width() - w) / 2;
    int y = avail.y();
    if (edgePlacement == QStringLiteral("Free")) {
        x = avail.x();
        y = avail.y();
    } else if (edgePlacement == QStringLiteral("Bottom")) {
        y = avail.y() + avail.height() - h;
    } else if (edgePlacement == QStringLiteral("Taskbar")) {
        x = geom.x() + (geom.width() - w) / 2;
        y = geom.y() + geom.height() - h;
    } else if (edgePlacement == QStringLiteral("Left")) {
        x = avail.x();
        y = avail.y() + (avail.height() - h) / 2;
    } else if (edgePlacement == QStringLiteral("Right")) {
        x = avail.x() + avail.width() - w;
        y = avail.y() + (avail.height() - h) / 2;
    }
    window->setPosition(x, y);
}

void WinPlatformWindow::setClickThrough(QWindow *window, bool enabled)
{
    if (!window)
        return;
    window->setFlag(Qt::WindowTransparentForInput, enabled);
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd) {
        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (enabled)
            exStyle |= WS_EX_TRANSPARENT;
        else
            exStyle &= ~WS_EX_TRANSPARENT;
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
    }
#endif
}

void WinPlatformWindow::setInputRegion(QWindow *window, const QRect &rect)
{
    if (!window)
        return;
    window->setMask(rect.isValid() ? QRegion(rect) : QRegion());
}

void WinPlatformWindow::setKeyboardInteractive(QWindow *window, bool interactive)
{
    if (!window)
        return;
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd) {
        LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (interactive)
            exStyle &= ~WS_EX_NOACTIVATE;
        else
            exStyle |= WS_EX_NOACTIVATE;
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
    }
#endif
    window->setFlag(Qt::WindowDoesNotAcceptFocus, !interactive);
}

} // namespace Atoll
