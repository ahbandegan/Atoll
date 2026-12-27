#pragma once

#include "../IMediaProvider.h"

namespace Atoll {

// Windows SMTC adapter (uses WinRT GlobalSystemMediaTransportControls when compiled with C++/WinRT,
// with graceful media-key fallback so MinGW/MSVC builds compile cleanly without extra NuGet dependencies).
class SmtcMediaProvider : public IMediaProvider {
    Q_OBJECT
public:
    explicit SmtcMediaProvider(QObject *parent = nullptr);
    ~SmtcMediaProvider() override = default;

    void poll() override;
    QVector<MediaTrackInfo> players() const override;
    void playPause(const QString &playerId) override;
    void next(const QString &playerId) override;
    void previous(const QString &playerId) override;
    void seek(const QString &playerId, double positionSec) override;
    void setVolume(const QString &playerId, double volume) override;
    void toggleShuffle(const QString &playerId) override;
    void cycleLoopStatus(const QString &playerId) override;

private:
    QVector<MediaTrackInfo> m_players;
};

} // namespace Atoll
