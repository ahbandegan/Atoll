#pragma once

#include "../IFullscreenDetector.h"
#include <QTimer>

namespace Atoll {

class LinuxFullscreenDetector : public IFullscreenDetector {
    Q_OBJECT
public:
    explicit LinuxFullscreenDetector(QObject *parent = nullptr);
    ~LinuxFullscreenDetector() override = default;

    void start() override;
    void stop() override;

private:
    void pollActiveWindow();

    QTimer m_timer;
    bool m_lastFullscreen = false;
    bool m_lastMaximized = false;
    QString m_lastApp;
};

} // namespace Atoll
