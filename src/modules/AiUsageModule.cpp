#include "AiUsageModule.h"
#include "../core/AppController.h"
#include "../core/SecurityVault.h"
#include "../core/SettingsManager.h"
#include "../core/ThemeManager.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace Atoll {

AiUsageModule::AiUsageModule(SettingsManager *settings,
                             ThemeManager *theme,
                             SecurityVault *vault,
                             AppController *controller,
                             QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_theme(theme)
    , m_vault(vault)
    , m_controller(controller)
{
    m_enabledTools = {
        QStringLiteral("claude"),
        QStringLiteral("codex"),
        QStringLiteral("grokBuild"),
        QStringLiteral("antigravity"),
        QStringLiteral("opencode")
    };

    connect(&m_timer, &QTimer::timeout, this, [this]() {
        if (!m_controller || !m_controller->isHidden())
            refreshAll();
    });
    auto syncInterval = [this]() {
        const QString prof = m_settings ? m_settings->resourceProfile() : QStringLiteral("Balanced");
        if (prof == QStringLiteral("Saver")) m_timer.start(180 * 1000);
        else if (prof == QStringLiteral("Smooth")) m_timer.start(30 * 1000);
        else m_timer.start(60 * 1000);
    };
    if (m_controller)
        connect(m_controller, &AppController::resourceProfileChanged, this, syncInterval);
    syncInterval();

    QTimer::singleShot(400, this, &AiUsageModule::refreshAll);
}

double AiUsageModule::estimateModelCostUsd(const QString &model, qint64 input, qint64 cacheRead, qint64 output)
{
    const QString m = model.toLower();
    double inPerM = 3.0, cachePerM = 0.3, outPerM = 15.0; // Default Sonnet-class
    if (m.contains("opus")) {
        inPerM = 15.0; cachePerM = 1.5; outPerM = 75.0;
    } else if (m.contains("haiku")) {
        inPerM = 0.8; cachePerM = 0.08; outPerM = 4.0;
    } else if (m.contains("gpt-4o-mini") || m.contains("o4-mini") || m.contains("o3-mini")) {
        inPerM = 1.1; cachePerM = 0.275; outPerM = 4.4;
    } else if (m.contains("gpt-5") || m.contains("codex") || m.contains("o3")) {
        inPerM = 2.5; cachePerM = 0.625; outPerM = 10.0;
    } else if (m.contains("gemini") && m.contains("flash")) {
        inPerM = 0.15; cachePerM = 0.0375; outPerM = 0.6;
    } else if (m.contains("gemini")) {
        inPerM = 1.25; cachePerM = 0.31; outPerM = 10.0;
    } else if (m.contains("deepseek")) {
        inPerM = 0.27; cachePerM = 0.07; outPerM = 1.1;
    } else if (m.contains("kimi")) {
        inPerM = 0.6; cachePerM = 0.15; outPerM = 2.5;
    }
    return (input * inPerM + cacheRead * cachePerM + output * outPerM) / 1000000.0;
}

QString AiUsageModule::formatTokenCount(qint64 tokens)
{
    if (tokens >= 1000000000LL) return QStringLiteral("%1B").arg(tokens / 1e9, 0, 'f', 2);
    if (tokens >= 1000000LL) return QStringLiteral("%1M").arg(tokens / 1e6, 0, 'f', 2);
    if (tokens >= 1000LL) return QStringLiteral("%1K").arg(tokens / 1e3, 0, 'f', 1);
    return QString::number(tokens);
}

QString AiUsageModule::formatCountdown(const QDateTime &resetAt)
{
    if (!resetAt.isValid()) return {};
    const qint64 secs = QDateTime::currentDateTimeUtc().secsTo(resetAt.toUTC());
    if (secs <= 0) return QStringLiteral("Resets soon");
    const qint64 days = secs / 86400;
    const qint64 hrs = (secs % 86400) / 3600;
    const qint64 mins = (secs % 3600) / 60;
    if (days > 0) return QStringLiteral("%1d %2h").arg(days).arg(hrs);
    if (hrs > 0) return QStringLiteral("%1h %2m").arg(hrs).arg(mins);
    return QStringLiteral("%1m").arg(std::max<qint64>(1, mins));
}

void AiUsageModule::refreshAll()
{
    if (m_refreshing)
        return;
    m_refreshing = true;

    const QStringList tools = m_enabledTools;
    const bool hasDs = hasApiKey("deepseek");
    const bool hasOr = hasApiKey("openrouter");
    QPointer<AiUsageModule> self(this);

    (void)QtConcurrent::run([self, tools, hasDs, hasOr]() {
        if (!self) return;
        QVector<AiToolColumn> nextCols;
        QVector<ModelUsageRow> todayRows;
        QVector<ModelUsageRow> weekRows;

        auto ensureTool = [&](const QString &id, const QString &name) -> AiToolColumn & {
            AiToolColumn c;
            c.id = id;
            c.displayName = name;
            c.status = QStringLiteral("Not connected");
            nextCols.append(c);
            return nextCols.last();
        };

        for (const QString &id : tools) {
            if (nextCols.size() >= 7) break;
            if (id == "claude") {
                auto &c = ensureTool(id, QStringLiteral("Claude"));
                self->readClaude(c, todayRows, weekRows);
            } else if (id == "codex") {
                auto &c = ensureTool(id, QStringLiteral("Codex"));
                self->readCodex(c, todayRows, weekRows);
            } else if (id == "grokBuild") {
                auto &c = ensureTool(id, QStringLiteral("Grok Build"));
                self->readGrokBuild(c);
            } else if (id == "antigravity") {
                auto &c = ensureTool(id, QStringLiteral("Antigravity"));
                self->readAntigravity(c);
            } else if (id == "opencode") {
                auto &c = ensureTool(id, QStringLiteral("OpenCode"));
                self->readOpenCode(c, todayRows, weekRows);
            } else if (id == "deepseek") {
                auto &c = ensureTool(id, QStringLiteral("DeepSeek"));
                c.status = hasDs ? QStringLiteral("Waiting for update") : QStringLiteral("Enter API key");
            } else if (id == "openrouter") {
                auto &c = ensureTool(id, QStringLiteral("OpenRouter"));
                c.status = hasOr ? QStringLiteral("Waiting for update") : QStringLiteral("Enter API key");
            }
        }

        QMetaObject::invokeMethod(self, [self, nextCols = std::move(nextCols),
                                         todayRows = std::move(todayRows),
                                         weekRows = std::move(weekRows),
                                         hasDs, hasOr]() mutable {
            if (!self) return;
            self->m_refreshing = false;
            self->m_columns = std::move(nextCols);
            self->m_todayModels = std::move(todayRows);
            self->m_weekModels = std::move(weekRows);

            for (const auto &c : self->m_columns)
                self->checkQuotaThresholds(c);

            if (self->m_enabledTools.contains("deepseek") && hasDs)
                self->fetchDeepSeekBalance();
            if (self->m_enabledTools.contains("openrouter") && hasOr)
                self->fetchOpenRouterCredits();

            emit self->updated();
        }, Qt::QueuedConnection);
    });
}

void AiUsageModule::readClaude(AiToolColumn &col, QVector<ModelUsageRow> &todayRows, QVector<ModelUsageRow> &weekRows)
{
    const QString envDir = qEnvironmentVariable("CLAUDE_CONFIG_DIR");
    const QString claudeDir = envDir.isEmpty() ? (QDir::homePath() + "/.claude") : envDir;

    // 1. Read-only in-memory credentials check
    const QString credPath = claudeDir + "/.credentials.json";
    if (QFile f(credPath); f.open(QIODevice::ReadOnly)) {
        const auto obj = QJsonDocument::fromJson(f.readAll()).object();
        const auto oauth = obj.value("claudeAiOauth").toObject();
        const QString token = oauth.value("accessToken").toString();
        if (!token.isEmpty()) {
            if (m_vault) m_vault->setMemoryToken(QStringLiteral("claude.oauth"), token);
            col.connected = true;
            col.planName = oauth.value("subscriptionType").toString(QStringLiteral("Claude Code"));
            col.status = QStringLiteral("Local session");
        }
    }

    // 2. Read Claude Desktop local plan-usage-history.json if present (per BrimDeck ClaudeUsageHistory.cs)
    const QStringList desktopDirs = {
        QDir::homePath() + "/.config/Claude",
        QDir::homePath() + "/AppData/Roaming/Claude"
    };
    for (const QString &d : desktopDirs) {
        QFile f(d + "/plan-usage-history.json");
        if (!f.open(QIODevice::ReadOnly)) continue;
        const auto samples = QJsonDocument::fromJson(f.readAll()).object().value("samples").toArray();
        QDateTime latestTime;
        double fh = -1, sd = -1;
        for (const auto &sv : samples) {
            const auto s = sv.toObject();
            const QDateTime ts = QDateTime::fromString(s.value("t").toString(), Qt::ISODate);
            const auto u = s.value("u").toObject();
            if (ts.isValid() && (!latestTime.isValid() || ts > latestTime) && u.contains("fh")) {
                latestTime = ts;
                fh = std::clamp(u.value("fh").toDouble(), 0.0, 100.0);
                sd = std::clamp(u.value("sd").toDouble(), 0.0, 100.0);
            }
        }
        if (fh >= 0) {
            col.connected = true;
            col.status = QStringLiteral("Local history");
            col.quotas = {
                { QStringLiteral("5-hour"), fh, QStringLiteral("%1%").arg(qRound(fh)), {}, {} },
                { QStringLiteral("7-day"),  sd, QStringLiteral("%1%").arg(qRound(sd)), {}, {} }
            };
            col.updatedAt = latestTime;
        }
    }

    // 3. Scan local Claude Code session JSONL records (~/.claude/projects/**/*.jsonl)
    const QString projectsDir = claudeDir + "/projects";
    if (!QDir(projectsDir).exists())
        return;

    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime startToday(now.date(), QTime(0, 0));
    const QDateTime startWeek = now.addDays(-7);

    QHash<QString, ModelUsageRow> todayMap, weekMap;
    QSet<QString> seenMsgIds;

    QDirIterator it(projectsDir, { QStringLiteral("*.jsonl") }, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString filePath = it.next();
        if (QFileInfo(filePath).lastModified() < startWeek)
            continue;

        QFile jf(filePath);
        if (!jf.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        while (!jf.atEnd()) {
            const QByteArray line = jf.readLine();
            if (!line.contains("\"usage\"")) continue;
            const auto obj = QJsonDocument::fromJson(line).object();
            const QDateTime ts = QDateTime::fromString(obj.value("timestamp").toString(), Qt::ISODate).toLocalTime();
            if (!ts.isValid() || ts < startWeek) continue;

            const auto msg = obj.value("message").toObject();
            const QString msgId = msg.value("id").toString();
            if (!msgId.isEmpty()) {
                if (seenMsgIds.contains(msgId)) continue;
                seenMsgIds.insert(msgId);
            }

            const auto usage = msg.value("usage").toObject();
            const qint64 inTok = usage.value("input_tokens").toInteger();
            const qint64 crTok = usage.value("cache_read_input_tokens").toInteger();
            const qint64 cwTok = usage.value("cache_creation_input_tokens").toInteger();
            const qint64 outTok = usage.value("output_tokens").toInteger();
            const qint64 tot = inTok + crTok + cwTok + outTok;
            if (tot <= 0) continue;

            const QString model = msg.value("model").toString(QStringLiteral("claude"));
            const double cost = estimateModelCostUsd(model, inTok + cwTok, crTok, outTok);

            col.connected = true;
            if (col.status == QStringLiteral("Not connected"))
                col.status = QStringLiteral("Local sessions");

            col.weekTokens += tot;
            col.weekCostUsd += cost;
            auto &wm = weekMap[model];
            wm.toolId = col.id; wm.model = model;
            wm.inputTokens += inTok + cwTok; wm.cacheReadTokens += crTok; wm.outputTokens += outTok; wm.costUsd += cost;

            if (ts >= startToday) {
                col.todayTokens += tot;
                col.todayCostUsd += cost;
                auto &tm = todayMap[model];
                tm.toolId = col.id; tm.model = model;
                tm.inputTokens += inTok + cwTok; tm.cacheReadTokens += crTok; tm.outputTokens += outTok; tm.costUsd += cost;
            }
        }
    }

    for (const auto &r : todayMap) todayRows.append(r);
    for (const auto &r : weekMap) weekRows.append(r);
}

void AiUsageModule::readCodex(AiToolColumn &col, QVector<ModelUsageRow> &todayRows, QVector<ModelUsageRow> &weekRows)
{
    const QString envDir = qEnvironmentVariable("CODEX_HOME");
    const QString codexDir = envDir.isEmpty() ? (QDir::homePath() + "/.codex") : envDir;

    if (QFile f(codexDir + "/auth.json"); f.open(QIODevice::ReadOnly)) {
        const auto obj = QJsonDocument::fromJson(f.readAll()).object();
        if (!obj.isEmpty()) {
            col.connected = true;
            col.planName = QStringLiteral("Codex");
            col.status = QStringLiteral("Signed in");
        }
    }

    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime startToday(now.date(), QTime(0, 0));
    const QDateTime startWeek = now.addDays(-7);

    QHash<QString, ModelUsageRow> todayMap, weekMap;
    for (const QString &sub : { QStringLiteral("sessions"), QStringLiteral("archived_sessions") }) {
        const QString dir = codexDir + "/" + sub;
        if (!QDir(dir).exists()) continue;

        QDirIterator it(dir, { QStringLiteral("*.jsonl") }, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString filePath = it.next();
            if (QFileInfo(filePath).lastModified() < startWeek) continue;
            QFile jf(filePath);
            if (!jf.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
            while (!jf.atEnd()) {
                const QByteArray line = jf.readLine();
                if (!line.contains("token_count") && !line.contains("rate_limits")) continue;
                const auto obj = QJsonDocument::fromJson(line).object();
                const auto payload = obj.value("payload").toObject();
                const QDateTime ts = QDateTime::fromString(obj.value("timestamp").toString(), Qt::ISODate).toLocalTime();
                if (!ts.isValid() || ts < startWeek) continue;

                // Rate limits from Codex session logs
                const auto rl = payload.value("rate_limits").toObject();
                if (!rl.isEmpty() && col.quotas.isEmpty()) {
                    const auto primary = rl.value("primary").toObject();
                    const auto secondary = rl.value("secondary").toObject();
                    if (primary.contains("used_percent")) {
                        const double p = std::clamp(primary.value("used_percent").toDouble(), 0.0, 100.0);
                        QDateTime rst = QDateTime::fromSecsSinceEpoch(primary.value("resets_at").toInteger());
                        col.quotas.append({ QStringLiteral("5-hour"), p, QStringLiteral("%1%").arg(qRound(p)), formatCountdown(rst), rst });
                    }
                    if (secondary.contains("used_percent")) {
                        const double s = std::clamp(secondary.value("used_percent").toDouble(), 0.0, 100.0);
                        QDateTime rst = QDateTime::fromSecsSinceEpoch(secondary.value("resets_at").toInteger());
                        col.quotas.append({ QStringLiteral("Weekly"), s, QStringLiteral("%1%").arg(qRound(s)), formatCountdown(rst), rst });
                    }
                }

                const auto info = payload.value("info").toObject().value("last_token_usage").toObject();
                if (!info.isEmpty()) {
                    const qint64 inTok = info.value("input_tokens").toInteger();
                    const qint64 crTok = info.value("cached_input_tokens").toInteger();
                    const qint64 outTok = info.value("output_tokens").toInteger();
                    const qint64 tot = inTok + outTok;
                    if (tot <= 0) continue;
                    const QString model = QStringLiteral("codex");
                    const double cost = estimateModelCostUsd(model, std::max<qint64>(0, inTok - crTok), crTok, outTok);
                    col.connected = true;
                    col.weekTokens += tot;
                    col.weekCostUsd += cost;
                    auto &wm = weekMap[model];
                    wm.toolId = col.id; wm.model = model;
                    wm.inputTokens += inTok; wm.cacheReadTokens += crTok; wm.outputTokens += outTok; wm.costUsd += cost;
                    if (ts >= startToday) {
                        col.todayTokens += tot;
                        col.todayCostUsd += cost;
                        auto &tm = todayMap[model];
                        tm.toolId = col.id; tm.model = model;
                        tm.inputTokens += inTok; tm.cacheReadTokens += crTok; tm.outputTokens += outTok; tm.costUsd += cost;
                    }
                }
            }
        }
    }

    for (const auto &r : todayMap) todayRows.append(r);
    for (const auto &r : weekMap) weekRows.append(r);
}

void AiUsageModule::readGrokBuild(AiToolColumn &col)
{
    const QStringList candidates = {
        QDir::homePath() + "/.config/Cursor/User/globalStorage/state.vscdb",
        QDir::homePath() + "/AppData/Roaming/Cursor/User/globalStorage/state.vscdb"
    };
    for (const QString &dbPath : candidates) {
        if (QFileInfo::exists(dbPath)) {
            col.connected = true;
            col.planName = QStringLiteral("Cursor / Grok Build");
            col.status = QStringLiteral("Local profile detected");
            return;
        }
    }
    col.status = QStringLiteral("Not connected");
}

void AiUsageModule::readAntigravity(AiToolColumn &col)
{
    const QString daemonDir = QDir::homePath() + "/.gemini/antigravity/daemon";
    const QString cliConvDir = QDir::homePath() + "/.gemini/antigravity-cli/conversations";
    const QString appConvDir = QDir::homePath() + "/.gemini/antigravity/conversations";

    const QDir d(daemonDir);
    const auto hubs = d.entryList({ QStringLiteral("hub_*.json") }, QDir::Files);
    if (!hubs.isEmpty()) {
        col.connected = true;
        col.planName = QStringLiteral("Antigravity");
        col.status = QStringLiteral("Local daemon active");
    } else if (QDir(cliConvDir).exists() || QDir(appConvDir).exists()) {
        col.connected = true;
        col.planName = QStringLiteral("Antigravity");
        col.status = QStringLiteral("Waiting for update");
    } else {
        col.status = QStringLiteral("Not connected");
    }
}

void AiUsageModule::readOpenCode(AiToolColumn &col, QVector<ModelUsageRow> &todayRows, QVector<ModelUsageRow> &weekRows)
{
    QString dbPath = qEnvironmentVariable("OPENCODE_DB");
    if (dbPath.isEmpty()) {
        const QString xdg = qEnvironmentVariable("XDG_DATA_HOME");
        const QString base = xdg.isEmpty() ? (QDir::homePath() + "/.local/share") : xdg;
        dbPath = base + "/opencode/opencode.db";
    }
    if (!QFileInfo::exists(dbPath)) {
        col.status = QStringLiteral("Not connected");
        return;
    }

    const QString connName = QStringLiteral("atoll_opencode_ro");
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(dbPath);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (db.open()) {
            col.connected = true;
            col.planName = QStringLiteral("OpenCode");
            col.status = QStringLiteral("Local DB");
            // Read-only query if message table exists
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("SELECT data FROM message ORDER BY time_created DESC LIMIT 500"))) {
                const QDateTime now = QDateTime::currentDateTime();
                const QDateTime startToday(now.date(), QTime(0, 0));
                const QDateTime startWeek = now.addDays(-7);
                QHash<QString, ModelUsageRow> todayMap, weekMap;

                while (q.next()) {
                    const auto o = QJsonDocument::fromJson(q.value(0).toByteArray()).object();
                    const auto tokens = o.value("tokens").toObject();
                    if (tokens.isEmpty()) continue;
                    const qint64 inTok = tokens.value("input").toInteger();
                    const qint64 outTok = tokens.value("output").toInteger();
                    const qint64 crTok = tokens.value("cache").toObject().value("read").toInteger();
                    const qint64 tot = inTok + outTok + crTok;
                    if (tot <= 0) continue;

                    const qint64 ms = o.value("time").toObject().value("created").toInteger();
                    const QDateTime ts = ms > 0 ? QDateTime::fromMSecsSinceEpoch(ms) : now;
                    if (ts < startWeek) continue;

                    const QString model = o.value("modelID").toString(QStringLiteral("opencode"));
                    const double cost = o.contains("cost")
                        ? o.value("cost").toDouble()
                        : estimateModelCostUsd(model, inTok, crTok, outTok);

                    col.weekTokens += tot;
                    col.weekCostUsd += cost;
                    auto &wm = weekMap[model];
                    wm.toolId = col.id; wm.model = model;
                    wm.inputTokens += inTok; wm.cacheReadTokens += crTok; wm.outputTokens += outTok; wm.costUsd += cost;
                    if (ts >= startToday) {
                        col.todayTokens += tot;
                        col.todayCostUsd += cost;
                        auto &tm = todayMap[model];
                        tm.toolId = col.id; tm.model = model;
                        tm.inputTokens += inTok; tm.cacheReadTokens += crTok; tm.outputTokens += outTok; tm.costUsd += cost;
                    }
                }
                for (const auto &r : todayMap) todayRows.append(r);
                for (const auto &r : weekMap) weekRows.append(r);
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connName);
}

void AiUsageModule::fetchDeepSeekBalance()
{
    const QString key = m_vault ? m_vault->loadSecret(QStringLiteral("ai.deepseek.key")) : QString();
    if (key.isEmpty()) return;

    QNetworkRequest req(QUrl(QStringLiteral("https://api.deepseek.com/user/balance")));
    req.setRawHeader("Authorization", QByteArray("Bearer ") + key.toUtf8());
    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        for (auto &c : m_columns) {
            if (c.id != "deepseek") continue;
            if (reply->error() != QNetworkReply::NoError) {
                c.status = QStringLiteral("HTTP error");
                emit updated();
                return;
            }
            const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
            const auto infos = obj.value("balance_infos").toArray();
            if (!infos.isEmpty()) {
                const auto b = infos.first().toObject();
                const QString cur = b.value("currency").toString("USD");
                const double total = b.value("total_balance").toString().toDouble();
                c.connected = true;
                c.planName = QStringLiteral("API Balance");
                c.status = QStringLiteral("Connected");
                c.quotas = {
                    { QStringLiteral("Balance"), -1.0, QStringLiteral("%1 %2").arg(cur).arg(total, 0, 'f', 2), {}, {} }
                };
            }
            emit updated();
            return;
        }
    });
}

void AiUsageModule::fetchOpenRouterCredits()
{
    const QString key = m_vault ? m_vault->loadSecret(QStringLiteral("ai.openrouter.key")) : QString();
    if (key.isEmpty()) return;

    QNetworkRequest req(QUrl(QStringLiteral("https://openrouter.ai/api/v1/credits")));
    req.setRawHeader("Authorization", QByteArray("Bearer ") + key.toUtf8());
    auto *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        for (auto &c : m_columns) {
            if (c.id != "openrouter") continue;
            if (reply->error() != QNetworkReply::NoError) {
                c.status = QStringLiteral("HTTP error");
                emit updated();
                return;
            }
            const auto data = QJsonDocument::fromJson(reply->readAll()).object().value("data").toObject();
            const double totalCred = data.value("total_credits").toDouble();
            const double totalUsage = data.value("total_usage").toDouble();
            const double pct = totalCred > 0 ? std::clamp(totalUsage / totalCred * 100.0, 0.0, 100.0) : -1.0;
            c.connected = true;
            c.planName = QStringLiteral("OpenRouter");
            c.status = QStringLiteral("Connected");
            c.quotas = {
                { QStringLiteral("Credits"), pct, QStringLiteral("$%1 left").arg(std::max(0.0, totalCred - totalUsage), 0, 'f', 2), {}, {} }
            };
            checkQuotaThresholds(c);
            emit updated();
            return;
        }
    });
}

void AiUsageModule::checkQuotaThresholds(const AiToolColumn &col)
{
    if (!m_controller || !m_settings || !m_settings->quotaAlertsEnabled())
        return;

    for (const auto &q : col.quotas) {
        if (q.usedPercent < 0) continue;
        const QString key = col.id + ":" + q.label;
        const int prev = m_lastAlertLevel.value(key, 0);
        int level = 0;
        if (q.usedPercent >= 90.0) level = 90;
        else if (q.usedPercent >= 70.0) level = 70;

        if (level > prev) {
            m_lastAlertLevel.insert(key, level);
            const QString sev = (level >= 90) ? QStringLiteral("critical") : QStringLiteral("warning");
            m_controller->showAlert(
                QStringLiteral("%1 %2 %3% used").arg(col.displayName, q.label).arg(qRound(q.usedPercent)),
                q.resetText.isEmpty() ? QStringLiteral("Quota threshold reached") : QStringLiteral("Resets in %1").arg(q.resetText),
                sev, 5000, QStringLiteral("ai"));
        } else if (level < prev) {
            m_lastAlertLevel.insert(key, level);
        }
    }
}

QVariantList AiUsageModule::columns() const
{
    QVariantList out;
    const bool showRemaining = m_settings && m_settings->quotaDisplayMode() == QStringLiteral("remaining");

    for (const auto &c : m_columns) {
        QVariantMap m;
        m["id"] = c.id;
        m["displayName"] = c.displayName;
        m["planName"] = c.planName;
        m["status"] = c.status;
        m["connected"] = c.connected;
        m["color"] = m_theme ? m_theme->appColor(c.id).name() : QStringLiteral("#CBA6F7");
        m["todayTokensText"] = formatTokenCount(c.todayTokens);
        m["todayCostText"] = QStringLiteral("$%1").arg(c.todayCostUsd, 0, 'f', 2);
        m["weekTokensText"] = formatTokenCount(c.weekTokens);
        m["weekCostText"] = QStringLiteral("$%1").arg(c.weekCostUsd, 0, 'f', 2);
        m["hasUsage"] = (c.todayTokens > 0 || c.weekTokens > 0);

        QVariantList qList;
        for (const auto &q : c.quotas) {
            QVariantMap qm;
            qm["label"] = q.label;
            const double pct = q.usedPercent >= 0 ? (showRemaining ? (100.0 - q.usedPercent) : q.usedPercent) : -1.0;
            qm["percent"] = pct;
            qm["usedPercent"] = q.usedPercent;
            qm["valueText"] = q.usedPercent >= 0
                ? QStringLiteral("%1%").arg(qRound(pct))
                : q.valueText;
            qm["resetText"] = q.resetText;
            QString barColor = m["color"].toString();
            if (m_theme && q.usedPercent >= 90.0) barColor = m_theme->criticalColor().name();
            else if (m_theme && q.usedPercent >= 70.0) barColor = m_theme->warningColor().name();
            qm["barColor"] = barColor;
            qList.append(qm);
        }
        m["quotas"] = qList;
        out.append(m);
    }
    return out;
}

QVariantList AiUsageModule::collapsedRings() const
{
    QVariantList out;
    for (const auto &c : m_columns) {
        if (!c.connected || c.quotas.isEmpty()) continue;
        QVariantMap ring;
        ring["id"] = c.id;
        ring["letter"] = c.displayName.left(1).toUpper();
        const QString baseColor = m_theme ? m_theme->appColor(c.id).name() : QStringLiteral("#CBA6F7");

        auto colorFor = [&](double usedPct) -> QString {
            if (!m_theme) return baseColor;
            if (usedPct >= 90.0) return m_theme->criticalColor().name();
            if (usedPct >= 70.0) return m_theme->warningColor().name();
            return baseColor;
        };

        ring["outerProgress"] = (!c.quotas.isEmpty() && c.quotas[0].usedPercent >= 0) ? (c.quotas[0].usedPercent / 100.0) : 0.0;
        ring["outerColor"] = (!c.quotas.isEmpty()) ? colorFor(c.quotas[0].usedPercent) : baseColor;

        if (c.quotas.size() >= 2 && c.quotas[1].usedPercent >= 0) {
            ring["middleProgress"] = c.quotas[1].usedPercent / 100.0;
            ring["middleColor"] = colorFor(c.quotas[1].usedPercent);
        }
        if (c.quotas.size() >= 3 && c.quotas[2].usedPercent >= 0) {
            ring["innerProgress"] = c.quotas[2].usedPercent / 100.0;
            ring["innerColor"] = colorFor(c.quotas[2].usedPercent);
        }
        out.append(ring);
    }
    return out;
}

QVariantList AiUsageModule::modelDetails() const
{
    const auto &src = (m_detailsPeriod == QStringLiteral("week")) ? m_weekModels : m_todayModels;
    QVector<ModelUsageRow> filtered;
    qint64 grandTotal = 0;
    for (const auto &r : src) {
        if (m_detailsToolFilter != QStringLiteral("all") && r.toolId != m_detailsToolFilter)
            continue;
        filtered.append(r);
        grandTotal += (r.inputTokens + r.cacheReadTokens + r.outputTokens);
    }
    std::sort(filtered.begin(), filtered.end(), [](const ModelUsageRow &a, const ModelUsageRow &b) {
        return a.costUsd > b.costUsd;
    });

    QVariantList out;
    for (const auto &r : filtered) {
        const qint64 tot = r.inputTokens + r.cacheReadTokens + r.outputTokens;
        QVariantMap m;
        m["toolId"] = r.toolId;
        m["model"] = r.model;
        m["inputText"] = formatTokenCount(r.inputTokens);
        m["cacheText"] = formatTokenCount(r.cacheReadTokens);
        m["outputText"] = formatTokenCount(r.outputTokens);
        m["totalText"] = formatTokenCount(tot);
        m["costText"] = QStringLiteral("$%1").arg(r.costUsd, 0, 'f', 3);
        m["sharePercent"] = grandTotal > 0 ? (static_cast<double>(tot) / grandTotal * 100.0) : 0.0;
        out.append(m);
    }
    return out;
}

QString AiUsageModule::detailsPeriod() const { return m_detailsPeriod; }
void AiUsageModule::setDetailsPeriod(const QString &period) { if (m_detailsPeriod != period) { m_detailsPeriod = period; emit updated(); } }
QString AiUsageModule::detailsToolFilter() const { return m_detailsToolFilter; }
void AiUsageModule::setDetailsToolFilter(const QString &toolId) { if (m_detailsToolFilter != toolId) { m_detailsToolFilter = toolId; emit updated(); } }
bool AiUsageModule::showingDetails() const { return m_showingDetails; }
void AiUsageModule::setShowingDetails(bool show) { if (m_showingDetails != show) { m_showingDetails = show; emit updated(); } }
QStringList AiUsageModule::enabledTools() const { return m_enabledTools; }

void AiUsageModule::setApiKey(const QString &toolId, const QString &apiKey)
{
    if (!m_vault) return;
    const QString secretKey = QStringLiteral("ai.%1.key").arg(toolId);
    if (apiKey.trimmed().isEmpty())
        m_vault->removeSecret(secretKey);
    else
        m_vault->storeSecret(secretKey, apiKey.trimmed());
    if (!m_enabledTools.contains(toolId) && m_enabledTools.size() < 7)
        m_enabledTools.append(toolId);
    refreshAll();
}

bool AiUsageModule::hasApiKey(const QString &toolId) const
{
    return m_vault && m_vault->hasSecret(QStringLiteral("ai.%1.key").arg(toolId));
}

void AiUsageModule::toggleColumnEnabled(const QString &toolId)
{
    if (m_enabledTools.contains(toolId)) {
        if (m_enabledTools.size() > 1)
            m_enabledTools.removeAll(toolId);
    } else if (m_enabledTools.size() < 7) {
        m_enabledTools.append(toolId);
    }
    refreshAll();
}

} // namespace Atoll
