#include "WinDeviceBatteryProvider.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <xinput.h>
#endif

namespace Atoll {

QVector<PeripheralBatteryInfo> WinDeviceBatteryProvider::scanDevices()
{
    QVector<PeripheralBatteryInfo> out;
#ifdef Q_OS_WIN
    // Read-only XInput wireless controller battery query (matches BrimDeck XInputBattery)
    for (DWORD i = 0; i < 4; ++i) {
        XINPUT_BATTERY_INFORMATION bi{};
        if (XInputGetBatteryInformation(i, BATTERY_DEVTYPE_GAMEPAD, &bi) == ERROR_SUCCESS) {
            if (bi.BatteryType == BATTERY_TYPE_DISCONNECTED)
                continue;
            PeripheralBatteryInfo info;
            info.id = QStringLiteral("xinput:%1").arg(i);
            info.name = QStringLiteral("Xbox Controller #%1").arg(i + 1);
            info.kind = QStringLiteral("controller");
            info.transport = (bi.BatteryType == BATTERY_TYPE_WIRED) ? QStringLiteral("USB") : QStringLiteral("XInput");
            info.stepped = true;
            if (bi.BatteryType == BATTERY_TYPE_WIRED) {
                info.percent = 100;
                info.charging = true;
            } else {
                switch (bi.BatteryLevel) {
                case BATTERY_LEVEL_EMPTY:  info.percent = 10; break;
                case BATTERY_LEVEL_LOW:    info.percent = 40; break;
                case BATTERY_LEVEL_MEDIUM: info.percent = 70; break;
                case BATTERY_LEVEL_FULL:   info.percent = 100; break;
                default: info.percent = -1; break;
                }
            }
            out.append(info);
        }
    }
#endif
    return out;
}

} // namespace Atoll
