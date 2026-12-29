#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace Atoll {

struct MediaTrackInfo {
    QString playerId;
    QString playerName;
    QString title;
    QString artist;
    QString album;
    QString artUrl;
    QString localFilePath;
    QString qualityText;
    bool playing = false;
    bool canSeek = false;
    double positionSec = 0.0;
    double durationSec = 0.0;
    double volume = 1.0;
    bool shuffle = false;
    QString loopStatus = QStringLiteral("None"); // None | Track | Playlist
    QVariantList queueItems;
    int queueCursor = -1;
    int queueTotalCount = 0;
};

class IMediaProvider : public QObject {
    Q_OBJECT
public:
    explicit IMediaProvider(QObject *parent = nullptr) : QObject(parent) {}
    ~IMediaProvider() override = default;

    virtual void poll() = 0;
    virtual QVector<MediaTrackInfo> players() const = 0;
    virtual void playPause(const QString &playerId) = 0;
    virtual void next(const QString &playerId) = 0;
    virtual void previous(const QString &playerId) = 0;
    virtual void seek(const QString &playerId, double positionSec) = 0;
    virtual void setVolume(const QString &playerId, double volume) = 0;
    virtual void toggleShuffle(const QString &playerId) = 0;
    virtual void cycleLoopStatus(const QString &playerId) = 0;
    virtual void playQueueIndex(const QString &playerId, int index)
    {
        Q_UNUSED(playerId)
        Q_UNUSED(index)
    }

signals:
    void playersUpdated();
};

} // namespace Atoll
