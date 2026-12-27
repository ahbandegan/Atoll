#include "LinuxPlatformWindow.h"

#include <QGuiApplication>
#include <QRegion>
#include <QScreen>
#include <QWindow>

#ifdef ATOLL_HAS_LAYERSHELLQT
#include <LayerShellQt/Window>
#endif

#ifdef ATOLL_HAS_X11
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#ifdef ATOLL_HAS_XFIXES
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shapeconst.h>
#endif
#endif

namespace Atoll {

LinuxPlatformWindow::LinuxPlatformWindow() = default;

bool LinuxPlatformWindow::isWayland() const
{
    return QGuiApplication::platformName().contains(QStringLiteral("wayland"), Qt::CaseInsensitive);
}

bool LinuxPlatformWindow::isX11() const
{
    return QGuiApplication::platformName().contains(QStringLiteral("xcb"), Qt::CaseInsensitive);
}

QString LinuxPlatformWindow::platformBackendName() const
{
#ifdef ATOLL_HAS_LAYERSHELLQT
    if (isWayland())
        return QStringLiteral("Wayland (LayerShellQt)");
#endif
    if (isWayland())
        return QStringLiteral("Wayland (Qt Fallback)");
    if (isX11())
        return QStringLiteral("X11 (XCB/XFixes)");
    return QGuiApplication::platformName();
}

void LinuxPlatformWindow::configureOverlayWindow(QWindow *window, const QString &edgePlacement)
{
    if (!window)
        return;

    // Set window flags ONCE before show() — changing Qt flags at runtime on X11 unmaps/hides the window!
    window->setFlags(Qt::FramelessWindowHint
                     | Qt::WindowStaysOnTopHint
                     | Qt::Tool);

    if (isWayland()) {
        applyWaylandLayerShell(window, edgePlacement);
    } else if (isX11()) {
        applyX11WindowHints(window);
    }
    setEdgePlacement(window, edgePlacement);
}

void LinuxPlatformWindow::applyWaylandLayerShell(QWindow *window, const QString &edgePlacement)
{
#ifdef ATOLL_HAS_LAYERSHELLQT
    if (auto *ls = LayerShellQt::Window::get(window)) {
        ls->setScope(QStringLiteral("atoll-hud"));
        ls->setLayer(LayerShellQt::Window::LayerOverlay);
        ls->setExclusiveZone(0);
        ls->setActivateOnShow(false);
        ls->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);

        LayerShellQt::Window::Anchors anchors = LayerShellQt::Window::AnchorTop;
        if (edgePlacement == QStringLiteral("Bottom") || edgePlacement == QStringLiteral("Taskbar"))
            anchors = LayerShellQt::Window::AnchorBottom;
        else if (edgePlacement == QStringLiteral("Left"))
            anchors = LayerShellQt::Window::AnchorLeft;
        else if (edgePlacement == QStringLiteral("Right"))
            anchors = LayerShellQt::Window::AnchorRight;
        ls->setAnchors(anchors);
        ls->setMargins(QMargins(0, 0, 0, 0));
    }
#else
    Q_UNUSED(window)
    Q_UNUSED(edgePlacement)
#endif
}

void LinuxPlatformWindow::applyX11WindowHints(QWindow *window)
{
#ifdef ATOLL_HAS_X11
    auto *x11App = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11App)
        return;
    Display *dpy = x11App->display();
    if (!dpy)
        return;
    const Window win = static_cast<Window>(window->winId());
    if (!win)
        return;

    Atom wmState = XInternAtom(dpy, "_NET_WM_STATE", False);
    Atom stateAbove = XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False);
    Atom stateSticky = XInternAtom(dpy, "_NET_WM_STATE_STICKY", False);
    Atom stateSkipTaskbar = XInternAtom(dpy, "_NET_WM_STATE_SKIP_TASKBAR", False);
    Atom stateSkipPager = XInternAtom(dpy, "_NET_WM_STATE_SKIP_PAGER", False);
    Atom states[] = { stateAbove, stateSticky, stateSkipTaskbar, stateSkipPager };
    XChangeProperty(dpy, win, wmState, XA_ATOM, 32, PropModeReplace,
                    reinterpret_cast<unsigned char *>(states), 4);
    XFlush(dpy);
#else
    Q_UNUSED(window)
#endif
}

void LinuxPlatformWindow::setEdgePlacement(QWindow *window, const QString &edgePlacement)
{
    if (!window)
        return;

    if (isWayland()) {
        applyWaylandLayerShell(window, edgePlacement);
        return;
    }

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
        x = avail.x() + (avail.width() - w) / 2;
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

void LinuxPlatformWindow::setClickThrough(QWindow *window, bool enabled)
{
    if (m_clickThrough == enabled && window)
        return;
    m_clickThrough = enabled;
    if (!window)
        return;

    if (isX11()) {
        // On X11, NEVER call setFlag() or setMask() on a live window (setFlag hides it; setMask clips visual alpha!).
        // XFixes ShapeInput sets click-through cleanly without affecting visuals or visibility.
        applyX11InputRegion(window, m_lastInputRect, enabled);
    } else if (isWayland()) {
        if (enabled)
            window->setMask(QRegion());
        else if (m_lastInputRect.isValid())
            window->setMask(QRegion(m_lastInputRect));
    }
}

void LinuxPlatformWindow::setInputRegion(QWindow *window, const QRect &rect)
{
    if (m_lastInputRect == rect)
        return;
    m_lastInputRect = rect;
    if (!window)
        return;

    if (isX11()) {
        applyX11InputRegion(window, rect, m_clickThrough);
    } else if (isWayland()) {
        if (m_clickThrough || !rect.isValid())
            window->setMask(QRegion());
        else
            window->setMask(QRegion(rect));
    }
}

void LinuxPlatformWindow::applyX11InputRegion(QWindow *window, const QRect &rect, bool clickThrough)
{
#if defined(ATOLL_HAS_X11) && defined(ATOLL_HAS_XFIXES)
    auto *x11App = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11App)
        return;
    Display *dpy = x11App->display();
    if (!dpy)
        return;
    const Window win = static_cast<Window>(window->winId());
    if (!win)
        return;

    XserverRegion region;
    if (clickThrough || !rect.isValid()) {
        region = XFixesCreateRegion(dpy, nullptr, 0);
    } else {
        const qreal dpr = window->devicePixelRatio();
        XRectangle xrect;
        xrect.x = static_cast<short>(rect.x() * dpr);
        xrect.y = static_cast<short>(rect.y() * dpr);
        xrect.width = static_cast<unsigned short>(rect.width() * dpr);
        xrect.height = static_cast<unsigned short>(rect.height() * dpr);
        region = XFixesCreateRegion(dpy, &xrect, 1);
    }
    XFixesSetWindowShapeRegion(dpy, win, ShapeInput, 0, 0, region);
    XFixesDestroyRegion(dpy, region);
    XFlush(dpy);
#else
    Q_UNUSED(window)
    Q_UNUSED(rect)
    Q_UNUSED(clickThrough)
#endif
}

void LinuxPlatformWindow::setKeyboardInteractive(QWindow *window, bool interactive)
{
    if (!window)
        return;
#ifdef ATOLL_HAS_LAYERSHELLQT
    if (isWayland()) {
        if (auto *ls = LayerShellQt::Window::get(window)) {
            ls->setKeyboardInteractivity(interactive
                ? LayerShellQt::Window::KeyboardInteractivityOnDemand
                : LayerShellQt::Window::KeyboardInteractivityNone);
        }
        return;
    }
#endif
    // On X11, do NOT toggle Qt::WindowDoesNotAcceptFocus via setFlag() after show() because Qt unmaps the X11 window.
    Q_UNUSED(interactive)
}

} // namespace Atoll
