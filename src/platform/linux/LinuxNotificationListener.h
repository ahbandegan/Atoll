#pragma once

#include "../INotificationListener.h"
#include <QProcess>

namespace Atoll {

// Monitors org.freedesktop.Notifications Notify calls on the Linux session D-Bus
// via a non-intrusive monitor stream (never replaces the desktop notification daemon).
class LinuxNotificationListener : public INotificationListener {
    Q_OBJECT
public:
    explicit LinuxNotificationListener(QObject *parent = nullptr);
    ~LinuxNotificationListener() override;

    void start() override;
    void stop() override;
    QString statusMessage() const override;

private:
    void onMonitorOutput();

    QProcess m_monitorProc;
    QString m_buffer;
    QString m_status = QStringLiteral("Stopped");
    bool m_inNotify = false;
    QStringList m_notifyStrings;
};

} // namespace Atoll
