#include "MediaModule.h"
#include "../core/AppController.h"
#include "../core/SettingsManager.h"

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

MediaModule::MediaModule(SettingsManager *settings,
                         AppController *controller,
                         std::unique_ptr<IMediaProvider> provider,
                         QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
    , m_provider(std::move(provider))
{
    for (int i = 0; i < 16; ++i)
        m_eqBars.append(0.15);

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
        const int pollMs = expanded ? 1200 : 3000;
        m_pollTimer.start(pollMs);
        const bool anims = !m_settings || m_settings->animationsEnabled();
        if (m_hasActive && m_current.playing) {
            m_animTimer.start(anims ? (expanded ? 110 : 180) : 500);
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
        m_animTimer.stop();
        m_lyrics.clear();
        m_prevLyric.clear();
        m_currentLyric.clear();
        m_nextLyric.clear();
        emit updated();
        emit positionTicked();
        return;
    }

    // Choose player: pinned -> selected -> first playing -> first
    int chosenIdx = -1;
    if (!m_pinnedPlayerId.isEmpty()) {
        for (int i = 0; i < m_players.size(); ++i)
            if (m_players[i].playerId == m_pinnedPlayerId) { chosenIdx = i; break; }
    }
    if (chosenIdx < 0 && !m_selectedPlayerId.isEmpty()) {
        for (int i = 0; i < m_players.size(); ++i)
            if (m_players[i].playerId == m_selectedPlayerId) { chosenIdx = i; break; }
    }
    if (chosenIdx < 0) {
        for (int i = 0; i < m_players.size(); ++i)
            if (m_players[i].playing) { chosenIdx = i; break; }
    }
    if (chosenIdx < 0) chosenIdx = 0;

    m_hasActive = true;
    m_current = m_players[chosenIdx];
    m_selectedPlayerId = m_current.playerId;
    m_interpolatedPos = m_current.positionSec;
    m_posClock.restart();

    const QString trackKey = m_current.title + "|" + m_current.artist;
    if (trackKey != m_lastTrackKey && !m_current.title.isEmpty()) {
        m_lastTrackKey = trackKey;
        loadLyricsForTrack(m_current);
    }
    if (m_current.artUrl != m_lastArtUrl) {
        m_lastArtUrl = m_current.artUrl;
        extractCoverColor(m_current.artUrl);
    }

    updateActiveLyricLines();
    if (m_hasActive && m_current.playing && !m_animTimer.isActive()) {
        const bool anims = !m_settings || m_settings->animationsEnabled();
        m_animTimer.start(anims ? 140 : 500);
    } else if (!m_current.playing && m_animTimer.isActive()) {
        m_animTimer.stop();
    }
    emit updated();
    emit positionTicked();
}

void MediaModule::tickPlaybackAndEq()
{
    if (!m_hasActive)
        return;

    if (m_current.playing) {
        m_interpolatedPos = m_current.positionSec + m_posClock.elapsed() / 1000.0;
        if (m_current.durationSec > 0)
            m_interpolatedPos = std::min(m_interpolatedPos, m_current.durationSec);
        updateActiveLyricLines();
        emit positionTicked();
    }

    const bool anims = !m_settings || m_settings->animationsEnabled();
    if (m_current.playing && anims) {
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

void MediaModule::loadLyricsForTrack(const MediaTrackInfo &track)
{
    m_lyrics.clear();
    m_lyricSource.clear();
    m_prevLyric.clear();
    m_currentLyric.clear();
    m_nextLyric.clear();

    if (!track.localFilePath.isEmpty() && loadLocalLrc(track.localFilePath)) {
        updateActiveLyricLines();
        emit updated();
        return;
    }
    fetchLrcLib(track);
}

bool MediaModule::loadLocalLrc(const QString &audioFilePath)
{
    const QFileInfo fi(audioFilePath);
    const QString lrcPath = fi.absolutePath() + "/" + fi.completeBaseName() + ".lrc";
    QFile f(lrcPath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    parseLrcText(QString::fromUtf8(f.readAll()), QStringLiteral("Local .lrc"));
    return !m_lyrics.isEmpty();
}

void MediaModule::fetchLrcLib(const MediaTrackInfo &track)
{
    if (track.title.trimmed().isEmpty()) return;

    QUrl url(QStringLiteral("https://lrclib.net/api/get"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("track_name"), track.title);
    if (!track.artist.isEmpty()) q.addQueryItem(QStringLiteral("artist_name"), track.artist);
    if (!track.album.isEmpty()) q.addQueryItem(QStringLiteral("album_name"), track.album);
    if (track.durationSec > 1.0) q.addQueryItem(QStringLiteral("duration"), QString::number(qRound(track.durationSec)));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Atoll/0.1 (https://github.com/atoll)"));
    const QString expectedKey = track.title + "|" + track.artist;

    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, expectedKey]() {
        reply->deleteLater();
        if (m_lastTrackKey != expectedKey) return;
        if (reply->error() != QNetworkReply::NoError) return;
        const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
        const QString synced = obj.value("syncedLyrics").toString();
        if (!synced.isEmpty()) {
            parseLrcText(synced, QStringLiteral("LRCLIB"));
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

void MediaModule::updateActiveLyricLines()
{
    if (m_lyrics.isEmpty()) {
        m_prevLyric.clear();
        m_currentLyric.clear();
        m_nextLyric.clear();
        return;
    }

    const double t = m_interpolatedPos + m_lyricOffsetSec;
    int lo = 0, hi = m_lyrics.size() - 1, idx = -1;
    while (lo <= hi) {
        const int mid = lo + ((hi - lo) >> 1);
        if (m_lyrics[mid].seconds <= t) { idx = mid; lo = mid + 1; }
        else hi = mid - 1;
    }

    if (idx < 0) {
        m_prevLyric.clear();
        m_currentLyric = QStringLiteral("♪");
        m_nextLyric = m_lyrics.first().text;
    } else {
        m_prevLyric = idx > 0 ? m_lyrics[idx - 1].text : QString();
        m_currentLyric = m_lyrics[idx].text.isEmpty() ? QStringLiteral("♪") : m_lyrics[idx].text;
        m_nextLyric = (idx + 1 < m_lyrics.size()) ? m_lyrics[idx + 1].text : QString();
    }
}

void MediaModule::extractCoverColor(const QString &artUrl)
{
    if (artUrl.startsWith(QStringLiteral("file://"))) {
        QImage img(QUrl(artUrl).toLocalFile());
        if (!img.isNull()) {
            const QImage tiny = img.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            QColor c = tiny.pixelColor(0, 0);
            if (c.isValid()) {
                m_coverAccentColor = c;
                emit updated();
            }
        }
    }
}

QString MediaModule::formatTime(double seconds)
{
    const int total = std::max(0, static_cast<int>(seconds));
    return QStringLiteral("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
}

bool MediaModule::hasActivePlayer() const { return m_hasActive; }
QString MediaModule::playerId() const { return m_current.playerId; }
QString MediaModule::playerName() const { return m_current.playerName; }
QString MediaModule::title() const { return m_current.title; }
QString MediaModule::artist() const { return m_current.artist; }
QString MediaModule::album() const { return m_current.album; }
QString MediaModule::artUrl() const { return m_current.artUrl; }
QColor MediaModule::coverAccentColor() const { return m_coverAccentColor; }
bool MediaModule::playing() const { return m_current.playing; }
bool MediaModule::canSeek() const { return m_current.canSeek; }
double MediaModule::positionSec() const { return m_interpolatedPos; }
double MediaModule::durationSec() const { return m_current.durationSec; }
QString MediaModule::positionText() const { return formatTime(m_interpolatedPos); }
QString MediaModule::durationText() const { return formatTime(m_current.durationSec); }
double MediaModule::volume() const { return m_current.volume; }
bool MediaModule::shuffle() const { return m_current.shuffle; }
QString MediaModule::loopStatus() const { return m_current.loopStatus; }
QString MediaModule::pinnedPlayerId() const { return m_pinnedPlayerId; }

QVariantList MediaModule::availablePlayers() const
{
    QVariantList out;
    for (const auto &p : m_players) {
        QVariantMap m;
        m["playerId"] = p.playerId;
        m["playerName"] = p.playerName;
        m["title"] = p.title;
        m["playing"] = p.playing;
        m["active"] = (p.playerId == m_current.playerId);
        m["pinned"] = (p.playerId == m_pinnedPlayerId);
        out.append(m);
    }
    return out;
}

QString MediaModule::prevLyric() const { return m_prevLyric; }
QString MediaModule::currentLyric() const { return m_currentLyric; }
QString MediaModule::nextLyric() const { return m_nextLyric; }
QString MediaModule::lyricSource() const { return m_lyricSource; }
double MediaModule::lyricOffsetSec() const { return m_lyricOffsetSec; }
void MediaModule::setLyricOffsetSec(double sec)
{
    m_lyricOffsetSec = std::clamp(sec, -3.0, 3.0);
    updateActiveLyricLines();
    if (m_hasActive && m_current.playing && !m_animTimer.isActive()) {
        const bool anims = !m_settings || m_settings->animationsEnabled();
        m_animTimer.start(anims ? 140 : 500);
    } else if (!m_current.playing && m_animTimer.isActive()) {
        m_animTimer.stop();
    }
    emit updated();
    emit positionTicked();
}
QString MediaModule::backgroundStyle() const { return m_backgroundStyle; }
void MediaModule::setBackgroundStyle(const QString &style) { m_backgroundStyle = style; emit updated(); }
QString MediaModule::equalizerMode() const { return m_equalizerMode; }
void MediaModule::setEqualizerMode(const QString &mode) { m_equalizerMode = mode; emit updated(); }
QVariantList MediaModule::equalizerBars() const { return m_eqBars; }

void MediaModule::playPause() { if (m_provider && m_hasActive) m_provider->playPause(m_current.playerId); }
void MediaModule::nextTrack() { if (m_provider && m_hasActive) m_provider->next(m_current.playerId); }
void MediaModule::previousTrack() { if (m_provider && m_hasActive) m_provider->previous(m_current.playerId); }
void MediaModule::seekTo(double seconds)
{
    if (!m_provider || !m_hasActive) return;
    m_interpolatedPos = std::clamp(seconds, 0.0, std::max(0.0, m_current.durationSec));
    m_current.positionSec = m_interpolatedPos;
    m_posClock.restart();
    m_provider->seek(m_current.playerId, m_interpolatedPos);
    updateActiveLyricLines();
    emit positionTicked();
}
void MediaModule::adjustVolume(double delta)
{
    if (!m_provider || !m_hasActive) return;
    m_current.volume = std::clamp(m_current.volume + delta, 0.0, 1.0);
    m_provider->setVolume(m_current.playerId, m_current.volume);
    emit updated();
}
void MediaModule::toggleShuffle() { if (m_provider && m_hasActive) m_provider->toggleShuffle(m_current.playerId); }
void MediaModule::cycleLoop() { if (m_provider && m_hasActive) m_provider->cycleLoopStatus(m_current.playerId); }

void MediaModule::selectPlayer(const QString &playerId)
{
    m_selectedPlayerId = playerId;
    onPlayersUpdated();
}

void MediaModule::cyclePlayer()
{
    if (m_players.size() <= 1) return;
    for (int i = 0; i < m_players.size(); ++i) {
        if (m_players[i].playerId == m_current.playerId) {
            m_selectedPlayerId = m_players[(i + 1) % m_players.size()].playerId;
            onPlayersUpdated();
            return;
        }
    }
}

void MediaModule::togglePinCurrentPlayer()
{
    if (!m_hasActive) return;
    m_pinnedPlayerId = (m_pinnedPlayerId == m_current.playerId) ? QString() : m_current.playerId;
    emit updated();
}

void MediaModule::ignorePlayer(const QString &playerName)
{
    if (!playerName.isEmpty() && !m_ignoredPlayers.contains(playerName))
        m_ignoredPlayers.append(playerName);
    onPlayersUpdated();
}

} // namespace Atoll
