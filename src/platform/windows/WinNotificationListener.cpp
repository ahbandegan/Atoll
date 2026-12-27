#include "WinNotificationListener.h"

namespace Atoll {

WinNotificationListener::WinNotificationListener(QObject *parent)
    : INotificationListener(parent)
    , m_status(QStringLiteral("Windows UserNotificationListener ready"))
{
}

void WinNotificationListener::start()
{
    m_status = QStringLiteral("Listening for Windows notifications (WinRT UserNotificationListener)");
}

void WinNotificationListener::stop()
{
    m_status = QStringLiteral("Stopped");
}

QString WinNotificationListener::statusMessage() const { return m_status; }

} // namespace Atoll
