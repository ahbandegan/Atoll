#include "LocalMusicModule.h"
#include "MediaModule.h"
#include "../core/AppController.h"
#include "../core/LocalizationManager.h"
#include "../core/SettingsManager.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUrl>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>
#include <cmath>

namespace Atoll {

namespace {

static const QSet<QString> kAudioExtensions = {
    QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("wav"),
    QStringLiteral("m4a"), QStringLiteral("aac"), QStringLiteral("ogg"),
    QStringLiteral("opus"), QStringLiteral("wma"), QStringLiteral("aiff"),
    QStringLiteral("aif")
};

quint32 readBE32(const QByteArray &b, int pos)
{
    return (static_cast<quint32>(static_cast<quint8>(b[pos])) << 24)
         | (static_cast<quint32>(static_cast<quint8>(b[pos + 1])) << 16)
         | (static_cast<quint32>(static_cast<quint8>(b[pos + 2])) << 8)
         | static_cast<quint32>(static_cast<quint8>(b[pos + 3]));
}

quint32 readBE24(const QByteArray &b, int pos)
{
    return (static_cast<quint32>(static_cast<quint8>(b[pos])) << 16)
         | (static_cast<quint32>(static_cast<quint8>(b[pos + 1])) << 8)
         | static_cast<quint32>(static_cast<quint8>(b[pos + 2]));
}

quint16 readBE16(const QByteArray &b, int pos)
{
    return static_cast<quint16>((static_cast<quint16>(static_cast<quint8>(b[pos])) << 8)
         | static_cast<quint16>(static_cast<quint8>(b[pos + 1])));
}

QByteArray removeId3Unsync(const QByteArray &in)
{
    QByteArray out;
    out.reserve(in.size());
    for (int i = 0; i < in.size(); ++i) {
        out.append(in[i]);
        if (static_cast<quint8>(in[i]) == 0xFF && i + 1 < in.size() && static_cast<quint8>(in[i + 1]) == 0x00)
            ++i;
    }
    return out;
}

// Fast pure-C++ MPEG audio duration estimator (handles Xing/Info/VBRI VBR headers + CBR bitrate)
double estimateMpegDurationSec(QFile &f, qint64 audioStartOffset, qint64 totalFileSize)
{
    if (audioStartOffset < 0 || audioStartOffset >= totalFileSize)
        return 0.0;
    f.seek(audioStartOffset);
    const QByteArray buf = f.read(16384);
    for (int i = 0; i + 4 < buf.size(); ++i) {
        if (static_cast<quint8>(buf[i]) != 0xFF || (static_cast<quint8>(buf[i + 1]) & 0xE0) != 0xE0)
            continue;
        const quint8 b1 = static_cast<quint8>(buf[i + 1]);
        const quint8 b2 = static_cast<quint8>(buf[i + 2]);
        const quint8 b3 = static_cast<quint8>(buf[i + 3]);

        const int verBits = (b1 >> 3) & 0x03;   // 3=MPEG1, 2=MPEG2, 0=MPEG2.5
        const int layerBits = (b1 >> 1) & 0x03; // 1=Layer3, 2=Layer2, 3=Layer1
        const int brIdx = (b2 >> 4) & 0x0F;
        const int srIdx = (b2 >> 2) & 0x03;
        if (verBits == 1 || layerBits == 0 || brIdx == 0 || brIdx == 15 || srIdx == 3)
            continue;

        static constexpr int srTable[4][3] = {
            { 11025, 12000, 8000 },  // MPEG 2.5
            { 0, 0, 0 },
            { 22050, 24000, 16000 }, // MPEG 2
            { 44100, 48000, 32000 }  // MPEG 1
        };
        static constexpr int brMpeg1L3[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
        static constexpr int brMpeg2L3[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };

        const int sampleRate = srTable[verBits][srIdx];
        const int bitrateKbps = (verBits == 3) ? brMpeg1L3[brIdx] : brMpeg2L3[brIdx];
        if (sampleRate <= 0 || bitrateKbps <= 0)
            continue;

        const int samplesPerFrame = (verBits == 3) ? 1152 : 576;
        const bool isMono = ((b3 >> 6) & 0x03) == 3;
        const int sideInfoLen = (verBits == 3) ? (isMono ? 17 : 32) : (isMono ? 9 : 17);

        // Check Xing / Info VBR header
        const int xingPos = i + 4 + sideInfoLen;
        if (xingPos + 12 <= buf.size()) {
            const QByteArray xTag = buf.mid(xingPos, 4);
            if (xTag == "Xing" || xTag == "Info") {
                const quint32 flags = readBE32(buf, xingPos + 4);
                if ((flags & 0x01) != 0 && xingPos + 12 <= buf.size()) {
                    const quint32 totalFrames = readBE32(buf, xingPos + 8);
                    if (totalFrames > 0)
                        return static_cast<double>(totalFrames) * samplesPerFrame / sampleRate;
                }
            }
        }
        // Check VBRI header
        const int vbriPos = i + 4 + 32;
        if (vbriPos + 18 <= buf.size() && buf.mid(vbriPos, 4) == "VBRI") {
            const quint32 totalFrames = readBE32(buf, vbriPos + 14);
            if (totalFrames > 0)
                return static_cast<double>(totalFrames) * samplesPerFrame / sampleRate;
        }

        // CBR calculation
        const qint64 audioBytes = std::max<qint64>(0, totalFileSize - (audioStartOffset + i));
        return static_cast<double>(audioBytes) * 8.0 / (bitrateKbps * 1000.0);
    }
    return 0.0;
}

QProcessEnvironment cLocaleProcEnv()
{
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    env.insert(QStringLiteral("LANG"), QStringLiteral("C"));
    return env;
}

quint32 readSyncSafe32(const QByteArray &b, int pos)
{
    return ((static_cast<quint32>(static_cast<quint8>(b[pos])) & 0x7F) << 21)
         | ((static_cast<quint32>(static_cast<quint8>(b[pos + 1])) & 0x7F) << 14)
         | ((static_cast<quint32>(static_cast<quint8>(b[pos + 2])) & 0x7F) << 7)
         | (static_cast<quint32>(static_cast<quint8>(b[pos + 3])) & 0x7F);
}

quint32 readLE32(const QByteArray &b, int pos)
{
    return static_cast<quint32>(static_cast<quint8>(b[pos]))
         | (static_cast<quint32>(static_cast<quint8>(b[pos + 1])) << 8)
         | (static_cast<quint32>(static_cast<quint8>(b[pos + 2])) << 16)
         | (static_cast<quint32>(static_cast<quint8>(b[pos + 3])) << 24);
}

QString decodeId3Text(quint8 encoding, const QByteArray &payload)
{
    if (payload.isEmpty())
        return {};
    if (encoding == 0) {
        return QString::fromLatin1(payload).remove(QChar('\0')).trimmed();
    }
    if (encoding == 3) {
        return QString::fromUtf8(payload).remove(QChar('\0')).trimmed();
    }
    if (encoding == 1 || encoding == 2) {
        int start = 0;
        bool bigEndian = (encoding == 2);
        if (payload.size() >= 2) {
            const quint8 b0 = static_cast<quint8>(payload[0]);
            const quint8 b1 = static_cast<quint8>(payload[1]);
            if (b0 == 0xFF && b1 == 0xFE) { bigEndian = false; start = 2; }
            else if (b0 == 0xFE && b1 == 0xFF) { bigEndian = true; start = 2; }
        }
        QString out;
        out.reserve((payload.size() - start) / 2);
        for (int i = start; i + 1 < payload.size(); i += 2) {
            const quint16 ch = bigEndian
                ? ((static_cast<quint16>(static_cast<quint8>(payload[i])) << 8) | static_cast<quint8>(payload[i + 1]))
                : ((static_cast<quint16>(static_cast<quint8>(payload[i + 1])) << 8) | static_cast<quint8>(payload[i]));
            if (ch == 0) break;
            out.append(QChar(ch));
        }
        return out.trimmed();
    }
    return QString::fromUtf8(payload).remove(QChar('\0')).trimmed();
}

QString saveArtBytes(const QByteArray &imgData, const QString &artCacheDir, const QString &trackId)
{
    if (imgData.size() < 32 || imgData.size() > 20 * 1024 * 1024)
        return {};
    int imgOff = imgData.indexOf("\xFF\xD8\xFF");
    if (imgOff < 0) imgOff = imgData.indexOf("\x89PNG");
    if (imgOff < 0) imgOff = imgData.indexOf("RIFF");
    const QByteArray slice = (imgOff > 0) ? imgData.mid(imgOff) : imgData;

    QImage img;
    if (!img.loadFromData(slice))
        return {};
    if (img.width() > 420 || img.height() > 420)
        img = img.scaled(420, 420, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QDir().mkpath(artCacheDir);
    const QString outPath = artCacheDir + QStringLiteral("/") + trackId.left(24) + QStringLiteral(".jpg");
    if (img.save(outPath, "JPG", 88))
        return QUrl::fromLocalFile(outPath).toString();
    return {};
}

} // namespace

LocalMusicModule::LocalMusicModule(SettingsManager *settings,
                                   AppController *controller,
                                   QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
    , m_dbConnName(QStringLiteral("atoll_local_music_db"))
{
    const QString baseData = m_settings ? m_settings->dataDir() : QDir::tempPath();
    m_dataDir = baseData + QStringLiteral("/local_music");
    m_artCacheDir = m_dataDir + QStringLiteral("/art");
    QDir().mkpath(m_artCacheDir);

#ifdef ATOLL_HAS_MULTIMEDIA
    m_audioOutput = new QAudioOutput(this);
    m_audioOutput->setVolume(static_cast<float>(m_volume));
    m_player = new QMediaPlayer(this);
    m_player->setAudioOutput(m_audioOutput);

    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 posMs) {
        const double nextSec = posMs / 1000.0;
        const double delta = nextSec - m_positionSec;
        if (m_playing && delta > 0.0 && delta < 3.0)
            recordListeningDelta(delta);
        m_positionSec = nextSec;
        updateActiveLyric();
        emit positionTicked();
    });
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 durMs) {
        if (durMs > 0) {
            m_durationSec = durMs / 1000.0;
            const int idx = m_trackIndexById.value(m_currentTrackId, -1);
            if (idx >= 0 && m_tracks[idx].durationSec <= 0.1)
                m_tracks[idx].durationSec = m_durationSec;
            emit stateChanged();
        }
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState st) {
        const bool nowPlaying = (st == QMediaPlayer::PlayingState);
        if (nowPlaying != m_playing) {
            m_playing = nowPlaying;
            emit stateChanged();
        }
    });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus st) {
        if (st == QMediaPlayer::EndOfMedia)
            onMediaFinished();
    });

    m_lastOutputCount = m_mediaDevices.audioOutputs().size();
    connect(&m_mediaDevices, &QMediaDevices::audioOutputsChanged, this, [this]() {
        const int newCount = m_mediaDevices.audioOutputs().size();
        const bool unplugged = newCount < m_lastOutputCount;
        m_lastOutputCount = newCount;
        refreshAudioOutputs();
        if (unplugged && m_playing && (!m_settings || m_settings->localMusicPauseOnUnplug())) {
            pause();
            announce(m_settings && m_settings->language() == QStringLiteral("fa")
                         ? QStringLiteral("هدفون قطع شد · پخش متوقف شد")
                         : QStringLiteral("Output disconnected · Paused"),
                     {}, QStringLiteral("headset"));
        }
    });
#endif

    initDatabase();
    loadFromDatabase();
    refreshAudioOutputs();
    watchFolders();

    m_rescanDebounce.setSingleShot(true);
    m_rescanDebounce.setInterval(1200);
    connect(&m_rescanDebounce, &QTimer::timeout, this, &LocalMusicModule::rescan);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this]() {
        m_rescanDebounce.start();
    });

    m_tickTimer.setInterval(500);
    connect(&m_tickTimer, &QTimer::timeout, this, &LocalMusicModule::tickSleepAndFade);
    m_tickTimer.start();

    if (m_settings) {
        connect(m_settings, &SettingsManager::settingUpdated, this, [this](const QString &key) {
            if (key == QStringLiteral("localMusicFolders")
                || key == QStringLiteral("localMusicRecursive")
                || key == QStringLiteral("localMusicDedupe")
                || key == QStringLiteral("localMusicSkipShort")) {
                watchFolders();
                rescan();
            }
        });
    }

    if (m_tracks.isEmpty() && m_settings && !m_settings->localMusicFolders().isEmpty())
        rescan();
}

LocalMusicModule::~LocalMusicModule()
{
    saveStateToDatabase();
    if (m_db.isOpen())
        m_db.close();
}

void LocalMusicModule::initDatabase()
{
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_dbConnName);
    m_db.setDatabaseName(m_dataDir + QStringLiteral("/library.db"));
    if (!m_db.open())
        return;

    QSqlQuery q(m_db);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS kv (k TEXT PRIMARY KEY, body TEXT NOT NULL)"));
}

void LocalMusicModule::loadFromDatabase()
{
    if (!m_db.isOpen())
        return;

    auto readJson = [&](const QString &key) -> QJsonDocument {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT body FROM kv WHERE k = ?"));
        q.addBindValue(key);
        if (q.exec() && q.next())
            return QJsonDocument::fromJson(q.value(0).toString().toUtf8());
        return {};
    };

    // Load tracks
    const auto tracksArr = readJson(QStringLiteral("tracks")).array();
    m_tracks.clear();
    m_trackIndexById.clear();
    for (const auto &v : tracksArr) {
        const auto o = v.toObject();
        LocalTrack t;
        t.id = o.value("id").toString();
        t.filePath = o.value("filePath").toString();
        if (t.id.isEmpty() || !QFileInfo::exists(t.filePath))
            continue;
        t.folderPath = QFileInfo(t.filePath).absolutePath();
        t.title = o.value("title").toString();
        t.artist = o.value("artist").toString();
        t.album = o.value("album").toString();
        t.albumKey = t.artist + QStringLiteral(" · ") + t.album;
        t.artUrl = o.value("artUrl").toString();
        t.embeddedLyrics = o.value("embeddedLyrics").toString();
        t.trackNumber = o.value("trackNumber").toInt();
        t.discNumber = o.value("discNumber").toInt(1);
        t.durationSec = o.value("durationSec").toDouble();
        t.fileSize = o.value("fileSize").toVariant().toLongLong();
        t.modifiedMs = o.value("modifiedMs").toVariant().toLongLong();
        t.addedMs = o.value("addedMs").toVariant().toLongLong();
        m_trackIndexById.insert(t.id, m_tracks.size());
        m_tracks.append(t);
    }

    // Load state
    const auto st = readJson(QStringLiteral("state")).object();
    m_volume = qBound(0.0, st.value("volume").toDouble(0.85), 1.0);
    m_shuffle = st.value("shuffle").toBool(false);
    m_repeatMode = st.value("repeatMode").toString(QStringLiteral("Off"));
    for (const auto &f : st.value("favorites").toArray())
        m_favorites.insert(f.toString());

    const auto plObj = st.value("playlists").toObject();
    for (auto it = plObj.constBegin(); it != plObj.constEnd(); ++it) {
        QStringList ids;
        for (const auto &id : it.value().toArray())
            ids.append(id.toString());
        m_playlists.insert(it.key(), ids);
    }

    const auto statsObj = st.value("stats").toObject();
    for (auto it = statsObj.constBegin(); it != statsObj.constEnd(); ++it) {
        const auto so = it.value().toObject();
        m_stats.insert(it.key(), {
            so.value("plays").toInt(),
            so.value("seconds").toDouble(),
            so.value("last").toVariant().toLongLong()
        });
    }

    const bool resume = !m_settings || m_settings->localMusicResumeState();
    if (resume) {
        m_selected = st.value("selected").toBool(false) && !m_tracks.isEmpty();
        for (const auto &id : st.value("queue").toArray()) {
            if (m_trackIndexById.contains(id.toString()))
                m_queue.append(id.toString());
        }
        m_originalQueue = m_queue;
        m_cursor = qBound(0, st.value("cursor").toInt(0), std::max<int>(0, m_queue.size() - 1));
        m_currentTrackId = st.value("currentTrackId").toString();
        m_positionSec = std::max(0.0, st.value("positionSec").toDouble(0.0));
        if (!m_currentTrackId.isEmpty() && m_trackIndexById.contains(m_currentTrackId)) {
            if (!m_queue.contains(m_currentTrackId)) {
                m_queue.prepend(m_currentTrackId);
                m_cursor = 0;
            }
            loadTrackAtCursor(false, m_positionSec);
        }
    }

#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_audioOutput)
        m_audioOutput->setVolume(static_cast<float>(m_volume));
#endif
}

void LocalMusicModule::saveTracksToDatabase()
{
    if (!m_db.isOpen())
        return;
    QJsonArray arr;
    for (const auto &t : m_tracks) {
        QJsonObject o;
        o["id"] = t.id;
        o["filePath"] = t.filePath;
        o["title"] = t.title;
        o["artist"] = t.artist;
        o["album"] = t.album;
        o["artUrl"] = t.artUrl;
        o["embeddedLyrics"] = t.embeddedLyrics;
        o["trackNumber"] = t.trackNumber;
        o["discNumber"] = t.discNumber;
        o["durationSec"] = t.durationSec;
        o["fileSize"] = t.fileSize;
        o["modifiedMs"] = t.modifiedMs;
        o["addedMs"] = t.addedMs;
        arr.append(o);
    }
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO kv (k, body) VALUES (?, ?)"));
    q.addBindValue(QStringLiteral("tracks"));
    q.addBindValue(QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
    q.exec();
}

void LocalMusicModule::saveStateToDatabase()
{
    if (!m_db.isOpen())
        return;
    QJsonObject st;
    st["selected"] = m_selected;
    st["volume"] = m_volume;
    st["shuffle"] = m_shuffle;
    st["repeatMode"] = m_repeatMode;
    st["currentTrackId"] = m_currentTrackId;
    st["cursor"] = m_cursor;
    st["positionSec"] = m_positionSec;

    QJsonArray qArr;
    for (const auto &id : m_queue) qArr.append(id);
    st["queue"] = qArr;

    QJsonArray favArr;
    for (const auto &id : m_favorites) favArr.append(id);
    st["favorites"] = favArr;

    QJsonObject plObj;
    for (auto it = m_playlists.constBegin(); it != m_playlists.constEnd(); ++it) {
        QJsonArray ids;
        for (const auto &id : it.value()) ids.append(id);
        plObj.insert(it.key(), ids);
    }
    st["playlists"] = plObj;

    QJsonObject statsObj;
    for (auto it = m_stats.constBegin(); it != m_stats.constEnd(); ++it) {
        QJsonObject so;
        so["plays"] = it.value().plays;
        so["seconds"] = it.value().totalSeconds;
        so["last"] = it.value().lastPlayedMs;
        statsObj.insert(it.key(), so);
    }
    st["stats"] = statsObj;

    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO kv (k, body) VALUES (?, ?)"));
    q.addBindValue(QStringLiteral("state"));
    q.addBindValue(QString::fromUtf8(QJsonDocument(st).toJson(QJsonDocument::Compact)));
    q.exec();
}

void LocalMusicModule::watchFolders()
{
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    if (!m_settings)
        return;
    for (const auto &dir : m_settings->localMusicFolders()) {
        if (QDir(dir).exists())
            m_watcher.addPath(dir);
    }
}

QString LocalMusicModule::defaultMusicDir() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/Music");
    return dir;
}

bool LocalMusicModule::hasDefaultMusicDir() const
{
    const QString d = defaultMusicDir();
    return !d.isEmpty() && QDir(d).exists();
}

void LocalMusicModule::addDefaultMusicFolder()
{
    if (hasDefaultMusicDir())
        addFolder(defaultMusicDir());
}

void LocalMusicModule::addFolderDialog()
{
    const bool fa = m_settings && m_settings->language() == QStringLiteral("fa");
    if (m_controller)
        m_controller->setDialogOpen(true);
    const QString startDir = hasDefaultMusicDir() ? defaultMusicDir() : QDir::homePath();
    const QString dir = QFileDialog::getExistingDirectory(
        nullptr,
        fa ? QStringLiteral("انتخاب پوشه موسیقی") : QStringLiteral("Select Music Folder"),
        startDir);
    if (m_controller)
        m_controller->setDialogOpen(false);
    if (!dir.isEmpty())
        addFolder(dir);
}

void LocalMusicModule::addFolder(const QString &folderPath)
{
    if (!m_settings || folderPath.trimmed().isEmpty())
        return;
    QString clean = QDir::cleanPath(folderPath.trimmed());
    if (!QDir(clean).exists())
        return;
    QStringList folders = m_settings->localMusicFolders();
    if (!folders.contains(clean)) {
        folders.append(clean);
        m_settings->setLocalMusicFolders(folders);
    }
}

void LocalMusicModule::removeFolder(const QString &folderPath)
{
    if (!m_settings)
        return;
    QStringList folders = m_settings->localMusicFolders();
    if (folders.removeAll(folderPath) > 0)
        m_settings->setLocalMusicFolders(folders);
}

QString LocalMusicModule::findFolderCover(const QString &dirPath)
{
    QDir d(dirPath);
    const QStringList images = d.entryList({ QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"), QStringLiteral("*.webp") },
                                           QDir::Files | QDir::Readable);
    static const QStringList preferred = { QStringLiteral("cover"), QStringLiteral("folder"), QStringLiteral("front"), QStringLiteral("album") };
    for (const auto &img : images) {
        const QString base = QFileInfo(img).completeBaseName().toLower();
        if (preferred.contains(base))
            return QUrl::fromLocalFile(d.absoluteFilePath(img)).toString();
    }
    if (images.size() == 1)
        return QUrl::fromLocalFile(d.absoluteFilePath(images.first())).toString();
    return {};
}

bool LocalMusicModule::readAudioMetadata(const QString &filePath, const QString &artCacheDir, LocalTrack &out)
{
    QFileInfo fi(filePath);
    if (!fi.exists() || !fi.isReadable())
        return false;

    out.filePath = fi.absoluteFilePath();
    out.folderPath = fi.absolutePath();
    out.fileSize = fi.size();
    out.modifiedMs = fi.lastModified().toMSecsSinceEpoch();
    out.title = fi.completeBaseName();
    out.artist = QStringLiteral("Unknown Artist");
    out.album = fi.dir().dirName();
    out.id = QString::fromLatin1(QCryptographicHash::hash(
        (out.filePath + QStringLiteral("|") + QString::number(out.fileSize)).toUtf8(),
        QCryptographicHash::Sha256).toHex());

    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly))
        return true;

    const QString ext = fi.suffix().toLower();
    const QByteArray magic = f.read(12);

    // 1. ID3v2.2 / v2.3 / v2.4 (dynamic size up to 16MB — never truncates large cover art!)
    if (magic.size() >= 10 && magic.startsWith("ID3")) {
        const quint8 ver = static_cast<quint8>(magic[3]);
        const quint8 id3Flags = static_cast<quint8>(magic[5]);
        const quint32 tagSize = readSyncSafe32(magic, 6);
        const int readCap = std::min<int>(static_cast<int>(tagSize), 16 * 1024 * 1024);
        f.seek(10);
        QByteArray tag = f.read(readCap);
        if ((id3Flags & 0x80) != 0 && ver <= 3)
            tag = removeId3Unsync(tag);

        int pos = 0;
        if ((id3Flags & 0x40) != 0 && tag.size() >= 4) {
            const int extSz = (ver >= 4) ? static_cast<int>(readSyncSafe32(tag, 0))
                                         : static_cast<int>(readBE32(tag, 0)) + 4;
            if (extSz > 0 && extSz < tag.size())
                pos = extSz;
        }

        if (ver == 2) {
            while (pos + 6 <= tag.size()) {
                const QByteArray fid = tag.mid(pos, 3);
                if (fid[0] == '\0') break;
                const int fSize = static_cast<int>(readBE24(tag, pos + 3));
                if (fSize <= 0 || pos + 6 + fSize > tag.size()) break;
                const QByteArray payload = tag.mid(pos + 6, fSize);
                if (payload.size() >= 2) {
                    const quint8 enc = static_cast<quint8>(payload[0]);
                    if (fid == "TT2") { const QString v = decodeId3Text(enc, payload.mid(1)); if (!v.isEmpty()) out.title = v; }
                    else if (fid == "TP1") { const QString v = decodeId3Text(enc, payload.mid(1)); if (!v.isEmpty()) out.artist = v; }
                    else if (fid == "TAL") { const QString v = decodeId3Text(enc, payload.mid(1)); if (!v.isEmpty()) out.album = v; }
                    else if (fid == "TRK") { out.trackNumber = decodeId3Text(enc, payload.mid(1)).section('/', 0, 0).toInt(); }
                    else if (fid == "TLE") {
                        const double ms = decodeId3Text(enc, payload.mid(1)).toDouble();
                        if (ms > 0) out.durationSec = ms / 1000.0;
                    } else if (fid == "PIC" && out.artUrl.isEmpty()) {
                        out.artUrl = saveArtBytes(payload, artCacheDir, out.id);
                    }
                }
                pos += 6 + fSize;
            }
        } else {
            while (pos + 10 <= tag.size()) {
                const QByteArray frameId = tag.mid(pos, 4);
                if (frameId[0] == '\0')
                    break;
                const quint32 fSize = (ver >= 4) ? readSyncSafe32(tag, pos + 4) : readBE32(tag, pos + 4);
                const quint8 fFlags2 = static_cast<quint8>(tag[pos + 9]);
                if (fSize == 0 || pos + 10 + static_cast<int>(fSize) > tag.size())
                    break;
                QByteArray payload = tag.mid(pos + 10, static_cast<int>(fSize));
                if ((fFlags2 & 0x01) != 0 && payload.size() > 4)
                    payload = payload.mid(4);
                if ((fFlags2 & 0x02) != 0)
                    payload = removeId3Unsync(payload);

                if (payload.size() >= 2) {
                    const quint8 enc = static_cast<quint8>(payload[0]);
                    if (frameId == "TIT2") {
                        const QString v = decodeId3Text(enc, payload.mid(1));
                        if (!v.isEmpty()) out.title = v;
                    } else if (frameId == "TPE1") {
                        const QString v = decodeId3Text(enc, payload.mid(1));
                        if (!v.isEmpty()) out.artist = v;
                    } else if (frameId == "TALB") {
                        const QString v = decodeId3Text(enc, payload.mid(1));
                        if (!v.isEmpty()) out.album = v;
                    } else if (frameId == "TRCK") {
                        const QString v = decodeId3Text(enc, payload.mid(1));
                        out.trackNumber = v.section('/', 0, 0).toInt();
                    } else if (frameId == "TPOS") {
                        const QString v = decodeId3Text(enc, payload.mid(1));
                        out.discNumber = std::max(1, v.section('/', 0, 0).toInt());
                    } else if (frameId == "TLEN") {
                        const double ms = decodeId3Text(enc, payload.mid(1)).toDouble();
                        if (ms > 0) out.durationSec = ms / 1000.0;
                    } else if (frameId == "USLT" && payload.size() > 5) {
                        int p = 4;
                        if (enc == 1 || enc == 2) {
                            while (p + 1 < payload.size() && !(payload[p] == 0 && payload[p + 1] == 0)) p += 2;
                            p += 2;
                        } else {
                            while (p < payload.size() && payload[p] != 0) ++p;
                            ++p;
                        }
                        if (p < payload.size())
                            out.embeddedLyrics = decodeId3Text(enc, payload.mid(p));
                    } else if (frameId == "APIC" && out.artUrl.isEmpty()) {
                        out.artUrl = saveArtBytes(payload, artCacheDir, out.id);
                    }
                }
                pos += 10 + static_cast<int>(fSize);
            }
        }

        if (out.durationSec <= 0.1)
            out.durationSec = estimateMpegDurationSec(f, 10 + static_cast<qint64>(tagSize), out.fileSize);
    }
    // 2. FLAC (magic-byte detected, streaming block-by-block up to 16MB/block!)
    else if (magic.size() >= 4 && magic.startsWith("fLaC")) {
        f.seek(4);
        while (!f.atEnd()) {
            const QByteArray bh = f.read(4);
            if (bh.size() < 4) break;
            const bool isLast = (static_cast<quint8>(bh[0]) & 0x80) != 0;
            const quint8 type = static_cast<quint8>(bh[0]) & 0x7F;
            const quint32 len = readBE24(bh, 1);
            if (len > 16 * 1024 * 1024) break;

            if (type == 0 && len >= 18) {
                const QByteArray blk = f.read(len);
                if (blk.size() >= 18) {
                    const quint32 sr = (static_cast<quint32>(static_cast<quint8>(blk[10])) << 12)
                                     | (static_cast<quint32>(static_cast<quint8>(blk[11])) << 4)
                                     | (static_cast<quint32>(static_cast<quint8>(blk[12])) >> 4);
                    const quint64 samples = (static_cast<quint64>(static_cast<quint8>(blk[13]) & 0x0F) << 32)
                                          | readBE32(blk, 14);
                    if (sr > 0 && samples > 0)
                        out.durationSec = static_cast<double>(samples) / sr;
                }
            } else if (type == 4 && len >= 8) {
                const QByteArray blk = f.read(len);
                int vp = 0;
                if (vp + 4 <= blk.size()) {
                    const quint32 vendorLen = readLE32(blk, vp);
                    vp += 4 + static_cast<int>(vendorLen);
                    if (vp + 4 <= blk.size()) {
                        const quint32 count = readLE32(blk, vp);
                        vp += 4;
                        for (quint32 i = 0; i < count && vp + 4 <= blk.size(); ++i) {
                            const quint32 clen = readLE32(blk, vp);
                            vp += 4;
                            if (vp + static_cast<int>(clen) > blk.size()) break;
                            const QString kv = QString::fromUtf8(blk.mid(vp, static_cast<int>(clen)));
                            vp += static_cast<int>(clen);
                            const int eq = kv.indexOf('=');
                            if (eq <= 0) continue;
                            const QString k = kv.left(eq).toUpper();
                            const QString v = kv.mid(eq + 1).trimmed();
                            if (k == QStringLiteral("TITLE") && !v.isEmpty()) out.title = v;
                            else if (k == QStringLiteral("ARTIST") && !v.isEmpty()) out.artist = v;
                            else if (k == QStringLiteral("ALBUM") && !v.isEmpty()) out.album = v;
                            else if (k == QStringLiteral("TRACKNUMBER")) out.trackNumber = v.section('/', 0, 0).toInt();
                            else if (k == QStringLiteral("DISCNUMBER")) out.discNumber = std::max(1, v.section('/', 0, 0).toInt());
                            else if (k == QStringLiteral("LYRICS") && !v.isEmpty()) out.embeddedLyrics = v;
                        }
                    }
                }
            } else if (type == 6 && out.artUrl.isEmpty() && len > 32) {
                const QByteArray blk = f.read(len);
                int pp = 4;
                if (pp + 4 <= blk.size()) {
                    const quint32 mimeLen = readBE32(blk, pp); pp += 4 + static_cast<int>(mimeLen);
                    if (pp + 4 <= blk.size()) {
                        const quint32 descLen = readBE32(blk, pp); pp += 4 + static_cast<int>(descLen) + 16;
                        if (pp + 4 <= blk.size()) {
                            const quint32 dataLen = readBE32(blk, pp); pp += 4;
                            if (pp + static_cast<int>(dataLen) <= blk.size())
                                out.artUrl = saveArtBytes(blk.mid(pp, static_cast<int>(dataLen)), artCacheDir, out.id);
                        }
                    }
                }
            } else {
                f.seek(f.pos() + len);
            }

            if (isLast) break;
        }
    }
    // 3. MP4 / M4A (magic-byte detected — works even when M4A files have .mp3 extension!)
    else if (magic.size() >= 8 && magic.mid(4, 4) == "ftyp") {
        qint64 pos = 0;
        while (pos + 8 <= out.fileSize) {
            f.seek(pos);
            const QByteArray ah = f.read(8);
            if (ah.size() < 8) break;
            qint64 aLen = readBE32(ah, 0);
            const QByteArray aType = ah.mid(4, 4);
            int hdrLen = 8;
            if (aLen == 1) {
                const QByteArray ext64 = f.read(8);
                if (ext64.size() < 8) break;
                aLen = (static_cast<qint64>(readBE32(ext64, 0)) << 32) | readBE32(ext64, 4);
                hdrLen = 16;
            } else if (aLen == 0) {
                aLen = out.fileSize - pos;
            }
            if (aLen < hdrLen || pos + aLen > out.fileSize) break;
            if (aType == "moov" && (aLen - hdrLen) <= 16 * 1024 * 1024) {
                const QByteArray moov = f.read(aLen - hdrLen);
                auto walkMoov = [&](auto &self, int start, int end) -> void {
                    int p = start;
                    while (p + 8 <= end) {
                        const int bLen = static_cast<int>(readBE32(moov, p));
                        const QByteArray bType = moov.mid(p + 4, 4);
                        if (bLen < 8 || p + bLen > end) break;
                        const int bStart = p + 8;
                        const int bEnd = p + bLen;

                        if (bType == "mvhd" && bStart + 20 <= bEnd) {
                            const quint8 mVer = static_cast<quint8>(moov[bStart]);
                            if (mVer == 0 && bStart + 20 <= bEnd) {
                                const quint32 ts = readBE32(moov, bStart + 12);
                                const quint32 dur = readBE32(moov, bStart + 16);
                                if (ts > 0 && dur > 0) out.durationSec = static_cast<double>(dur) / ts;
                            } else if (mVer == 1 && bStart + 32 <= bEnd) {
                                const quint32 ts = readBE32(moov, bStart + 20);
                                const quint64 dur = (static_cast<quint64>(readBE32(moov, bStart + 24)) << 32) | readBE32(moov, bStart + 28);
                                if (ts > 0 && dur > 0) out.durationSec = static_cast<double>(dur) / ts;
                            }
                        } else if (bType == "udta" || bType == "ilst") {
                            self(self, bStart, bEnd);
                        } else if (bType == "meta" && bStart + 4 <= bEnd) {
                            self(self, bStart + 4, bEnd);
                        } else if (bType == "\xA9nam" || bType == "\xA9" "ART" || bType == "aART"
                                   || bType == "\xA9" "alb" || bType == "\xA9lyr"
                                   || bType == "trkn" || bType == "disk" || bType == "covr") {
                            int dp = bStart;
                            while (dp + 16 <= bEnd) {
                                const int dLen = static_cast<int>(readBE32(moov, dp));
                                const QByteArray dType = moov.mid(dp + 4, 4);
                                if (dLen < 16 || dp + dLen > bEnd) break;
                                if (dType == "data") {
                                    const QByteArray val = moov.mid(dp + 16, dLen - 16);
                                    if (bType == "\xA9nam") { const QString s = QString::fromUtf8(val).trimmed(); if (!s.isEmpty()) out.title = s; }
                                    else if (bType == "\xA9" "ART") { const QString s = QString::fromUtf8(val).trimmed(); if (!s.isEmpty()) out.artist = s; }
                                    else if (bType == "aART" && out.artist == QStringLiteral("Unknown Artist")) { const QString s = QString::fromUtf8(val).trimmed(); if (!s.isEmpty()) out.artist = s; }
                                    else if (bType == "\xA9" "alb") { const QString s = QString::fromUtf8(val).trimmed(); if (!s.isEmpty()) out.album = s; }
                                    else if (bType == "\xA9lyr") { out.embeddedLyrics = QString::fromUtf8(val).trimmed(); }
                                    else if (bType == "trkn" && val.size() >= 4) { out.trackNumber = readBE16(val, 2); }
                                    else if (bType == "disk" && val.size() >= 4) { out.discNumber = std::max<int>(1, readBE16(val, 2)); }
                                    else if (bType == "covr" && out.artUrl.isEmpty()) { out.artUrl = saveArtBytes(val, artCacheDir, out.id); }
                                    break;
                                }
                                dp += dLen;
                            }
                        }
                        p += bLen;
                    }
                };
                walkMoov(walkMoov, 0, moov.size());
                break;
            }
            pos += aLen;
        }
    }
    // 4. Headerless MP3 fallback duration
    else if (ext == QStringLiteral("mp3")) {
        out.durationSec = estimateMpegDurationSec(f, 0, out.fileSize);
    }

    // Clean filename fallback ("05 Artist - Title (320)") if artist is still unknown
    if (out.artist == QStringLiteral("Unknown Artist")) {
        QString clean = out.title.trimmed();
        static const QRegularExpression qualRx(QStringLiteral("\\s*[\\(\\[]\\s*(320|256|192|128|flac|hq|hd|kbps|\\d+kbps)\\s*[\\)\\]]"),
                                               QRegularExpression::CaseInsensitiveOption);
        clean.remove(qualRx);
        static const QRegularExpression numRx(QStringLiteral("^\\d{1,3}[\\.\\s\\-_]+"));
        clean.remove(numRx);
        clean = clean.trimmed();
        const int sep = clean.indexOf(QStringLiteral(" - "));
        if (sep > 0 && sep + 3 < clean.size()) {
            out.artist = clean.left(sep).trimmed();
            out.title = clean.mid(sep + 3).trimmed();
        } else if (!clean.isEmpty()) {
            out.title = clean;
        }
    }

    out.albumKey = out.artist + QStringLiteral(" · ") + out.album;
    if (out.artUrl.isEmpty())
        out.artUrl = findFolderCover(out.folderPath);

    return true;
}

void LocalMusicModule::rescan()
{
    if (m_scanning || !m_settings)
        return;
    const QStringList folders = m_settings->localMusicFolders();
    const bool recursive = m_settings->localMusicRecursive();
    const bool dedupe = m_settings->localMusicDedupe();
    const bool skipShort = m_settings->localMusicSkipShort();
    const QString artDir = m_artCacheDir;

    // Cache existing metadata by filePath + size + mtime
    QHash<QString, LocalTrack> known;
    for (const auto &t : m_tracks)
        known.insert(t.filePath, t);

    m_scanning = true;
    m_statusText = m_settings->language() == QStringLiteral("fa")
        ? QStringLiteral("در حال اسکن کتابخانه...")
        : QStringLiteral("Scanning library...");
    emit libraryChanged();

    auto future = QtConcurrent::run([folders, recursive, dedupe, skipShort, artDir, known]() {
        QVector<LocalTrack> scanned;
        QSet<QString> seenPaths;
        QSet<QString> seenDedupe;
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();

        for (const QString &root : folders) {
            if (!QDir(root).exists())
                continue;
            QDirIterator it(root, QDir::Files | QDir::Readable,
                            recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
            while (it.hasNext()) {
                const QString path = it.next();
                const QFileInfo fi(path);
                if (!kAudioExtensions.contains(fi.suffix().toLower()))
                    continue;
                if (seenPaths.contains(path))
                    continue;
                seenPaths.insert(path);

                LocalTrack t;
                const auto hit = known.constFind(path);
                if (hit != known.constEnd() && hit->fileSize == fi.size()
                    && hit->modifiedMs == fi.lastModified().toMSecsSinceEpoch()) {
                    t = *hit;
                } else {
                    if (!readAudioMetadata(path, artDir, t))
                        continue;
                    t.addedMs = nowMs;
                }
                if (skipShort && t.durationSec > 0.1 && t.durationSec < 30.0)
                    continue;
                if (dedupe) {
                    const QString dk = t.title.toLower() + "|" + t.artist.toLower() + "|" + QString::number(t.fileSize);
                    if (seenDedupe.contains(dk))
                        continue;
                    seenDedupe.insert(dk);
                }
                scanned.append(t);
            }
        }

        std::sort(scanned.begin(), scanned.end(), [](const LocalTrack &a, const LocalTrack &b) {
            if (a.albumKey != b.albumKey) return a.albumKey.compare(b.albumKey, Qt::CaseInsensitive) < 0;
            if (a.discNumber != b.discNumber) return a.discNumber < b.discNumber;
            if (a.trackNumber != b.trackNumber) return a.trackNumber < b.trackNumber;
            return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
        });
        return scanned;
    });

    auto *watcher = new QFutureWatcher<QVector<LocalTrack>>(this);
    connect(watcher, &QFutureWatcher<QVector<LocalTrack>>::finished, this, [this, watcher]() {
        m_tracks = watcher->result();
        watcher->deleteLater();

        m_trackIndexById.clear();
        for (int i = 0; i < m_tracks.size(); ++i)
            m_trackIndexById.insert(m_tracks[i].id, i);

        // Clean queue of removed tracks
        QStringList validQueue;
        for (const auto &id : m_queue) {
            if (m_trackIndexById.contains(id))
                validQueue.append(id);
        }
        if (validQueue.isEmpty() && !m_tracks.isEmpty()) {
            for (const auto &t : m_tracks)
                validQueue.append(t.id);
        }
        m_queue = validQueue;
        m_originalQueue = m_queue;
        if (m_cursor >= m_queue.size())
            m_cursor = 0;

        m_scanning = false;
        m_statusText.clear();
        saveTracksToDatabase();
        saveStateToDatabase();
        emit libraryChanged();
        emit queueChanged();
        emit stateChanged();
    });
    watcher->setFuture(future);
}

QString LocalMusicModule::normalizeSearch(const QString &s)
{
    QString out = s.normalized(QString::NormalizationForm_KC).toLower();
    out.replace(QChar(0x064A), QChar(0x06CC)); // Arabic yeh -> Persian yeh
    out.replace(QChar(0x0649), QChar(0x06CC));
    out.replace(QChar(0x0643), QChar(0x06A9)); // Arabic kaf -> Persian kaf
    out.replace(QChar(0x200C), QString());     // ZWNJ
    out.remove(QRegularExpression(QStringLiteral(R"([\s\p{Mn}ـ]+)")));
    return out;
}

QString LocalMusicModule::formatTime(double seconds)
{
    const int total = std::max(0, static_cast<int>(seconds));
    if (total >= 3600)
        return QStringLiteral("%1:%2:%3").arg(total / 3600).arg((total / 60) % 60, 2, 10, QLatin1Char('0')).arg(total % 60, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
}

QVector<LocalLyricLine> LocalMusicModule::parseLrc(const QString &raw)
{
    QVector<LocalLyricLine> timed;
    QVector<LocalLyricLine> plain;
    double offsetSec = 0.0;
    static const QRegularExpression offsetRe(QStringLiteral(R"(\[offset:\s*([+-]?\d+)\])"), QRegularExpression::CaseInsensitiveOption);
    if (auto m = offsetRe.match(raw); m.hasMatch())
        offsetSec = m.captured(1).toDouble() / 1000.0;

    static const QRegularExpression stampRe(QStringLiteral(R"(\[(\d{1,3}):(\d{2})(?:[.:](\d{1,3}))?\])"));
    static const QRegularExpression wordRe(QStringLiteral(R"(<\d+:\d+(?:[.:]\d+)?>)"));
    static const QRegularExpression metaRe(QStringLiteral(R"(^\[\w+:.*\]$)"));

    for (const QString &part : raw.split('\n')) {
        QString line = part.trimmed();
        if (line.startsWith(QChar(0xFEFF))) line.remove(0, 1);
        auto it = stampRe.globalMatch(line);
        QVector<double> stamps;
        int lastEnd = 0;
        while (it.hasNext()) {
            const auto match = it.next();
            double sec = match.captured(1).toInt() * 60.0 + match.captured(2).toInt();
            const QString frac = match.captured(3);
            if (!frac.isEmpty())
                sec += QStringLiteral("0.%1").arg(frac).toDouble();
            stamps.append(std::max(0.0, sec + offsetSec));
            lastEnd = match.capturedEnd();
        }
        if (stamps.isEmpty()) {
            if (!line.isEmpty() && !metaRe.match(line).hasMatch())
                plain.append({ -1.0, line, LocalizationManager::containsPersian(line) });
            continue;
        }
        QString text = line.mid(lastEnd).remove(wordRe).trimmed();
        const bool rtl = LocalizationManager::containsPersian(text);
        for (double s : stamps)
            timed.append({ s, text, rtl });
    }
    if (!timed.isEmpty()) {
        std::sort(timed.begin(), timed.end(), [](const LocalLyricLine &a, const LocalLyricLine &b) {
            return a.seconds < b.seconds;
        });
        return timed;
    }
    return plain;
}

void LocalMusicModule::loadLyricsForCurrent()
{
    m_lyrics.clear();
    m_currentLyricIdx = -1;
    const int idx = m_trackIndexById.value(m_currentTrackId, -1);
    if (idx < 0) {
        emit lyricsChanged();
        return;
    }
    const auto &t = m_tracks[idx];
    const QFileInfo fi(t.filePath);
    const QString lrcPath = fi.absolutePath() + QStringLiteral("/") + fi.completeBaseName() + QStringLiteral(".lrc");
    QFile f(lrcPath);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text) && f.size() < 4 * 1024 * 1024) {
        m_lyrics = parseLrc(QString::fromUtf8(f.readAll()));
    }
    if (m_lyrics.isEmpty() && !t.embeddedLyrics.isEmpty()) {
        m_lyrics = parseLrc(t.embeddedLyrics);
    }
    updateActiveLyric();
    emit lyricsChanged();
}

void LocalMusicModule::updateActiveLyric()
{
    if (m_lyrics.isEmpty()) {
        m_currentLyricIdx = -1;
        return;
    }
    if (m_lyrics.first().seconds < 0.0) {
        m_currentLyricIdx = 0;
        return;
    }
    int found = -1;
    for (int i = 0; i < m_lyrics.size(); ++i) {
        if (m_lyrics[i].seconds <= m_positionSec + 0.08)
            found = i;
        else
            break;
    }
    m_currentLyricIdx = found;
}

void LocalMusicModule::extractCoverColor(const QString &artUrl)
{
    if (artUrl.startsWith(QStringLiteral("file://"))) {
        QImage img(QUrl(artUrl).toLocalFile());
        if (!img.isNull()) {
            m_coverAccentColor = MediaModule::computeVibrantAccent(img);
            return;
        }
    }
    m_coverAccentColor = QColor(QStringLiteral("#CBA6F7"));
}

void LocalMusicModule::recordListeningDelta(double deltaSec)
{
    if (m_currentTrackId.isEmpty())
        return;
    auto &st = m_stats[m_currentTrackId];
    st.totalSeconds += deltaSec;
    st.lastPlayedMs = QDateTime::currentMSecsSinceEpoch();
    m_pendingListenAccumSec += deltaSec;
    if (m_pendingListenAccumSec >= 15.0) {
        m_pendingListenAccumSec = 0.0;
        saveStateToDatabase();
        emit statsChanged();
    }
}

void LocalMusicModule::startQueueFromIds(const QStringList &ids, int startIndex)
{
    if (ids.isEmpty() || startIndex < 0 || startIndex >= ids.size())
        return;
    m_selected = true;
    m_queue = ids;
    m_originalQueue = ids;
    m_cursor = startIndex;
    if (m_shuffle) {
        const QString first = m_queue.takeAt(startIndex);
        m_queue.prepend(first);
        m_cursor = 0;
        applySmartShuffle(1);
    }
    loadTrackAtCursor(true, 0.0);
    emit queueChanged();
    saveStateToDatabase();
}

void LocalMusicModule::applySmartShuffle(int keepPrefixCount)
{
    if (m_queue.size() <= keepPrefixCount + 1)
        return;
    QStringList tail = m_queue.mid(keepPrefixCount);
    const bool smart = !m_settings || m_settings->localMusicSmartShuffle();
    auto *rng = QRandomGenerator::global();

    // Fisher-Yates shuffle
    for (int i = tail.size() - 1; i > 0; --i) {
        const int j = rng->bounded(i + 1);
        tail.swapItemsAt(i, j);
    }

    m_queue = m_queue.mid(0, keepPrefixCount);
    for (int i = 0; i < tail.size(); ++i) {
        if (smart && !m_queue.isEmpty()) {
            const int lastIdx = m_trackIndexById.value(m_queue.last(), -1);
            const QString lastArtist = lastIdx >= 0 ? m_tracks[lastIdx].artist : QString();
            for (int j = i; j < std::min<int>(i + 24, tail.size()); ++j) {
                const int candIdx = m_trackIndexById.value(tail[j], -1);
                if (candIdx >= 0 && m_tracks[candIdx].artist != lastArtist) {
                    tail.swapItemsAt(i, j);
                    break;
                }
            }
        }
        m_queue.append(tail[i]);
    }
}

void LocalMusicModule::loadTrackAtCursor(bool autoPlay, double resumePosSec)
{
    if (m_cursor < 0 || m_cursor >= m_queue.size())
        return;
    const QString id = m_queue[m_cursor];
    const int idx = m_trackIndexById.value(id, -1);
    if (idx < 0)
        return;

    m_currentTrackId = id;
    const auto &t = m_tracks[idx];
    m_durationSec = t.durationSec;
    m_positionSec = resumePosSec;
    extractCoverColor(t.artUrl);
    loadLyricsForCurrent();

#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_player) {
        m_player->setSource(QUrl::fromLocalFile(t.filePath));
        if (resumePosSec > 0.5)
            m_player->setPosition(static_cast<qint64>(resumePosSec * 1000.0));
        if (autoPlay) {
            const float targetVol = static_cast<float>(m_volume * (m_settings && m_settings->localMusicNormalize() ? 0.85 : 1.0));
            if (m_audioOutput) {
                const int fade = m_settings ? m_settings->localMusicCrossfadeSec() : 0;
                m_audioOutput->setVolume(fade > 0 ? 0.12f : targetVol);
            }
            m_player->play();
            auto &st = m_stats[id];
            st.plays += 1;
            st.lastPlayedMs = QDateTime::currentMSecsSinceEpoch();
            emit statsChanged();
            announce(t.title, t.artist, QStringLiteral("media"));
        }
    }
#else
    Q_UNUSED(autoPlay);
#endif

    emit stateChanged();
    emit positionTicked();
    emit queueChanged();
}

void LocalMusicModule::onMediaFinished()
{
    if (m_sleepMode == QStringLiteral("Track")) {
        cancelSleep();
        pause();
        return;
    }
    if (m_repeatMode == QStringLiteral("Track")) {
        loadTrackAtCursor(true, 0.0);
        return;
    }
    if (m_sleepMode == QStringLiteral("Album")) {
        const int curIdx = m_trackIndexById.value(m_currentTrackId, -1);
        const int nextCursor = m_cursor + 1;
        if (nextCursor >= m_queue.size()) {
            cancelSleep();
            pause();
            return;
        }
        const int nextIdx = m_trackIndexById.value(m_queue[nextCursor], -1);
        if (curIdx >= 0 && nextIdx >= 0 && m_tracks[curIdx].albumKey != m_tracks[nextIdx].albumKey) {
            cancelSleep();
            pause();
            return;
        }
    }
    if (m_cursor + 1 < m_queue.size()) {
        ++m_cursor;
        loadTrackAtCursor(true, 0.0);
    } else if (m_sleepMode == QStringLiteral("Queue")) {
        cancelSleep();
        pause();
    } else if (m_repeatMode == QStringLiteral("List") && !m_queue.isEmpty()) {
        m_cursor = 0;
        loadTrackAtCursor(true, 0.0);
    } else {
        m_playing = false;
        emit stateChanged();
    }
}

void LocalMusicModule::tickSleepAndFade()
{
#ifdef ATOLL_HAS_MULTIMEDIA
    // Smooth crossfade-in / fade-out envelope
    if (m_audioOutput && m_playing) {
        const double baseVol = m_volume * (m_settings && m_settings->localMusicNormalize() ? 0.85 : 1.0);
        const int fadeSec = m_settings ? m_settings->localMusicCrossfadeSec() : 0;
        double target = baseVol;
        if (fadeSec > 0 && m_durationSec > fadeSec * 2.0) {
            if (m_positionSec < fadeSec)
                target = baseVol * std::clamp(m_positionSec / fadeSec, 0.15, 1.0);
            else if (m_durationSec - m_positionSec < fadeSec)
                target = baseVol * std::clamp((m_durationSec - m_positionSec) / fadeSec, 0.15, 1.0);
        }
        if (m_sleepMode == QStringLiteral("Time") && m_sleepEndMs > 0) {
            const double leftSec = (m_sleepEndMs - QDateTime::currentMSecsSinceEpoch()) / 1000.0;
            if (leftSec > 0.0 && leftSec <= 5.0)
                target *= std::clamp(leftSec / 5.0, 0.05, 1.0);
        }
        m_audioOutput->setVolume(static_cast<float>(target));
    }
#endif

    if (m_sleepMode == QStringLiteral("Time") && m_sleepEndMs > 0) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now >= m_sleepEndMs) {
            cancelSleep();
            if (m_selected && m_playing) {
                pause();
            } else {
                emit externalSleepPauseRequested();
            }
            announce(m_settings && m_settings->language() == QStringLiteral("fa")
                         ? QStringLiteral("تایمر خواب · پخش متوقف شد")
                         : QStringLiteral("Sleep timer · Playback paused"),
                     {}, QStringLiteral("timer"));
        } else {
            emit sleepChanged();
        }
    }
}

void LocalMusicModule::announce(const QString &title, const QString &body, const QString &icon)
{
    if (!m_controller || !m_settings || !m_settings->solarExtrasEnabled() || !m_settings->alertPlayback())
        return;
    if (m_controller->isExpanded() && m_controller->activePageId() == QStringLiteral("media"))
        return;
    m_controller->showAlert(title, body, QStringLiteral("info"), m_settings->alertDurationMs(),
                            QStringLiteral("media"), {}, {}, icon, -1);
}

void LocalMusicModule::onExternalPlaybackStarted()
{
    if (m_playing && (!m_settings || m_settings->localMusicPauseOnOtherApp()))
        pause();
}

// --- Playback Commands ---
void LocalMusicModule::playPause()
{
    if (m_playing) pause();
    else play();
}

void LocalMusicModule::play()
{
    if (m_tracks.isEmpty()) return;
    m_selected = true;
    if (m_currentTrackId.isEmpty() && !m_queue.isEmpty()) {
        loadTrackAtCursor(true, 0.0);
        return;
    }
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_player) {
        if (m_player->source().isEmpty() && !m_queue.isEmpty())
            loadTrackAtCursor(true, m_positionSec);
        else
            m_player->play();
    }
#endif
    emit stateChanged();
}

void LocalMusicModule::pause()
{
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_player)
        m_player->pause();
#endif
    m_playing = false;
    saveStateToDatabase();
    emit stateChanged();
}

void LocalMusicModule::nextTrack()
{
    if (m_queue.isEmpty()) return;
    m_cursor = (m_cursor + 1) % m_queue.size();
    loadTrackAtCursor(true, 0.0);
    saveStateToDatabase();
}

void LocalMusicModule::previousTrack()
{
    if (m_queue.isEmpty()) return;
    if (m_positionSec > 3.0 || m_cursor == 0) {
        seekTo(0.0);
        return;
    }
    --m_cursor;
    loadTrackAtCursor(true, 0.0);
    saveStateToDatabase();
}

void LocalMusicModule::seekTo(double seconds)
{
    const double clamped = std::clamp(seconds, 0.0, std::max(0.0, m_durationSec));
    m_positionSec = clamped;
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_player)
        m_player->setPosition(static_cast<qint64>(clamped * 1000.0));
#endif
    updateActiveLyric();
    emit positionTicked();
}

void LocalMusicModule::setVolume(double vol)
{
    m_volume = std::clamp(vol, 0.0, 1.0);
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_audioOutput)
        m_audioOutput->setVolume(static_cast<float>(m_volume));
#endif
    emit stateChanged();
}

void LocalMusicModule::adjustVolume(double delta)
{
    setVolume(m_volume + delta);
}

void LocalMusicModule::toggleShuffle()
{
    m_shuffle = !m_shuffle;
    if (m_shuffle) {
        m_originalQueue = m_queue;
        applySmartShuffle(std::min<int>(m_cursor + 1, m_queue.size()));
    } else if (!m_originalQueue.isEmpty()) {
        m_queue = m_originalQueue;
        const int idx = m_queue.indexOf(m_currentTrackId);
        if (idx >= 0) m_cursor = idx;
    }
    saveStateToDatabase();
    emit stateChanged();
    emit queueChanged();
}

void LocalMusicModule::cycleRepeat()
{
    if (m_repeatMode == QStringLiteral("Off")) m_repeatMode = QStringLiteral("List");
    else if (m_repeatMode == QStringLiteral("List")) m_repeatMode = QStringLiteral("Track");
    else m_repeatMode = QStringLiteral("Off");
    saveStateToDatabase();
    emit stateChanged();
}

void LocalMusicModule::toggleFavorite(const QString &trackId)
{
    const QString id = trackId.isEmpty() ? m_currentTrackId : trackId;
    if (id.isEmpty()) return;
    if (m_favorites.contains(id)) {
        m_favorites.remove(id);
    } else {
        m_favorites.insert(id);
        const bool fa = m_settings && m_settings->language() == QStringLiteral("fa");
        announce(fa ? QStringLiteral("به علاقه‌مندی‌ها اضافه شد") : QStringLiteral("Added to Favorites"),
                 {}, QStringLiteral("heart"));
    }
    saveStateToDatabase();
    emit stateChanged();
    emit libraryChanged();
}

// --- Library & Queue Play Helpers ---
void LocalMusicModule::playTrack(const QString &trackId)
{
    QStringList ids;
    int startIdx = 0;
    const auto visible = filteredTracks();
    for (int i = 0; i < visible.size(); ++i) {
        const QString id = visible[i].toMap().value("id").toString();
        ids.append(id);
        if (id == trackId) startIdx = i;
    }
    if (ids.isEmpty() && m_trackIndexById.contains(trackId)) {
        ids.append(trackId);
        startIdx = 0;
    }
    startQueueFromIds(ids, startIdx);
}

void LocalMusicModule::playAlbum(const QString &albumKey)
{
    QStringList ids;
    for (const auto &t : m_tracks)
        if (t.albumKey == albumKey) ids.append(t.id);
    startQueueFromIds(ids, 0);
}

void LocalMusicModule::playArtist(const QString &artistName)
{
    QStringList ids;
    for (const auto &t : m_tracks)
        if (t.artist == artistName) ids.append(t.id);
    startQueueFromIds(ids, 0);
}

void LocalMusicModule::playFolder(const QString &folderPath)
{
    QStringList ids;
    for (const auto &t : m_tracks)
        if (t.folderPath == folderPath) ids.append(t.id);
    startQueueFromIds(ids, 0);
}

void LocalMusicModule::playPlaylist(const QString &playlistName)
{
    const QStringList ids = m_playlists.value(playlistName);
    QStringList valid;
    for (const auto &id : ids)
        if (m_trackIndexById.contains(id)) valid.append(id);
    startQueueFromIds(valid, 0);
}

void LocalMusicModule::playSmartMix(const QString &mixId)
{
    QVector<LocalTrack> pool = m_tracks;
    if (mixId == QStringLiteral("most_played")) {
        std::sort(pool.begin(), pool.end(), [&](const LocalTrack &a, const LocalTrack &b) {
            return m_stats.value(a.id).plays > m_stats.value(b.id).plays;
        });
    } else if (mixId == QStringLiteral("recently_added")) {
        std::sort(pool.begin(), pool.end(), [](const LocalTrack &a, const LocalTrack &b) {
            return a.addedMs > b.addedMs;
        });
    } else if (mixId == QStringLiteral("unplayed")) {
        pool.erase(std::remove_if(pool.begin(), pool.end(), [&](const LocalTrack &t) {
            return m_stats.value(t.id).plays > 0;
        }), pool.end());
    } else if (mixId == QStringLiteral("favorites_mix")) {
        pool.erase(std::remove_if(pool.begin(), pool.end(), [&](const LocalTrack &t) {
            return !m_favorites.contains(t.id);
        }), pool.end());
    }
    QStringList ids;
    for (int i = 0; i < std::min<int>(50, pool.size()); ++i)
        ids.append(pool[i].id);
    startQueueFromIds(ids, 0);
}

void LocalMusicModule::playQueueIndex(int idx)
{
    if (idx < 0 || idx >= m_queue.size()) return;
    m_selected = true;
    m_cursor = idx;
    loadTrackAtCursor(true, 0.0);
    saveStateToDatabase();
}

void LocalMusicModule::enqueueNext(const QString &trackId)
{
    if (!m_trackIndexById.contains(trackId)) return;
    const int pos = std::min<int>(m_cursor + 1, m_queue.size());
    m_queue.insert(pos, trackId);
    m_originalQueue.append(trackId);
    saveStateToDatabase();
    emit queueChanged();
}

void LocalMusicModule::enqueueEnd(const QString &trackId)
{
    if (!m_trackIndexById.contains(trackId)) return;
    m_queue.append(trackId);
    m_originalQueue.append(trackId);
    saveStateToDatabase();
    emit queueChanged();
}

void LocalMusicModule::removeFromQueue(int idx)
{
    if (idx < 0 || idx >= m_queue.size()) return;
    const bool removingCurrent = (idx == m_cursor);
    const bool wasPlaying = m_playing;
    m_queue.removeAt(idx);
    if (idx < m_cursor) --m_cursor;
    m_originalQueue = m_queue;
    if (removingCurrent) {
        if (m_queue.isEmpty()) {
            pause();
            m_currentTrackId.clear();
        } else {
            m_cursor = std::min<int>(idx, m_queue.size() - 1);
            loadTrackAtCursor(wasPlaying, 0.0);
        }
    }
    saveStateToDatabase();
    emit queueChanged();
    emit stateChanged();
}

void LocalMusicModule::clearQueue()
{
    pause();
    m_queue.clear();
    m_originalQueue.clear();
    m_cursor = 0;
    m_currentTrackId.clear();
    saveStateToDatabase();
    emit queueChanged();
    emit stateChanged();
}

void LocalMusicModule::createPlaylist(const QString &name)
{
    const QString clean = name.trimmed();
    if (clean.isEmpty() || m_playlists.contains(clean)) return;
    m_playlists.insert(clean, {});
    saveStateToDatabase();
    emit libraryChanged();
}

void LocalMusicModule::deletePlaylist(const QString &name)
{
    if (m_playlists.remove(name) > 0) {
        saveStateToDatabase();
        emit libraryChanged();
    }
}

void LocalMusicModule::addTrackToPlaylist(const QString &playlistName, const QString &trackId)
{
    if (!m_playlists.contains(playlistName) || !m_trackIndexById.contains(trackId)) return;
    auto &list = m_playlists[playlistName];
    if (!list.contains(trackId)) {
        list.append(trackId);
        saveStateToDatabase();
        emit libraryChanged();
    }
}

void LocalMusicModule::removeTrackFromPlaylist(const QString &playlistName, const QString &trackId)
{
    if (!m_playlists.contains(playlistName)) return;
    if (m_playlists[playlistName].removeAll(trackId) > 0) {
        saveStateToDatabase();
        emit libraryChanged();
    }
}

// --- Sleep Timer ---
void LocalMusicModule::startSleepMinutes(int minutes)
{
    if (minutes <= 0) { cancelSleep(); return; }
    m_sleepMode = QStringLiteral("Time");
    m_sleepEndMs = QDateTime::currentMSecsSinceEpoch() + static_cast<qint64>(minutes) * 60000;
    emit sleepChanged();
}

void LocalMusicModule::startSleepMode(const QString &mode)
{
    m_sleepMode = mode;
    m_sleepEndMs = 0;
    emit sleepChanged();
}

void LocalMusicModule::cancelSleep()
{
    m_sleepMode.clear();
    m_sleepEndMs = 0;
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_audioOutput)
        m_audioOutput->setVolume(static_cast<float>(m_volume));
#endif
    emit sleepChanged();
}

bool LocalMusicModule::sleepActive() const { return !m_sleepMode.isEmpty(); }
QString LocalMusicModule::sleepMode() const { return m_sleepMode; }

QString LocalMusicModule::sleepRemainingText() const
{
    if (m_sleepMode.isEmpty()) return {};
    if (m_sleepMode == QStringLiteral("Time") && m_sleepEndMs > 0) {
        const qint64 leftSec = std::max<qint64>(0, (m_sleepEndMs - QDateTime::currentMSecsSinceEpoch() + 999) / 1000);
        return formatTime(static_cast<double>(leftSec));
    }
    return m_sleepMode;
}

// --- Audio Output Switcher ---
void LocalMusicModule::refreshAudioOutputs()
{
    m_audioOutputs.clear();
#ifdef Q_OS_LINUX
    // Use pactl so switching updates the system-wide default PulseAudio/PipeWire sink!
    QProcess defProc;
    defProc.setProcessEnvironment(cLocaleProcEnv());
    defProc.start(QStringLiteral("pactl"), { QStringLiteral("get-default-sink") });
    QString defaultSink;
    if (defProc.waitForFinished(400))
        defaultSink = QString::fromUtf8(defProc.readAllStandardOutput()).trimmed();

    QProcess listProc;
    listProc.setProcessEnvironment(cLocaleProcEnv());
    listProc.start(QStringLiteral("pactl"), { QStringLiteral("list"), QStringLiteral("sinks") });
    if (listProc.waitForFinished(600)) {
        const QString out = QString::fromUtf8(listProc.readAllStandardOutput());
        QString curName, curDesc;
        auto flushSink = [&]() {
            if (curName.isEmpty()) return;
            QVariantMap m;
            m["id"] = curName;
            m["name"] = curDesc.isEmpty() ? curName : curDesc;
            m["active"] = (curName == defaultSink);
            if (curName == defaultSink) m_activeOutputId = curName;
            m_audioOutputs.append(m);
            curName.clear();
            curDesc.clear();
        };
        for (const QString &line : out.split('\n')) {
            const QString t = line.trimmed();
            if (t.startsWith(QStringLiteral("Sink #"))) flushSink();
            else if (t.startsWith(QStringLiteral("Name:"))) curName = t.mid(5).trimmed();
            else if (t.startsWith(QStringLiteral("Description:"))) curDesc = t.mid(12).trimmed();
        }
        flushSink();
    }
#endif
#ifdef ATOLL_HAS_MULTIMEDIA
    if (m_audioOutputs.isEmpty()) {
        const auto defDev = QMediaDevices::defaultAudioOutput();
        for (const auto &dev : QMediaDevices::audioOutputs()) {
            QVariantMap m;
            const QString id = QString::fromUtf8(dev.id());
            m["id"] = id;
            m["name"] = dev.description();
            m["active"] = (dev.id() == defDev.id());
            if (dev.id() == defDev.id()) m_activeOutputId = id;
            m_audioOutputs.append(m);
        }
    }
#endif
    emit audioOutputsChanged();
}

bool LocalMusicModule::selectAudioOutput(const QString &outputId)
{
    bool ok = false;
#ifdef Q_OS_LINUX
    if (QProcess::execute(QStringLiteral("pactl"), { QStringLiteral("set-default-sink"), outputId }) == 0) {
        ok = true;
        // Also move active sink-inputs to the new sink
        QProcess p;
        p.setProcessEnvironment(cLocaleProcEnv());
        p.start(QStringLiteral("pactl"), { QStringLiteral("list"), QStringLiteral("short"), QStringLiteral("sink-inputs") });
        if (p.waitForFinished(400)) {
            for (const QString &line : QString::fromUtf8(p.readAllStandardOutput()).split('\n')) {
                const QString idx = line.section('\t', 0, 0).trimmed();
                if (!idx.isEmpty())
                    QProcess::execute(QStringLiteral("pactl"), { QStringLiteral("move-sink-input"), idx, outputId });
            }
        }
    }
#endif
#ifdef ATOLL_HAS_MULTIMEDIA
    for (const auto &dev : QMediaDevices::audioOutputs()) {
        if (QString::fromUtf8(dev.id()) == outputId || dev.description() == outputId) {
            if (m_audioOutput)
                m_audioOutput->setDevice(dev);
            ok = true;
            break;
        }
    }
#endif
    refreshAudioOutputs();
    return ok;
}

// --- Property Getters ---
bool LocalMusicModule::selected() const { return m_selected; }
void LocalMusicModule::setSelected(bool sel)
{
    if (m_selected == sel) return;
    m_selected = sel;
    if (!m_selected && m_playing) {
        pause();
    } else if (m_selected && m_currentTrackId.isEmpty() && !m_tracks.isEmpty()) {
        if (m_queue.isEmpty()) {
            for (const auto &t : m_tracks)
                m_queue.append(t.id);
            m_originalQueue = m_queue;
            m_cursor = 0;
        }
        loadTrackAtCursor(false, 0.0);
    }
    saveStateToDatabase();
    emit stateChanged();
}

bool LocalMusicModule::hasLibrary() const { return !m_tracks.isEmpty(); }
bool LocalMusicModule::scanning() const { return m_scanning; }
QString LocalMusicModule::statusText() const { return m_statusText; }
int LocalMusicModule::trackCount() const { return m_tracks.size(); }

bool LocalMusicModule::hasCurrentTrack() const { return m_trackIndexById.contains(m_currentTrackId); }
QString LocalMusicModule::currentTrackId() const { return m_currentTrackId; }

QString LocalMusicModule::title() const
{
    const int i = m_trackIndexById.value(m_currentTrackId, -1);
    return i >= 0 ? m_tracks[i].title : QString();
}
QString LocalMusicModule::artist() const
{
    const int i = m_trackIndexById.value(m_currentTrackId, -1);
    return i >= 0 ? m_tracks[i].artist : QString();
}
QString LocalMusicModule::album() const
{
    const int i = m_trackIndexById.value(m_currentTrackId, -1);
    return i >= 0 ? m_tracks[i].album : QString();
}
QString LocalMusicModule::artUrl() const
{
    const int i = m_trackIndexById.value(m_currentTrackId, -1);
    return i >= 0 ? m_tracks[i].artUrl : QString();
}
QString LocalMusicModule::qualityText() const
{
    const int i = m_trackIndexById.value(m_currentTrackId, -1);
    if (i < 0) return {};
    const QString ext = QFileInfo(m_tracks[i].filePath).suffix().toUpper();
    return ext;
}
QColor LocalMusicModule::coverAccentColor() const { return m_coverAccentColor; }
bool LocalMusicModule::playing() const { return m_playing; }
bool LocalMusicModule::isCurrentFavorite() const { return m_favorites.contains(m_currentTrackId); }
double LocalMusicModule::positionSec() const { return m_positionSec; }
double LocalMusicModule::durationSec() const { return m_durationSec; }
QString LocalMusicModule::positionText() const { return formatTime(m_positionSec); }
QString LocalMusicModule::remainingText() const { return QStringLiteral("−") + formatTime(std::max(0.0, m_durationSec - m_positionSec)); }
QString LocalMusicModule::durationText() const { return formatTime(m_durationSec); }
double LocalMusicModule::volume() const { return m_volume; }
bool LocalMusicModule::shuffle() const { return m_shuffle; }
QString LocalMusicModule::repeatMode() const { return m_repeatMode; }

bool LocalMusicModule::hasLyrics() const { return !m_lyrics.isEmpty(); }
int LocalMusicModule::currentLyricIndex() const { return m_currentLyricIdx; }

QVariantList LocalMusicModule::lyricsLines() const
{
    QVariantList out;
    for (const auto &l : m_lyrics) {
        QVariantMap m;
        m["time"] = l.seconds;
        m["text"] = l.text;
        m["isRtl"] = l.isRtl;
        out.append(m);
    }
    return out;
}

QString LocalMusicModule::currentLyric() const
{
    if (m_currentLyricIdx >= 0 && m_currentLyricIdx < m_lyrics.size())
        return m_lyrics[m_currentLyricIdx].text;
    return {};
}
QString LocalMusicModule::prevLyric() const
{
    if (m_currentLyricIdx > 0 && m_currentLyricIdx - 1 < m_lyrics.size())
        return m_lyrics[m_currentLyricIdx - 1].text;
    return {};
}
QString LocalMusicModule::nextLyric() const
{
    if (m_currentLyricIdx + 1 >= 0 && m_currentLyricIdx + 1 < m_lyrics.size())
        return m_lyrics[m_currentLyricIdx + 1].text;
    return {};
}

QString LocalMusicModule::searchQuery() const { return m_searchQuery; }
void LocalMusicModule::setSearchQuery(const QString &q) { if (m_searchQuery != q) { m_searchQuery = q; emit libraryChanged(); } }

QString LocalMusicModule::activeCategory() const { return m_activeCategory; }
void LocalMusicModule::setActiveCategory(const QString &cat) { if (m_activeCategory != cat) { m_activeCategory = cat; m_activeGroup.clear(); emit libraryChanged(); } }

QString LocalMusicModule::activeGroup() const { return m_activeGroup; }
void LocalMusicModule::setActiveGroup(const QString &grp) { if (m_activeGroup != grp) { m_activeGroup = grp; emit libraryChanged(); } }

QVariantList LocalMusicModule::filteredTracks() const
{
    QVariantList out;
    const QString normQ = normalizeSearch(m_searchQuery);

    for (const auto &t : m_tracks) {
        if (m_activeCategory == QStringLiteral("favorites") && !m_favorites.contains(t.id))
            continue;
        if (m_activeCategory == QStringLiteral("albums") && !m_activeGroup.isEmpty() && t.albumKey != m_activeGroup)
            continue;
        if (m_activeCategory == QStringLiteral("artists") && !m_activeGroup.isEmpty() && t.artist != m_activeGroup)
            continue;
        if (m_activeCategory == QStringLiteral("folders") && !m_activeGroup.isEmpty() && t.folderPath != m_activeGroup)
            continue;
        if (m_activeCategory == QStringLiteral("playlists") && !m_activeGroup.isEmpty()) {
            if (!m_playlists.value(m_activeGroup).contains(t.id))
                continue;
        }
        if (!normQ.isEmpty()) {
            const QString hay = normalizeSearch(t.title + " " + t.artist + " " + t.album);
            if (!hay.contains(normQ))
                continue;
        }
        QVariantMap m;
        m["id"] = t.id;
        m["title"] = t.title;
        m["artist"] = t.artist;
        m["album"] = t.album;
        m["albumKey"] = t.albumKey;
        m["artUrl"] = t.artUrl;
        m["durationText"] = t.durationSec > 0 ? formatTime(t.durationSec) : QStringLiteral("--:--");
        m["favorite"] = m_favorites.contains(t.id);
        m["isCurrent"] = (t.id == m_currentTrackId);
        m["plays"] = m_stats.value(t.id).plays;
        out.append(m);
    }
    return out;
}

QVariantList LocalMusicModule::albums() const
{
    QHash<QString, QVariantMap> map;
    QStringList order;
    for (const auto &t : m_tracks) {
        if (!map.contains(t.albumKey)) {
            QVariantMap m;
            m["key"] = t.albumKey;
            m["album"] = t.album;
            m["artist"] = t.artist;
            m["artUrl"] = t.artUrl;
            m["count"] = 1;
            m["isCurrent"] = (t.albumKey == album() || (hasCurrentTrack() && m_tracks[m_trackIndexById.value(m_currentTrackId)].albumKey == t.albumKey));
            map.insert(t.albumKey, m);
            order.append(t.albumKey);
        } else {
            auto &m = map[t.albumKey];
            m["count"] = m["count"].toInt() + 1;
            if (m["artUrl"].toString().isEmpty() && !t.artUrl.isEmpty())
                m["artUrl"] = t.artUrl;
        }
    }
    QVariantList out;
    for (const auto &k : order)
        out.append(map.value(k));
    return out;
}

QVariantList LocalMusicModule::artists() const
{
    QHash<QString, int> counts;
    QHash<QString, QString> arts;
    for (const auto &t : m_tracks) {
        counts[t.artist] += 1;
        if (!arts.contains(t.artist) && !t.artUrl.isEmpty())
            arts[t.artist] = t.artUrl;
    }
    QStringList keys = counts.keys();
    std::sort(keys.begin(), keys.end(), [](const QString &a, const QString &b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const auto &k : keys) {
        QVariantMap m;
        m["name"] = k;
        m["count"] = counts[k];
        m["artUrl"] = arts.value(k);
        out.append(m);
    }
    return out;
}

QVariantList LocalMusicModule::folders() const
{
    QHash<QString, int> counts;
    for (const auto &t : m_tracks)
        counts[t.folderPath] += 1;
    QVariantList out;
    for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) {
        QVariantMap m;
        m["path"] = it.key();
        m["name"] = QDir(it.key()).dirName();
        m["count"] = it.value();
        out.append(m);
    }
    return out;
}

QVariantList LocalMusicModule::playlists() const
{
    QVariantList out;
    for (auto it = m_playlists.constBegin(); it != m_playlists.constEnd(); ++it) {
        QVariantMap m;
        m["name"] = it.key();
        m["count"] = it.value().size();
        out.append(m);
    }
    return out;
}

QVariantList LocalMusicModule::queueItems() const
{
    QVariantList out;
    for (int i = 0; i < m_queue.size(); ++i) {
        const int idx = m_trackIndexById.value(m_queue[i], -1);
        if (idx < 0) continue;
        const auto &t = m_tracks[idx];
        QVariantMap m;
        m["queueIndex"] = i;
        m["id"] = t.id;
        m["title"] = t.title;
        m["artist"] = t.artist;
        m["artUrl"] = t.artUrl;
        m["durationText"] = t.durationSec > 0 ? formatTime(t.durationSec) : QStringLiteral("--:--");
        m["isCurrent"] = (i == m_cursor);
        out.append(m);
    }
    return out;
}

int LocalMusicModule::queueCursor() const { return m_cursor; }

QVariantMap LocalMusicModule::recapStats() const
{
    int totalPlays = 0;
    double totalSeconds = 0.0;
    QHash<QString, int> artistPlays;
    QVector<QPair<int, QString>> trackRanks;

    for (auto it = m_stats.constBegin(); it != m_stats.constEnd(); ++it) {
        totalPlays += it.value().plays;
        totalSeconds += it.value().totalSeconds;
        const int idx = m_trackIndexById.value(it.key(), -1);
        if (idx >= 0) {
            artistPlays[m_tracks[idx].artist] += it.value().plays;
            trackRanks.append({ it.value().plays, it.key() });
        }
    }
    std::sort(trackRanks.begin(), trackRanks.end(), [](const auto &a, const auto &b) { return a.first > b.first; });

    QVariantList topTracks;
    for (int i = 0; i < std::min<int>(5, trackRanks.size()); ++i) {
        const int idx = m_trackIndexById.value(trackRanks[i].second, -1);
        if (idx < 0 || trackRanks[i].first <= 0) continue;
        QVariantMap m;
        m["id"] = m_tracks[idx].id;
        m["title"] = m_tracks[idx].title;
        m["artist"] = m_tracks[idx].artist;
        m["artUrl"] = m_tracks[idx].artUrl;
        m["plays"] = trackRanks[i].first;
        topTracks.append(m);
    }

    QVector<QPair<int, QString>> artistRanks;
    for (auto it = artistPlays.constBegin(); it != artistPlays.constEnd(); ++it)
        if (it.value() > 0) artistRanks.append({ it.value(), it.key() });
    std::sort(artistRanks.begin(), artistRanks.end(), [](const auto &a, const auto &b) { return a.first > b.first; });

    QVariantList topArtists;
    for (int i = 0; i < std::min<int>(5, artistRanks.size()); ++i) {
        QVariantMap m;
        m["name"] = artistRanks[i].second;
        m["plays"] = artistRanks[i].first;
        topArtists.append(m);
    }

    QVariantMap out;
    out["totalPlays"] = totalPlays;
    out["totalMinutes"] = qRound(totalSeconds / 60.0);
    out["trackCount"] = m_tracks.size();
    out["favoritesCount"] = m_favorites.size();
    out["topTracks"] = topTracks;
    out["topArtists"] = topArtists;
    return out;
}

QVariantList LocalMusicModule::audioOutputs() const { return m_audioOutputs; }
QString LocalMusicModule::activeOutputId() const { return m_activeOutputId; }

} // namespace Atoll
