#include "LinuxDeviceBatteryProvider.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QSet>

#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <linux/hidraw.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace Atoll {

QString LinuxDeviceBatteryProvider::inferKindFromName(const QString &name, int upowerType)
{
    // UPower DeviceType enum: 5=Mouse, 6=Keyboard, 7=PDA, 8=Phone, 10=Tablet, 12=GamingInput, 13=Pen, 17=Headphones, 18=Headset, 20=Earbuds
    switch (upowerType) {
    case 5: return QStringLiteral("mouse");
    case 6: return QStringLiteral("keyboard");
    case 8: return QStringLiteral("phone");
    case 12: return QStringLiteral("controller");
    case 13: return QStringLiteral("pen");
    case 17:
    case 18: return QStringLiteral("headset");
    case 20: return QStringLiteral("earbuds");
    default: break;
    }

    const QString low = name.toLower();
    if (low.contains("airpods") || low.contains("buds") || low.contains("earbud") || low.contains("beats"))
        return QStringLiteral("earbuds");
    if (low.contains("headset") || low.contains("headphone") || low.contains("wh-") || low.contains("arctis")
        || low.contains("virtuoso") || low.contains("cloud") || low.contains("jabra") || low.contains("inzone"))
        return QStringLiteral("headset");
    if (low.contains("mouse") || low.contains("mx master") || low.contains("superlight") || low.contains("viper")
        || low.contains("deathadder") || low.contains("trackpad") || low.contains("g pro") || low.contains("darmoshark"))
        return QStringLiteral("mouse");
    if (low.contains("keyboard") || low.contains("keychron") || low.contains("nuphy") || low.contains("aula")
        || low.contains("mchose") || low.contains("akko") || low.contains("monsgeek"))
        return QStringLiteral("keyboard");
    if (low.contains("controller") || low.contains("dualsense") || low.contains("dualshock")
        || low.contains("xbox") || low.contains("8bitdo") || low.contains("gamesir") || low.contains("gamepad"))
        return QStringLiteral("controller");
    if (low.contains("pen") || low.contains("stylus") || low.contains("wacom"))
        return QStringLiteral("pen");
    if (low.contains("phone") || low.contains("iphone") || low.contains("pixel") || low.contains("galaxy"))
        return QStringLiteral("phone");
    return QStringLiteral("other");
}

QVector<PeripheralBatteryInfo> LinuxDeviceBatteryProvider::scanDevices()
{
    QVector<PeripheralBatteryInfo> out;
    scanUPower(out);
    scanBlueZ(out);
    scanHidrawReadOnly(out);
    return out;
}

void LinuxDeviceBatteryProvider::scanUPower(QVector<PeripheralBatteryInfo> &out)
{
    auto bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) return;

    QDBusInterface upower(QStringLiteral("org.freedesktop.UPower"),
                          QStringLiteral("/org/freedesktop/UPower"),
                          QStringLiteral("org.freedesktop.UPower"),
                          bus);
    if (!upower.isValid()) return;

    QDBusReply<QList<QDBusObjectPath>> reply = upower.call(QStringLiteral("EnumerateDevices"));
    if (!reply.isValid()) return;

    for (const auto &path : reply.value()) {
        QDBusInterface dev(QStringLiteral("org.freedesktop.UPower"),
                           path.path(),
                           QStringLiteral("org.freedesktop.UPower.Device"),
                           bus);
        if (!dev.isValid()) continue;

        const uint type = dev.property("Type").toUInt();
        // Skip AC LinePower (1), Laptop internal Battery (2), UPS (3), DisplayDevice
        if (type <= 3 || path.path().contains(QStringLiteral("DisplayDevice"))
            || path.path().contains(QStringLiteral("battery_BAT")))
            continue;

        const bool present = dev.property("IsPresent").toBool();
        if (!present) continue;

        PeripheralBatteryInfo info;
        info.id = QStringLiteral("upower:") + path.path();
        info.name = dev.property("Model").toString().trimmed();
        if (info.name.isEmpty())
            info.name = dev.property("NativePath").toString().trimmed();
        if (info.name.isEmpty())
            info.name = path.path().section('/', -1);

        info.kind = inferKindFromName(info.name, static_cast<int>(type));
        info.transport = path.path().contains("bluez", Qt::CaseInsensitive)
            ? QStringLiteral("Bluetooth") : QStringLiteral("UPower / HID");
        info.percent = qRound(dev.property("Percentage").toDouble());
        const uint state = dev.property("State").toUInt(); // 1=Charging, 4=FullyCharged
        info.charging = (state == 1);
        info.connected = true;
        out.append(info);
    }
}

void LinuxDeviceBatteryProvider::scanBlueZ(QVector<PeripheralBatteryInfo> &out)
{
    auto bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) return;

    QSet<QString> existingNames;
    for (const auto &d : out)
        existingNames.insert(d.name.toLower());

    QDBusInterface mgr(QStringLiteral("org.bluez"),
                       QStringLiteral("/"),
                       QStringLiteral("org.freedesktop.DBus.ObjectManager"),
                       bus);
    if (!mgr.isValid()) return;

    QDBusMessage reply = mgr.call(QStringLiteral("GetManagedObjects"));
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return;

    const auto arg = reply.arguments().first().value<QDBusArgument>();
    arg.beginMap();
    while (!arg.atEnd()) {
        QDBusObjectPath objPath;
        QVariantMap ifaces;
        arg.beginMapEntry();
        arg >> objPath;

        // Parse inner map<string, map<string, variant>>
        QString devName;
        bool connected = false;
        int batteryPct = -1;

        arg.beginMap();
        while (!arg.atEnd()) {
            QString ifaceName;
            QVariantMap props;
            arg.beginMapEntry();
            arg >> ifaceName >> props;
            arg.endMapEntry();

            if (ifaceName == QStringLiteral("org.bluez.Device1")) {
                devName = props.value(QStringLiteral("Alias")).toString();
                if (devName.isEmpty()) devName = props.value(QStringLiteral("Name")).toString();
                connected = props.value(QStringLiteral("Connected")).toBool();
            } else if (ifaceName == QStringLiteral("org.bluez.Battery1")) {
                batteryPct = props.value(QStringLiteral("Percentage")).toInt();
            }
        }
        arg.endMap();
        arg.endMapEntry();

        if (connected && batteryPct >= 0 && !devName.isEmpty() && !existingNames.contains(devName.toLower())) {
            PeripheralBatteryInfo info;
            info.id = QStringLiteral("bluez:") + objPath.path();
            info.name = devName;
            info.kind = inferKindFromName(devName);
            info.transport = QStringLiteral("Bluetooth");
            info.percent = std::clamp(batteryPct, 0, 100);
            info.connected = true;
            out.append(info);
            existingNames.insert(devName.toLower());
        }
    }
    arg.endMap();
}

void LinuxDeviceBatteryProvider::scanHidrawReadOnly(QVector<PeripheralBatteryInfo> &out)
{
#ifdef Q_OS_LINUX
    QSet<QString> existingNames;
    for (const auto &d : out) existingNames.insert(d.name.toLower());

    QDir devDir(QStringLiteral("/dev"));
    const auto hidraws = devDir.entryList({ QStringLiteral("hidraw*") }, QDir::System);
    for (const auto &node : hidraws) {
        const QString devPath = QStringLiteral("/dev/") + node;
        // Strictly read-only, non-blocking: never writes commands or alters device state
        const int fd = ::open(devPath.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;

        hidraw_devinfo devinfo{};
        char nameBuf[256] = {};
        const bool okInfo = (::ioctl(fd, HIDIOCGRAWINFO, &devinfo) >= 0);
        const bool okName = (::ioctl(fd, HIDIOCGRAWNAME(sizeof(nameBuf) - 1), nameBuf) >= 0);
        if (!okInfo) {
            ::close(fd);
            continue;
        }

        const int vid = devinfo.vendor & 0xFFFF;
        const int pid = devinfo.product & 0xFFFF;
        const QString devName = okName ? QString::fromUtf8(nameBuf).trimmed() : node;

        // Apple Magic Mouse / Trackpad / Keyboard (Input Report 0x90 via HIDIOCGINPUT, strictly read-only)
        if ((vid == 0x004C || vid == 0x05AC) &&
            (pid == 0x0265 || pid == 0x0324 || pid == 0x0269 || pid == 0x0323 ||
             pid == 0x0267 || pid == 0x026C || pid == 0x029A || pid == 0x029C ||
             pid == 0x029F || pid == 0x0320 || pid == 0x0321 || pid == 0x0322)) {
            unsigned char buf[16] = {};
            buf[0] = 0x90;
#ifdef HIDIOCGINPUT
            if (::ioctl(fd, HIDIOCGINPUT(sizeof(buf)), buf) >= 3 && buf[0] == 0x90 && buf[2] <= 100) {
                if (!existingNames.contains(devName.toLower())) {
                    PeripheralBatteryInfo info;
                    info.id = QStringLiteral("hidraw:%1:%2").arg(vid, 4, 16, QLatin1Char('0')).arg(pid, 4, 16, QLatin1Char('0'));
                    info.name = devName.isEmpty() ? QStringLiteral("Apple Magic Device") : devName;
                    info.kind = inferKindFromName(info.name);
                    info.transport = QStringLiteral("HID (Apple)");
                    info.percent = buf[2];
                    info.charging = (buf[1] & 0x02) != 0;
                    info.connected = true;
                    out.append(info);
                    existingNames.insert(info.name.toLower());
                }
            }
#endif
        }
        ::close(fd);
    }
#else
    Q_UNUSED(out)
#endif
}

} // namespace Atoll
