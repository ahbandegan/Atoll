#include "WinSystemStatsProvider.h"

#include <QStorageInfo>
#include <algorithm>
#include <string>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <psapi.h>
#endif

namespace Atoll {

WinSystemStatsProvider::WinSystemStatsProvider()
{
    m_elapsed.start();
}

SystemSnapshot WinSystemStatsProvider::sample(bool includeProcesses,
                                              bool includeTemperatures,
                                              bool includeDrives)
{
    Q_UNUSED(includeProcesses)
    Q_UNUSED(includeTemperatures)
    SystemSnapshot snap;
    const double dtSec = std::max(0.1, m_elapsed.restart() / 1000.0);

#ifdef Q_OS_WIN
    // CPU
    FILETIME idleFt{}, kernelFt{}, userFt{};
    if (GetSystemTimes(&idleFt, &kernelFt, &userFt)) {
        auto toU64 = [](FILETIME ft) -> quint64 {
            return (static_cast<quint64>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
        };
        const quint64 idle = toU64(idleFt), kernel = toU64(kernelFt), user = toU64(userFt);
        if (m_prevKernel > 0) {
            const quint64 dTotal = (kernel - m_prevKernel) + (user - m_prevUser);
            const quint64 dIdle = idle - m_prevIdle;
            if (dTotal > 0)
                snap.cpuTotalPercent = std::clamp(static_cast<double>(dTotal - dIdle) / dTotal * 100.0, 0.0, 100.0);
        }
        m_prevIdle = idle; m_prevKernel = kernel; m_prevUser = user;
    }

    // Memory
    MEMORYSTATUSEX mem{ sizeof(MEMORYSTATUSEX) };
    if (GlobalMemoryStatusEx(&mem)) {
        snap.memTotalGB = static_cast<double>(mem.ullTotalPhys) / (1024.0 * 1024.0 * 1024.0);
        snap.memUsedGB = static_cast<double>(mem.ullTotalPhys - mem.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0);
        snap.memPercent = static_cast<double>(mem.dwMemoryLoad);
    }

    // Network via IPHelper
    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) == NO_ERROR && table) {
        quint64 rx = 0, tx = 0;
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const auto &row = table->Table[i];
            if (row.Type == IF_TYPE_SOFTWARE_LOOPBACK || row.OperStatus != IfOperStatusUp)
                continue;
            rx += row.InOctets;
            tx += row.OutOctets;
        }
        FreeMibTable(table);
        if (m_hasPrevNet && rx >= m_prevRx && tx >= m_prevTx) {
            snap.netDownKBps = static_cast<double>(rx - m_prevRx) / 1024.0 / dtSec;
            snap.netUpKBps = static_cast<double>(tx - m_prevTx) / 1024.0 / dtSec;
        }
        snap.netDownTotalGB = static_cast<double>(rx) / (1024.0 * 1024.0 * 1024.0);
        snap.netUpTotalGB = static_cast<double>(tx) / (1024.0 * 1024.0 * 1024.0);
        m_prevRx = rx; m_prevTx = tx; m_hasPrevNet = true;
    }

    // Battery
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps) && sps.BatteryFlag != 128 && sps.BatteryLifePercent <= 100) {
        snap.hasBattery = true;
        snap.batteryPercent = sps.BatteryLifePercent;
        snap.batteryPluggedIn = (sps.ACLineStatus == 1);
        snap.batteryCharging = (sps.BatteryFlag & 8) != 0;
        if (sps.BatteryLifeTime != 0xFFFFFFFF) {
            int mins = static_cast<int>(sps.BatteryLifeTime / 60);
            snap.batteryTimeText = QStringLiteral("%1h %2m left").arg(mins / 60).arg(mins % 60);
        }
    }
#else
    Q_UNUSED(dtSec)
#endif

    if (includeDrives) {
        for (const auto &vol : QStorageInfo::mountedVolumes()) {
            if (!vol.isValid() || !vol.isReady() || vol.bytesTotal() <= 0)
                continue;
            DriveStat d;
            d.mountPoint = vol.rootPath();
            d.name = vol.rootPath();
            d.totalGB = static_cast<double>(vol.bytesTotal()) / (1024.0 * 1024.0 * 1024.0);
            d.usedGB = static_cast<double>(vol.bytesTotal() - vol.bytesAvailable()) / (1024.0 * 1024.0 * 1024.0);
            d.usedPercent = d.totalGB > 0 ? (d.usedGB / d.totalGB * 100.0) : 0.0;
            snap.drives.append(d);
        }
    }

    if (includeProcesses)
        snap.openWindows = listOpenWindows();

    return snap;
}

QVector<OpenWindowInfo> WinSystemStatsProvider::listOpenWindows()
{
    QVector<OpenWindowInfo> result;
#ifdef Q_OS_WIN
    struct Ctx {
        QVector<OpenWindowInfo> *out;
        HWND active;
        DWORD selfPid;
    } ctx{ &result, GetForegroundWindow(), GetCurrentProcessId() };

    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        auto *c = reinterpret_cast<Ctx *>(lParam);
        if (!IsWindowVisible(hwnd)) return TRUE;
        const int len = GetWindowTextLengthW(hwnd);
        if (len <= 0) return TRUE;
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == c->selfPid) return TRUE;
        std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
        GetWindowTextW(hwnd, buf.data(), len + 1);
        OpenWindowInfo info;
        info.windowId = reinterpret_cast<quint64>(hwnd);
        info.pid = static_cast<int>(pid);
        info.title = QString::fromWCharArray(buf.c_str()).trimmed();
        info.appName = info.title;
        info.active = (hwnd == c->active);
        info.minimized = IsIconic(hwnd) != 0;
        if (!info.title.isEmpty())
            c->out->append(info);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
#endif
    return result;
}

bool WinSystemStatsProvider::focusWindow(quint64 windowId)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(windowId);
    if (!IsWindow(hwnd)) return false;
    if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
    return SetForegroundWindow(hwnd) != 0;
#else
    Q_UNUSED(windowId)
    return false;
#endif
}

bool WinSystemStatsProvider::closeWindow(quint64 windowId)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(windowId);
    if (!IsWindow(hwnd)) return false;
    return PostMessageW(hwnd, WM_CLOSE, 0, 0) != 0;
#else
    Q_UNUSED(windowId)
    return false;
#endif
}

bool WinSystemStatsProvider::killProcess(int pid, bool force)
{
    Q_UNUSED(force)
#ifdef Q_OS_WIN
    if (pid <= 4 || static_cast<DWORD>(pid) == GetCurrentProcessId()) return false;
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
    if (!h) return false;
    const bool ok = TerminateProcess(h, 1) != 0;
    CloseHandle(h);
    return ok;
#else
    Q_UNUSED(pid)
    return false;
#endif
}

bool WinSystemStatsProvider::killProcessByName(const QString &name, bool force)
{
    Q_UNUSED(name)
    Q_UNUSED(force)
    return false;
}

} // namespace Atoll
