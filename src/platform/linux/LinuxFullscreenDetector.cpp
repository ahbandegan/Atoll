#include "LinuxFullscreenDetector.h"

#include <QGuiApplication>

#ifdef ATOLL_HAS_X11
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#endif

namespace Atoll {

LinuxFullscreenDetector::LinuxFullscreenDetector(QObject *parent)
    : IFullscreenDetector(parent)
{
    m_timer.setInterval(1200);
    connect(&m_timer, &QTimer::timeout, this, &LinuxFullscreenDetector::pollActiveWindow);
}

void LinuxFullscreenDetector::start()
{
    pollActiveWindow();
    m_timer.start();
}

void LinuxFullscreenDetector::stop()
{
    m_timer.stop();
}

void LinuxFullscreenDetector::pollActiveWindow()
{
    bool fullscreen = false;
    bool maximized = false;
    QString appName;

#ifdef ATOLL_HAS_X11
    if (QGuiApplication::platformName().contains(QStringLiteral("xcb"), Qt::CaseInsensitive)) {
        if (auto *x11App = qGuiApp->nativeInterface<QNativeInterface::QX11Application>()) {
            Display *dpy = x11App->display();
            if (dpy) {
                Window root = DefaultRootWindow(dpy);
                Atom activeAtom = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", True);
                Atom actualType = None;
                int actualFormat = 0;
                unsigned long nitems = 0, bytesAfter = 0;
                unsigned char *prop = nullptr;

                if (activeAtom != None &&
                    XGetWindowProperty(dpy, root, activeAtom, 0, 1, False, XA_WINDOW,
                                       &actualType, &actualFormat, &nitems, &bytesAfter, &prop) == Success &&
                    prop && nitems > 0) {
                    Window activeWin = *reinterpret_cast<Window *>(prop);
                    XFree(prop);
                    prop = nullptr;

                    if (activeWin != None) {
                        Atom stateAtom = XInternAtom(dpy, "_NET_WM_STATE", True);
                        Atom fsAtom = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", True);
                        Atom maxHAtom = XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ", True);
                        Atom maxVAtom = XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT", True);

                        if (stateAtom != None &&
                            XGetWindowProperty(dpy, activeWin, stateAtom, 0, 32, False, XA_ATOM,
                                               &actualType, &actualFormat, &nitems, &bytesAfter, &prop) == Success &&
                            prop) {
                            auto *atoms = reinterpret_cast<Atom *>(prop);
                            bool hasH = false, hasV = false;
                            for (unsigned long i = 0; i < nitems; ++i) {
                                if (atoms[i] == fsAtom) fullscreen = true;
                                if (atoms[i] == maxHAtom) hasH = true;
                                if (atoms[i] == maxVAtom) hasV = true;
                            }
                            maximized = (hasH && hasV) && !fullscreen;
                            XFree(prop);
                        }

                        XClassHint hint{};
                        if (XGetClassHint(dpy, activeWin, &hint)) {
                            if (hint.res_class) {
                                appName = QString::fromUtf8(hint.res_class);
                                XFree(hint.res_class);
                            }
                            if (hint.res_name) {
                                if (appName.isEmpty())
                                    appName = QString::fromUtf8(hint.res_name);
                                XFree(hint.res_name);
                            }
                        }
                    }
                } else if (prop) {
                    XFree(prop);
                }
            }
        }
    }
#endif

    if (fullscreen != m_lastFullscreen || maximized != m_lastMaximized || appName != m_lastApp) {
        m_lastFullscreen = fullscreen;
        m_lastMaximized = maximized;
        m_lastApp = appName;
        emit stateChanged(fullscreen, maximized, appName);
    }
}

} // namespace Atoll
