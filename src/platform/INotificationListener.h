#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>

namespace Atoll {

struct OsNotification {
    QString id;
    QString appName;
    QString appId;
    QString title;
    QString body;
    QString category; // message | mail | task | info | call
    QDateTime timestamp;
};

class INotificationListener : public QObject {
    Q_OBJECT
public:
    explicit INotificationListener(QObject *parent = nullptr) : QObject(parent) {}
    ~INotificationListener() override = default;

    virtual void start() = 0;
    virtual void stop() = 0;
    virtual QString statusMessage() const = 0;

signals:
    void notificationReceived(const Atoll::OsNotification &notification);
};

} // namespace Atoll
