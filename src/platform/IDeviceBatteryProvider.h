#pragma once

#include <QString>
#include <QVector>

namespace Atoll {

struct PeripheralBatteryInfo {
    QString id;
    QString name;
    QString kind;        // mouse | keyboard | headset | earbuds | controller | pen | phone | other
    QString transport;   // Bluetooth | UPower | HID 2.4GHz | USB | XInput
    int percent = -1;    // -1 means no battery reported
    int leftPercent = -1;
    int rightPercent = -1;
    int casePercent = -1;
    bool charging = false;
    bool connected = true;
    bool stepped = false;
    bool asleep = false;
};

class IDeviceBatteryProvider {
public:
    virtual ~IDeviceBatteryProvider() = default;
    virtual QVector<PeripheralBatteryInfo> scanDevices() = 0;
};

} // namespace Atoll
