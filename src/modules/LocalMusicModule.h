#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QSqlDatabase>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#ifdef ATOLL_HAS_MULTIMEDIA
#include <QAudioDevice>
#include <QAudioOutput>
#include <QMediaDevices>
#include <QMediaPlayer>
#endif

namespace Atoll {

class AppController;
class SettingsManager;

struct LocalTrack {
    QString id;
    QString filePath;
    QString folderPath;
    QString title;
    QString artist;
    QString album;
    QString albumKey;
    QString artUrl;
    QString embeddedLyrics;
    int trackNumber = 0;
    int discNumber = 1;
    double durationSec = 0.0;
    qint64 fileSize = 0;
    qint64 modifiedMs = 0;
    qint64 addedMs = 0;
};

struct LocalLyricLine {
    double seconds = -1.0;
    QString text;
    bool isRtl = false;
};

struct TrackListenStat {
    int plays = 0;
    double totalSeconds = 0.0;
    qint64 lastPlayedMs = 0;
};

class LocalMusicModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY stateChanged)
    Q_PROPERTY(bool hasLibrary READ hasLibrary NOTIFY libraryChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY libraryChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY libraryChanged)
    Q_PROPERTY(int trackCount READ trackCount NOTIFY libraryChanged)
    Q_PROPERTY(QString defaultMusicDir READ defaultMusicDir CONSTANT)
    Q_PROPERTY(bool hasDefaultMusicDir READ hasDefaultMusicDir CONSTANT)

    // Active local track playback state
    Q_PROPERTY(bool hasCurrentTrack READ hasCurrentTrack NOTIFY stateChanged)
    Q_PROPERTY(QString currentTrackId READ currentTrackId NOTIFY stateChanged)
    Q_PROPERTY(QString title READ title NOTIFY stateChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY stateChanged)
    Q_PROPERTY(QString album READ album NOTIFY stateChanged)
    Q_PROPERTY(QString artUrl READ artUrl NOTIFY stateChanged)
    Q_PROPERTY(QString qualityText READ qualityText NOTIFY stateChanged)
    Q_PROPERTY(QColor coverAccentColor READ coverAccentColor NOTIFY stateChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(bool favorite READ isCurrentFavorite NOTIFY stateChanged)
    Q_PROPERTY(double positionSec READ positionSec NOTIFY positionTicked)
    Q_PROPERTY(double durationSec READ durationSec NOTIFY stateChanged)
    Q_PROPERTY(QString positionText READ positionText NOTIFY positionTicked)
    Q_PROPERTY(QString remainingText READ remainingText NOTIFY positionTicked)
    Q_PROPERTY(QString durationText READ durationText NOTIFY stateChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY stateChanged)
    Q_PROPERTY(bool shuffle READ shuffle NOTIFY stateChanged)
    Q_PROPERTY(QString repeatMode READ repeatMode NOTIFY stateChanged) // Off | List | Track

    // Lyrics (full scrollable list + active index for smooth edge-faded scrolling)
    Q_PROPERTY(bool hasLyrics READ hasLyrics NOTIFY lyricsChanged)
    Q_PROPERTY(QVariantList lyricsLines READ lyricsLines NOTIFY lyricsChanged)
    Q_PROPERTY(int currentLyricIndex READ currentLyricIndex NOTIFY positionTicked)
    Q_PROPERTY(QString currentLyric READ currentLyric NOTIFY positionTicked)
    Q_PROPERTY(QString prevLyric READ prevLyric NOTIFY positionTicked)
    Q_PROPERTY(QString nextLyric READ nextLyric NOTIFY positionTicked)

    // Library Browsing, Albums Carousel & Scrollable Queue Ribbon
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY libraryChanged)
    Q_PROPERTY(QString activeCategory READ activeCategory WRITE setActiveCategory NOTIFY libraryChanged)
    Q_PROPERTY(QString activeGroup READ activeGroup WRITE setActiveGroup NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList filteredTracks READ filteredTracks NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList albums READ albums NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList artists READ artists NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList folders READ folders NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY libraryChanged)
    Q_PROPERTY(QVariantList queueItems READ queueItems NOTIFY queueChanged)
    Q_PROPERTY(int queueCursor READ queueCursor NOTIFY queueChanged)
    Q_PROPERTY(QVariantMap recapStats READ recapStats NOTIFY statsChanged)

    // Sleep Timer & Audio Output Switcher (Orbit parity)
    Q_PROPERTY(bool sleepActive READ sleepActive NOTIFY sleepChanged)
    Q_PROPERTY(QString sleepMode READ sleepMode NOTIFY sleepChanged) // "" | Time | Track | Album | Queue
    Q_PROPERTY(QString sleepRemainingText READ sleepRemainingText NOTIFY sleepChanged)
    Q_PROPERTY(QVariantList audioOutputs READ audioOutputs NOTIFY audioOutputsChanged)
    Q_PROPERTY(QString activeOutputId READ activeOutputId NOTIFY audioOutputsChanged)

public:
    explicit LocalMusicModule(SettingsManager *settings,
                              AppController *controller,
                              QObject *parent = nullptr);
    ~LocalMusicModule() override;

    bool selected() const;
    void setSelected(bool sel);
    bool hasLibrary() const;
    bool scanning() const;
    QString statusText() const;
    int trackCount() const;
    QString defaultMusicDir() const;
    bool hasDefaultMusicDir() const;

    bool hasCurrentTrack() const;
    QString currentTrackId() const;
    QString title() const;
    QString artist() const;
    QString album() const;
    QString artUrl() const;
    QString qualityText() const;
    QColor coverAccentColor() const;
    bool playing() const;
    bool isCurrentFavorite() const;
    double positionSec() const;
    double durationSec() const;
    QString positionText() const;
    QString remainingText() const;
    QString durationText() const;
    double volume() const;
    void setVolume(double vol);
    bool shuffle() const;
    QString repeatMode() const;

    bool hasLyrics() const;
    QVariantList lyricsLines() const;
    int currentLyricIndex() const;
    QString currentLyric() const;
    QString prevLyric() const;
    QString nextLyric() const;

    QString searchQuery() const;
    void setSearchQuery(const QString &q);
    QString activeCategory() const;
    void setActiveCategory(const QString &cat);
    QString activeGroup() const;
    void setActiveGroup(const QString &grp);

    QVariantList filteredTracks() const;
    QVariantList albums() const;
    QVariantList artists() const;
    QVariantList folders() const;
    QVariantList playlists() const;
    QVariantList queueItems() const;
    int queueCursor() const;
    QVariantMap recapStats() const;

    bool sleepActive() const;
    QString sleepMode() const;
    QString sleepRemainingText() const;
    QVariantList audioOutputs() const;
    QString activeOutputId() const;

    // Folder & Library management
    Q_INVOKABLE void addFolderDialog();
    Q_INVOKABLE void addDefaultMusicFolder();
    Q_INVOKABLE void addFolder(const QString &folderPath);
    Q_INVOKABLE void removeFolder(const QString &folderPath);
    Q_INVOKABLE void rescan();

    // Playback controls
    Q_INVOKABLE void playPause();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void nextTrack();
    Q_INVOKABLE void previousTrack();
    Q_INVOKABLE void seekTo(double seconds);
    Q_INVOKABLE void adjustVolume(double delta);
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void cycleRepeat();
    Q_INVOKABLE void toggleFavorite(const QString &trackId = {});

    // Library & Queue actions
    Q_INVOKABLE void playTrack(const QString &trackId);
    Q_INVOKABLE void playAlbum(const QString &albumKey);
    Q_INVOKABLE void playArtist(const QString &artistName);
    Q_INVOKABLE void playFolder(const QString &folderPath);
    Q_INVOKABLE void playPlaylist(const QString &playlistName);
    Q_INVOKABLE void playSmartMix(const QString &mixId);
    Q_INVOKABLE void playQueueIndex(int idx);
    Q_INVOKABLE void enqueueNext(const QString &trackId);
    Q_INVOKABLE void enqueueEnd(const QString &trackId);
    Q_INVOKABLE void removeFromQueue(int idx);
    Q_INVOKABLE void clearQueue();

    // Playlists
    Q_INVOKABLE void createPlaylist(const QString &name);
    Q_INVOKABLE void deletePlaylist(const QString &name);
    Q_INVOKABLE void addTrackToPlaylist(const QString &playlistName, const QString &trackId);
    Q_INVOKABLE void removeTrackFromPlaylist(const QString &playlistName, const QString &trackId);

    // Sleep timer & Audio outputs
    Q_INVOKABLE void startSleepMinutes(int minutes);
    Q_INVOKABLE void startSleepMode(const QString &mode); // Track | Album | Queue
    Q_INVOKABLE void cancelSleep();
    Q_INVOKABLE void refreshAudioOutputs();
    Q_INVOKABLE bool selectAudioOutput(const QString &outputId);

    // Notify local player when an external app starts playing
    void onExternalPlaybackStarted();

signals:
    void stateChanged();
    void positionTicked();
    void lyricsChanged();
    void libraryChanged();
    void queueChanged();
    void statsChanged();
    void sleepChanged();
    void audioOutputsChanged();
    void externalSleepPauseRequested();

private:
    void initDatabase();
    void loadFromDatabase();
    void saveStateToDatabase();
    void saveTracksToDatabase();
    void watchFolders();
    void startQueueFromIds(const QStringList &ids, int startIndex);
    void loadTrackAtCursor(bool autoPlay, double resumePosSec = 0.0);
    void loadLyricsForCurrent();
    void updateActiveLyric();
    void extractCoverColor(const QString &artUrl);
    void recordListeningDelta(double deltaSec);
    void applySmartShuffle(int keepPrefixCount);
    void tickSleepAndFade();
    void onMediaFinished();
    void announce(const QString &title, const QString &body = {}, const QString &icon = QStringLiteral("media"));

    static QString normalizeSearch(const QString &s);
    static QString formatTime(double seconds);
    static bool readAudioMetadata(const QString &filePath, const QString &artCacheDir, LocalTrack &out);
    static QString findFolderCover(const QString &dirPath);
    static QVector<LocalLyricLine> parseLrc(const QString &raw);

    SettingsManager *m_settings = nullptr;
    AppController *m_controller = nullptr;

    QSqlDatabase m_db;
    QString m_dbConnName;
    QString m_dataDir;
    QString m_artCacheDir;
    QFileSystemWatcher m_watcher;
    QTimer m_rescanDebounce;
    QTimer m_tickTimer;

#ifdef ATOLL_HAS_MULTIMEDIA
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOutput = nullptr;
    QMediaDevices m_mediaDevices;
    int m_lastOutputCount = 0;
#endif

    bool m_selected = false;
    bool m_scanning = false;
    QString m_statusText;

    QVector<LocalTrack> m_tracks;
    QHash<QString, int> m_trackIndexById;
    QStringList m_queue;
    QStringList m_originalQueue;
    int m_cursor = 0;
    QString m_currentTrackId;
    double m_positionSec = 0.0;
    double m_durationSec = 0.0;
    double m_volume = 0.85;
    bool m_playing = false;
    bool m_shuffle = false;
    QString m_repeatMode = QStringLiteral("Off"); // Off | List | Track
    QColor m_coverAccentColor = QColor(QStringLiteral("#CBA6F7"));

    QSet<QString> m_favorites;
    QHash<QString, QStringList> m_playlists;
    QHash<QString, TrackListenStat> m_stats;
    double m_pendingListenAccumSec = 0.0;

    QVector<LocalLyricLine> m_lyrics;
    int m_currentLyricIdx = -1;

    QString m_searchQuery;
    QString m_activeCategory = QStringLiteral("songs"); // songs | albums | artists | folders | favorites | playlists | mixes | recap
    QString m_activeGroup;

    // Sleep timer
    QString m_sleepMode; // "" | Time | Track | Album | Queue
    qint64 m_sleepEndMs = 0;

    // Audio outputs
    QVariantList m_audioOutputs;
    QString m_activeOutputId;
};

} // namespace Atoll
