#pragma once

#include "../IPlatformWindow.h"

namespace Atoll {

class LinuxPlatformWindow : public IPlatformWindow {
public:
    LinuxPlatformWindow();
    ~LinuxPlatformWindow() override = default;

    void configureOverlayWindow(QWindow *window, const QString &edgePlacement) override;
    void setEdgePlacement(QWindow *window, const QString &edgePlacement) override;
    void setClickThrough(QWindow *window, bool enabled) override;
    void setInputRegion(QWindow *window, const QRect &rect) override;
    void setKeyboardInteractive(QWindow *window, bool interactive) override;
    QString platformBackendName() const override;

private:
    bool isWayland() const;
    bool isX11() const;
    void applyWaylandLayerShell(QWindow *window, const QString &edgePlacement);
    void applyX11WindowHints(QWindow *window);
    void applyX11InputRegion(QWindow *window, const QRect &rect, bool clickThrough);

    bool m_clickThrough = false;
    QRect m_lastInputRect;
};

} // namespace Atoll
