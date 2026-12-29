#include "MediaModule.h"
#include "LocalMusicModule.h"
#include "../core/AppController.h"
#include "../core/LocalizationManager.h"
#include "../core/SettingsManager.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>

namespace Atoll {

QColor MediaModule::computeVibrantAccent(const QImage &img)
{
    if (img.isNull())
        return QColor(QStringLiteral("#CBA6F7"));

    const QImage sample = img.scaled(28, 28, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    double bestWeight = -1.0;
    double sumR = 0.0, sumG = 0.0, sumB = 0.0, totalW = 0.0;
    QColor bestPixel(QStringLiteral("#CBA6F7"));

    for (int y = 2; y < sample.height() - 2; ++y) {
        for (int x = 2; x < sample.width() - 2; ++x) {
            const QColor c = sample.pixelColor(x, y);
            if (c.alpha() < 180)
                continue;
            float h = 0, s = 0, v = 0;
            c.getHsvF(&h, &s, &v);
            // Favor rich chromatic pixels over black/white/muddy gray borders
            if (v < 0.14f || (v > 0.94f && s < 0.15f))
                continue;
            const double w = (0.15 + s * 2.4) * (0.3 + std::sin(v * 3.14159) * 0.7);
            sumR += c.redF() * w;
            sumG += c.greenF() * w;
            sumB += c.blueF() * w;
            totalW += w;
            if (w > bestWeight) {
                bestWeight = w;
                bestPixel = c;
            }
        }
    }

    QColor out = bestPixel;
    if (totalW > 0.01) {
        QColor avg;
        avg.setRgbF(static_cast<float>(sumR / totalW),
                    static_cast<float>(sumG / totalW),
                    static_cast<float>(sumB / totalW));
        // Blend 55% vibrant peak + 45% weighted chromatic mean
        out.setRgbF(bestPixel.redF() * 0.55f + avg.redF() * 0.45f,
                    bestPixel.greenF() * 0.55f + avg.greenF() * 0.45f,
                    bestPixel.blueF() * 0.55f + avg.blueF() * 0.45f);
    }

    float h = 0, s = 0, l = 0;
    out.getHslF(&h, &s, &l);
    if (h < 0) h = 0.74f;
    s = std::clamp(s < 0.18f ? s * 1.4f : std::max(0.42f, s), 0.12f, 0.88f);
    l = std::clamp(l, 0.58f, 0.78f); // Crisp readable pastel/vivid glow on dark & translucent surfaces
    out.setHslF(h, s, l);
    return out;
}

MediaModule::MediaModule(SettingsManager *settings,
                         AppController *controller,
                         std::unique_ptr<IMediaProvider> provider,
                         LocalMusicModule *localMusic,
                         QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
    , m_localMusic(localMusic)
    , m_provider(std::move(provider))
{
    for (int i = 0; i < 16; ++i)
        m_eqBars.append(0.15);

    if (m_localMusic) {
        connect(m_localMusic, &LocalMusicModule::stateChanged, this, [this]() {
            if (m_localMusic->selected() && m_localMusic->playing() && !m_animTimer.isActive()) {
                const bool anims = !m_settings || m_settings->animationsEnabled();
                m_animTimer.start(anims ? 110 : 500);
            }
            // Fetch online LRCLIB lyrics for Local Music tracks when no local .lrc exists
            if (isLocalActive() && !m_localMusic->hasLyrics() && !m_localMusic->title().isEmpty()) {
                const QString key = QStringLiteral("local|") + m_localMusic->title() + QStringLiteral("|") + m_localMusic->artist();
                if (key != m_lastLocalOnlineTrackKey) {
                    m_lastLocalOnlineTrackKey = key;
                    m_lastTrackKey = key;
                    loadLyricsForTrack(m_localMusic->title(), m_localMusic->artist(),
                                       m_localMusic->album(), m_localMusic->durationSec(), {});
                }
            }
            emit updated();
            emit positionTicked();
        });
        connect(m_localMusic, &LocalMusicModule::positionTicked, this, [this]() {
            if (isLocalActive()) {
                if (!m_localMusic->hasLyrics() && !m_lyrics.isEmpty())
                    updateActiveLyricLines();
                emit positionTicked();
            }
        });
        connect(m_localMusic, &LocalMusicModule::lyricsChanged, this, [this]() {
            if (isLocalActive())
                emit updated();
        });
        connect(m_localMusic, &LocalMusicModule::libraryChanged, this, [this]() {
            emit updated();
        });
        connect(m_localMusic, &LocalMusicModule::queueChanged, this, [this]() {
            emit updated();
        });
        connect(m_localMusic, &LocalMusicModule::externalSleepPauseRequested, this, [this]() {
            if (m_provider && m_hasActive && m_current.playing)
                m_provider->playPause(m_current.playerId);
        });
    }

    if (m_provider) {
        connect(m_provider.get(), &IMediaProvider::playersUpdated, this, &MediaModule::onPlayersUpdated);
    }

    auto syncTimers = [this]() {
        if (m_controller && m_controller->isHidden()) {
            m_pollTimer.stop();
            m_animTimer.stop();
            return;
        }
        const bool expanded = m_controller && m_controller->isExpanded();
        const int pollMs = expanded ? 1000 : 2500;
        m_pollTimer.start(pollMs);
        const bool anims = !m_settings || m_settings->animationsEnabled();
        if (playing()) {
            m_animTimer.start(anims ? (expanded ? 95 : 160) : 500);
        } else {
            m_animTimer.stop();
        }
    };

    connect(&m_pollTimer, &QTimer::timeout, this, [this]() {
        if (m_provider && (!m_controller || !m_controller->isHidden()))
            m_provider->poll();
    });
    connect(&m_animTimer, &QTimer::timeout, this, &MediaModule::tickPlaybackAndEq);

    if (m_controller) {
        connect(m_controller, &AppController::islandStateChanged, this, syncTimers);
        connect(m_controller, &AppController::resourceProfileChanged, this, syncTimers);
    }
    syncTimers();

    m_posClock.start();
    if (m_provider) m_provider->poll();
}

void MediaModule::onPlayersUpdated()
{
    if (!m_provider) return;
    const auto raw = m_provider->players();
    m_players.clear();
    for (const auto &p : raw) {
        bool ignored = false;
        for (const auto &ig : m_ignoredPlayers) {
            if (!ig.isEmpty() && p.playerName.contains(ig, Qt::CaseInsensitive)) {
                ignored = true;
                break;
            }
        }
        if (!ignored) m_players.append(p);
    }

    if (m_players.isEmpty()) {
        m_hasActive = false;
        m_current = {};
        if (!isLocalActive()) {
            m_animTimer.stop();
            m_lyrics.clear();
            m_prevLyric.clear();
            m_currentLyric.clear();
            m_nextLyric.clear();
        }
        emit updated();
        emit positionTicked();
        return;
    }

    // Choose external player: pinned -> selected (if playing, or if none playing) -> first playing -> first
    int chosenIdx = -1;
    if (!m_pinnedPlayerId.isEmpty() && m_pinnedPlayerId != QStringLiteral("local")) {
        for (int i = 0; i < m_players.size(); ++i)
            if (m_players[i].playerId == m_pinnedPlayerId) { chosenIdx = i; break; }
    }
    int firstPlayingIdx = -1;
    for (int i = 0; i < m_players.size(); ++i) {
        if (m_players[i].playing) { firstPlayingIdx = i; break; }
    }
    if (chosenIdx < 0 && !m_selectedPlayerId.isEmpty()) {
        for (int i = 0; i < m_players.size(); ++i) {
            if (m_players[i].playerId == m_selectedPlayerId) {
                chosenIdx = i;
                break;
            }
        }
    }
    if (chosenIdx < 0 && firstPlayingIdx >= 0)
        chosenIdx = firstPlayingIdx;
    if (chosenIdx < 0)
        chosenIdx = 0;

    // If an external player is actively playing while Local Music is sitting paused (and not pinned), auto-switch to live audio!
    if (firstPlayingIdx >= 0 && m_localMusic && m_localMusic->selected()
        && !m_localMusic->playing() && m_pinnedPlayerId != QStringLiteral("local")) {
        m_localMusic->setSelected(false);
        chosenIdx = firstPlayingIdx;
    }

    const bool wasExtPlaying = m_hasActive && m_current.playing;
    m_hasActive = true;
    m_current = m_players[chosenIdx];
    m_selectedPlayerId = m_current.playerId;
    m_interpolatedPos = m_current.positionSec;
    m_posClock.restart();

    if (!wasExtPlaying && m_current.playing && m_localMusic && m_localMusic->playing())
        m_localMusic->onExternalPlaybackStarted();

    if (!isLocalActive()) {
        const QString trackKey = m_current.playerId + QStringLiteral("|") + m_current.title + QStringLiteral("|") + m_current.artist;
        if (trackKey != m_lastTrackKey && !m_current.title.isEmpty()) {
            m_lastTrackKey = trackKey;
            loadLyricsForTrack(m_current.title, m_current.artist, m_current.album,
                               m_current.durationSec, m_current.localFilePath);
        }
        if (m_current.artUrl != m_lastArtUrl) {
            m_lastArtUrl = m_current.artUrl;
            m_resolvedRemoteArtUrl.clear();
            extractCoverColor(m_current.artUrl);
        }
        updateActiveLyricLines();
    }

    if (playing() && !m_animTimer.isActive()) {
        const bool anims = !m_settings || m_settings->animationsEnabled();
        m_animTimer.start(anims ? 110 : 500);
    } else if (!playing() && m_animTimer.isActive()) {
        m_animTimer.stop();
    }
    emit updated();
    emit positionTicked();
}

void MediaModule::tickPlaybackAndEq()
{
    if (!hasActivePlayer())
        return;

    if (!isLocalActive() && m_current.playing) {
        m_interpolatedPos = m_current.positionSec + m_posClock.elapsed() / 1000.0;
        if (m_current.durationSec > 0)
            m_interpolatedPos = std::min(m_interpolatedPos, m_current.durationSec);
        updateActiveLyricLines();
        emit positionTicked();
    }

    const bool anims = !m_settings || m_settings->animationsEnabled();
    if (playing() && anims) {
        m_eqPhase += 0.28;
        for (int i = 0; i < m_eqBars.size(); ++i) {
            double val = 0.2;
            if (m_equalizerMode == QStringLiteral("spectrum")) {
                const double env = 1.0 - std::abs(i - 6.0) / 10.0;
                val = 0.18 + 0.78 * std::max(0.1, env) * (0.5 + 0.5 * std::sin(m_eqPhase * (1.2 + i * 0.17) + i * 0.9));
            } else {
                val = 0.22 + 0.72 * (0.5 + 0.5 * std::sin(m_eqPhase + i * 0.65) * std::cos(m_eqPhase * 0.43 + i * 0.3));
            }
            m_eqBars[i] = std::clamp(val, 0.12, 1.0);
        }
        emit equalizerTicked();
    }
}

void MediaModule::loadLyricsForTrack(const QString &trackTitle, const QString &trackArtist,
                                     const QString &trackAlbum, double trackDurSec,
                                     const QString &localPath)
{
    m_lyrics.clear();
    m_currentLyricIdx = -1;
    m_lyricSource.clear();
    m_prevLyric.clear();
    m_currentLyric.clear();
    m_nextLyric.clear();

    if (!localPath.isEmpty() && loadLocalLrc(localPath)) {
        updateActiveLyricLines();
        emit updated();
        return;
    }
    fetchLrcLib(trackTitle, trackArtist, trackAlbum, trackDurSec);
}

bool MediaModule::loadLocalLrc(const QString &audioFilePath)
{
    const QFileInfo fi(audioFilePath);
    const QString lrcPath = fi.absolutePath() + QStringLiteral("/") + fi.completeBaseName() + QStringLiteral(".lrc");
    QFile f(lrcPath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    parseLrcText(QString::fromUtf8(f.readAll()), QStringLiteral("Local .lrc"));
    return !m_lyrics.isEmpty();
}

void MediaModule::fetchLrcLib(const QString &trackTitle, const QString &trackArtist,
                              const QString &trackAlbum, double trackDurSec)
{
    const QString cleanTitle = trackTitle.trimmed();
    if (cleanTitle.isEmpty()) return;

    // Use primary artist (before first comma) so multi-artist tags match LRCLIB cleanly
    const QString primaryArtist = trackArtist.section(',', 0, 0).trimmed();

    QUrl url(QStringLiteral("https://lrclib.net/api/get"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("track_name"), cleanTitle);
    if (!primaryArtist.isEmpty()) q.addQueryItem(QStringLiteral("artist_name"), primaryArtist);
    if (!trackAlbum.isEmpty()) q.addQueryItem(QStringLiteral("album_name"), trackAlbum);
    if (trackDurSec > 1.0) q.addQueryItem(QStringLiteral("duration"), QString::number(qRound(trackDurSec)));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Atoll/1.0 (https://github.com/atoll)"));
    const QString expectedKey = m_lastTrackKey;

    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, expectedKey, cleanTitle, primaryArtist]() {
        reply->deleteLater();
        if (m_lastTrackKey != expectedKey) return;
        if (reply->error() == QNetworkReply::NoError) {
            const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
            const QString synced = obj.value(QStringLiteral("syncedLyrics")).toString();
            const QString plain = obj.value(QStringLiteral("plainLyrics")).toString();
            if (!synced.isEmpty()) {
                parseLrcText(synced, QStringLiteral("LRCLIB"));
                updateActiveLyricLines();
                emit updated();
                emit positionTicked();
                return;
            }
            if (!plain.isEmpty()) {
                parsePlainLyrics(plain, QStringLiteral("LRCLIB"));
                updateActiveLyricLines();
                emit updated();
                emit positionTicked();
                return;
            }
        }
        // Fallback: broader LRCLIB search without strict album/duration match
        fetchLrcLibSearchFallback(cleanTitle, primaryArtist, expectedKey);
    });
}

void MediaModule::fetchLrcLibSearchFallback(const QString &trackTitle, const QString &trackArtist, const QString &expectedKey)
{
    QUrl url(QStringLiteral("https://lrclib.net/api/search"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("track_name"), trackTitle);
    if (!trackArtist.isEmpty())
        q.addQueryItem(QStringLiteral("artist_name"), trackArtist);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Atoll/1.0 (https://github.com/atoll)"));
    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, expectedKey]() {
        reply->deleteLater();
        if (m_lastTrackKey != expectedKey || reply->error() != QNetworkReply::NoError)
            return;
        const auto arr = QJsonDocument::fromJson(reply->readAll()).array();
        QString bestPlain;
        for (const auto &v : arr) {
            const auto obj = v.toObject();
            const QString synced = obj.value(QStringLiteral("syncedLyrics")).toString();
            if (!synced.isEmpty()) {
                parseLrcText(synced, QStringLiteral("LRCLIB"));
                updateActiveLyricLines();
                emit updated();
                emit positionTicked();
                return;
            }
            if (bestPlain.isEmpty())
                bestPlain = obj.value(QStringLiteral("plainLyrics")).toString();
        }
        if (!bestPlain.isEmpty()) {
            parsePlainLyrics(bestPlain, QStringLiteral("LRCLIB"));
            updateActiveLyricLines();
            emit updated();
            emit positionTicked();
        }
    });
}

void MediaModule::parseLrcText(const QString &lrc, const QString &source)
{
    m_lyrics.clear();
    m_lyricSource = source;

    double globalOffsetSec = 0.0;
    static const QRegularExpression offsetRe(QStringLiteral(R"(\[offset:([+-]?\d+)\])"), QRegularExpression::CaseInsensitiveOption);
    if (auto m = offsetRe.match(lrc); m.hasMatch())
        globalOffsetSec = m.captured(1).toDouble() / 1000.0;

    static const QRegularExpression stampRe(QStringLiteral(R"(\[(\d{1,3}):(\d{2})(?:[.:](\d{1,3}))?\])"));
    static const QRegularExpression wordTagRe(QStringLiteral(R"(<\d{1,3}:\d{2}(?:[.:]\d{1,3})?>)"));

    const auto lines = lrc.split('\n');
    for (const QString &rawLine : lines) {
        auto it = stampRe.globalMatch(rawLine);
        QVector<double> stamps;
        int lastEnd = 0;
        while (it.hasNext()) {
            const auto match = it.next();
            double sec = match.captured(1).toInt() * 60.0 + match.captured(2).toInt();
            const QString frac = match.captured(3);
            if (!frac.isEmpty())
                sec += QStringLiteral("0.%1").arg(frac).toDouble();
            stamps.append(std::max(0.0, sec + globalOffsetSec));
            lastEnd = match.capturedEnd();
        }
        if (stamps.isEmpty()) continue;
        QString text = rawLine.mid(lastEnd).remove(wordTagRe).trimmed();
        for (double s : stamps)
            m_lyrics.append({ s, text });
    }

    std::sort(m_lyrics.begin(), m_lyrics.end(), [](const LyricLineItem &a, const LyricLineItem &b) {
        return a.seconds < b.seconds;
    });
}

void MediaModule::parsePlainLyrics(const QString &plain, const QString &source)
{
    m_lyrics.clear();
    m_lyricSource = source;
    for (const QString &raw : plain.split('\n')) {
        const QString line = raw.trimmed();
        if (!line.isEmpty())
            m_lyrics.append({ -1.0, line });
    }
}

void MediaModule::updateActiveLyricLines()
{
    if (m_lyrics.isEmpty()) {
        m_currentLyricIdx = -1;
        m_prevLyric.clear();
        m_currentLyric.clear();
        m_nextLyric.clear();
        return;
    }

    if (m_lyrics.first().seconds < 0.0) {
        // Plain unsynced lyrics
        m_currentLyricIdx = 0;
        m_prevLyric.clear();
        m_currentLyric.clear();
        m_nextLyric = m_lyrics.first().text;
        return;
    }

    const double basePos = isLocalActive() ? m_localMusic->positionSec() : m_interpolatedPos;
    const double t = basePos + m_lyricOffsetSec;
    int lo = 0, hi = m_lyrics.size() - 1, idx = -1;
    while (lo <= hi) {
        const int mid = lo + ((hi - lo) >> 1);
        if (m_lyrics[mid].seconds <= t) { idx = mid; lo = mid + 1; }
        else hi = mid - 1;
    }

    m_currentLyricIdx = idx;

    if (idx < 0) {
        m_prevLyric.clear();
        m_currentLyric.clear();
        m_nextLyric = m_lyrics.first().text;
    } else {
        m_prevLyric = idx > 0 ? m_lyrics[idx - 1].text : QString();
        m_currentLyric = m_lyrics[idx].text;
        m_nextLyric = (idx + 1 < m_lyrics.size()) ? m_lyrics[idx + 1].text : QString();
    }
}

void MediaModule::extractCoverColor(const QString &rawArtUrl)
{
    if (rawArtUrl.isEmpty()) {
        m_coverAccentColor = QColor(QStringLiteral("#CBA6F7"));
        return;
    }

    if (rawArtUrl.startsWith(QStringLiteral("file://"))) {
        QImage img(QUrl(rawArtUrl).toLocalFile());
        if (!img.isNull()) {
            m_coverAccentColor = computeVibrantAccent(img);
            emit updated();
        }
        return;
    }

    if (rawArtUrl.startsWith(QStringLiteral("data:image/"))) {
        const int comma = rawArtUrl.indexOf(',');
        if (comma > 0) {
            const QByteArray bytes = QByteArray::fromBase64(rawArtUrl.mid(comma + 1).toLatin1());
            QImage img;
            if (img.loadFromData(bytes)) {
                m_coverAccentColor = computeVibrantAccent(img);
                emit updated();
            }
        }
        return;
    }

    if (rawArtUrl.startsWith(QStringLiteral("http://")) || rawArtUrl.startsWith(QStringLiteral("https://"))) {
        const QByteArray hash = QCryptographicHash::hash(rawArtUrl.toUtf8(), QCryptographicHash::Md5).toHex();
        const QString cachePath = QDir::tempPath() + QStringLiteral("/atoll_remote_art_%1.jpg").arg(QString::fromLatin1(hash));
        if (QFileInfo::exists(cachePath)) {
            QImage img(cachePath);
            if (!img.isNull()) {
                m_resolvedRemoteArtUrl = QUrl::fromLocalFile(cachePath).toString();
                m_coverAccentColor = computeVibrantAccent(img);
                emit updated();
                return;
            }
        }

        const QString expectedArt = rawArtUrl;
        QNetworkRequest req{ QUrl(rawArtUrl) };
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Atoll/1.0"));
        auto *reply = m_nam.get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, expectedArt, cachePath]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError || m_lastArtUrl != expectedArt)
                return;
            QImage img;
            if (img.loadFromData(reply->readAll())) {
                if (img.width() > 480 || img.height() > 480)
                    img = img.scaled(480, 480, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                img.save(cachePath, "JPG", 88);
                m_resolvedRemoteArtUrl = QUrl::fromLocalFile(cachePath).toString();
                m_coverAccentColor = computeVibrantAccent(img);
                emit updated();
            }
        });
    }
}

QString MediaModule::formatTime(double seconds)
{
    const int total = std::max(0, static_cast<int>(seconds));
    if (total >= 3600)
        return QStringLiteral("%1:%2:%3").arg(total / 3600).arg((total / 60) % 60, 2, 10, QLatin1Char('0')).arg(total % 60, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
}

bool MediaModule::isLocalActive() const
{
    return m_localMusic && m_localMusic->selected() && (m_localMusic->hasCurrentTrack() || m_localMusic->hasLibrary());
}

bool MediaModule::hasActivePlayer() const
{
    if (isLocalActive())
        return m_localMusic->hasCurrentTrack();
    return m_hasActive;
}

QString MediaModule::playerId() const { return isLocalActive() ? QStringLiteral("local") : m_current.playerId; }

QString MediaModule::playerName() const
{
    if (isLocalActive())
        return (m_settings && m_settings->language() == QStringLiteral("fa"))
            ? QStringLiteral("موسیقی محلی") : QStringLiteral("Local Music");
    return m_current.playerName;
}

QString MediaModule::title() const { return isLocalActive() ? m_localMusic->title() : m_current.title; }
QString MediaModule::artist() const { return isLocalActive() ? m_localMusic->artist() : m_current.artist; }
QString MediaModule::album() const { return isLocalActive() ? m_localMusic->album() : m_current.album; }

QString MediaModule::artUrl() const
{
    if (isLocalActive())
        return m_localMusic->artUrl();
    if (!m_resolvedRemoteArtUrl.isEmpty())
        return m_resolvedRemoteArtUrl;
    return m_current.artUrl;
}

QString MediaModule::qualityText() const
{
    if (isLocalActive())
        return m_localMusic->qualityText();
    return m_current.qualityText;
}

QColor MediaModule::coverAccentColor() const { return isLocalActive() ? m_localMusic->coverAccentColor() : m_coverAccentColor; }
bool MediaModule::playing() const { return isLocalActive() ? m_localMusic->playing() : m_current.playing; }
bool MediaModule::canSeek() const { return isLocalActive() ? (m_localMusic->durationSec() > 0) : m_current.canSeek; }
double MediaModule::positionSec() const { return isLocalActive() ? m_localMusic->positionSec() : m_interpolatedPos; }
double MediaModule::durationSec() const { return isLocalActive() ? m_localMusic->durationSec() : m_current.durationSec; }
QString MediaModule::positionText() const { return isLocalActive() ? m_localMusic->positionText() : formatTime(m_interpolatedPos); }

QString MediaModule::remainingText() const
{
    if (isLocalActive()) return m_localMusic->remainingText();
    return QStringLiteral("−") + formatTime(std::max(0.0, m_current.durationSec - m_interpolatedPos));
}

QString MediaModule::durationText() const { return isLocalActive() ? m_localMusic->durationText() : formatTime(m_current.durationSec); }
double MediaModule::volume() const { return isLocalActive() ? m_localMusic->volume() : m_current.volume; }
bool MediaModule::muted() const { return volume() <= 0.005; }
bool MediaModule::shuffle() const { return isLocalActive() ? m_localMusic->shuffle() : m_current.shuffle; }

QString MediaModule::loopStatus() const
{
    if (isLocalActive()) {
        const QString r = m_localMusic->repeatMode();
        if (r == QStringLiteral("Off")) return QStringLiteral("None");
        if (r == QStringLiteral("List")) return QStringLiteral("Playlist");
        return r;
    }
    return m_current.loopStatus;
}

bool MediaModule::liked() const { return isLocalActive() && m_localMusic->isCurrentFavorite(); }
QString MediaModule::pinnedPlayerId() const { return m_pinnedPlayerId; }

QVariantList MediaModule::availablePlayers() const
{
    QVariantList out;
    if (m_localMusic && (m_localMusic->hasLibrary() || m_localMusic->selected())) {
        QVariantMap lm;
        lm["playerId"] = QStringLiteral("local");
        lm["playerName"] = (m_settings && m_settings->language() == QStringLiteral("fa"))
            ? QStringLiteral("موسیقی محلی") : QStringLiteral("Local Music");
        lm["title"] = m_localMusic->title();
        lm["playing"] = m_localMusic->playing();
        lm["active"] = isLocalActive();
        lm["pinned"] = (m_pinnedPlayerId == QStringLiteral("local"));
        out.append(lm);
    }
    for (const auto &p : m_players) {
        QVariantMap m;
        m["playerId"] = p.playerId;
        m["playerName"] = p.playerName;
        m["title"] = p.title;
        m["playing"] = p.playing;
        m["active"] = (!isLocalActive() && p.playerId == m_current.playerId);
        m["pinned"] = (p.playerId == m_pinnedPlayerId);
        out.append(m);
    }
    return out;
}

QVariantList MediaModule::activeQueue() const
{
    if (isLocalActive() && m_localMusic)
        return m_localMusic->queueItems();
    return m_current.queueItems;
}

int MediaModule::activeQueueCount() const
{
    if (isLocalActive() && m_localMusic)
        return m_localMusic->queueItems().size();
    return m_current.queueTotalCount > 0 ? m_current.queueTotalCount : m_current.queueItems.size();
}

bool MediaModule::hasLyrics() const
{
    if (isLocalActive() && m_localMusic->hasLyrics())
        return true;
    return !m_lyrics.isEmpty();
}

QVariantList MediaModule::lyricsLines() const
{
    if (isLocalActive() && m_localMusic->hasLyrics())
        return m_localMusic->lyricsLines();
    QVariantList out;
    for (const auto &l : m_lyrics) {
        QVariantMap m;
        m["time"] = l.seconds;
        m["text"] = l.text;
        m["isRtl"] = LocalizationManager::containsPersian(l.text);
        out.append(m);
    }
    return out;
}

int MediaModule::currentLyricIndex() const
{
    if (isLocalActive() && m_localMusic->hasLyrics())
        return m_localMusic->currentLyricIndex();
    return m_currentLyricIdx;
}

QString MediaModule::prevLyric() const
{
    if (isLocalActive() && m_localMusic->hasLyrics())
        return m_localMusic->prevLyric();
    return m_prevLyric;
}

QString MediaModule::currentLyric() const
{
    if (isLocalActive() && m_localMusic->hasLyrics())
        return m_localMusic->currentLyric();
    return m_currentLyric;
}

QString MediaModule::nextLyric() const
{
    if (isLocalActive() && m_localMusic->hasLyrics())
        return m_localMusic->nextLyric();
    return m_nextLyric;
}

QString MediaModule::collapsedText() const
{
    const QString lyr = currentLyric().trimmed();
    if (!lyr.isEmpty() && lyr != QStringLiteral("♪"))
        return lyr;
    return title();
}

QString MediaModule::lyricSource() const
{
    if (isLocalActive() && m_localMusic->hasLyrics())
        return QStringLiteral("Local .lrc");
    return m_lyricSource;
}

double MediaModule::lyricOffsetSec() const { return m_lyricOffsetSec; }

void MediaModule::setLyricOffsetSec(double sec)
{
    m_lyricOffsetSec = std::clamp(sec, -5.0, 5.0);
    updateActiveLyricLines();
    emit updated();
    emit positionTicked();
}

QString MediaModule::backgroundStyle() const { return m_backgroundStyle; }
void MediaModule::setBackgroundStyle(const QString &style) { if (m_backgroundStyle != style) { m_backgroundStyle = style; emit updated(); } }
QString MediaModule::equalizerMode() const { return m_equalizerMode; }
void MediaModule::setEqualizerMode(const QString &mode) { if (m_equalizerMode != mode) { m_equalizerMode = mode; emit updated(); } }
QVariantList MediaModule::equalizerBars() const { return m_eqBars; }

void MediaModule::playPause()
{
    if (isLocalActive()) { m_localMusic->playPause(); return; }
    if (!m_provider || !m_hasActive) return;

    // Optimistic state flip for 0ms responsive UI
    m_current.playing = !m_current.playing;
    if (m_current.playing) {
        m_posClock.restart();
        const bool anims = !m_settings || m_settings->animationsEnabled();
        if (!m_animTimer.isActive()) m_animTimer.start(anims ? 110 : 500);
    } else {
        m_current.positionSec = m_interpolatedPos;
        m_animTimer.stop();
    }
    m_provider->playPause(m_current.playerId);
    emit updated();
}

void MediaModule::nextTrack()
{
    if (isLocalActive()) { m_localMusic->nextTrack(); return; }
    if (m_provider && m_hasActive) m_provider->next(m_current.playerId);
}

void MediaModule::previousTrack()
{
    if (isLocalActive()) { m_localMusic->previousTrack(); return; }
    if (m_provider && m_hasActive) m_provider->previous(m_current.playerId);
}

void MediaModule::seekTo(double seconds)
{
    if (isLocalActive()) { m_localMusic->seekTo(seconds); return; }
    if (!m_provider || !m_hasActive) return;
    m_interpolatedPos = std::clamp(seconds, 0.0, std::max(0.0, m_current.durationSec));
    m_current.positionSec = m_interpolatedPos;
    m_posClock.restart();
    m_provider->seek(m_current.playerId, m_interpolatedPos);
    updateActiveLyricLines();
    emit positionTicked();
}

void MediaModule::setVolume(double vol)
{
    const double clamped = std::clamp(vol, 0.0, 1.0);
    if (clamped > 0.02)
        m_preMuteVolume = clamped;
    if (isLocalActive()) {
        m_localMusic->setVolume(clamped);
        emit updated();
        return;
    }
    if (!m_provider || !m_hasActive) return;
    m_current.volume = clamped;
    m_provider->setVolume(m_current.playerId, clamped);
    emit updated();
}

void MediaModule::adjustVolume(double delta)
{
    setVolume(volume() + delta);
}

void MediaModule::toggleMute()
{
    if (muted())
        setVolume(m_preMuteVolume > 0.05 ? m_preMuteVolume : 0.65);
    else {
        m_preMuteVolume = volume();
        setVolume(0.0);
    }
}

void MediaModule::toggleShuffle()
{
    if (isLocalActive()) { m_localMusic->toggleShuffle(); return; }
    if (!m_provider || !m_hasActive) return;
    m_current.shuffle = !m_current.shuffle;
    m_provider->toggleShuffle(m_current.playerId);
    emit updated();
}

void MediaModule::cycleLoop()
{
    if (isLocalActive()) { m_localMusic->cycleRepeat(); return; }
    if (!m_provider || !m_hasActive) return;
    if (m_current.loopStatus == QStringLiteral("None")) m_current.loopStatus = QStringLiteral("Playlist");
    else if (m_current.loopStatus == QStringLiteral("Playlist")) m_current.loopStatus = QStringLiteral("Track");
    else m_current.loopStatus = QStringLiteral("None");
    m_provider->cycleLoopStatus(m_current.playerId);
    emit updated();
}

void MediaModule::toggleLike()
{
    if (isLocalActive()) m_localMusic->toggleFavorite();
}

void MediaModule::selectPlayer(const QString &playerId)
{
    if (playerId == QStringLiteral("local") && m_localMusic) {
        m_localMusic->setSelected(true);
        emit updated();
        emit positionTicked();
        return;
    }
    if (m_localMusic && m_localMusic->selected())
        m_localMusic->setSelected(false);
    m_selectedPlayerId = playerId;
    onPlayersUpdated();
}

void MediaModule::cyclePlayer()
{
    const auto list = availablePlayers();
    if (list.size() <= 1) return;
    const QString curId = playerId();
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].toMap().value(QStringLiteral("playerId")).toString() == curId) {
            selectPlayer(list[(i + 1) % list.size()].toMap().value(QStringLiteral("playerId")).toString());
            return;
        }
    }
}

void MediaModule::togglePinCurrentPlayer()
{
    const QString curId = playerId();
    if (curId.isEmpty()) return;
    m_pinnedPlayerId = (m_pinnedPlayerId == curId) ? QString() : curId;
    emit updated();
}

void MediaModule::ignorePlayer(const QString &playerName)
{
    if (!playerName.isEmpty() && !m_ignoredPlayers.contains(playerName))
        m_ignoredPlayers.append(playerName);
    onPlayersUpdated();
}

void MediaModule::playActiveQueueIndex(int idx)
{
    if (isLocalActive() && m_localMusic) {
        m_localMusic->playQueueIndex(idx);
        return;
    }
    if (m_provider && m_hasActive)
        m_provider->playQueueIndex(m_current.playerId, idx);
}

} // namespace Atoll
