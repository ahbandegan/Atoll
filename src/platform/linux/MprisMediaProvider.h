#pragma once

#include "../IMediaProvider.h"
#include <QVector>

namespace Atoll {

class MprisMediaProvider : public IMediaProvider {
    Q_OBJECT
public:
    explicit MprisMediaProvider(QObject *parent = nullptr);
    ~MprisMediaProvider() override = default;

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
    QVector<MediaTrackInfo> pollMpris();
    static QVector<MediaTrackInfo> pollPulseAudioStreams(const QVector<MediaTrackInfo> &mprisPlayers);
    static QString extractLocalFileFromPid(int pid);
    static QString extractEmbeddedOrFolderArt(const QString &audioPath);
    static void parseCleanTitleArtist(const QString &rawName, QString &titleOut, QString &artistOut);

    QVector<MediaTrackInfo> m_players;
    bool m_polling = false;
};

} // namespace Atoll
