#include "LinuxSystemStatsProvider.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStorageInfo>
#include <QTextStream>
#include <algorithm>
#include <csignal>
#include <cstring>
#include <unistd.h>

#ifdef ATOLL_HAS_X11
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#endif

namespace Atoll {

LinuxSystemStatsProvider::LinuxSystemStatsProvider()
{
    m_elapsed.start();
}

static QString readTrimmedFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(f.readAll()).trimmed();
}

SystemSnapshot LinuxSystemStatsProvider::sample(bool includeProcesses,
                                                bool includeTemperatures,
                                                bool includeDrives)
{
    SystemSnapshot snap;
    const double dtSec = m_hasPrev ? std::max(0.1, m_elapsed.restart() / 1000.0) : 1.0;
    if (!m_hasPrev) {
        m_elapsed.restart();
        m_hasPrev = true;
    }

    readCpu(snap);
    readMemory(snap);
    readNetwork(snap, dtSec);
    readGpus(snap, includeTemperatures);
    readPowerAndBattery(snap);
    if (includeTemperatures)
        readTemperatures(snap);
    if (includeDrives)
        readDrives(snap, dtSec, includeTemperatures);
    if (includeProcesses) {
        readProcesses(snap, dtSec);
        snap.openWindows = listOpenWindows();
    }

    return snap;
}

void LinuxSystemStatsProvider::readCpu(SystemSnapshot &snap)
{
    QFile f(QStringLiteral("/proc/stat"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    QVector<CpuTicks> cores;
    CpuTicks total{};
    bool gotTotal = false;

    const QList<QByteArray> lines = f.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (!line.startsWith("cpu"))
            break;
        const auto parts = line.simplified().split(' ');
        if (parts.size() < 5)
            continue;

        quint64 user = parts[1].toULongLong();
        quint64 nice = parts[2].toULongLong();
        quint64 sys = parts[3].toULongLong();
        quint64 idle = parts[4].toULongLong();
        quint64 iowait = parts.size() > 5 ? parts[5].toULongLong() : 0;
        quint64 irq = parts.size() > 6 ? parts[6].toULongLong() : 0;
        quint64 softirq = parts.size() > 7 ? parts[7].toULongLong() : 0;
        quint64 steal = parts.size() > 8 ? parts[8].toULongLong() : 0;

        CpuTicks t;
        t.idle = idle + iowait;
        t.total = user + nice + sys + idle + iowait + irq + softirq + steal;

        if (parts[0] == "cpu") {
            total = t;
            gotTotal = true;
        } else {
            cores.append(t);
        }
    }

    if (gotTotal && m_prevTotalCpu.total > 0 && total.total > m_prevTotalCpu.total) {
        const double dTotal = static_cast<double>(total.total - m_prevTotalCpu.total);
        const double dIdle = static_cast<double>(total.idle - m_prevTotalCpu.idle);
        snap.cpuTotalPercent = std::clamp((dTotal - dIdle) / dTotal * 100.0, 0.0, 100.0);
    }
    m_prevTotalCpu = total;

    snap.cpuPerCore.resize(cores.size());
    for (int i = 0; i < cores.size(); ++i) {
        if (i < m_prevCoreCpu.size() && cores[i].total > m_prevCoreCpu[i].total) {
            const double dTotal = static_cast<double>(cores[i].total - m_prevCoreCpu[i].total);
            const double dIdle = static_cast<double>(cores[i].idle - m_prevCoreCpu[i].idle);
            snap.cpuPerCore[i] = std::clamp((dTotal - dIdle) / dTotal * 100.0, 0.0, 100.0);
        } else {
            snap.cpuPerCore[i] = 0.0;
        }
    }
    m_prevCoreCpu = cores;
}

void LinuxSystemStatsProvider::readMemory(SystemSnapshot &snap)
{
    QFile f(QStringLiteral("/proc/meminfo"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    quint64 memTotalKb = 0, memAvailKb = 0, cachedKb = 0, buffersKb = 0;
    const QList<QByteArray> lines = f.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith("MemTotal:"))
            memTotalKb = line.simplified().split(' ').value(1).toULongLong();
        else if (line.startsWith("MemAvailable:"))
            memAvailKb = line.simplified().split(' ').value(1).toULongLong();
        else if (line.startsWith("Cached:"))
            cachedKb = line.simplified().split(' ').value(1).toULongLong();
        else if (line.startsWith("Buffers:"))
            buffersKb = line.simplified().split(' ').value(1).toULongLong();
    }

    if (memTotalKb > 0) {
        const quint64 usedKb = memTotalKb > memAvailKb ? (memTotalKb - memAvailKb) : 0;
        snap.memTotalGB = static_cast<double>(memTotalKb) / (1024.0 * 1024.0);
        snap.memUsedGB = static_cast<double>(usedKb) / (1024.0 * 1024.0);
        snap.memCachedGB = static_cast<double>(cachedKb + buffersKb) / (1024.0 * 1024.0);
        snap.memPercent = static_cast<double>(usedKb) / static_cast<double>(memTotalKb) * 100.0;
    }
}

void LinuxSystemStatsProvider::readNetwork(SystemSnapshot &snap, double dtSec)
{
    QFile f(QStringLiteral("/proc/net/dev"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    quint64 rxTotal = 0, txTotal = 0;
    int lineNo = 0;
    const QList<QByteArray> rawLines = f.readAll().split('\n');
    for (const QByteArray &rawLine : rawLines) {
        const QString line = QString::fromUtf8(rawLine).trimmed();
        if (++lineNo <= 2 || line.isEmpty())
            continue;
        const int colon = line.indexOf(':');
        if (colon < 0)
            continue;
        const QString iface = line.left(colon).trimmed();
        // Skip loopback and virtual bridge/docker/vpn duplicate interfaces
        if (iface == "lo" || iface.startsWith("docker") || iface.startsWith("veth")
            || iface.startsWith("br-") || iface.startsWith("virbr"))
            continue;
        const auto parts = line.mid(colon + 1).simplified().split(' ');
        if (parts.size() < 10)
            continue;
        rxTotal += parts[0].toULongLong();
        txTotal += parts[8].toULongLong();
    }

    if (m_hasPrevNet && rxTotal >= m_prevNetRx && txTotal >= m_prevNetTx) {
        snap.netDownKBps = static_cast<double>(rxTotal - m_prevNetRx) / 1024.0 / dtSec;
        snap.netUpKBps = static_cast<double>(txTotal - m_prevNetTx) / 1024.0 / dtSec;
    }
    snap.netDownTotalGB = static_cast<double>(rxTotal) / (1024.0 * 1024.0 * 1024.0);
    snap.netUpTotalGB = static_cast<double>(txTotal) / (1024.0 * 1024.0 * 1024.0);
    m_prevNetRx = rxTotal;
    m_prevNetTx = txTotal;
    m_hasPrevNet = true;
}

void LinuxSystemStatsProvider::readGpus(SystemSnapshot &snap, bool includeTemps)
{
    // 1. Check sysfs DRM cards (AMD / Intel open-source drivers)
    QDir drm(QStringLiteral("/sys/class/drm"));
    const auto cards = drm.entryList({ QStringLiteral("card[0-9]") }, QDir::Dirs);
    for (const auto &card : cards) {
        const QString devPath = drm.filePath(card + "/device");
        const QString busyStr = readTrimmedFile(devPath + "/gpu_busy_percent");
        const QString vendorStr = readTrimmedFile(devPath + "/vendor");
        if (busyStr.isEmpty() && vendorStr != "0x1002" && vendorStr != "0x8086")
            continue;

        GpuStat gpu;
        if (vendorStr == "0x1002") gpu.name = QStringLiteral("AMD Radeon (%1)").arg(card);
        else if (vendorStr == "0x8086") gpu.name = QStringLiteral("Intel Graphics (%1)").arg(card);
        else gpu.name = QStringLiteral("GPU (%1)").arg(card);

        if (!busyStr.isEmpty())
            gpu.usagePercent = busyStr.toDouble();

        const QString vramUsed = readTrimmedFile(devPath + "/mem_info_vram_used");
        const QString vramTotal = readTrimmedFile(devPath + "/mem_info_vram_total");
        if (!vramUsed.isEmpty() && !vramTotal.isEmpty()) {
            gpu.memUsedMB = vramUsed.toDouble() / (1024.0 * 1024.0);
            gpu.memTotalMB = vramTotal.toDouble() / (1024.0 * 1024.0);
        }

        if (includeTemps) {
            QDir hwmonDir(devPath + "/hwmon");
            const auto hwmons = hwmonDir.entryList({ QStringLiteral("hwmon*") }, QDir::Dirs);
            if (!hwmons.isEmpty()) {
                const QString tStr = readTrimmedFile(hwmonDir.filePath(hwmons.first() + "/temp1_input"));
                if (!tStr.isEmpty())
                    gpu.tempC = tStr.toDouble() / 1000.0;
                const QString pStr = readTrimmedFile(hwmonDir.filePath(hwmons.first() + "/power1_average"));
                if (!pStr.isEmpty())
                    gpu.powerWatts = pStr.toDouble() / 1000000.0;
            }
        }
        snap.gpus.append(gpu);
    }

    // 2. Check NVIDIA via nvidia-smi ONLY when Monitor page is actively open (never spawn process while collapsed)
    if (includeTemps && QFile::exists(QStringLiteral("/proc/driver/nvidia/version"))) {
        QProcess proc;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
        proc.setProcessEnvironment(env);
        proc.start(QStringLiteral("nvidia-smi"),
                   { QStringLiteral("--query-gpu=name,utilization.gpu,memory.used,memory.total,temperature.gpu,power.draw"),
                     QStringLiteral("--format=csv,noheader,nounits") });
        if (proc.waitForFinished(400) && proc.exitCode() == 0) {
            const auto lines = QString::fromUtf8(proc.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
            for (const auto &line : lines) {
                const auto cols = line.split(',');
                if (cols.size() >= 6) {
                    GpuStat gpu;
                    gpu.name = cols[0].trimmed();
                    gpu.usagePercent = cols[1].trimmed().toDouble();
                    gpu.memUsedMB = cols[2].trimmed().toDouble();
                    gpu.memTotalMB = cols[3].trimmed().toDouble();
                    if (includeTemps)
                        gpu.tempC = cols[4].trimmed().toDouble();
                    bool okP = false;
                    const double pw = cols[5].trimmed().toDouble(&okP);
                    if (okP) gpu.powerWatts = pw;
                    snap.gpus.append(gpu);
                }
            }
        }
    }
}

void LinuxSystemStatsProvider::readTemperatures(SystemSnapshot &snap)
{
    QDir hwmonRoot(QStringLiteral("/sys/class/hwmon"));
    const auto entries = hwmonRoot.entryList({ QStringLiteral("hwmon*") }, QDir::Dirs);
    for (const auto &entry : entries) {
        const QString base = hwmonRoot.filePath(entry);
        const QString name = readTrimmedFile(base + "/name").toLower();
        if (name == "coretemp" || name == "k10temp" || name == "zenpower" || name == "cpu_thermal") {
            const QString val = readTrimmedFile(base + "/temp1_input");
            if (!val.isEmpty()) {
                snap.cpuTempC = val.toDouble() / 1000.0;
                snap.cpuTempSource = name;
                return;
            }
        }
    }
    // Fallback to thermal_zone0
    const QString tz = readTrimmedFile(QStringLiteral("/sys/class/thermal/thermal_zone0/temp"));
    if (!tz.isEmpty()) {
        snap.cpuTempC = tz.toDouble() / 1000.0;
        snap.cpuTempSource = QStringLiteral("acpi-thermal");
    }
}

void LinuxSystemStatsProvider::readPowerAndBattery(SystemSnapshot &snap)
{
    QDir psDir(QStringLiteral("/sys/class/power_supply"));
    const auto supplies = psDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);

    for (const auto &s : supplies) {
        const QString base = psDir.filePath(s);
        const QString type = readTrimmedFile(base + "/type");
        if (type == "Mains") {
            if (readTrimmedFile(base + "/online") == "1")
                snap.batteryPluggedIn = true;
        } else if (type == "Battery") {
            // Skip peripheral batteries (HID/UPower mice etc. handled in DeviceBatteriesModule)
            if (s.startsWith("hidpp") || s.startsWith("hid-") || s.contains("wacom"))
                continue;
            const QString cap = readTrimmedFile(base + "/capacity");
            if (cap.isEmpty())
                continue;
            snap.hasBattery = true;
            snap.batteryPercent = cap.toInt();
            const QString status = readTrimmedFile(base + "/status");
            snap.batteryCharging = (status == "Charging");
            if (status == "Charging" || status == "Full")
                snap.batteryPluggedIn = true;

            const QString powerNow = readTrimmedFile(base + "/power_now");
            if (!powerNow.isEmpty()) {
                const double w = powerNow.toDouble() / 1000000.0;
                if (w > 0.1 && status == "Discharging") {
                    snap.systemPowerWatts = w;
                    snap.powerSource = QStringLiteral("Battery discharge");
                    const QString energyNow = readTrimmedFile(base + "/energy_now");
                    if (!energyNow.isEmpty()) {
                        const double hrs = (energyNow.toDouble() / 1000000.0) / w;
                        const int h = static_cast<int>(hrs);
                        const int m = static_cast<int>((hrs - h) * 60.0);
                        snap.batteryTimeText = QStringLiteral("%1h %2m left").arg(h).arg(m);
                    }
                }
            }
        }
    }

    // Fallback: Intel/AMD RAPL package power
    if (snap.systemPowerWatts < 0) {
        const QString energyStr = readTrimmedFile(QStringLiteral("/sys/class/powercap/intel-rapl:0/energy_uj"));
        if (!energyStr.isEmpty()) {
            const quint64 uj = energyStr.toULongLong();
            if (m_hasPrevRapl && uj >= m_prevRaplEnergyUj) {
                const double dtSec = std::max(0.2, m_elapsed.elapsed() / 1000.0);
                double cpuW = static_cast<double>(uj - m_prevRaplEnergyUj) / 1000000.0 / dtSec;
                double gpuW = 0.0;
                for (const auto &g : snap.gpus)
                    if (g.powerWatts > 0) gpuW += g.powerWatts;
                if (cpuW > 0.0 && cpuW < 400.0) {
                    snap.systemPowerWatts = cpuW + gpuW;
                    snap.powerSource = gpuW > 0 ? QStringLiteral("CPU + GPU estimate") : QStringLiteral("CPU RAPL");
                }
            }
            m_prevRaplEnergyUj = uj;
            m_hasPrevRapl = true;
        }
    }
}

void LinuxSystemStatsProvider::readDrives(SystemSnapshot &snap, double dtSec, bool includeTemps)
{
    // Read disk R/W rates from /proc/diskstats
    QHash<QString, std::tuple<double, double, double>> devRates; // dev -> (readMBps, writeMBps, active%)
    QFile ds(QStringLiteral("/proc/diskstats"));
    if (ds.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QList<QByteArray> dsLines = ds.readAll().split('\n');
        for (const QByteArray &rawLine : dsLines) {
            const auto cols = QString::fromUtf8(rawLine).simplified().split(' ');
            if (cols.size() < 14)
                continue;
            const QString dev = cols[2];
            if (dev.startsWith("loop") || dev.startsWith("ram") || dev.startsWith("dm-"))
                continue;
            DiskCounters cur{
                cols[5].toULongLong(),
                cols[9].toULongLong(),
                cols[12].toULongLong()
            };
            if (m_prevDisks.contains(dev)) {
                const auto &prev = m_prevDisks[dev];
                const double rMB = cur.sectorsRead >= prev.sectorsRead
                    ? static_cast<double>(cur.sectorsRead - prev.sectorsRead) * 512.0 / (1024.0 * 1024.0) / dtSec : 0.0;
                const double wMB = cur.sectorsWritten >= prev.sectorsWritten
                    ? static_cast<double>(cur.sectorsWritten - prev.sectorsWritten) * 512.0 / (1024.0 * 1024.0) / dtSec : 0.0;
                const double act = cur.ioMs >= prev.ioMs
                    ? std::clamp(static_cast<double>(cur.ioMs - prev.ioMs) / (dtSec * 1000.0) * 100.0, 0.0, 100.0) : 0.0;
                devRates.insert(dev, { rMB, wMB, act });
            }
            m_prevDisks.insert(dev, cur);
        }
    }

    // Optional NVMe temp map
    QHash<QString, double> nvmeTemps;
    if (includeTemps) {
        QDir hwmonRoot(QStringLiteral("/sys/class/hwmon"));
        for (const auto &entry : hwmonRoot.entryList({ QStringLiteral("hwmon*") }, QDir::Dirs)) {
            const QString base = hwmonRoot.filePath(entry);
            if (readTrimmedFile(base + "/name") == "nvme") {
                const QString val = readTrimmedFile(base + "/temp1_input");
                if (!val.isEmpty())
                    nvmeTemps.insert(QStringLiteral("nvme"), val.toDouble() / 1000.0);
            }
        }
    }

    QSet<QString> seenMounts;
    for (const auto &vol : QStorageInfo::mountedVolumes()) {
        if (!vol.isValid() || !vol.isReady() || vol.bytesTotal() <= 0)
            continue;
        const QString dev = QString::fromUtf8(vol.device());
        if (!dev.startsWith("/dev/") || dev.startsWith("/dev/loop"))
            continue;
        if (seenMounts.contains(dev))
            continue;
        seenMounts.insert(dev);

        DriveStat st;
        st.mountPoint = vol.rootPath();
        st.name = dev.mid(5); // e.g. nvme0n1p2 or sda1
        st.totalGB = static_cast<double>(vol.bytesTotal()) / (1024.0 * 1024.0 * 1024.0);
        st.usedGB = static_cast<double>(vol.bytesTotal() - vol.bytesAvailable()) / (1024.0 * 1024.0 * 1024.0);
        st.usedPercent = st.totalGB > 0 ? (st.usedGB / st.totalGB * 100.0) : 0.0;

        if (devRates.contains(st.name)) {
            const auto [r, w, a] = devRates[st.name];
            st.readMBps = r;
            st.writeMBps = w;
            st.activityPercent = a;
        }
        if (st.name.startsWith("nvme") && nvmeTemps.contains("nvme"))
            st.tempC = nvmeTemps["nvme"];

        snap.drives.append(st);
    }
}

void LinuxSystemStatsProvider::readProcesses(SystemSnapshot &snap, double dtSec)
{
    Q_UNUSED(dtSec)
    const long pageSize = sysconf(_SC_PAGESIZE);
    const int cpuCount = std::max(1, static_cast<int>(m_prevCoreCpu.size()));
    const quint64 totalJiffies = m_prevTotalCpu.total;
    const quint64 deltaTotal = (m_prevTotalJiffies > 0 && totalJiffies > m_prevTotalJiffies)
        ? (totalJiffies - m_prevTotalJiffies) : 0;

    QHash<int, ProcTicks> currentProcs;
    QHash<QString, ProcessStat> grouped;

    QDir procDir(QStringLiteral("/proc"));
    const auto pids = procDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &pidStr : pids) {
        bool ok = false;
        const int pid = pidStr.toInt(&ok);
        if (!ok) continue;

        QFile statFile(QStringLiteral("/proc/%1/stat").arg(pid));
        if (!statFile.open(QIODevice::ReadOnly))
            continue;
        const QByteArray raw = statFile.readAll();
        const int openP = raw.indexOf('(');
        const int closeP = raw.lastIndexOf(')');
        if (openP < 0 || closeP <= openP)
            continue;

        const QString comm = QString::fromUtf8(raw.mid(openP + 1, closeP - openP - 1));
        const auto rest = raw.mid(closeP + 2).split(' ');
        if (rest.size() < 22)
            continue;

        const quint64 utime = rest[11].toULongLong();
        const quint64 stime = rest[12].toULongLong();
        const qint64 rssPages = rest[21].toLongLong();
        const quint64 procTicks = utime + stime;
        currentProcs.insert(pid, { procTicks });

        double cpuPct = 0.0;
        if (deltaTotal > 0 && m_prevProcs.contains(pid) && procTicks >= m_prevProcs[pid].ticks) {
            cpuPct = std::clamp(static_cast<double>(procTicks - m_prevProcs[pid].ticks)
                / static_cast<double>(deltaTotal) * 100.0 * cpuCount, 0.0, 100.0 * cpuCount);
        }
        const double memMB = static_cast<double>(std::max<qint64>(0, rssPages)) * pageSize / (1024.0 * 1024.0);

        auto &agg = grouped[comm];
        if (agg.name.isEmpty()) {
            agg.pid = pid;
            agg.name = comm;
        }
        agg.cpuPercent += cpuPct;
        agg.memoryMB += memMB;
    }

    m_prevProcs = std::move(currentProcs);
    m_prevTotalJiffies = totalJiffies;

    QVector<ProcessStat> list;
    list.reserve(grouped.size());
    for (auto it = grouped.constBegin(); it != grouped.constEnd(); ++it) {
        if (it.value().cpuPercent > 0.05 || it.value().memoryMB > 10.0)
            list.append(it.value());
    }
    std::sort(list.begin(), list.end(), [](const ProcessStat &a, const ProcessStat &b) {
        return a.cpuPercent > b.cpuPercent;
    });
    if (list.size() > 36)
        list.resize(36);
    snap.processes = std::move(list);
}

QVector<OpenWindowInfo> LinuxSystemStatsProvider::listOpenWindows()
{
    QVector<OpenWindowInfo> result;
#ifdef ATOLL_HAS_X11
    Display *dpy = XOpenDisplay(nullptr);
    if (!dpy)
        return result;

    const ::Window root = DefaultRootWindow(dpy);
    const Atom aClientList = XInternAtom(dpy, "_NET_CLIENT_LIST", True);
    const Atom aActiveWin = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", True);
    const Atom aWmName = XInternAtom(dpy, "_NET_WM_NAME", True);
    const Atom aUtf8 = XInternAtom(dpy, "UTF8_STRING", True);
    const Atom aWmPid = XInternAtom(dpy, "_NET_WM_PID", True);
    const Atom aWmState = XInternAtom(dpy, "_NET_WM_STATE", True);
    const Atom aHidden = XInternAtom(dpy, "_NET_WM_STATE_HIDDEN", True);
    const Atom aSkipTaskbar = XInternAtom(dpy, "_NET_WM_STATE_SKIP_TASKBAR", True);
    const Atom aWinType = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", True);
    const Atom aDock = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DOCK", True);
    const Atom aDesktop = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DESKTOP", True);

    ::Window activeWin = 0;
    if (aActiveWin != None) {
        Atom actualType = None;
        int actualFormat = 0;
        unsigned long nitems = 0, bytesAfter = 0;
        unsigned char *prop = nullptr;
        if (XGetWindowProperty(dpy, root, aActiveWin, 0, 1, False, XA_WINDOW,
                               &actualType, &actualFormat, &nitems, &bytesAfter, &prop) == Success && prop) {
            if (nitems > 0)
                activeWin = *reinterpret_cast<::Window *>(prop);
            XFree(prop);
        }
    }

    if (aClientList != None) {
        Atom actualType = None;
        int actualFormat = 0;
        unsigned long nitems = 0, bytesAfter = 0;
        unsigned char *prop = nullptr;
        if (XGetWindowProperty(dpy, root, aClientList, 0, 4096, False, XA_WINDOW,
                               &actualType, &actualFormat, &nitems, &bytesAfter, &prop) == Success && prop) {
            auto *wins = reinterpret_cast<::Window *>(prop);
            const int selfPid = static_cast<int>(getpid());

            for (unsigned long i = 0; i < nitems; ++i) {
                const ::Window w = wins[i];

                // Check window type (skip docks & desktop)
                bool skip = false;
                if (aWinType != None) {
                    Atom tType = None; int tFmt = 0; unsigned long tN = 0, tRem = 0; unsigned char *tProp = nullptr;
                    if (XGetWindowProperty(dpy, w, aWinType, 0, 16, False, XA_ATOM,
                                           &tType, &tFmt, &tN, &tRem, &tProp) == Success && tProp) {
                        auto *atoms = reinterpret_cast<Atom *>(tProp);
                        for (unsigned long k = 0; k < tN; ++k) {
                            if (atoms[k] == aDock || atoms[k] == aDesktop) {
                                skip = true;
                                break;
                            }
                        }
                        XFree(tProp);
                    }
                }
                if (skip)
                    continue;

                // Check state (minimized / skip taskbar)
                bool minimized = false;
                if (aWmState != None) {
                    Atom sType = None; int sFmt = 0; unsigned long sN = 0, sRem = 0; unsigned char *sProp = nullptr;
                    if (XGetWindowProperty(dpy, w, aWmState, 0, 32, False, XA_ATOM,
                                           &sType, &sFmt, &sN, &sRem, &sProp) == Success && sProp) {
                        auto *atoms = reinterpret_cast<Atom *>(sProp);
                        for (unsigned long k = 0; k < sN; ++k) {
                            if (atoms[k] == aSkipTaskbar) skip = true;
                            if (atoms[k] == aHidden) minimized = true;
                        }
                        XFree(sProp);
                    }
                }
                if (skip)
                    continue;

                // PID
                int pid = 0;
                if (aWmPid != None) {
                    Atom pType = None; int pFmt = 0; unsigned long pN = 0, pRem = 0; unsigned char *pProp = nullptr;
                    if (XGetWindowProperty(dpy, w, aWmPid, 0, 1, False, XA_CARDINAL,
                                           &pType, &pFmt, &pN, &pRem, &pProp) == Success && pProp) {
                        if (pN > 0)
                            pid = static_cast<int>(*reinterpret_cast<unsigned long *>(pProp));
                        XFree(pProp);
                    }
                }
                if (pid == selfPid)
                    continue;

                // Title (_NET_WM_NAME UTF-8, fallback WM_NAME)
                QString title;
                if (aWmName != None && aUtf8 != None) {
                    Atom nType = None; int nFmt = 0; unsigned long nN = 0, nRem = 0; unsigned char *nProp = nullptr;
                    if (XGetWindowProperty(dpy, w, aWmName, 0, 256, False, aUtf8,
                                           &nType, &nFmt, &nN, &nRem, &nProp) == Success && nProp) {
                        title = QString::fromUtf8(reinterpret_cast<const char *>(nProp)).trimmed();
                        XFree(nProp);
                    }
                }
                if (title.isEmpty()) {
                    char *rawName = nullptr;
                    if (XFetchName(dpy, w, &rawName) && rawName) {
                        title = QString::fromUtf8(rawName).trimmed();
                        XFree(rawName);
                    }
                }

                // App class name
                QString appName;
                XClassHint ch{ nullptr, nullptr };
                if (XGetClassHint(dpy, w, &ch)) {
                    if (ch.res_class) appName = QString::fromUtf8(ch.res_class);
                    else if (ch.res_name) appName = QString::fromUtf8(ch.res_name);
                    if (ch.res_name) XFree(ch.res_name);
                    if (ch.res_class) XFree(ch.res_class);
                }
                if (title.isEmpty() && appName.isEmpty())
                    continue;
                if (title.isEmpty())
                    title = appName;

                OpenWindowInfo info;
                info.windowId = static_cast<quint64>(w);
                info.pid = pid;
                info.title = title;
                info.appName = appName.isEmpty() ? title : appName;
                info.active = (w == activeWin);
                info.minimized = minimized;
                result.append(info);
            }
            XFree(prop);
        }
    }

    XCloseDisplay(dpy);
    // Keep active window first, non-minimized next
    std::stable_sort(result.begin(), result.end(), [](const OpenWindowInfo &a, const OpenWindowInfo &b) {
        if (a.active != b.active) return a.active;
        if (a.minimized != b.minimized) return !a.minimized;
        return false;
    });
#endif
    return result;
}

bool LinuxSystemStatsProvider::focusWindow(quint64 windowId)
{
#ifdef ATOLL_HAS_X11
    if (windowId == 0)
        return false;
    Display *dpy = XOpenDisplay(nullptr);
    if (!dpy)
        return false;

    const ::Window root = DefaultRootWindow(dpy);
    const ::Window target = static_cast<::Window>(windowId);

    // Switch to target window's desktop first if _NET_WM_DESKTOP is set
    const Atom aWmDesktop = XInternAtom(dpy, "_NET_WM_DESKTOP", True);
    const Atom aCurDesktop = XInternAtom(dpy, "_NET_CURRENT_DESKTOP", True);
    if (aWmDesktop != None && aCurDesktop != None) {
        Atom dtType = None; int dtFmt = 0; unsigned long dtN = 0, dtRem = 0; unsigned char *dtProp = nullptr;
        if (XGetWindowProperty(dpy, target, aWmDesktop, 0, 1, False, XA_CARDINAL,
                               &dtType, &dtFmt, &dtN, &dtRem, &dtProp) == Success && dtProp) {
            if (dtN > 0) {
                const long desk = static_cast<long>(*reinterpret_cast<unsigned long *>(dtProp));
                if (desk >= 0 && desk < 64) {
                    XEvent dEv{};
                    dEv.xclient.type = ClientMessage;
                    dEv.xclient.window = root;
                    dEv.xclient.message_type = aCurDesktop;
                    dEv.xclient.format = 32;
                    dEv.xclient.data.l[0] = desk;
                    dEv.xclient.data.l[1] = CurrentTime;
                    XSendEvent(dpy, root, False, SubstructureNotifyMask | SubstructureRedirectMask, &dEv);
                }
            }
            XFree(dtProp);
        }
    }

    // Send EWMH _NET_ACTIVE_WINDOW client message (source indication = 2 for pager/panel)
    const Atom aActive = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
    XEvent ev{};
    ev.xclient.type = ClientMessage;
    ev.xclient.window = target;
    ev.xclient.message_type = aActive;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = 2;
    ev.xclient.data.l[1] = CurrentTime;
    ev.xclient.data.l[2] = 0;
    XSendEvent(dpy, root, False, SubstructureNotifyMask | SubstructureRedirectMask, &ev);
    XMapRaised(dpy, target);
    XFlush(dpy);
    XCloseDisplay(dpy);
    return true;
#else
    Q_UNUSED(windowId)
    return false;
#endif
}

bool LinuxSystemStatsProvider::closeWindow(quint64 windowId)
{
#ifdef ATOLL_HAS_X11
    if (windowId == 0)
        return false;
    Display *dpy = XOpenDisplay(nullptr);
    if (!dpy)
        return false;

    const ::Window root = DefaultRootWindow(dpy);
    const ::Window target = static_cast<::Window>(windowId);
    const Atom aClose = XInternAtom(dpy, "_NET_CLOSE_WINDOW", False);

    XEvent ev{};
    ev.xclient.type = ClientMessage;
    ev.xclient.window = target;
    ev.xclient.message_type = aClose;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = CurrentTime;
    ev.xclient.data.l[1] = 2; // Pager / taskbar source
    XSendEvent(dpy, root, False, SubstructureNotifyMask | SubstructureRedirectMask, &ev);
    XFlush(dpy);
    XCloseDisplay(dpy);
    return true;
#else
    Q_UNUSED(windowId)
    return false;
#endif
}

bool LinuxSystemStatsProvider::killProcess(int pid, bool force)
{
    if (pid <= 1 || pid == static_cast<int>(getpid()))
        return false;
    return ::kill(static_cast<pid_t>(pid), force ? SIGKILL : SIGTERM) == 0;
}

bool LinuxSystemStatsProvider::killProcessByName(const QString &name, bool force)
{
    const QString target = name.trimmed();
    if (target.isEmpty() || target == QStringLiteral("atoll")
        || target == QStringLiteral("systemd") || target == QStringLiteral("init")
        || target == QStringLiteral("Xorg"))
        return false;

    const int selfPid = static_cast<int>(getpid());
    bool anyKilled = false;
    QDir procDir(QStringLiteral("/proc"));
    const auto pids = procDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &pidStr : pids) {
        bool ok = false;
        const int pid = pidStr.toInt(&ok);
        if (!ok || pid <= 1 || pid == selfPid)
            continue;
        if (readTrimmedFile(QStringLiteral("/proc/%1/comm").arg(pid)) == target) {
            if (::kill(static_cast<pid_t>(pid), force ? SIGKILL : SIGTERM) == 0)
                anyKilled = true;
        }
    }
    return anyKilled;
}

} // namespace Atoll
