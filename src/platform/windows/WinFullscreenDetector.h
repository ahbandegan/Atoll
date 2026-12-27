#pragma once

#include "../IFullscreenDetector.h"
#include <QTimer>

namespace Atoll {

class WinFullscreenDetector : public IFullscreenDetector {
    Q_OBJECT
public:
    explicit WinFullscreenDetector(QObject *parent = nullptr);
    ~WinFullscreenDetector() override = default;

    void start() override;
    void stop() override;

private:
    void poll();

    QTimer m_timer;
    bool m_lastFullscreen = false;
    bool m_lastMaximized = false;
    QString m_lastApp;
};

} // namespace Atoll
