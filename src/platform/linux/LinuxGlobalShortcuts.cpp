#include "LinuxGlobalShortcuts.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QKeySequence>

#ifdef ATOLL_HAS_X11
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <xcb/xcb.h>
#endif

namespace Atoll {

LinuxGlobalShortcuts::LinuxGlobalShortcuts(QObject *parent)
    : IGlobalShortcuts(parent)
{
    if (qApp) {
        qApp->installNativeEventFilter(this);
        m_filterInstalled = true;
    }
}

LinuxGlobalShortcuts::~LinuxGlobalShortcuts()
{
    unregisterAll();
    if (m_filterInstalled && qApp)
        qApp->removeNativeEventFilter(this);
}

QString LinuxGlobalShortcuts::backendName() const
{
#ifdef ATOLL_HAS_X11
    if (QGuiApplication::platformName().contains(QStringLiteral("xcb"), Qt::CaseInsensitive))
        return QStringLiteral("X11 XGrabKey");
#endif
    return QStringLiteral("Wayland (Compositor/In-App Shortcuts)");
}

bool LinuxGlobalShortcuts::registerShortcut(const QString &id,
                                            const QString &sequence,
                                            std::function<void()> callback)
{
    if (sequence.trimmed().isEmpty() || !callback)
        return false;

#ifdef ATOLL_HAS_X11
    if (QGuiApplication::platformName().contains(QStringLiteral("xcb"), Qt::CaseInsensitive)) {
        auto *x11App = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
        if (!x11App || !x11App->display())
            return false;
        Display *dpy = x11App->display();

        const QKeySequence ks(sequence);
        if (ks.isEmpty())
            return false;
        const QKeyCombination comb = ks[0];
        const Qt::KeyboardModifiers mods = comb.keyboardModifiers();
        const Qt::Key key = comb.key();

        unsigned int xmods = 0;
        if (mods & Qt::ShiftModifier) xmods |= ShiftMask;
        if (mods & Qt::ControlModifier) xmods |= ControlMask;
        if (mods & Qt::AltModifier) xmods |= Mod1Mask;
        if (mods & Qt::MetaModifier) xmods |= Mod4Mask;

        KeySym keysym = NoSymbol;
        if (key == Qt::Key_Space) keysym = XK_space;
        else if (key >= Qt::Key_A && key <= Qt::Key_Z) keysym = XK_a + (key - Qt::Key_A);
        else if (key >= Qt::Key_0 && key <= Qt::Key_9) keysym = XK_0 + (key - Qt::Key_0);
        else if (key >= Qt::Key_F1 && key <= Qt::Key_F12) keysym = XK_F1 + (key - Qt::Key_F1);
        else keysym = XStringToKeysym(QKeySequence(key).toString().toLatin1().constData());

        if (keysym == NoSymbol)
            return false;
        const KeyCode code = XKeysymToKeycode(dpy, keysym);
        if (!code)
            return false;

        Window root = DefaultRootWindow(dpy);
        // Grab with common LockMask / NumLock combinations
        static constexpr unsigned int extraMasks[] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
        for (unsigned int em : extraMasks)
            XGrabKey(dpy, code, xmods | em, root, True, GrabModeAsync, GrabModeAsync);
        XFlush(dpy);

        m_entries.push_back({ id, static_cast<unsigned int>(code), xmods, std::move(callback) });
        return true;
    }
#else
    Q_UNUSED(id)
#endif
    return false;
}

void LinuxGlobalShortcuts::unregisterAll()
{
#ifdef ATOLL_HAS_X11
    if (QGuiApplication::platformName().contains(QStringLiteral("xcb"), Qt::CaseInsensitive)) {
        if (auto *x11App = qGuiApp->nativeInterface<QNativeInterface::QX11Application>()) {
            if (Display *dpy = x11App->display()) {
                Window root = DefaultRootWindow(dpy);
                static constexpr unsigned int extraMasks[] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
                for (const auto &entry : m_entries) {
                    for (unsigned int em : extraMasks)
                        XUngrabKey(dpy, static_cast<int>(entry.keycode), entry.modifiers | em, root);
                }
                XFlush(dpy);
            }
        }
    }
#endif
    m_entries.clear();
}

bool LinuxGlobalShortcuts::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(result)
#ifdef ATOLL_HAS_X11
    if (eventType == "xcb_generic_event_t" && message) {
        auto *ev = static_cast<xcb_generic_event_t *>(message);
        if ((ev->response_type & ~0x80) == XCB_KEY_PRESS) {
            auto *kp = reinterpret_cast<xcb_key_press_event_t *>(ev);
            const unsigned int cleanMods = kp->state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
            for (const auto &entry : m_entries) {
                if (entry.keycode == kp->detail && entry.modifiers == cleanMods) {
                    if (entry.callback)
                        entry.callback();
                    return true;
                }
            }
        }
    }
#else
    Q_UNUSED(eventType)
    Q_UNUSED(message)
#endif
    return false;
}

} // namespace Atoll
