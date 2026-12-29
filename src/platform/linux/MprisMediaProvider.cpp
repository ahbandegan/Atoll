#include "MprisMediaProvider.h"

#include <QCryptographicHash>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLocalSocket>
#include <QMap>
#include <QMetaObject>
#include <QMutexLocker>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <unistd.h>

namespace Atoll {

namespace {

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

quint32 readSyncSafe32(const QByteArray &b, int pos)
{
    return ((static_cast<quint32>(static_cast<quint8>(b[pos])) & 0x7F) << 21)
         | ((static_cast<quint32>(static_cast<quint8>(b[pos + 1])) & 0x7F) << 14)
         | ((static_cast<quint32>(static_cast<quint8>(b[pos + 2])) & 0x7F) << 7)
         | (static_cast<quint32>(static_cast<quint8>(b[pos + 3])) & 0x7F);
}

QByteArray removeUnsync(const QByteArray &in)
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

QString writeCachedArtImage(const QByteArray &rawBytes, const QString &cacheBaseNoExt)
{
    if (rawBytes.size() < 64 || rawBytes.size() > 20 * 1024 * 1024)
        return {};

    int imgOff = rawBytes.indexOf("\xFF\xD8\xFF");
    if (imgOff < 0)
        imgOff = rawBytes.indexOf("\x89PNG");
    if (imgOff < 0)
        imgOff = rawBytes.indexOf("RIFF");
    const QByteArray slice = (imgOff > 0) ? rawBytes.mid(imgOff) : rawBytes;

    QImage img;
    if (!img.loadFromData(slice))
        return {};
    if (img.width() > 480 || img.height() > 480)
        img = img.scaled(480, 480, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    const QString outPath = cacheBaseNoExt + QStringLiteral(".jpg");
    if (img.save(outPath, "JPG", 88))
        return QUrl::fromLocalFile(outPath).toString();
    return {};
}

QByteArray extractMp4CovrFromMoov(const QByteArray &moov)
{
    // Iterative search through container boxes (moov -> udta -> meta -> ilst -> covr -> data)
    auto findCovr = [&](auto &self, int start, int end) -> QByteArray {
        int pos = start;
        while (pos + 8 <= end) {
            const quint32 boxLen = readBE32(moov, pos);
            const QByteArray boxType = moov.mid(pos + 4, 4);
            if (boxLen < 8 || pos + static_cast<int>(boxLen) > end)
                break;
            const int bodyStart = pos + 8;
            const int bodyEnd = pos + static_cast<int>(boxLen);

            if (boxType == "udta" || boxType == "ilst") {
                const QByteArray hit = self(self, bodyStart, bodyEnd);
                if (!hit.isEmpty()) return hit;
            } else if (boxType == "meta" && bodyStart + 4 <= bodyEnd) {
                const QByteArray hit = self(self, bodyStart + 4, bodyEnd);
                if (!hit.isEmpty()) return hit;
            } else if (boxType == "covr") {
                int dp = bodyStart;
                while (dp + 16 <= bodyEnd) {
                    const quint32 dLen = readBE32(moov, dp);
                    const QByteArray dType = moov.mid(dp + 4, 4);
                    if (dLen < 16 || dp + static_cast<int>(dLen) > bodyEnd)
                        break;
                    if (dType == "data")
                        return moov.mid(dp + 16, static_cast<int>(dLen) - 16);
                    dp += static_cast<int>(dLen);
                }
            }
            pos += static_cast<int>(boxLen);
        }
        return {};
    };
    return findCovr(findCovr, 0, moov.size());
}

QString expandHomePath(QString path)
{
    path = path.trimmed();
    if (path.startsWith('"') && path.endsWith('"') && path.size() >= 2)
        path = path.mid(1, path.size() - 2);
    if (path.startsWith(QStringLiteral("~/")))
        path = QDir::homePath() + path.mid(1);
    return path;
}

QString escapeMpdArg(QString s)
{
    s.replace('\\', QStringLiteral("\\\\"));
    s.replace('"', QStringLiteral("\\\""));
    return QStringLiteral("\"%1\"").arg(s);
}

QString formatShortDuration(double sec)
{
    const int total = std::max(0, qRound(sec));
    if (total <= 0) return QStringLiteral("--:--");
    if (total >= 3600)
        return QStringLiteral("%1:%2:%3").arg(total / 3600).arg((total / 60) % 60, 2, 10, QLatin1Char('0')).arg(total % 60, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
}

QProcessEnvironment cLocaleEnv()
{
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    env.insert(QStringLiteral("LANG"), QStringLiteral("C"));
    return env;
}

} // namespace

MprisMediaProvider::MprisMediaProvider(QObject *parent)
    : IMediaProvider(parent)
{
}

void MprisMediaProvider::scheduleQuickPoll(int delayMs)
{
    if (m_repollQueued)
        return;
    m_repollQueued = true;
    QTimer::singleShot(delayMs, this, [this]() {
        m_repollQueued = false;
        poll();
    });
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
    static const QRegularExpression extRx(QStringLiteral("\\.(mp3|flac|m4a|ogg|opus|wav|aac|wma|mp4|mkv|webm|avi)$"),
                                          QRegularExpression::CaseInsensitiveOption);
    clean.remove(extRx);
    static const QRegularExpression qualRx(QStringLiteral("\\s*[\\(\\[]\\s*(320|256|192|128|flac|hq|hd|kbps|\\d+kbps)\\s*[\\)\\]]"),
                                           QRegularExpression::CaseInsensitiveOption);
    clean.remove(qualRx);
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

// Universal embedded & folder cover art extractor (ID3v2.2/2.3/2.4 up to 16MB, FLAC PICTURE, MP4/M4A covr, folder art)
QString MprisMediaProvider::extractEmbeddedOrFolderArt(const QString &audioPath)
{
    if (audioPath.isEmpty())
        return {};
    QFileInfo fi(audioPath);
    if (!fi.exists() || !fi.isReadable())
        return {};

    const QByteArray hash = QCryptographicHash::hash(
        (fi.absoluteFilePath() + QStringLiteral("|") + QString::number(fi.size())).toUtf8(),
        QCryptographicHash::Md5).toHex();
    const QString cacheBase = QDir::tempPath() + QStringLiteral("/atoll_art_%1").arg(QString::fromLatin1(hash));
    if (QFileInfo::exists(cacheBase + QStringLiteral(".jpg")))
        return QUrl::fromLocalFile(cacheBase + QStringLiteral(".jpg")).toString();

    QFile f(audioPath);
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray magic = f.read(12);

        // 1. ID3v2.2 / v2.3 / v2.4
        if (magic.size() >= 10 && magic.startsWith("ID3")) {
            const quint8 ver = static_cast<quint8>(magic[3]);
            const quint8 id3Flags = static_cast<quint8>(magic[5]);
            const int tagSize = static_cast<int>(readSyncSafe32(magic, 6));
            const int readCap = std::min(tagSize, 16 * 1024 * 1024);
            f.seek(10);
            QByteArray tag = f.read(readCap);
            if ((id3Flags & 0x80) != 0 && ver <= 3)
                tag = removeUnsync(tag);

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
                    if (fid == "PIC") {
                        const QString url = writeCachedArtImage(tag.mid(pos + 6, fSize), cacheBase);
                        if (!url.isEmpty()) return url;
                        break;
                    }
                    pos += 6 + fSize;
                }
            } else {
                while (pos + 10 <= tag.size()) {
                    const QByteArray fid = tag.mid(pos, 4);
                    if (fid[0] == '\0') break;
                    const int fSize = (ver >= 4) ? static_cast<int>(readSyncSafe32(tag, pos + 4))
                                                 : static_cast<int>(readBE32(tag, pos + 4));
                    const quint8 fFlags2 = static_cast<quint8>(tag[pos + 9]);
                    if (fSize <= 0 || pos + 10 + fSize > tag.size()) break;
                    if (fid == "APIC") {
                        QByteArray payload = tag.mid(pos + 10, fSize);
                        if ((fFlags2 & 0x01) != 0 && payload.size() > 4)
                            payload = payload.mid(4); // ID3v2.4 Data Length Indicator
                        if ((fFlags2 & 0x02) != 0)
                            payload = removeUnsync(payload);
                        const QString url = writeCachedArtImage(payload, cacheBase);
                        if (!url.isEmpty()) return url;
                        break;
                    }
                    pos += 10 + fSize;
                }
            }
        }
        // 2. FLAC METADATA_BLOCK_PICTURE
        else if (magic.size() >= 4 && magic.startsWith("fLaC")) {
            f.seek(4);
            while (!f.atEnd()) {
                const QByteArray bh = f.read(4);
                if (bh.size() < 4) break;
                const bool isLast = (static_cast<quint8>(bh[0]) & 0x80) != 0;
                const quint8 bType = static_cast<quint8>(bh[0]) & 0x7F;
                const int bLen = static_cast<int>(readBE24(bh, 1));
                if (bLen < 0 || bLen > 16 * 1024 * 1024) break;
                if (bType == 6 && bLen > 32) {
                    const QByteArray pic = f.read(bLen);
                    int pp = 4;
                    if (pp + 4 <= pic.size()) {
                        const int mimeLen = static_cast<int>(readBE32(pic, pp));
                        pp += 4 + mimeLen;
                        if (pp + 4 <= pic.size()) {
                            const int descLen = static_cast<int>(readBE32(pic, pp));
                            pp += 4 + descLen + 16;
                            if (pp + 4 <= pic.size()) {
                                const int dataLen = static_cast<int>(readBE32(pic, pp));
                                pp += 4;
                                if (dataLen > 0 && pp + dataLen <= pic.size()) {
                                    const QString url = writeCachedArtImage(pic.mid(pp, dataLen), cacheBase);
                                    if (!url.isEmpty()) return url;
                                }
                            }
                        }
                    }
                } else {
                    f.seek(f.pos() + bLen);
                }
                if (isLast) break;
            }
        }
        // 3. MP4 / M4A (ftyp at offset 4 — works even when saved with .mp3 extension!)
        else if (magic.size() >= 8 && magic.mid(4, 4) == "ftyp") {
            const qint64 totalSz = f.size();
            qint64 pos = 0;
            while (pos + 8 <= totalSz) {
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
                    aLen = totalSz - pos;
                }
                if (aLen < hdrLen || pos + aLen > totalSz) break;
                if (aType == "moov" && (aLen - hdrLen) <= 16 * 1024 * 1024) {
                    const QByteArray moov = f.read(aLen - hdrLen);
                    const QByteArray covr = extractMp4CovrFromMoov(moov);
                    if (!covr.isEmpty()) {
                        const QString url = writeCachedArtImage(covr, cacheBase);
                        if (!url.isEmpty()) return url;
                    }
                    break;
                }
                pos += aLen;
            }
        }
    }

    // 4. Folder cover image fallback
    const QDir dir = fi.dir();
    static const QStringList coverNames = {
        QStringLiteral("cover.jpg"), QStringLiteral("cover.jpeg"), QStringLiteral("cover.png"), QStringLiteral("cover.webp"),
        QStringLiteral("folder.jpg"), QStringLiteral("folder.png"),
        QStringLiteral("front.jpg"), QStringLiteral("front.png"),
        QStringLiteral("album.jpg"), QStringLiteral("album.png"),
        QStringLiteral("artwork.jpg"), QStringLiteral("artwork.png")
    };
    for (const QString &cn : coverNames) {
        if (dir.exists(cn))
            return QUrl::fromLocalFile(dir.filePath(cn)).toString();
    }
    const QStringList anyImgs = dir.entryList({ QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.png"), QStringLiteral("*.webp") },
                                              QDir::Files | QDir::Readable);
    if (anyImgs.size() == 1)
        return QUrl::fromLocalFile(dir.filePath(anyImgs.first())).toString();
    return {};
}

// --- Native MPD Protocol Client ---
MprisMediaProvider::MpdEndpoint MprisMediaProvider::resolveMpdEndpoint()
{
    MpdEndpoint ep;
    ep.musicDirectory = QDir::homePath() + QStringLiteral("/Music");

    const QString xdgConfig = qEnvironmentVariable("XDG_CONFIG_HOME", QDir::homePath() + QStringLiteral("/.config"));
    const QStringList confCandidates = {
        xdgConfig + QStringLiteral("/mpd/mpd.conf"),
        QDir::homePath() + QStringLiteral("/.mpdconf"),
        QStringLiteral("/etc/mpd.conf")
    };

    static const QRegularExpression kvRx(QStringLiteral(R"(^\s*(\w+)\s+\"?([^\"]+?)\"?\s*$)"));
    for (const QString &path : confCandidates) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        while (!f.atEnd()) {
            const QString line = QString::fromUtf8(f.readLine()).trimmed();
            if (line.isEmpty() || line.startsWith('#'))
                continue;
            const auto m = kvRx.match(line);
            if (!m.hasMatch())
                continue;
            const QString k = m.captured(1).toLower();
            const QString v = expandHomePath(m.captured(2));
            if (k == QStringLiteral("music_directory") && !v.isEmpty()) {
                ep.musicDirectory = v;
            } else if (k == QStringLiteral("port")) {
                const int p = v.toInt();
                if (p > 0) ep.port = p;
            } else if (k == QStringLiteral("bind_to_address") && !v.isEmpty()) {
                if (v.startsWith('/')) {
                    if (QFileInfo::exists(v)) {
                        ep.isUnixSocket = true;
                        ep.host = v;
                    }
                } else if (v != QStringLiteral("any") && v != QStringLiteral("0.0.0.0") && v != QStringLiteral("::")) {
                    ep.isUnixSocket = false;
                    ep.host = v;
                }
            }
        }
        break; // Use highest-priority config file
    }

    // Environment overrides ($MPD_HOST, $MPD_PORT)
    const QString envPort = qEnvironmentVariable("MPD_PORT").trimmed();
    if (!envPort.isEmpty() && envPort.toInt() > 0)
        ep.port = envPort.toInt();

    QString envHost = qEnvironmentVariable("MPD_HOST").trimmed();
    if (!envHost.isEmpty()) {
        const int atIdx = envHost.indexOf('@');
        if (atIdx > 0) {
            ep.password = envHost.left(atIdx);
            envHost = envHost.mid(atIdx + 1);
        }
        envHost = expandHomePath(envHost);
        if (envHost.startsWith('/')) {
            ep.isUnixSocket = true;
            ep.host = envHost;
        } else if (!envHost.isEmpty()) {
            ep.isUnixSocket = false;
            ep.host = envHost;
        }
    } else if (!ep.isUnixSocket) {
        const QString runtimeSock = QStringLiteral("/run/user/%1/mpd/socket").arg(::getuid());
        if (ep.host.isEmpty() && QFileInfo::exists(runtimeSock)) {
            ep.isUnixSocket = true;
            ep.host = runtimeSock;
        }
    }

    return ep;
}

bool MprisMediaProvider::sendMpdCommands(const QStringList &commands, QList<QMap<QString, QString>> *parsedBlocks)
{
    const MpdEndpoint ep = resolveMpdEndpoint();

    QIODevice *io = nullptr;
    QLocalSocket unixSock;
    QTcpSocket tcpSock;

    if (ep.isUnixSocket) {
        unixSock.connectToServer(ep.host);
        if (!unixSock.waitForConnected(160))
            return false;
        io = &unixSock;
    } else {
        tcpSock.connectToHost(ep.host, static_cast<quint16>(ep.port));
        if (!tcpSock.waitForConnected(160))
            return false;
        io = &tcpSock;
    }

    auto readLineWithTimeout = [&](QByteArray &lineOut, int timeoutMs = 220) -> bool {
        while (!io->canReadLine()) {
            if (!io->waitForReadyRead(timeoutMs))
                return false;
        }
        lineOut = io->readLine();
        return !lineOut.isEmpty();
    };

    QByteArray banner;
    if (!readLineWithTimeout(banner, 220) || !banner.startsWith("OK MPD"))
        return false;

    auto execOne = [&](const QString &cmd, QMap<QString, QString> *outMap) -> bool {
        io->write((cmd + QStringLiteral("\n")).toUtf8());
        io->waitForBytesWritten(120);

        QByteArray line;
        while (readLineWithTimeout(line, 250)) {
            const QString s = QString::fromUtf8(line).trimmed();
            if (s == QStringLiteral("OK"))
                return true;
            if (s.startsWith(QStringLiteral("ACK ")))
                return false;
            if (outMap) {
                const int colon = s.indexOf(':');
                if (colon > 0) {
                    const QString k = s.left(colon).trimmed().toLower();
                    const QString v = s.mid(colon + 1).trimmed();
                    // Preserve first Title/Artist if multi-valued, or join artists cleanly
                    if (k == QStringLiteral("artist") && outMap->contains(k)) {
                        const QString prev = outMap->value(k);
                        if (!prev.contains(v))
                            (*outMap)[k] = prev + QStringLiteral(", ") + v;
                    } else if (!outMap->contains(k)) {
                        outMap->insert(k, v);
                    }
                }
            }
        }
        return false;
    };

    if (!ep.password.isEmpty()) {
        if (!execOne(QStringLiteral("password ") + escapeMpdArg(ep.password), nullptr))
            return false;
    }

    for (const QString &cmd : commands) {
        QMap<QString, QString> block;
        if (!execOne(cmd, parsedBlocks ? &block : nullptr))
            return false;
        if (parsedBlocks)
            parsedBlocks->append(std::move(block));
    }

    io->write("close\n");
    io->waitForBytesWritten(60);
    return true;
}

QString MprisMediaProvider::fetchMpdProtocolArt(const MpdEndpoint &ep, const QString &mpdRelFile)
{
    if (mpdRelFile.isEmpty())
        return {};

    const QByteArray hash = QCryptographicHash::hash(mpdRelFile.toUtf8(), QCryptographicHash::Md5).toHex();
    const QString cacheBase = QDir::tempPath() + QStringLiteral("/atoll_mpd_art_%1").arg(QString::fromLatin1(hash));
    if (QFileInfo::exists(cacheBase + QStringLiteral(".jpg")))
        return QUrl::fromLocalFile(cacheBase + QStringLiteral(".jpg")).toString();

    QIODevice *io = nullptr;
    QLocalSocket unixSock;
    QTcpSocket tcpSock;
    if (ep.isUnixSocket) {
        unixSock.connectToServer(ep.host);
        if (!unixSock.waitForConnected(160)) return {};
        io = &unixSock;
    } else {
        tcpSock.connectToHost(ep.host, static_cast<quint16>(ep.port));
        if (!tcpSock.waitForConnected(160)) return {};
        io = &tcpSock;
    }

    auto waitLine = [&](QByteArray &out) -> bool {
        while (!io->canReadLine()) {
            if (!io->waitForReadyRead(240)) return false;
        }
        out = io->readLine();
        return !out.isEmpty();
    };

    QByteArray banner;
    if (!waitLine(banner) || !banner.startsWith("OK MPD"))
        return {};

    if (!ep.password.isEmpty()) {
        io->write((QStringLiteral("password ") + escapeMpdArg(ep.password) + QStringLiteral("\n")).toUtf8());
        io->waitForBytesWritten(100);
        QByteArray pwResp;
        if (!waitLine(pwResp) || !pwResp.trimmed().startsWith("OK"))
            return {};
    }

    for (const QString &verb : { QStringLiteral("readpicture"), QStringLiteral("albumart") }) {
        QByteArray fullImage;
        qint64 totalSize = -1;
        qint64 offset = 0;
        bool failed = false;

        while (!failed && (totalSize < 0 || offset < totalSize) && offset < 12 * 1024 * 1024) {
            const QString cmd = QStringLiteral("%1 %2 %3\n").arg(verb, escapeMpdArg(mpdRelFile)).arg(offset);
            io->write(cmd.toUtf8());
            io->waitForBytesWritten(120);

            qint64 chunkLen = -1;
            QByteArray line;
            while (waitLine(line)) {
                const QString s = QString::fromUtf8(line).trimmed();
                if (s.startsWith(QStringLiteral("ACK ")) || s == QStringLiteral("OK")) {
                    failed = true;
                    break;
                }
                if (s.startsWith(QStringLiteral("size:"))) {
                    totalSize = s.mid(5).trimmed().toLongLong();
                } else if (s.startsWith(QStringLiteral("binary:"))) {
                    chunkLen = s.mid(7).trimmed().toLongLong();
                    break;
                }
            }
            if (failed || chunkLen <= 0 || totalSize <= 0) {
                failed = true;
                break;
            }

            QByteArray chunk;
            chunk.reserve(static_cast<int>(chunkLen));
            while (chunk.size() < chunkLen) {
                if (io->bytesAvailable() == 0 && !io->waitForReadyRead(300)) {
                    failed = true;
                    break;
                }
                chunk.append(io->read(chunkLen - chunk.size()));
            }
            if (failed) break;

            // Consume trailing newline + "OK\n"
            while (waitLine(line)) {
                const QString s = QString::fromUtf8(line).trimmed();
                if (s == QStringLiteral("OK")) break;
                if (s.startsWith(QStringLiteral("ACK "))) { failed = true; break; }
            }

            fullImage.append(chunk);
            offset += chunk.size();
        }

        if (!failed && !fullImage.isEmpty()) {
            io->write("close\n");
            return writeCachedArtImage(fullImage, cacheBase);
        }
    }

    io->write("close\n");
    return {};
}

bool MprisMediaProvider::pollNativeMpd(MediaTrackInfo &outInfo)
{
    const MpdEndpoint ep = resolveMpdEndpoint();
    QList<QMap<QString, QString>> blocks;
    if (!sendMpdCommands({ QStringLiteral("status"), QStringLiteral("currentsong") }, &blocks) || blocks.size() < 2)
        return false;

    const auto &st = blocks[0];
    const auto &song = blocks[1];

    const int playlistLen = st.value(QStringLiteral("playlistlength")).toInt();
    const QString state = st.value(QStringLiteral("state"));
    if (song.isEmpty() && playlistLen <= 0)
        return false;

    outInfo.playerId = QStringLiteral("mpd:local");
    outInfo.playerName = QStringLiteral("MPD");
    outInfo.playing = (state == QStringLiteral("play"));
    outInfo.canSeek = true;

    const int volInt = st.value(QStringLiteral("volume"), QStringLiteral("100")).toInt();
    outInfo.volume = (volInt >= 0) ? std::clamp(volInt / 100.0, 0.0, 1.0) : 1.0;
    outInfo.shuffle = (st.value(QStringLiteral("random")) == QStringLiteral("1"));

    const bool repeat = (st.value(QStringLiteral("repeat")) == QStringLiteral("1"));
    const bool single = (st.value(QStringLiteral("single")) == QStringLiteral("1"))
                     || (st.value(QStringLiteral("single")) == QStringLiteral("oneshot"));
    if (single)
        outInfo.loopStatus = QStringLiteral("Track");
    else if (repeat)
        outInfo.loopStatus = QStringLiteral("Playlist");
    else
        outInfo.loopStatus = QStringLiteral("None");

    if (st.contains(QStringLiteral("elapsed"))) {
        outInfo.positionSec = std::max(0.0, st.value(QStringLiteral("elapsed")).toDouble());
    } else if (st.contains(QStringLiteral("time"))) {
        outInfo.positionSec = std::max(0.0, st.value(QStringLiteral("time")).section(':', 0, 0).toDouble());
    }

    if (st.contains(QStringLiteral("duration"))) {
        outInfo.durationSec = std::max(0.0, st.value(QStringLiteral("duration")).toDouble());
    } else if (song.contains(QStringLiteral("duration"))) {
        outInfo.durationSec = std::max(0.0, song.value(QStringLiteral("duration")).toDouble());
    } else if (st.contains(QStringLiteral("time"))) {
        outInfo.durationSec = std::max(0.0, st.value(QStringLiteral("time")).section(':', 1, 1).toDouble());
    }

    // Audio quality badge (e.g., "320 kbps · 44.1 kHz")
    QStringList qParts;
    const int kbps = st.value(QStringLiteral("bitrate")).toInt();
    if (kbps > 0)
        qParts.append(QStringLiteral("%1 kbps").arg(kbps));
    const QString audioFmt = st.value(QStringLiteral("audio"), song.value(QStringLiteral("format")));
    if (!audioFmt.isEmpty()) {
        const int sr = audioFmt.section(':', 0, 0).toInt();
        if (sr > 0)
            qParts.append(QStringLiteral("%1 kHz").arg(sr / 1000.0, 0, 'g', 3));
    }
    outInfo.qualityText = qParts.join(QStringLiteral(" · "));

    const QString relFile = song.value(QStringLiteral("file"));
    QString realUri = song.value(QStringLiteral("realuri"));
    if (realUri.startsWith(QStringLiteral("file://")))
        realUri = QUrl(realUri).toLocalFile();
    if (!realUri.isEmpty() && QFileInfo::exists(realUri)) {
        outInfo.localFilePath = realUri;
    } else if (!relFile.isEmpty() && !ep.musicDirectory.isEmpty()) {
        const QString cand = QDir(ep.musicDirectory).filePath(relFile);
        if (QFileInfo::exists(cand))
            outInfo.localFilePath = cand;
    }

    outInfo.title = song.value(QStringLiteral("title"));
    outInfo.artist = song.value(QStringLiteral("artist"), song.value(QStringLiteral("albumartist")));
    outInfo.album = song.value(QStringLiteral("album"));

    if (outInfo.title.isEmpty() && !relFile.isEmpty()) {
        QString parsedTitle, parsedArtist;
        parseCleanTitleArtist(QFileInfo(relFile).fileName(), parsedTitle, parsedArtist);
        outInfo.title = parsedTitle;
        if (outInfo.artist.isEmpty())
            outInfo.artist = parsedArtist;
    }
    if (outInfo.title.isEmpty())
        outInfo.title = QStringLiteral("MPD");

    if (!outInfo.localFilePath.isEmpty())
        outInfo.artUrl = extractEmbeddedOrFolderArt(outInfo.localFilePath);
    if (outInfo.artUrl.isEmpty() && !relFile.isEmpty())
        outInfo.artUrl = fetchMpdProtocolArt(ep, relFile);

    // Populate live MPD queue window (cached by MPD playlist version!)
    const int curPos = st.value(QStringLiteral("song"), QStringLiteral("0")).toInt();
    const int plVer = st.value(QStringLiteral("playlist"), QStringLiteral("-1")).toInt();
    outInfo.queueCursor = curPos;
    outInfo.queueTotalCount = playlistLen;

    if (playlistLen > 0) {
        const int winStart = std::max(0, curPos - 8);
        const int winEnd = std::min(playlistLen, winStart + 50);

        QMutexLocker lock(&m_mpdCacheMutex);
        if (m_mpdQueueCache.playlistVersion != plVer
            || curPos < m_mpdQueueCache.windowStart
            || (curPos >= m_mpdQueueCache.windowEnd - 3 && m_mpdQueueCache.windowEnd < playlistLen)) {
            lock.unlock();

            // Fetch playlistinfo window in one lightweight socket command
            QIODevice *io = nullptr;
            QLocalSocket unixSock;
            QTcpSocket tcpSock;
            bool connected = false;
            if (ep.isUnixSocket) {
                unixSock.connectToServer(ep.host);
                connected = unixSock.waitForConnected(140);
                io = &unixSock;
            } else {
                tcpSock.connectToHost(ep.host, static_cast<quint16>(ep.port));
                connected = tcpSock.waitForConnected(140);
                io = &tcpSock;
            }

            QVariantList parsedItems;
            if (connected) {
                auto waitLine = [&](QByteArray &out) -> bool {
                    while (!io->canReadLine()) {
                        if (!io->waitForReadyRead(220)) return false;
                    }
                    out = io->readLine();
                    return !out.isEmpty();
                };
                QByteArray banner;
                if (waitLine(banner) && banner.startsWith("OK MPD")) {
                    bool authOk = true;
                    if (!ep.password.isEmpty()) {
                        io->write((QStringLiteral("password ") + escapeMpdArg(ep.password) + QStringLiteral("\n")).toUtf8());
                        io->waitForBytesWritten(80);
                        QByteArray pr;
                        authOk = waitLine(pr) && pr.trimmed().startsWith("OK");
                    }
                    if (authOk) {
                        io->write(QStringLiteral("playlistinfo %1:%2\n").arg(winStart).arg(winEnd).toUtf8());
                        io->waitForBytesWritten(100);

                        QMap<QString, QString> curEntry;
                        auto flushEntry = [&]() {
                            if (curEntry.isEmpty()) return;
                            const QString fRel = curEntry.value(QStringLiteral("file"));
                            QString rUri = curEntry.value(QStringLiteral("realuri"));
                            if (rUri.startsWith(QStringLiteral("file://")))
                                rUri = QUrl(rUri).toLocalFile();
                            if (rUri.isEmpty() && !fRel.isEmpty() && !ep.musicDirectory.isEmpty())
                                rUri = QDir(ep.musicDirectory).filePath(fRel);

                            QString ttl = curEntry.value(QStringLiteral("title"));
                            QString art = curEntry.value(QStringLiteral("artist"), curEntry.value(QStringLiteral("albumartist")));
                            if (ttl.isEmpty() && !fRel.isEmpty())
                                parseCleanTitleArtist(QFileInfo(fRel).fileName(), ttl, art);

                            const int qPos = curEntry.value(QStringLiteral("pos")).toInt();
                            const double dur = curEntry.value(QStringLiteral("duration"), curEntry.value(QStringLiteral("time"))).toDouble();

                            QVariantMap m;
                            m["queueIndex"] = qPos;
                            m["id"] = QStringLiteral("mpd:%1").arg(qPos);
                            m["title"] = ttl.isEmpty() ? QFileInfo(fRel).completeBaseName() : ttl;
                            m["artist"] = art;
                            m["artUrl"] = (!rUri.isEmpty() && QFileInfo::exists(rUri)) ? extractEmbeddedOrFolderArt(rUri) : QString();
                            m["durationText"] = formatShortDuration(dur);
                            m["isCurrent"] = (qPos == curPos);
                            parsedItems.append(m);
                            curEntry.clear();
                        };

                        QByteArray line;
                        while (waitLine(line)) {
                            const QString s = QString::fromUtf8(line).trimmed();
                            if (s == QStringLiteral("OK") || s.startsWith(QStringLiteral("ACK ")))
                                break;
                            const int colon = s.indexOf(':');
                            if (colon > 0) {
                                const QString k = s.left(colon).trimmed().toLower();
                                const QString v = s.mid(colon + 1).trimmed();
                                if (k == QStringLiteral("file") && !curEntry.isEmpty())
                                    flushEntry();
                                if (!curEntry.contains(k))
                                    curEntry.insert(k, v);
                            }
                        }
                        flushEntry();
                    }
                }
                io->write("close\n");
            }

            lock.relock();
            m_mpdQueueCache.playlistVersion = plVer;
            m_mpdQueueCache.windowStart = winStart;
            m_mpdQueueCache.windowEnd = winEnd;
            m_mpdQueueCache.items = parsedItems;
        }

        // Update isCurrent flag on cached items
        QVariantList qList = m_mpdQueueCache.items;
        for (int i = 0; i < qList.size(); ++i) {
            QVariantMap m = qList[i].toMap();
            m["isCurrent"] = (m.value(QStringLiteral("queueIndex")).toInt() == curPos);
            qList[i] = m;
        }
        outInfo.queueItems = std::move(qList);
    }

    return true;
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

QVector<MediaTrackInfo> MprisMediaProvider::pollPulseAudioStreams(const QVector<MediaTrackInfo> &knownPlayers)
{
    QVector<MediaTrackInfo> extra;

    QProcess proc;
    proc.setProcessEnvironment(cLocaleEnv());
    proc.start(QStringLiteral("pactl"), { QStringLiteral("list"), QStringLiteral("sink-inputs") });
    if (!proc.waitForFinished(450) || proc.exitCode() != 0)
        return extra;

    const QString out = QString::fromUtf8(proc.readAllStandardOutput());
    if (out.trimmed().isEmpty())
        return extra;

    QSet<QString> knownKeys;
    bool hasNativeMpd = false;
    for (const auto &mp : knownPlayers) {
        knownKeys.insert(mp.playerName.toLower());
        if (mp.playerId == QStringLiteral("mpd:local")
            || mp.playerId.contains(QStringLiteral("mpd"), Qt::CaseInsensitive)
            || mp.playerName.contains(QStringLiteral("music player daemon"), Qt::CaseInsensitive)) {
            hasNativeMpd = true;
        }
        const QString svcPart = mp.playerId.section('.', 3, 3).toLower();
        if (!svcPart.isEmpty()) knownKeys.insert(svcPart);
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
        QString mediaTitle;
        QString mediaArtist;
        QString mediaAlbum;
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
                else if (k == QStringLiteral("media.title")) cur.mediaTitle = v;
                else if (k == QStringLiteral("media.artist")) cur.mediaArtist = v;
                else if (k == QStringLiteral("media.album")) cur.mediaAlbum = v;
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

        if (mediaLow.contains(QStringLiteral("dummy"))
            || st.mediaRole == QStringLiteral("event")
            || st.mediaRole == QStringLiteral("notification")
            || st.mediaRole == QStringLiteral("phone")
            || appLow.contains(QStringLiteral("speech-dispatcher"))
            || appLow.contains(QStringLiteral("libcanberra"))
            || appLow.contains(QStringLiteral("cinnamon"))
            || appLow.contains(QStringLiteral("teamspeak"))
            || binLow == QStringLiteral("atoll")) {
            continue;
        }

        if (hasNativeMpd && (appLow.contains(QStringLiteral("music player daemon"))
                             || appLow == QStringLiteral("mpd")
                             || binLow == QStringLiteral("mpd"))) {
            continue;
        }

        bool alreadyKnown = false;
        for (const QString &mk : knownKeys) {
            if (mk.isEmpty()) continue;
            if (appLow.contains(mk) || binLow.contains(mk) || mk.contains(appLow)
                || (appLow.contains(QStringLiteral("chrome")) && mk.contains(QStringLiteral("chromium")))
                || (appLow.contains(QStringLiteral("chromium")) && mk.contains(QStringLiteral("chrome")))) {
                alreadyKnown = true;
                break;
            }
        }
        if (alreadyKnown)
            continue;

        MediaTrackInfo info;
        info.playerId = QStringLiteral("pa:%1").arg(st.id);
        info.playerName = st.appName.isEmpty() ? (st.binary.isEmpty() ? QStringLiteral("System Audio") : st.binary) : st.appName;
        info.playing = !st.corked && !st.muted;
        info.volume = std::clamp(st.volume, 0.0, 1.0);
        info.canSeek = false;
        info.loopStatus = QStringLiteral("None");

        info.localFilePath = extractLocalFileFromPid(st.pid);
        if (!st.mediaTitle.isEmpty()) {
            info.title = st.mediaTitle;
            info.artist = st.mediaArtist.isEmpty() ? info.playerName : st.mediaArtist;
            info.album = st.mediaAlbum;
        } else {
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
        }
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

    QVector<MediaTrackInfo> mprisList = pollMpris();

    QPointer<MprisMediaProvider> self(this);
    (void)QtConcurrent::run([self, mprisList = std::move(mprisList)]() mutable {
        if (!self) return;

        // Poll native MPD protocol (gives exact elapsed/duration, RealUri cover art, live queue, and full transport!)
        MediaTrackInfo mpdInfo;
        if (self->pollNativeMpd(mpdInfo)) {
            // Replace any partial mpd-mpris entry so native MPD's richer queue/art/RealUri wins without duplicates
            mprisList.erase(std::remove_if(mprisList.begin(), mprisList.end(), [](const MediaTrackInfo &p) {
                return p.playerId.contains(QStringLiteral("mpd"), Qt::CaseInsensitive)
                    || p.playerName.compare(QStringLiteral("Music Player Daemon"), Qt::CaseInsensitive) == 0;
            }), mprisList.end());
            mprisList.prepend(std::move(mpdInfo));
        }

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
    if (playerId == QStringLiteral("mpd:local")) {
        QPointer<MprisMediaProvider> self(this);
        (void)QtConcurrent::run([self]() {
            QList<QMap<QString, QString>> blocks;
            if (sendMpdCommands({ QStringLiteral("status") }, &blocks) && !blocks.isEmpty()) {
                const QString st = blocks[0].value(QStringLiteral("state"));
                if (st == QStringLiteral("stop"))
                    sendMpdCommands({ QStringLiteral("play") });
                else if (st == QStringLiteral("play"))
                    sendMpdCommands({ QStringLiteral("pause 1") });
                else
                    sendMpdCommands({ QStringLiteral("pause 0") });
            }
            if (self) QMetaObject::invokeMethod(self, [self]() { if (self) self->scheduleQuickPoll(25); }, Qt::QueuedConnection);
        });
        return;
    }
    if (playerId.startsWith(QStringLiteral("pa:"))) {
        const QString id = playerId.mid(3);
        QProcess::startDetached(QStringLiteral("pactl"),
                                { QStringLiteral("set-sink-input-mute"), id, QStringLiteral("toggle") });
        scheduleQuickPoll(60);
        return;
    }
    QDBusInterface iface(playerId, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.mpris.MediaPlayer2.Player"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) {
        iface.asyncCall(QStringLiteral("PlayPause"));
        scheduleQuickPoll(45);
    }
}

void MprisMediaProvider::next(const QString &playerId)
{
    if (playerId == QStringLiteral("mpd:local")) {
        QPointer<MprisMediaProvider> self(this);
        (void)QtConcurrent::run([self]() {
            sendMpdCommands({ QStringLiteral("next") });
            if (self) QMetaObject::invokeMethod(self, [self]() { if (self) self->scheduleQuickPoll(35); }, Qt::QueuedConnection);
        });
        return;
    }
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    QDBusInterface iface(playerId, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.mpris.MediaPlayer2.Player"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) {
        iface.asyncCall(QStringLiteral("Next"));
        scheduleQuickPoll(60);
    }
}

void MprisMediaProvider::previous(const QString &playerId)
{
    if (playerId == QStringLiteral("mpd:local")) {
        QPointer<MprisMediaProvider> self(this);
        (void)QtConcurrent::run([self]() {
            sendMpdCommands({ QStringLiteral("previous") });
            if (self) QMetaObject::invokeMethod(self, [self]() { if (self) self->scheduleQuickPoll(35); }, Qt::QueuedConnection);
        });
        return;
    }
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    QDBusInterface iface(playerId, QStringLiteral("/org/mpris/MediaPlayer2"),
                         QStringLiteral("org.mpris.MediaPlayer2.Player"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) {
        iface.asyncCall(QStringLiteral("Previous"));
        scheduleQuickPoll(60);
    }
}

void MprisMediaProvider::seek(const QString &playerId, double positionSec)
{
    if (playerId == QStringLiteral("mpd:local")) {
        const double clamped = std::max(0.0, positionSec);
        QPointer<MprisMediaProvider> self(this);
        (void)QtConcurrent::run([self, clamped]() {
            sendMpdCommands({ QStringLiteral("seekcur %1").arg(clamped, 0, 'f', 2) });
            if (self) QMetaObject::invokeMethod(self, [self]() { if (self) self->scheduleQuickPoll(35); }, Qt::QueuedConnection);
        });
        return;
    }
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
    if (iface.isValid()) {
        if (!trackId.path().isEmpty()) {
            iface.asyncCall(QStringLiteral("SetPosition"),
                            QVariant::fromValue(trackId),
                            static_cast<qint64>(positionSec * 1000000.0));
        } else {
            // Fallback relative Seek when mpris:trackid is omitted by non-compliant players
            const qint64 curUsec = getDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("Position")).toLongLong();
            const qint64 targetUsec = static_cast<qint64>(positionSec * 1000000.0);
            iface.asyncCall(QStringLiteral("Seek"), targetUsec - curUsec);
        }
        scheduleQuickPoll(50);
    }
}

void MprisMediaProvider::setVolume(const QString &playerId, double volume)
{
    const double clamped = std::clamp(volume, 0.0, 1.0);
    if (playerId == QStringLiteral("mpd:local")) {
        const int pct = qBound(0, qRound(clamped * 100.0), 100);
        QPointer<MprisMediaProvider> self(this);
        (void)QtConcurrent::run([self, pct]() {
            sendMpdCommands({ QStringLiteral("setvol %1").arg(pct) });
            if (self) QMetaObject::invokeMethod(self, [self]() { if (self) self->scheduleQuickPoll(40); }, Qt::QueuedConnection);
        });
        return;
    }
    if (playerId.startsWith(QStringLiteral("pa:"))) {
        const QString id = playerId.mid(3);
        const int pct = static_cast<int>(clamped * 100.0 + 0.5);
        QProcess::startDetached(QStringLiteral("pactl"),
                                { QStringLiteral("set-sink-input-volume"), id, QStringLiteral("%1%").arg(pct) });
        scheduleQuickPoll(60);
        return;
    }
    setDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"),
                QStringLiteral("Volume"), clamped);
    scheduleQuickPoll(50);
}

void MprisMediaProvider::toggleShuffle(const QString &playerId)
{
    if (playerId == QStringLiteral("mpd:local")) {
        QPointer<MprisMediaProvider> self(this);
        (void)QtConcurrent::run([self]() {
            QList<QMap<QString, QString>> blocks;
            if (sendMpdCommands({ QStringLiteral("status") }, &blocks) && !blocks.isEmpty()) {
                const bool cur = (blocks[0].value(QStringLiteral("random")) == QStringLiteral("1"));
                sendMpdCommands({ QStringLiteral("random %1").arg(cur ? 0 : 1) });
            }
            if (self) QMetaObject::invokeMethod(self, [self]() { if (self) self->scheduleQuickPoll(30); }, Qt::QueuedConnection);
        });
        return;
    }
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    const bool cur = getDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("Shuffle")).toBool();
    setDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("Shuffle"), !cur);
    scheduleQuickPoll(45);
}

void MprisMediaProvider::cycleLoopStatus(const QString &playerId)
{
    if (playerId == QStringLiteral("mpd:local")) {
        QPointer<MprisMediaProvider> self(this);
        (void)QtConcurrent::run([self]() {
            QList<QMap<QString, QString>> blocks;
            if (sendMpdCommands({ QStringLiteral("status") }, &blocks) && !blocks.isEmpty()) {
                const bool repeat = (blocks[0].value(QStringLiteral("repeat")) == QStringLiteral("1"));
                const bool single = (blocks[0].value(QStringLiteral("single")) == QStringLiteral("1"));
                if (!repeat && !single) {
                    sendMpdCommands({ QStringLiteral("repeat 1"), QStringLiteral("single 0") }); // Playlist
                } else if (repeat && !single) {
                    sendMpdCommands({ QStringLiteral("repeat 1"), QStringLiteral("single 1") }); // Track
                } else {
                    sendMpdCommands({ QStringLiteral("repeat 0"), QStringLiteral("single 0") }); // None
                }
            }
            if (self) QMetaObject::invokeMethod(self, [self]() { if (self) self->scheduleQuickPoll(30); }, Qt::QueuedConnection);
        });
        return;
    }
    if (playerId.startsWith(QStringLiteral("pa:"))) return;
    const QString cur = getDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("LoopStatus")).toString();
    QString nextMode = QStringLiteral("Playlist");
    if (cur == QStringLiteral("Playlist")) nextMode = QStringLiteral("Track");
    else if (cur == QStringLiteral("Track")) nextMode = QStringLiteral("None");
    setDbusProp(playerId, QStringLiteral("org.mpris.MediaPlayer2.Player"), QStringLiteral("LoopStatus"), nextMode);
    scheduleQuickPoll(45);
}

void MprisMediaProvider::playQueueIndex(const QString &playerId, int index)
{
    if (playerId == QStringLiteral("mpd:local") && index >= 0) {
        QPointer<MprisMediaProvider> self(this);
        (void)QtConcurrent::run([self, index]() {
            sendMpdCommands({ QStringLiteral("play %1").arg(index) });
            if (self) QMetaObject::invokeMethod(self, [self]() { if (self) self->scheduleQuickPoll(30); }, Qt::QueuedConnection);
        });
    }
}

} // namespace Atoll
