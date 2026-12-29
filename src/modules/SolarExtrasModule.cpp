#include "SolarExtrasModule.h"
#include "../core/AppController.h"
#include "../core/LocalizationManager.h"
#include "../core/SettingsManager.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QtConcurrent/QtConcurrent>

#ifdef Q_OS_LINUX
#include <QDBusInterface>
#include <QDBusReply>
#ifdef ATOLL_HAS_X11
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#undef Bool
#undef None
#undef Status
#endif
#elif defined(Q_OS_WIN)
#include <windows.h>
#include <QSettings>
#endif

namespace Atoll {

namespace {

struct SlowProbeResult {
    int volume = -1;
    bool muted = false;
    bool micMuted = false;
    bool hasMicMute = false;
    bool cameraActive = false;
    bool micActive = false;
    bool skydiveVisible = false;
    QString layoutCode;
};

#ifdef Q_OS_LINUX
int readSysfsBrightness()
{
    QDir blDir(QStringLiteral("/sys/class/backlight"));
    const QStringList entries = blDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &name : entries) {
        QFile curF(blDir.absoluteFilePath(name + "/brightness"));
        QFile maxF(blDir.absoluteFilePath(name + "/max_brightness"));
        if (curF.open(QIODevice::ReadOnly) && maxF.open(QIODevice::ReadOnly)) {
            const double cur = curF.readAll().trimmed().toDouble();
            const double mx = maxF.readAll().trimmed().toDouble();
            if (mx > 0.0)
                return qBound(0, qRound((cur / mx) * 100.0), 100);
        }
    }
    return -1;
}

int readSysfsCapsLock()
{
    QDir leds(QStringLiteral("/sys/class/leds"));
    const QStringList entries = leds.entryList({ QStringLiteral("*capslock*") }, QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &e : entries) {
        QFile f(leds.absoluteFilePath(e + "/brightness"));
        if (f.open(QIODevice::ReadOnly))
            return f.readAll().trimmed().toInt() > 0 ? 1 : 0;
    }
    return -1;
}

QPair<int, int> readLinuxAcAndBattery()
{
    int ac = -1;
    int bat = -1;
    QDir ps(QStringLiteral("/sys/class/power_supply"));
    for (const QString &e : ps.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile typeF(ps.absoluteFilePath(e + "/type"));
        if (!typeF.open(QIODevice::ReadOnly)) continue;
        const QString type = QString::fromLatin1(typeF.readAll()).trimmed();
        if (type == QStringLiteral("Mains")) {
            QFile onF(ps.absoluteFilePath(e + "/online"));
            if (onF.open(QIODevice::ReadOnly))
                ac = onF.readAll().trimmed().toInt() > 0 ? 1 : 0;
        } else if (type == QStringLiteral("Battery") && bat < 0) {
            QFile capF(ps.absoluteFilePath(e + "/capacity"));
            if (capF.open(QIODevice::ReadOnly))
                bat = capF.readAll().trimmed().toInt();
        }
    }
    return { ac, bat };
}

SlowProbeResult runLinuxSlowProbe(bool checkAudio, bool checkPrivacy, bool checkLayout, bool checkSkydive)
{
    SlowProbeResult r;
    auto cEnv = QProcessEnvironment::systemEnvironment();
    cEnv.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    cEnv.insert(QStringLiteral("LANG"), QStringLiteral("C"));

    if (checkAudio) {
        QProcess pVol;
        pVol.setProcessEnvironment(cEnv);
        pVol.start(QStringLiteral("pactl"), { QStringLiteral("get-sink-volume"), QStringLiteral("@DEFAULT_SINK@") });
        if (pVol.waitForFinished(350)) {
            const QString out = QString::fromUtf8(pVol.readAllStandardOutput());
            static const QRegularExpression re(QStringLiteral(R"((\d+)%)"));
            if (const auto m = re.match(out); m.hasMatch())
                r.volume = qBound(0, m.captured(1).toInt(), 150);
        }
        QProcess pMute;
        pMute.setProcessEnvironment(cEnv);
        pMute.start(QStringLiteral("pactl"), { QStringLiteral("get-sink-mute"), QStringLiteral("@DEFAULT_SINK@") });
        if (pMute.waitForFinished(250)) {
            r.muted = QString::fromUtf8(pMute.readAllStandardOutput()).contains(QStringLiteral("yes"), Qt::CaseInsensitive);
        }
        QProcess pMicM;
        pMicM.setProcessEnvironment(cEnv);
        pMicM.start(QStringLiteral("pactl"), { QStringLiteral("get-source-mute"), QStringLiteral("@DEFAULT_SOURCE@") });
        if (pMicM.waitForFinished(250)) {
            const QString out = QString::fromUtf8(pMicM.readAllStandardOutput());
            if (!out.isEmpty()) {
                r.hasMicMute = true;
                r.micMuted = out.contains(QStringLiteral("yes"), Qt::CaseInsensitive);
            }
        }
    }

    if (checkPrivacy) {
        // Active mic recording streams via PulseAudio / PipeWire
        QProcess pSrc;
        pSrc.setProcessEnvironment(cEnv);
        pSrc.start(QStringLiteral("pactl"), { QStringLiteral("list"), QStringLiteral("short"), QStringLiteral("source-outputs") });
        if (pSrc.waitForFinished(300)) {
            const QString out = QString::fromUtf8(pSrc.readAllStandardOutput()).trimmed();
            if (!out.isEmpty()) {
                for (const QString &line : out.split('\n')) {
                    if (!line.trimmed().isEmpty() && !line.contains(QStringLiteral("cava"), Qt::CaseInsensitive)) {
                        r.micActive = true;
                        break;
                    }
                }
            }
        }
        // Camera check: look for any open /dev/video* node via /proc/<pid>/fd (own user's processes only, strictly read-only)
        QDir procDir(QStringLiteral("/proc"));
        const QStringList pids = procDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &pid : pids) {
            if (!pid[0].isDigit()) continue;
            QDir fdDir(QStringLiteral("/proc/%1/fd").arg(pid));
            const QFileInfoList fds = fdDir.entryInfoList(QDir::NoDotAndDotDot | QDir::Files | QDir::System);
            for (const auto &fi : fds) {
                if (fi.symLinkTarget().startsWith(QStringLiteral("/dev/video"))) {
                    r.cameraActive = true;
                    break;
                }
            }
            if (r.cameraActive) break;
        }
    }

    if (checkLayout) {
#ifdef ATOLL_HAS_X11
        Display *dpy = XOpenDisplay(nullptr);
        if (dpy) {
            XkbStateRec state;
            if (XkbGetState(dpy, XkbUseCoreKbd, &state) == Success) {
                QProcess pXkb;
                pXkb.setProcessEnvironment(cEnv);
                pXkb.start(QStringLiteral("setxkbmap"), { QStringLiteral("-query") });
                if (pXkb.waitForFinished(250)) {
                    const QString out = QString::fromUtf8(pXkb.readAllStandardOutput());
                    for (const QString &line : out.split('\n')) {
                        if (line.startsWith(QStringLiteral("layout:"))) {
                            const QStringList layouts = line.mid(7).trimmed().split(',', Qt::SkipEmptyParts);
                            if (state.group < layouts.size())
                                r.layoutCode = layouts[state.group].trimmed().left(2).toUpper();
                        }
                    }
                }
            }
            XCloseDisplay(dpy);
        }
#endif
    }

    if (checkSkydive) {
        // Lightweight check for overlapping floating Codex Skydive window
        QProcess pWin;
        pWin.setProcessEnvironment(cEnv);
        pWin.start(QStringLiteral("wmctrl"), { QStringLiteral("-l") });
        if (pWin.waitForFinished(200)) {
            const QString out = QString::fromUtf8(pWin.readAllStandardOutput());
            r.skydiveVisible = out.contains(QStringLiteral("Skydive"), Qt::CaseInsensitive);
        }
    }

    return r;
}
#elif defined(Q_OS_WIN)
bool winCapabilityActive(const QString &capability)
{
    const QString base = QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\") + capability;
    QSettings root(base, QSettings::NativeFormat);
    auto checkGroup = [&](const QString &path) -> bool {
        QSettings s(path, QSettings::NativeFormat);
        const qint64 start = s.value(QStringLiteral("LastUsedTimeStart")).toLongLong();
        const qint64 stop = s.value(QStringLiteral("LastUsedTimeStop")).toLongLong();
        return start > 0 && (stop == 0 || stop < start);
    };
    for (const QString &g : root.childGroups()) {
        const QString sub = base + QStringLiteral("\\") + g;
        if (checkGroup(sub)) return true;
        if (g == QStringLiteral("NonPackaged")) {
            QSettings np(sub, QSettings::NativeFormat);
            for (const QString &child : np.childGroups()) {
                if (checkGroup(sub + QStringLiteral("\\") + child)) return true;
            }
        }
    }
    return false;
}
#endif

} // namespace

SolarExtrasModule::SolarExtrasModule(SettingsManager *settings,
                                     AppController *controller,
                                     QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
{
    // Seed initial mounted volumes so we only alert on newly plugged USB drives
    for (const auto &v : QStorageInfo::mountedVolumes()) {
        if (v.isValid() && v.isReady())
            m_knownMounts.insert(v.rootPath());
    }

    // Copy confirmation alert when clipboard history recording is disabled
    if (auto *cb = QGuiApplication::clipboard()) {
        connect(cb, &QClipboard::dataChanged, this, [this]() {
            if (!m_settings || !m_settings->solarExtrasEnabled() || !m_settings->alertCopy())
                return;
            if (m_settings->clipboardRecordEnabled())
                return; // Handled cleanly by ClipboardShelfModule without self-triggering
            if (m_controller && !m_controller->isExpanded())
                triggerAlert(isPersian() ? QStringLiteral("کپی شد") : QStringLiteral("Copied"),
                             {}, QStringLiteral("copy"));
        });
    }

    m_previewDotTimer.setSingleShot(true);
    connect(&m_previewDotTimer, &QTimer::timeout, this, [this]() {
        m_previewPrivacyDot = 0;
        updatePrivacyDot();
    });

    m_fastTimer.setInterval(450);
    connect(&m_fastTimer, &QTimer::timeout, this, &SolarExtrasModule::pollFastSignals);
    m_fastTimer.start();

    m_slowTimer.setInterval(1200);
    connect(&m_slowTimer, &QTimer::timeout, this, &SolarExtrasModule::pollSlowSignalsAsync);
    m_slowTimer.start();

    if (m_settings) {
        applyKeepAwake(m_settings->keepAwake());
        connect(m_settings, &SettingsManager::settingsChanged, this, [this]() {
            applyKeepAwake(m_settings->keepAwake());
            emit samplesChanged();
        });
    }
}

SolarExtrasModule::~SolarExtrasModule()
{
    applyKeepAwake(false);
}

bool SolarExtrasModule::isPersian() const
{
    return m_settings && m_settings->language() == QStringLiteral("fa");
}

QString SolarExtrasModule::fmtNum(const QString &s) const
{
    if (isPersian() && (!m_settings || m_settings->persianDigits()))
        return LocalizationManager::toPersianDigits(s);
    return s;
}

void SolarExtrasModule::triggerAlert(const QString &title,
                                     const QString &body,
                                     const QString &icon,
                                     int progress,
                                     const QString &severity)
{
    if (!m_controller || !m_settings || !m_settings->solarExtrasEnabled())
        return;
    m_controller->showAlert(title, body, severity, m_settings->alertDurationMs(),
                            {}, {}, {}, icon, progress);
}

void SolarExtrasModule::updatePrivacyDot()
{
    const int cam = (m_settings && m_settings->alertCameraPrivacy() && m_cameraActive) ? 2 : 0;
    const int mic = (m_settings && m_settings->alertMicPrivacy() && m_micActive) ? 1 : 0;
    const int level = std::max({ cam, mic, m_previewPrivacyDot });
    if (m_controller)
        m_controller->setPrivacyDot(level);
    emit privacyChanged();
}

void SolarExtrasModule::pollFastSignals()
{
    if (!m_settings || !m_settings->solarExtrasEnabled())
        return;

    const bool fa = isPersian();

    // 1. Brightness (Linux sysfs — instant)
#ifdef Q_OS_LINUX
    if (m_settings->alertBrightness()) {
        const int br = readSysfsBrightness();
        if (br >= 0) {
            if (m_initializedFast && m_brightnessPercent >= 0 && br != m_brightnessPercent) {
                triggerAlert(fa ? QStringLiteral("روشنایی · %1٪").arg(fmtNum(QString::number(br)))
                                : QStringLiteral("Brightness · %1%").arg(br),
                             {}, QStringLiteral("brightness"), br);
            }
            if (br != m_brightnessPercent) {
                m_brightnessPercent = br;
                emit telemetryChanged();
            }
        }
    }

    // 2. Caps Lock (Linux sysfs)
    if (m_settings->alertCapsLock()) {
        const int caps = readSysfsCapsLock();
        if (caps >= 0) {
            const bool on = (caps == 1);
            if (m_initializedFast && on != m_capsLockOn) {
                triggerAlert(on ? (fa ? QStringLiteral("کپس‌لاک روشن") : QStringLiteral("Caps Lock on"))
                                : (fa ? QStringLiteral("کپس‌لاک خاموش") : QStringLiteral("Caps Lock off")),
                             {}, QStringLiteral("caps"));
            }
            m_capsLockOn = on;
        }
    }

    // 3. Charger / AC (Linux sysfs)
    if (m_settings->alertCharger()) {
        const auto [ac, bat] = readLinuxAcAndBattery();
        if (ac >= 0) {
            if (m_initializedFast && m_acOnline >= 0 && ac != m_acOnline) {
                const QString pct = bat >= 0 ? QStringLiteral(" · %1%").arg(fmtNum(QString::number(bat))) : QString();
                if (ac == 1) {
                    triggerAlert((fa ? QStringLiteral("در حال شارژ") : QStringLiteral("Charging")) + pct,
                                 {}, QStringLiteral("bolt"), bat);
                } else {
                    triggerAlert((fa ? QStringLiteral("جدا شد از برق") : QStringLiteral("On battery")) + pct,
                                 {}, QStringLiteral("devices"), bat);
                }
            }
            m_acOnline = ac;
        }
    }
#elif defined(Q_OS_WIN)
    if (m_settings->alertCapsLock()) {
        const bool on = (GetKeyState(VK_CAPITAL) & 1) != 0;
        if (m_initializedFast && on != m_capsLockOn) {
            triggerAlert(on ? (fa ? QStringLiteral("کپس‌لاک روشن") : QStringLiteral("Caps Lock on"))
                            : (fa ? QStringLiteral("کپس‌لاک خاموش") : QStringLiteral("Caps Lock off")),
                         {}, QStringLiteral("caps"));
        }
        m_capsLockOn = on;
    }
    if (m_settings->alertKeyboardLayout()) {
        const DWORD tid = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
        if (tid != 0) {
            const LANGID lid = LOWORD(reinterpret_cast<quintptr>(GetKeyboardLayout(tid)));
            wchar_t buf[16] = {};
            if (GetLocaleInfoW(MAKELCID(lid, SORT_DEFAULT), LOCALE_SISO639LANGNAME, buf, 16) > 0) {
                const QString code = QString::fromWCharArray(buf).left(2).toUpper();
                if (m_initializedFast && !m_keyboardLayout.isEmpty() && code != m_keyboardLayout) {
                    triggerAlert(code, fa ? QStringLiteral("زبان کیبورد") : QStringLiteral("Keyboard layout"),
                                 QStringLiteral("layout"));
                }
                m_keyboardLayout = code;
            }
        }
    }
    if (m_settings->alertCharger()) {
        SYSTEM_POWER_STATUS pwr{};
        if (GetSystemPowerStatus(&pwr) && pwr.ACLineStatus <= 1) {
            const int ac = pwr.ACLineStatus;
            const int bat = pwr.BatteryLifePercent <= 100 ? pwr.BatteryLifePercent : -1;
            if (m_initializedFast && m_acOnline >= 0 && ac != m_acOnline) {
                const QString pct = bat >= 0 ? QStringLiteral(" · %1%").arg(fmtNum(QString::number(bat))) : QString();
                triggerAlert((ac == 1 ? (fa ? QStringLiteral("در حال شارژ") : QStringLiteral("Charging"))
                                      : (fa ? QStringLiteral("روی باتری") : QStringLiteral("On battery"))) + pct,
                             {}, QStringLiteral("bolt"), bat);
            }
            m_acOnline = ac;
        }
    }
#endif

    // 4. USB / Removable drive arrival (cross-platform QStorageInfo diff)
    if (m_settings->alertUsb()) {
        QSet<QString> currentMounts;
        for (const auto &v : QStorageInfo::mountedVolumes()) {
            if (!v.isValid() || !v.isReady()) continue;
            const QString root = v.rootPath();
            currentMounts.insert(root);
            if (m_initializedFast && !m_knownMounts.contains(root)) {
#ifdef Q_OS_LINUX
                if (!root.startsWith(QStringLiteral("/run/media")) && !root.startsWith(QStringLiteral("/media"))
                    && !root.startsWith(QStringLiteral("/mnt"))) {
                    continue;
                }
#endif
                const QString name = v.displayName().isEmpty() ? QDir(root).dirName() : v.displayName().left(16);
                const double freeGb = static_cast<double>(v.bytesAvailable()) / (1024.0 * 1024.0 * 1024.0);
                const QString freeStr = freeGb >= 1.0
                    ? QStringLiteral("%1 GB").arg(freeGb, 0, 'f', 1)
                    : QStringLiteral("%1 MB").arg(qRound(freeGb * 1024.0));
                triggerAlert(name, fmtNum(freeStr) + (fa ? QStringLiteral(" آزاد") : QStringLiteral(" free")),
                             QStringLiteral("usb"));
            }
        }
        m_knownMounts = currentMounts;
    }

    m_initializedFast = true;
}

void SolarExtrasModule::pollSlowSignalsAsync()
{
    if (m_slowBusy || !m_settings || !m_settings->solarExtrasEnabled())
        return;

    m_slowBusy = true;
    const bool checkAudio = m_settings->alertVolume() || m_settings->alertMicMute();
    const bool checkPrivacy = m_settings->alertCameraPrivacy() || m_settings->alertMicPrivacy();
    const bool checkLayout = m_settings->alertKeyboardLayout();
    const bool checkSkydive = m_settings->skydiveYieldEnabled();

    auto future = QtConcurrent::run([checkAudio, checkPrivacy, checkLayout, checkSkydive]() {
#ifdef Q_OS_LINUX
        return runLinuxSlowProbe(checkAudio, checkPrivacy, checkLayout, checkSkydive);
#elif defined(Q_OS_WIN)
        SlowProbeResult r;
        Q_UNUSED(checkAudio);
        Q_UNUSED(checkLayout);
        Q_UNUSED(checkSkydive);
        if (checkPrivacy) {
            r.cameraActive = winCapabilityActive(QStringLiteral("webcam"));
            r.micActive = winCapabilityActive(QStringLiteral("microphone"));
        }
        return r;
#else
        Q_UNUSED(checkAudio); Q_UNUSED(checkPrivacy); Q_UNUSED(checkLayout); Q_UNUSED(checkSkydive);
        return SlowProbeResult{};
#endif
    });

    auto *watcher = new QFutureWatcher<SlowProbeResult>(this);
    connect(watcher, &QFutureWatcher<SlowProbeResult>::finished, this, [this, watcher]() {
        const auto r = watcher->result();
        watcher->deleteLater();
        m_slowBusy = false;

        const bool fa = isPersian();

        // Volume alert
        if (r.volume >= 0) {
            const int effVol = r.muted ? 0 : r.volume;
            const int prevEff = m_systemMuted ? 0 : m_systemVolume;
            if (m_initializedSlow && m_systemVolume >= 0 && effVol != prevEff
                && m_settings && m_settings->alertVolume()) {
                const QString lbl = r.muted
                    ? (fa ? QStringLiteral("بی‌صدا") : QStringLiteral("Muted"))
                    : (fa ? QStringLiteral("صدا · %1٪").arg(fmtNum(QString::number(r.volume)))
                          : QStringLiteral("Volume · %1%").arg(r.volume));
                triggerAlert(lbl, {}, QStringLiteral("volume"), std::min(100, effVol));
            }
            m_systemVolume = r.volume;
            m_systemMuted = r.muted;
        }

        // Mic mute alert
        if (r.hasMicMute) {
            if (m_initializedSlow && r.micMuted != m_micMuted && m_settings && m_settings->alertMicMute()) {
                triggerAlert(r.micMuted
                                 ? (fa ? QStringLiteral("میکروفون بی‌صدا") : QStringLiteral("Mic muted"))
                                 : (fa ? QStringLiteral("میکروفون فعال") : QStringLiteral("Mic live")),
                             {}, QStringLiteral("mic"));
            }
            m_micMuted = r.micMuted;
        }

        // Keyboard layout (Linux X11)
        if (!r.layoutCode.isEmpty()) {
            if (m_initializedSlow && !m_keyboardLayout.isEmpty() && r.layoutCode != m_keyboardLayout
                && m_settings && m_settings->alertKeyboardLayout()) {
                triggerAlert(r.layoutCode,
                             fa ? QStringLiteral("زبان کیبورد") : QStringLiteral("Keyboard language"),
                             QStringLiteral("layout"));
            }
            m_keyboardLayout = r.layoutCode;
        }

        // Privacy indicators (Camera green priority, Mic red)
        const bool prevCam = m_cameraActive;
        const bool prevMic = m_micActive;
        m_cameraActive = r.cameraActive;
        m_micActive = r.micActive;
        if (m_initializedSlow) {
            if (m_cameraActive && !prevCam && m_settings && m_settings->alertCameraPrivacy()) {
                triggerAlert(fa ? QStringLiteral("دوربین فعال شد") : QStringLiteral("Camera on"),
                             {}, QStringLiteral("camera"));
            } else if (m_micActive && !prevMic && !m_cameraActive && m_settings && m_settings->alertMicPrivacy()) {
                triggerAlert(fa ? QStringLiteral("میکروفون در حال استفاده") : QStringLiteral("Mic in use"),
                             {}, QStringLiteral("mic"));
            }
        }
        updatePrivacyDot();

        // Skydive overlap yield
        if (m_controller)
            m_controller->setYieldedByOverlay(r.skydiveVisible && m_settings && m_settings->skydiveYieldEnabled());

        m_initializedSlow = true;
        emit telemetryChanged();
    });
    watcher->setFuture(future);
}

void SolarExtrasModule::setSystemVolume(int percent)
{
    const int p = qBound(0, percent, 100);
    m_systemVolume = p;
    m_systemMuted = (p == 0);
#ifdef Q_OS_LINUX
    QProcess::startDetached(QStringLiteral("pactl"),
                            { QStringLiteral("set-sink-volume"), QStringLiteral("@DEFAULT_SINK@"),
                              QStringLiteral("%1%").arg(p) });
#endif
    emit telemetryChanged();
}

void SolarExtrasModule::toggleKeepAwake()
{
    if (m_settings)
        m_settings->setKeepAwake(!m_settings->keepAwake());
    else
        applyKeepAwake(!m_keepAwakeActive);
}

void SolarExtrasModule::applyKeepAwake(bool enabled)
{
    if (m_keepAwakeActive == enabled)
        return;
    m_keepAwakeActive = enabled;
#ifdef Q_OS_LINUX
    QDBusInterface iface(QStringLiteral("org.freedesktop.ScreenSaver"),
                         QStringLiteral("/org/freedesktop/ScreenSaver"),
                         QStringLiteral("org.freedesktop.ScreenSaver"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) {
        if (enabled) {
            QDBusReply<quint32> reply = iface.call(QStringLiteral("Inhibit"),
                                                   QStringLiteral("Atoll"),
                                                   QStringLiteral("Keep Screen Awake (Caffeine)"));
            if (reply.isValid())
                m_inhibitCookie = reply.value();
        } else if (m_inhibitCookie != 0) {
            iface.call(QStringLiteral("UnInhibit"), m_inhibitCookie);
            m_inhibitCookie = 0;
        }
    }
#elif defined(Q_OS_WIN)
    if (enabled)
        SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    else
        SetThreadExecutionState(ES_CONTINUOUS);
#endif
    emit keepAwakeChanged();
}

void SolarExtrasModule::notifyHeadsetConnected(const QString &deviceName, int batteryPercent)
{
    if (!m_settings || !m_settings->solarExtrasEnabled() || !m_settings->alertHeadset())
        return;
    const bool fa = isPersian();
    const QString detail = batteryPercent >= 0
        ? fmtNum(QStringLiteral("%1%").arg(batteryPercent))
        : (fa ? QStringLiteral("متصل شد") : QStringLiteral("Connected"));
    triggerAlert(deviceName.left(20), detail, QStringLiteral("headset"), batteryPercent);
}

QVariantList SolarExtrasModule::previewSamples() const
{
    const bool fa = isPersian();
    struct SampleDef { const char *en; const char *fa; const char *icon; };
    static const SampleDef defs[] = {
        { "Headphones",  "هدفون",        "headset" },
        { "USB drive",   "حافظه USB",    "usb" },
        { "Charging",    "شارژر",        "bolt" },
        { "Volume",      "صدا",          "volume" },
        { "Brightness",  "روشنایی",      "brightness" },
        { "Caps Lock",   "کپس‌لاک",      "caps" },
        { "Language",    "زبان کیبورد",  "layout" },
        { "Timer",       "تایمر",        "timer" },
        { "Stopwatch",   "کرنومتر",      "timer" },
        { "Copy",        "کپی",          "copy" },
        { "Mic mute",    "سکوت میکروفون","mic" },
        { "Camera",      "دوربین",       "camera" },
        { "Microphone",  "میکروفون",     "mic" }
    };
    QVariantList out;
    int idx = 0;
    for (const auto &d : defs) {
        QVariantMap m;
        m["index"] = idx++;
        m["label"] = QString::fromUtf8(fa ? d.fa : d.en);
        m["icon"] = QString::fromLatin1(d.icon);
        out.append(m);
    }
    return out;
}

void SolarExtrasModule::previewAlert(int sampleIndex)
{
    const bool fa = isPersian();
    switch (sampleIndex) {
    case 0: triggerAlert(QStringLiteral("Studio Buds"), fmtNum(QStringLiteral("82%")), QStringLiteral("headset"), 82); break;
    case 1: triggerAlert(fa ? QStringLiteral("حافظه USB") : QStringLiteral("Travel USB"),
                         fmtNum(QStringLiteral("24 GB ")) + (fa ? QStringLiteral("آزاد") : QStringLiteral("free")),
                         QStringLiteral("usb")); break;
    case 2: triggerAlert(fa ? QStringLiteral("در حال شارژ · ۶۳٪") : QStringLiteral("Charging · 63%"),
                         {}, QStringLiteral("bolt"), 63); break;
    case 3: triggerAlert(fa ? QStringLiteral("صدا · ۶۸٪") : QStringLiteral("Volume · 68%"),
                         {}, QStringLiteral("volume"), 68); break;
    case 4: triggerAlert(fa ? QStringLiteral("روشنایی · ۷۴٪") : QStringLiteral("Brightness · 74%"),
                         {}, QStringLiteral("brightness"), 74); break;
    case 5: triggerAlert(fa ? QStringLiteral("کپس‌لاک روشن") : QStringLiteral("Caps Lock on"),
                         {}, QStringLiteral("caps")); break;
    case 6: triggerAlert(QStringLiteral("FA"), fa ? QStringLiteral("زبان کیبورد") : QStringLiteral("Keyboard language"),
                         QStringLiteral("layout")); break;
    case 7: triggerAlert(fmtNum(QStringLiteral("04:32")), fa ? QStringLiteral("تایمر") : QStringLiteral("Timer"),
                         QStringLiteral("timer")); break;
    case 8: triggerAlert(fmtNum(QStringLiteral("01:21.3")), fa ? QStringLiteral("کرنومتر") : QStringLiteral("Stopwatch"),
                         QStringLiteral("timer")); break;
    case 9: triggerAlert(fa ? QStringLiteral("کپی شد") : QStringLiteral("Copied"), {}, QStringLiteral("copy")); break;
    case 10: triggerAlert(fa ? QStringLiteral("میکروفون بی‌صدا") : QStringLiteral("Mic muted"), {}, QStringLiteral("mic")); break;
    case 11:
        triggerAlert(fa ? QStringLiteral("دوربین فعال شد") : QStringLiteral("Camera on"), {}, QStringLiteral("camera"));
        m_previewPrivacyDot = 2;
        updatePrivacyDot();
        m_previewDotTimer.start(4500);
        break;
    case 12:
        triggerAlert(fa ? QStringLiteral("میکروفون در حال استفاده") : QStringLiteral("Mic in use"), {}, QStringLiteral("mic"));
        m_previewPrivacyDot = 1;
        updatePrivacyDot();
        m_previewDotTimer.start(4500);
        break;
    default:
        break;
    }
}

void SolarExtrasModule::checkForUpdates()
{
    if (m_checkingUpdate) return;
    m_checkingUpdate = true;
    m_updateStatus = isPersian() ? QStringLiteral("در حال بررسی...") : QStringLiteral("Checking GitHub...");
    emit updateStatusChanged();

    QNetworkRequest req(QUrl(QStringLiteral("https://api.github.com/repos/ahbandegan/Atoll/releases/latest")));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Atoll/1.0.0"));
    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_checkingUpdate = false;
        const bool fa = isPersian();
        if (reply->error() != QNetworkReply::NoError) {
            m_updateStatus = fa ? QStringLiteral("خطا در اتصال به گیت‌هاب") : QStringLiteral("Could not reach GitHub");
            emit updateStatusChanged();
            return;
        }
        const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = obj.value("tag_name").toString();
        const QString current = QCoreApplication::applicationVersion();
        if (tag.isEmpty()) {
            m_updateStatus = fa ? QStringLiteral("شما آخرین نسخه (v%1) را دارید").arg(current)
                                : QStringLiteral("Up to date (v%1)").arg(current);
        } else if (tag.contains(current)) {
            m_updateStatus = fa ? QStringLiteral("به‌روز هستید (%1)").arg(tag)
                                : QStringLiteral("Up to date (%1)").arg(tag);
        } else {
            m_updateStatus = fa ? QStringLiteral("نسخه جدید موجود است: %1").arg(tag)
                                : QStringLiteral("Update available: %1").arg(tag);
        }
        emit updateStatusChanged();
    });
}

int SolarExtrasModule::systemVolume() const { return m_systemVolume; }
bool SolarExtrasModule::systemMuted() const { return m_systemMuted; }
int SolarExtrasModule::brightnessPercent() const { return m_brightnessPercent; }
bool SolarExtrasModule::cameraActive() const { return m_cameraActive; }
bool SolarExtrasModule::micActive() const { return m_micActive; }
bool SolarExtrasModule::micMuted() const { return m_micMuted; }
QString SolarExtrasModule::keyboardLayout() const { return m_keyboardLayout; }
bool SolarExtrasModule::capsLockOn() const { return m_capsLockOn; }
bool SolarExtrasModule::keepAwakeActive() const { return m_keepAwakeActive; }
QString SolarExtrasModule::updateStatus() const { return m_updateStatus; }
bool SolarExtrasModule::checkingUpdate() const { return m_checkingUpdate; }

} // namespace Atoll
