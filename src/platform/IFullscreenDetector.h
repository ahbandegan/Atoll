#pragma once

#include <QObject>
#include <QString>

namespace Atoll {

class IFullscreenDetector : public QObject {
    Q_OBJECT
public:
    explicit IFullscreenDetector(QObject *parent = nullptr) : QObject(parent) {}
    ~IFullscreenDetector() override = default;

    virtual void start() = 0;
    virtual void stop() = 0;

signals:
    void stateChanged(bool fullscreen, bool maximized, const QString &activeAppName);
};

} // namespace Atoll
