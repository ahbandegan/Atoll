#pragma once

#include <QRect>
#include <QString>

class QWindow;

namespace Atoll {

class IPlatformWindow {
public:
    virtual ~IPlatformWindow() = default;

    virtual void configureOverlayWindow(QWindow *window, const QString &edgePlacement) = 0;
    virtual void setEdgePlacement(QWindow *window, const QString &edgePlacement) = 0;
    virtual void setClickThrough(QWindow *window, bool enabled) = 0;
    virtual void setInputRegion(QWindow *window, const QRect &rect) = 0;
    virtual void setKeyboardInteractive(QWindow *window, bool interactive) = 0;
    virtual QString platformBackendName() const = 0;
};

} // namespace Atoll
