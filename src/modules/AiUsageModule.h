#pragma once

#include <QDateTime>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace Atoll {

class AppController;
class SecurityVault;
class SettingsManager;
class ThemeManager;

struct QuotaBar {
    QString label;
    double usedPercent = -1.0; // -1 = amount only / unavailable
    QString valueText;
    QString resetText;
    QDateTime resetAt;
};

struct ModelUsageRow {
    QString toolId;
    QString model;
    qint64 inputTokens = 0;
    qint64 cacheReadTokens = 0;
    qint64 outputTokens = 0;
    double costUsd = 0.0;
};

struct AiToolColumn {
    QString id;          // claude | codex | grokBuild | antigravity | opencode | deepseek | openrouter
    QString displayName;
    QString planName;
    QString status;      // "Connected" | "Not connected" | "Waiting for update" | "Local cache" | error
    bool connected = false;
    QVector<QuotaBar> quotas;
    qint64 todayTokens = 0;
    double todayCostUsd = 0.0;
    qint64 weekTokens = 0;
    double weekCostUsd = 0.0;
    QDateTime updatedAt;
};

class AiUsageModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList columns READ columns NOTIFY updated)
    Q_PROPERTY(QVariantList collapsedRings READ collapsedRings NOTIFY updated)
    Q_PROPERTY(QVariantList modelDetails READ modelDetails NOTIFY updated)
    Q_PROPERTY(QString detailsPeriod READ detailsPeriod WRITE setDetailsPeriod NOTIFY updated) // today | week
    Q_PROPERTY(QString detailsToolFilter READ detailsToolFilter WRITE setDetailsToolFilter NOTIFY updated)
    Q_PROPERTY(bool showingDetails READ showingDetails WRITE setShowingDetails NOTIFY updated)
    Q_PROPERTY(QStringList enabledTools READ enabledTools NOTIFY updated)

public:
    explicit AiUsageModule(SettingsManager *settings,
                           ThemeManager *theme,
                           SecurityVault *vault,
                           AppController *controller,
                           QObject *parent = nullptr);

    QVariantList columns() const;
    QVariantList collapsedRings() const;
    QVariantList modelDetails() const;

    QString detailsPeriod() const;
    void setDetailsPeriod(const QString &period);
    QString detailsToolFilter() const;
    void setDetailsToolFilter(const QString &toolId);
    bool showingDetails() const;
    void setShowingDetails(bool show);
    QStringList enabledTools() const;

    Q_INVOKABLE void refreshAll();
    Q_INVOKABLE void setApiKey(const QString &toolId, const QString &apiKey);
    Q_INVOKABLE bool hasApiKey(const QString &toolId) const;
    Q_INVOKABLE void toggleColumnEnabled(const QString &toolId);

signals:
    void updated();

private:
    void readClaude(AiToolColumn &col, QVector<ModelUsageRow> &todayRows, QVector<ModelUsageRow> &weekRows);
    void readCodex(AiToolColumn &col, QVector<ModelUsageRow> &todayRows, QVector<ModelUsageRow> &weekRows);
    void readGrokBuild(AiToolColumn &col);
    void readAntigravity(AiToolColumn &col);
    void readOpenCode(AiToolColumn &col, QVector<ModelUsageRow> &todayRows, QVector<ModelUsageRow> &weekRows);
    void fetchDeepSeekBalance();
    void fetchOpenRouterCredits();
    void checkQuotaThresholds(const AiToolColumn &col);
    static double estimateModelCostUsd(const QString &model, qint64 input, qint64 cacheRead, qint64 output);
    static QString formatTokenCount(qint64 tokens);
    static QString formatCountdown(const QDateTime &resetAt);

    SettingsManager *m_settings = nullptr;
    ThemeManager *m_theme = nullptr;
    SecurityVault *m_vault = nullptr;
    AppController *m_controller = nullptr;
    QNetworkAccessManager m_nam;
    QTimer m_timer;

    QStringList m_enabledTools;
    QVector<AiToolColumn> m_columns;
    QVector<ModelUsageRow> m_todayModels;
    QVector<ModelUsageRow> m_weekModels;
    QHash<QString, int> m_lastAlertLevel; // "toolId:quotaLabel" -> 0, 70, 90

    QString m_detailsPeriod = QStringLiteral("today");
    QString m_detailsToolFilter = QStringLiteral("all");
    bool m_showingDetails = false;
    bool m_refreshing = false;
};

} // namespace Atoll
