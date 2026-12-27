#include "MprisMediaProvider.h"

#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <QVariantMap>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace Atoll {

MprisMediaProvider::MprisMediaProvider(QObject *parent)
    : IMediaProvider(parent)
{
}

static QVariant getDbusProp(const QString &service, const QString &iface, const QString &prop)
{
    QDBusInterface props(service, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.freedesktop.DBus.Properties"),
                         QDBusConnection::sessionBus());
    if (!props.isValid())
        return {};
    QDBusReply<QDBusVariant> reply = props.call(QStringLiteral("Get"), iface, prop);
    return reply.isValid() ? reply.value().variant() : QVariant{};
}

static void setDbusProp(const QString &service, const QString &iface, const QString &prop, const QVariant &val)
{
    QDBusInterface props(service, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.freedesktop.DBus.Properties"),
                         QDBusConnection::sessionBus());
    if (props.isValid())
        props.asyncCall(QStringLiteral("Set"), iface, prop, QVariant::fromValue(QDBusVariant(val)));
}

void MprisMediaProvider::parseCleanTitleArtist(const QString &rawName, QString &titleOut, QString &artistOut)
{
    QString clean = rawName.trimmed();
    // Strip common audio/video file extensions
    static const QRegularExpression extRx(QStringLiteral("\\.(mp3|flac|m4a|ogg|opus|wav|aac|wma|mp4|mkv|webm|avi)$"),
                                          QRegularExpression::CaseInsensitiveOption);
    clean.remove(extRx);
    // Strip quality tags like (320), [320], (128kbps)
    static const QRegularExpression qualRx(QStringLiteral("\\s*[\\(\\[]\\s*(320|256|192|128|flac|hq|hd|kbps|\\d+kbps)\\s*[\\)\\]]"),
                                           QRegularExpression::CaseInsensitiveOption);
    clean.remove(qualRx);
    // Strip leading track numbers like "07 " or "07 - " or "07. "
    static const QRegularExpression numRx(QStringLiteral("^\\d{1,3}[\\.\\s\\-_]+"));
    clean.remove(numRx);
    clean = clean.trimmed();

    const int sep = clean.indexOf(QStringLiteral(" - "));
    if (sep > 0 && sep + 3 < clean.size()) {
        artistOut = clean.left(sep).trimmed();
        titleOut = clean.mid(sep + 3).trimmed();
    } else {
        titleOut = clean;
    }
}

QString MprisMediaProvider::extractLocalFileFromPid(int pid)
{
    if (pid <= 1)
        return {};
    QFile f(QStringLiteral("/proc/%1/cmdline").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QList<QByteArray> args = f.readAll().split('\0');
    static const QStringList mediaExts = {
        QStringLiteral(".mp3"), QStringLiteral(".flac"), QStringLiteral(".m4a"),
        QStringLiteral(".ogg"), QStringLiteral(".opus"), QStringLiteral(".wav"),
        QStringLiteral(".aac"), QStringLiteral(".wma"), QStringLiteral(".mp4"),
        QStringLiteral(".mkv"), QStringLiteral(".webm")
    };
    for (int i = 1; i < args.size(); ++i) {
        if (args[i].isEmpty()) continue;
        QString candidate = QString::fromUtf8(args[i]);
        if (candidate.startsWith(QStringLiteral("file://")))
            candidate = QUrl(candidate).toLocalFile();
        const QString lower = candidate.toLower();
        for (const QString &ext : mediaExts) {
            if (lower.endsWith(ext) && QFileInfo::exists(candidate))
                return candidate;
        }
    }
    return {};
}

// Fast pure-C++ ID3v2 APIC embedded album art extractor (for local .mp3 files played in mpv/ffplay)
QString MprisMediaProvider::extractEmbeddedOrFolderArt(const QString &audioPath)
{
    if (audioPath.isEmpty() || !QFileInfo::exists(audioPath))
        return {};

    const QByteArray hash = QCryptographicHash::hash(audioPath.toUtf8(), QCryptographicHash::Md5).toHex();
    const QString cacheJpg = QDir::tempPath() + QStringLiteral("/atoll_art_%1.jpg").arg(QString::fromLatin1(hash));
    const QString cachePng = QDir::tempPath() + QStringLiteral("/atoll_art_%1.png").arg(QString::fromLatin1(hash));
    if (QFileInfo::exists(cacheJpg)) return QUrl::fromLocalFile(cacheJpg).toString();
    if (QFileInfo::exists(cachePng)) return QUrl::fromLocalFile(cachePng).toString();

    if (audioPath.endsWith(QStringLiteral(".mp3"), Qt::CaseInsensitive)) {
        QFile f(audioPath);
        if (f.open(QIODevice::ReadOnly)) {
            const QByteArray hdr = f.read(10);
            if (hdr.size() == 10 && hdr.startsWith("ID3")) {
                const int ver = static_cast<unsigned char>(hdr[3]);
                const int tagSize = ((static_cast<unsigned char>(hdr[6]) & 0x7F) << 21)
                                  | ((static_cast<unsigned char>(hdr[7]) & 0x7F) << 14)
                                  | ((static_cast<unsigned char>(hdr[8]) & 0x7F) << 7)
                                  |  (static_cast<unsigned char>(hdr[9]) & 0x7F);
                const int readCap = std::min(tagSize, 4 * 1024 * 1024);
                const QByteArray tag = f.read(readCap);
                int pos = 0;
                while (pos + 10 < tag.size()) {
                    const QByteArray frameId = tag.mid(pos, 4);
                    if (frameId[0] == 0)
                        break;
                    int fSize = 0;
                    if (ver == 4) {
                        fSize = ((static_cast<unsigned char>(tag[pos + 4]) & 0x7F) << 21)
                              | ((static_cast<unsigned char>(tag[pos + 5]) & 0x7F) << 14)
                              | ((static_cast<unsigned char>(tag[pos + 6]) & 0x7F) << 7)
                              |  (static_cast<unsigned char>(tag[pos + 7]) & 0x7F);
                    } else {
                        fSize = (static_cast<unsigned char>(tag[pos + 4]) << 24)
                              | (static_cast<unsigned char>(tag[pos + 5]) << 16)
                              | (static_cast<unsigned char>(tag[pos + 6]) << 8)
                              |  static_cast<unsigned char>(tag[pos + 7]);
                    }
                    if (fSize <= 0 || pos + 10 + fSize > tag.size())
                        break;
                    if (frameId == "APIC") {
                        const QByteArray payload = tag.mid(pos + 10, fSize);
                        // Locate JPEG (FF D8 FF) or PNG (89 50 4E 47) magic signature inside APIC frame
                        int imgOff = payload.indexOf("\xFF\xD8\xFF");
                        bool isPng = false;
                        if (imgOff < 0) {
                            imgOff = payload.indexOf("\x89PNG");
                            isPng = (imgOff >= 0);
                        }
                        if (imgOff >= 0 && payload.size() - imgOff > 128) {
                            const QString outPath = isPng ? cachePng : cacheJpg;
                            QFile out(outPath);
                            if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                                out.write(payload.mid(imgOff));
                                out.close();
                                return QUrl::fromLocalFile(outPath).toString();
                            }
                        }
                        break;
                    }
                    pos += 10 + fSize;
                }
            }
        }
    }

    // Fallback: folder cover image (cover.jpg, folder.jpg, front.jpg, album.jpg)
    const QDir dir = QFileInfo(audioPath).dir();
    static const QStringList coverNames = {
        QStringLiteral("cover.jpg"), QStringLiteral("cover.png"),
        QStringLiteral("folder.jpg"), QStringLiteral("folder.png"),
        QStringLiteral("front.jpg"), QStringLiteral("album.jpg")
    };
    for (const QString &cn : coverNames) {
        if (dir.exists(cn))
            return QUrl::fromLocalFile(dir.filePath(cn)).toString();
    }
    return {};
}

QVector<MediaTrackInfo> MprisMediaProvider::pollMpris()
{
    QVector<MediaTrackInfo> found;
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface())
        return found;

    const QDBusReply<QStringList> namesReply = bus.interface()->registeredServiceNames();
    if (!namesReply.isValid())
        return found;

    const QString playerIface = QStringLiteral("org.mpris.MediaPlayer2.Player");
    const QString rootIface = QStringLiteral("org.mpris.MediaPlayer2");

    for (const QString &service : namesReply.value()) {
        if (!service.startsWith(QStringLiteral("org.mpris.MediaPlayer2.")))
            continue;

        MediaTrackInfo info;
        info.playerId = service;
        info.playerName = getDbusProp(service, rootIface, QStringLiteral("Identity")).toString();
        if (info.playerName.isEmpty())
            info.playerName = service.section('.', 3);

        const QString status = getDbusProp(service, playerIface, QStringLiteral("PlaybackStatus")).toString();
        info.playing = (status == QStringLiteral("Playing"));
        info.canSeek = getDbusProp(service, playerIface, QStringLiteral("CanSeek")).toBool();
        const QVariant volVar = getDbusProp(service, playerIface, QStringLiteral("Volume"));
        info.volume = volVar.isValid() ? std::clamp(volVar.toDouble(), 0.0, 1.0) : 1.0;
        info.shuffle = getDbusProp(service, playerIface, QStringLiteral("Shuffle")).toBool();
        info.loopStatus = getDbusProp(service, playerIface, QStringLiteral("LoopStatus")).toString();
        if (info.loopStatus.isEmpty()) info.loopStatus = QStringLiteral("None");

        const qint64 posUsec = getDbusProp(service, playerIface, QStringLiteral("Position")).toLongLong();
        info.positionSec = std::max(0.0, posUsec / 1000000.0);

        const QVariant metaVar = getDbusProp(service, playerIface, QStringLiteral("Metadata"));
        QVariantMap meta;
        if (metaVar.canConvert<QDBusArgument>()) {
            metaVar.value<QDBusArgument>() >> meta;
        } else {
            meta = metaVar.toMap();
        }

        info.title = meta.value(QStringLiteral("xesam:title")).toString();
        const QStringList artists = meta.value(QStringLiteral("xesam:artist")).toStringList();
        info.artist = artists.isEmpty() ? meta.value(QStringLiteral("xesam:artist")).toString() : artists.join(QStringLiteral(", "));
        info.album = meta.value(QStringLiteral("xesam:album")).toString();
        info.artUrl = meta.value(QStringLiteral("mpris:artUrl")).toString();
        const qint64 lenUsec = meta.value(QStringLiteral("mpris:length")).toLongLong();
        info.durationSec = std::max(0.0, lenUsec / 1000000.0);

        const QString trackUrl = meta.value(QStringLiteral("xesam:url")).toString();
        if (trackUrl.startsWith(QStringLiteral("file://"))) {
            info.localFilePath = QUrl(trackUrl).toLocalFile();
            if (info.title.isEmpty()) {
                QString parsedTitle, parsedArtist;
                parseCleanTitleArtist(QFileInfo(info.localFilePath).fileName(), parsedTitle, parsedArtist);
                info.title = parsedTitle;
                if (info.artist.isEmpty()) info.artist = parsedArtist;
            }
            if (info.artUrl.isEmpty())
                info.artUrl = extractEmbeddedOrFolderArt(info.localFilePath);
        }

        if (!info.title.isEmpty() || info.playing)
            found.append(info);
    }
    return found;
}

QVector<MediaTrackInfo> MprisMediaProvider::pollPulseAudioStreams(const QVector<MediaTrackInfo> &mprisPlayers)
{
    QVector<MediaTrackInfo> extra;

    QProcess proc;
    proc.start(QStringLiteral("pactl"), { QStringLiteral("list"), QStringLiteral("sink-inputs") });
    if (!proc.waitForFinished(450) || proc.exitCode() != 0)
        return extra;

    const QString out = QString::fromUtf8(proc.readAllStandardOutput());
    if (out.trimmed().isEmpty())
        return extra;

    // Collect lowercase names already handled by MPRIS2 to avoid duplicates
    QSet<QString> mprisKeys;
    for (const auto &mp : mprisPlayers) {
        mprisKeys.insert(mp.playerName.toLower());
        const QString svcPart = mp.playerId.section('.', 3, 3).toLower();
        if (!svcPart.isEmpty()) mprisKeys.insert(svcPart);
    }

    static const QRegularExpression sinkHdrRx(QStringLiteral("^Sink Input #(\\d+)"));
    static const QRegularExpression volPctRx(QStringLiteral("(\\d+)%"));
    static const QRegularExpression propRx(QStringLiteral("^\\s*([\\w\\.\\-]+)\\s*=\\s*\"(.*)\"\\s*$"));

    struct PaStream {
        QString id;
        bool corked = false;
        bool muted = false;
        double volume = 1.0;
        QString appName;
        QString mediaName;
        QString mediaRole;
        QString binary;
        int pid = 0;
    };

    QVector<PaStream> streams;
    PaStream cur;
    bool inBlock = false;

    auto flush = [&]() {
        if (!inBlock || cur.id.isEmpty()) return;
        streams.append(cur);
        cur = PaStream{};
        inBlock = false;
    };

    const QStringList lines = out.split('\n');
    for (const QString &rawLine : lines) {
        const auto mHdr = sinkHdrRx.match(rawLine);
        if (mHdr.hasMatch()) {
            flush();
            inBlock = true;
            cur.id = mHdr.captured(1);
            continue;
        }
        if (!inBlock) continue;

        const QString trimmed = rawLine.trimmed();
        if (trimmed.startsWith(QStringLiteral("Corked:"))) {
            cur.corked = trimmed.contains(QStringLiteral("yes"), Qt::CaseInsensitive);
        } else if (trimmed.startsWith(QStringLiteral("Mute:"))) {
            cur.muted = trimmed.contains(QStringLiteral("yes"), Qt::CaseInsensitive);
        } else if (trimmed.startsWith(QStringLiteral("Volume:"))) {
            const auto vm = volPctRx.match(trimmed);
            if (vm.hasMatch())
                cur.volume = std::clamp(vm.captured(1).toDouble() / 100.0, 0.0, 1.5);
        } else {
            const auto pm = propRx.match(rawLine);
            if (pm.hasMatch()) {
                const QString k = pm.captured(1);
                const QString v = pm.captured(2);
                if (k == QStringLiteral("application.name")) cur.appName = v;
                else if (k == QStringLiteral("media.name")) cur.mediaName = v;
                else if (k == QStringLiteral("media.role")) cur.mediaRole = v;
                else if (k == QStringLiteral("application.process.binary")) cur.binary = v;
                else if (k == QStringLiteral("application.process.id")) cur.pid = v.toInt();
            }
        }
    }
    flush();

    for (const auto &st : streams) {
        const QString appLow = st.appName.toLower();
        const QString mediaLow = st.mediaName.toLower();
        const QString binLow = st.binary.toLower();

        // Skip system sounds, dummy renderers, and event noises
        if (mediaLow.contains(QStringLiteral("dummy"))
            || st.mediaRole == QStringLiteral("event")
            || st.mediaRole == QStringLiteral("notification")
            || appLow.contains(QStringLiteral("speech-dispatcher"))
            || appLow.contains(QStringLiteral("libcanberra"))
            || appLow.contains(QStringLiteral("cinnamon"))
            || binLow == QStringLiteral("atoll")) {
            continue;
        }

        // Skip if already represented cleanly via MPRIS2
        bool alreadyMpris = false;
        for (const QString &mk : mprisKeys) {
            if (mk.isEmpty()) continue;
            if (appLow.contains(mk) || binLow.contains(mk) || mk.contains(appLow)
                || (appLow.contains(QStringLiteral("chrome")) && mk.contains(QStringLiteral("chromium")))
                || (appLow.contains(QStringLiteral("chromium")) && mk.contains(QStringLiteral("chrome")))) {
                alreadyMpris = true;
                break;
            }
        }
        if (alreadyMpris)
            continue;

        MediaTrackInfo info;
        info.playerId = QStringLiteral("pa:%1").arg(st.id);
        info.playerName = st.appName.isEmpty() ? (st.binary.isEmpty() ? QStringLiteral("System Audio") : st.binary) : st.appName;
        info.playing = !st.corked && !st.muted;
        info.volume = std::clamp(st.volume, 0.0, 1.0);
        info.canSeek = false;
        info.loopStatus = QStringLiteral("None");

        // Enrich from local file path if playing a local file (e.g. mpv / ffplay / celluloid)
        info.localFilePath = extractLocalFileFromPid(st.pid);
        QString rawTitle = st.mediaName;
        if ((rawTitle.isEmpty() || rawTitle.compare(QStringLiteral("AudioStream"), Qt::CaseInsensitive) == 0
             || rawTitle.compare(QStringLiteral("Playback"), Qt::CaseInsensitive) == 0)
            && !info.localFilePath.isEmpty()) {
            rawTitle = QFileInfo(info.localFilePath).fileName();
        }

        QString parsedTitle, parsedArtist;
        parseCleanTitleArtist(rawTitle, parsedTitle, parsedArtist);
        info.title = parsedTitle.isEmpty() ? info.playerName : parsedTitle;
        info.artist = parsedArtist.isEmpty() ? info.playerName : parsedArtist;
        if (!info.localFilePath.isEmpty())
            info.artUrl = extractEmbeddedOrFolderArt(info.localFilePath);

        extra.append(info);
    }

    return extra;
}

void MprisMediaProvider::poll()
{
    if (m_polling)
        return;
    m_polling = true;

    // 1. Read MPRIS2 on session bus (fast, main thread safe for QDBusConnection::sessionBus)
    QVector<MediaTrackInfo> mprisList = pollMpris();

    // 2. Poll PipeWire / PulseAudio sink-inputs asynchronously so local players (mpv, ffplay, etc.) show up with zero UI blocking
    QPointer<MprisMediaProvider> self(this);
    (void)QtConcurrent::run([self, mprisList = std::move(mprisList)]() mutable {
        auto paList = pollPulseAudioStreams(mprisList);
        for (auto &p : paList)
            mprisList.append(std::move(p));

        QMetaObject::invokeMethod(self, [self, combined = std::move(mprisList)]() mutable {
            if (!self) return;
            self->m_polling = false;
            self->m_players = std::move(combined);
            emit self->playersUpdated();
        }, Qt::QueuedConnection);
    });
}

QVector<MediaTrackInfo> MprisMediaProvider::players() const { return m_players; }

void MprisMediaProvider::playPause(const QString &playerId)
{
    if (playerId.startsWith(QStringLiteral("pa:"))) {
        const QString id = playerId.mid(3);
        QProcess::startDetached(QStringLiteral("pactl"),
                                { QStringLiteral("set-sink-input-mute"), id, QStringLiteral("toggle") });
        return;
    }
    QDBusInterface iface(playerId, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.mpris.MediaPlayer2.Player"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) iface.asyncCall(QStringLiteral("PlayPause"));
}

void MprisMediaProvider::next(const QString &playerId)
{
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    QDBusInterface iface(playerId, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.mpris.MediaPlayer2.Player"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) iface.asyncCall(QStringLiteral("Next"));
}

void MprisMediaProvider::previous(const QString &playerId)
{
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    QDBusInterface iface(playerId, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.mpris.MediaPlayer2.Player"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) iface.asyncCall(QStringLiteral("Previous"));
}

void MprisMediaProvider::seek(const QString &playerId, double positionSec)
{
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    const QVariant metaVar = getDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("Metadata"));
    QVariantMap meta;
    if (metaVar.canConvert<QDBusArgument>())
        metaVar.value<QDBusArgument>() >> meta;
    else
        meta = metaVar.toMap();

    const QDBusObjectPath trackId = meta.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>();
    QDBusInterface iface(playerId, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.mpris.MediaPlayer2.Player"),
                         QDBusConnection::sessionBus());
    if (iface.isValid() && !trackId.path().isEmpty()) {
        iface.asyncCall(QStringLiteral("SetPosition"),
                        QVariant::fromValue(trackId),
                        static_cast<qint64>(positionSec * 1000000.0));
    }
}

void MprisMediaProvider::setVolume(const QString &playerId, double volume)
{
    const double clamped = std::clamp(volume, 0.0, 1.0);
    if (playerId.startsWith(QStringLiteral("pa:"))) {
        const QString id = playerId.mid(3);
        const int pct = static_cast<int>(clamped * 100.0 + 0.5);
        QProcess::startDetached(QStringLiteral("pactl"),
                                { QStringLiteral("set-sink-input-volume"), id, QStringLiteral("%1%").arg(pct) });
        return;
    }
    setDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"),
                QStringLiteral("Volume"), clamped);
}

void MprisMediaProvider::toggleShuffle(const QString &playerId)
{
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    const bool cur = getDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("Shuffle")).toBool();
    setDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("Shuffle"), !cur);
}

void MprisMediaProvider::cycleLoopStatus(const QString &playerId)
{
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    const QString cur = getDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("LoopStatus")).toString();
    QString nextMode = QStringLiteral("Playlist");
    if (cur == QStringLiteral("Playlist")) nextMode = QStringLiteral("Track");
    else if (cur == QStringLiteral("Track")) nextMode = QStringLiteral("None");
    setDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("LoopStatus"), nextMode);
}

} // namespace Atoll
