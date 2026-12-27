#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <memory>

#include "../platform/IMediaProvider.h"

namespace Atoll {

class AppController;
class SettingsManager;

struct LyricLineItem {
    double seconds = 0.0;
    QString text;
};

class MediaModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasActivePlayer READ hasActivePlayer NOTIFY updated)
    Q_PROPERTY(QString playerId READ playerId NOTIFY updated)
    Q_PROPERTY(QString playerName READ playerName NOTIFY updated)
    Q_PROPERTY(QString title READ title NOTIFY updated)
    Q_PROPERTY(QString artist READ artist NOTIFY updated)
    Q_PROPERTY(QString album READ album NOTIFY updated)
    Q_PROPERTY(QString artUrl READ artUrl NOTIFY updated)
    Q_PROPERTY(QColor coverAccentColor READ coverAccentColor NOTIFY updated)
    Q_PROPERTY(bool playing READ playing NOTIFY updated)
    Q_PROPERTY(bool canSeek READ canSeek NOTIFY updated)
    Q_PROPERTY(double positionSec READ positionSec NOTIFY positionTicked)
    Q_PROPERTY(double durationSec READ durationSec NOTIFY updated)
    Q_PROPERTY(QString positionText READ positionText NOTIFY positionTicked)
    Q_PROPERTY(QString durationText READ durationText NOTIFY updated)
    Q_PROPERTY(double volume READ volume NOTIFY updated)
    Q_PROPERTY(bool shuffle READ shuffle NOTIFY updated)
    Q_PROPERTY(QString loopStatus READ loopStatus NOTIFY updated)
    Q_PROPERTY(QString pinnedPlayerId READ pinnedPlayerId NOTIFY updated)
    Q_PROPERTY(QVariantList availablePlayers READ availablePlayers NOTIFY updated)

    // Lyrics & Visuals
    Q_PROPERTY(QString prevLyric READ prevLyric NOTIFY positionTicked)
    Q_PROPERTY(QString currentLyric READ currentLyric NOTIFY positionTicked)
    Q_PROPERTY(QString nextLyric READ nextLyric NOTIFY positionTicked)
    Q_PROPERTY(QString lyricSource READ lyricSource NOTIFY updated)
    Q_PROPERTY(double lyricOffsetSec READ lyricOffsetSec WRITE setLyricOffsetSec NOTIFY updated)
    Q_PROPERTY(QString backgroundStyle READ backgroundStyle WRITE setBackgroundStyle NOTIFY updated) // none | blur | glow
    Q_PROPERTY(QString equalizerMode READ equalizerMode WRITE setEqualizerMode NOTIFY updated)       // reactive | spectrum
    Q_PROPERTY(QVariantList equalizerBars READ equalizerBars NOTIFY equalizerTicked)

public:
    explicit MediaModule(SettingsManager *settings,
                         AppController *controller,
                         std::unique_ptr<IMediaProvider> provider,
                         QObject *parent = nullptr);

    bool hasActivePlayer() const;
    QString playerId() const;
    QString playerName() const;
    QString title() const;
    QString artist() const;
    QString album() const;
    QString artUrl() const;
    QColor coverAccentColor() const;
    bool playing() const;
    bool canSeek() const;
    double positionSec() const;
    double durationSec() const;
    QString positionText() const;
    QString durationText() const;
    double volume() const;
    bool shuffle() const;
    QString loopStatus() const;
    QString pinnedPlayerId() const;
    QVariantList availablePlayers() const;

    QString prevLyric() const;
    QString currentLyric() const;
    QString nextLyric() const;
    QString lyricSource() const;
    double lyricOffsetSec() const;
    void setLyricOffsetSec(double sec);
    QString backgroundStyle() const;
    void setBackgroundStyle(const QString &style);
    QString equalizerMode() const;
    void setEqualizerMode(const QString &mode);
    QVariantList equalizerBars() const;

    Q_INVOKABLE void playPause();
    Q_INVOKABLE void nextTrack();
    Q_INVOKABLE void previousTrack();
    Q_INVOKABLE void seekTo(double seconds);
    Q_INVOKABLE void adjustVolume(double delta);
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void cycleLoop();
    Q_INVOKABLE void selectPlayer(const QString &playerId);
    Q_INVOKABLE void cyclePlayer();
    Q_INVOKABLE void togglePinCurrentPlayer();
    Q_INVOKABLE void ignorePlayer(const QString &playerName);

signals:
    void updated();
    void positionTicked();
    void equalizerTicked();

private:
    void onPlayersUpdated();
    void tickPlaybackAndEq();
    void loadLyricsForTrack(const MediaTrackInfo &track);
    bool loadLocalLrc(const QString &audioFilePath);
    void fetchLrcLib(const MediaTrackInfo &track);
    void parseLrcText(const QString &lrc, const QString &source);
    void extractCoverColor(const QString &artUrl);
    void updateActiveLyricLines();
    static QString formatTime(double seconds);

    SettingsManager *m_settings = nullptr;
    AppController *m_controller = nullptr;
    std::unique_ptr<IMediaProvider> m_provider;
    QNetworkAccessManager m_nam;

    QTimer m_pollTimer;
    QTimer m_animTimer;
    QElapsedTimer m_posClock;

    QVector<MediaTrackInfo> m_players;
    MediaTrackInfo m_current;
    bool m_hasActive = false;
    QString m_selectedPlayerId;
    QString m_pinnedPlayerId;
    QStringList m_ignoredPlayers;

    double m_interpolatedPos = 0.0;
    QString m_lastTrackKey;
    QString m_lastArtUrl;
    QColor m_coverAccentColor = QColor(QStringLiteral("#CBA6F7"));

    QVector<LyricLineItem> m_lyrics;
    QString m_lyricSource;
    QString m_prevLyric;
    QString m_currentLyric;
    QString m_nextLyric;
    double m_lyricOffsetSec = 0.0;

    QString m_backgroundStyle = QStringLiteral("glow");
    QString m_equalizerMode = QStringLiteral("reactive");
    QVariantList m_eqBars;
    double m_eqPhase = 0.0;
};

} // namespace Atoll
