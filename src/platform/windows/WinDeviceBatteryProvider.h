#pragma once

#include "../IDeviceBatteryProvider.h"

namespace Atoll {

class WinDeviceBatteryProvider : public IDeviceBatteryProvider {
public:
    WinDeviceBatteryProvider() = default;
    ~WinDeviceBatteryProvider() override = default;

    QVector<PeripheralBatteryInfo> scanDevices() override;
};

} // namespace Atoll
