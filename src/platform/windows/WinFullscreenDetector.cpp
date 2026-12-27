#include "WinFullscreenDetector.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#endif

namespace Atoll {

WinFullscreenDetector::WinFullscreenDetector(QObject *parent)
    : IFullscreenDetector(parent)
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &WinFullscreenDetector::poll);
}

void WinFullscreenDetector::start()
{
    poll();
    m_timer.start();
}

void WinFullscreenDetector::stop()
{
    m_timer.stop();
}

void WinFullscreenDetector::poll()
{
    bool fullscreen = false;
    bool maximized = false;
    QString appName;

#ifdef Q_OS_WIN
    HWND fg = GetForegroundWindow();
    if (fg && fg != GetDesktopWindow() && fg != GetShellWindow()) {
        RECT winRect{};
        if (GetWindowRect(fg, &winRect)) {
            HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{ sizeof(MONITORINFO) };
            if (mon && GetMonitorInfoW(mon, &mi)) {
                const bool coversMonitor =
                    winRect.left <= mi.rcMonitor.left &&
                    winRect.top <= mi.rcMonitor.top &&
                    winRect.right >= mi.rcMonitor.right &&
                    winRect.bottom >= mi.rcMonitor.bottom;
                if (coversMonitor)
                    fullscreen = true;
                else if (IsZoomed(fg))
                    maximized = true;
            }
        }
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        if (pid) {
            HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (proc) {
                wchar_t buf[MAX_PATH] = {};
                DWORD len = MAX_PATH;
                if (QueryFullProcessImageNameW(proc, 0, buf, &len)) {
                    const QString path = QString::fromWCharArray(buf);
                    appName = path.section('\\', -1);
                }
                CloseHandle(proc);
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
