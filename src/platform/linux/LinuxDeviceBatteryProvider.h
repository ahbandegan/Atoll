#pragma once

#include "../IDeviceBatteryProvider.h"

namespace Atoll {

// Strictly read-only peripheral battery scanner for Linux:
// 1. UPower via Qt DBus (covers kernel HID++ Logitech, Razer, Corsair, Apple Magic, Bluetooth, Wacom, controllers)
// 2. BlueZ org.bluez.Battery1 via Qt DBus (BLE GATT Battery Service & HFP Bluetooth headsets/earbuds/mice/keyboards)
// 3. Read-only /sys/class/power_supply peripheral entries + read-only /dev/hidraw Apple Magic / DualSense inspection
class LinuxDeviceBatteryProvider : public IDeviceBatteryProvider {
public:
    LinuxDeviceBatteryProvider() = default;
    ~LinuxDeviceBatteryProvider() override = default;

    QVector<PeripheralBatteryInfo> scanDevices() override;

private:
    void scanUPower(QVector<PeripheralBatteryInfo> &out);
    void scanBlueZ(QVector<PeripheralBatteryInfo> &out);
    void scanHidrawReadOnly(QVector<PeripheralBatteryInfo> &out);
    static QString inferKindFromName(const QString &name, int upowerType = -1);
};

} // namespace Atoll
