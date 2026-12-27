#include "WinGlobalShortcuts.h"

#include <QCoreApplication>
#include <QKeySequence>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace Atoll {

WinGlobalShortcuts::WinGlobalShortcuts(QObject *parent)
    : IGlobalShortcuts(parent)
{
    if (qApp)
        qApp->installNativeEventFilter(this);
}

WinGlobalShortcuts::~WinGlobalShortcuts()
{
    unregisterAll();
    if (qApp)
        qApp->removeNativeEventFilter(this);
}

QString WinGlobalShortcuts::backendName() const
{
    return QStringLiteral("Win32 RegisterHotKey");
}

bool WinGlobalShortcuts::registerShortcut(const QString &id,
                                          const QString &sequence,
                                          std::function<void()> callback)
{
    Q_UNUSED(id)
#ifdef Q_OS_WIN
    const QKeySequence ks(sequence);
    if (ks.isEmpty() || !callback)
        return false;
    const QKeyCombination comb = ks[0];
    UINT mods = 0;
    if (comb.keyboardModifiers() & Qt::AltModifier) mods |= MOD_ALT;
    if (comb.keyboardModifiers() & Qt::ControlModifier) mods |= MOD_CONTROL;
    if (comb.keyboardModifiers() & Qt::ShiftModifier) mods |= MOD_SHIFT;
    if (comb.keyboardModifiers() & Qt::MetaModifier) mods |= MOD_WIN;

    UINT vk = 0;
    const Qt::Key key = comb.key();
    if (key == Qt::Key_Space) vk = VK_SPACE;
    else if (key >= Qt::Key_A && key <= Qt::Key_Z) vk = static_cast<UINT>('A' + (key - Qt::Key_A));
    else if (key >= Qt::Key_0 && key <= Qt::Key_9) vk = static_cast<UINT>('0' + (key - Qt::Key_0));
    else if (key >= Qt::Key_F1 && key <= Qt::Key_F12) vk = static_cast<UINT>(VK_F1 + (key - Qt::Key_F1));
    if (!vk) return false;

    const int hotId = m_nextAtomId++;
    if (!RegisterHotKey(nullptr, hotId, mods, vk))
        return false;
    m_callbacks.insert(hotId, std::move(callback));
    return true;
#else
    Q_UNUSED(sequence)
    Q_UNUSED(callback)
    return false;
#endif
}

void WinGlobalShortcuts::unregisterAll()
{
#ifdef Q_OS_WIN
    for (auto it = m_callbacks.constBegin(); it != m_callbacks.constEnd(); ++it)
        UnregisterHotKey(nullptr, it.key());
#endif
    m_callbacks.clear();
}

bool WinGlobalShortcuts::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(result)
#ifdef Q_OS_WIN
    if ((eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") && message) {
        auto *msg = static_cast<MSG *>(message);
        if (msg->message == WM_HOTKEY) {
            const int id = static_cast<int>(msg->wParam);
            if (auto it = m_callbacks.constFind(id); it != m_callbacks.constEnd() && it.value()) {
                it.value()();
                return true;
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
