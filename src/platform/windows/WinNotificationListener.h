#pragma once

#include "../INotificationListener.h"

namespace Atoll {

class WinNotificationListener : public INotificationListener {
    Q_OBJECT
public:
    explicit WinNotificationListener(QObject *parent = nullptr);
    ~WinNotificationListener() override = default;

    void start() override;
    void stop() override;
    QString statusMessage() const override;

private:
    QString m_status;
};

} // namespace Atoll
