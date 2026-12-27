#pragma once

#include "../IPlatformWindow.h"

namespace Atoll {

class WinPlatformWindow : public IPlatformWindow {
public:
    WinPlatformWindow() = default;
    ~WinPlatformWindow() override = default;

    void configureOverlayWindow(QWindow *window, const QString &edgePlacement) override;
    void setEdgePlacement(QWindow *window, const QString &edgePlacement) override;
    void setClickThrough(QWindow *window, bool enabled) override;
    void setInputRegion(QWindow *window, const QRect &rect) override;
    void setKeyboardInteractive(QWindow *window, bool interactive) override;
    QString platformBackendName() const override;
};

} // namespace Atoll
