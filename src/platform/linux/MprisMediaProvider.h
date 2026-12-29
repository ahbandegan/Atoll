#pragma once

#include "../IMediaProvider.h"
#include <QMutex>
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
    void playQueueIndex(const QString &playerId, int index) override;

    static QString extractEmbeddedOrFolderArt(const QString &audioPath);
    static void parseCleanTitleArtist(const QString &rawName, QString &titleOut, QString &artistOut);

private:
    struct MpdEndpoint {
        bool isUnixSocket = false;
        QString host = QStringLiteral("127.0.0.1");
        int port = 6600;
        QString password;
        QString musicDirectory;
    };

    struct MpdQueueCache {
        int playlistVersion = -1;
        int windowStart = -1;
        int windowEnd = -1;
        QVariantList items;
    };

    void scheduleQuickPoll(int delayMs = 45);
    QVector<MediaTrackInfo> pollMpris();
    bool pollNativeMpd(MediaTrackInfo &outInfo);
    static MpdEndpoint resolveMpdEndpoint();
    static bool sendMpdCommands(const QStringList &commands, QList<QMap<QString, QString>> *parsedBlocks = nullptr);
    static QString fetchMpdProtocolArt(const MpdEndpoint &ep, const QString &mpdRelFile);
    static QVector<MediaTrackInfo> pollPulseAudioStreams(const QVector<MediaTrackInfo> &knownPlayers);
    static QString extractLocalFileFromPid(int pid);

    QVector<MediaTrackInfo> m_players;
    bool m_polling = false;
    bool m_repollQueued = false;

    mutable QMutex m_mpdCacheMutex;
    MpdQueueCache m_mpdQueueCache;
};

} // namespace Atoll
