#pragma once

#include <QDateTime>
#include <QHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QObject>
#include <QSslSocket>
#include <QTimer>
#include <QVariantList>
#include <memory>

#include "../platform/INotificationListener.h"

namespace Atoll {

class AppController;
class SecurityVault;
class SettingsManager;

struct NoticeItem {
    QString id;
    QString source;      // apps | agents | mail
    QString appName;
    QString title;
    QString body;
    QString otpCode;
    QDateTime timestamp;
    bool unread = true;
};

struct AgentSessionItem {
    QString key;         // toolId:sessionId
    QString toolId;
    QString toolName;
    QString sessionId;
    QString project;
    QString state;       // working | approval | question | done | failed | idle
    QString title;
    QString detail;
    QString codeSnippet;
    QString pendingRequestId;
    QStringList questionOptions;
    QDateTime updatedAt;
};

class NoticesAgentsModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList notices READ notices NOTIFY updated)
    Q_PROPERTY(QVariantList agentSessions READ agentSessions NOTIFY updated)
    Q_PROPERTY(int unreadCount READ unreadCount NOTIFY updated)
    Q_PROPERTY(int activeAgentCount READ activeAgentCount NOTIFY updated)
    Q_PROPERTY(int pendingApprovalCount READ pendingApprovalCount NOTIFY updated)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY updated) // all | apps | agents | mail
    Q_PROPERTY(QString listenerStatus READ listenerStatus NOTIFY updated)
    Q_PROPERTY(QString mailStatus READ mailStatus NOTIFY updated)
    Q_PROPERTY(QString hookServerName READ hookServerName CONSTANT)

public:
    explicit NoticesAgentsModule(SettingsManager *settings,
                                 SecurityVault *vault,
                                 AppController *controller,
                                 std::unique_ptr<INotificationListener> listener,
                                 QObject *parent = nullptr);
    ~NoticesAgentsModule() override;

    QVariantList notices() const;
    QVariantList agentSessions() const;
    int unreadCount() const;
    int activeAgentCount() const;
    int pendingApprovalCount() const;
    QString filter() const;
    void setFilter(const QString &f);
    QString listenerStatus() const;
    QString mailStatus() const;
    QString hookServerName() const;

    Q_INVOKABLE void markAllRead();
    Q_INVOKABLE void markRead(const QString &id);
    Q_INVOKABLE void removeNotice(const QString &id);
    Q_INVOKABLE void clearNotices();
    Q_INVOKABLE void copyOtp(const QString &code);

    // Interactive Agent Approval / Answer actions
    Q_INVOKABLE void respondToAgent(const QString &requestId, const QString &decision, const QString &answerText = {});
    Q_INVOKABLE QString hookSnippetFor(const QString &toolId) const;

    // Optional IMAP-over-TLS (port 993) mailbox setup
    Q_INVOKABLE void configureImap(const QString &host, const QString &email, const QString &appPassword);
    Q_INVOKABLE void checkMailNow();

    static QString extractOtpCode(const QString &title, const QString &body);

signals:
    void updated();

private:
    void startHookServer();
    void handleHookClient(QLocalSocket *sock);
    void processHookPayload(QLocalSocket *sock, const QJsonObject &obj);
    void onOsNotification(const OsNotification &n);
    void onAlertButtonClicked(const QString &actionId, const QString &buttonKey);
    void pollImapReadOnly();

    SettingsManager *m_settings = nullptr;
    SecurityVault *m_vault = nullptr;
    AppController *m_controller = nullptr;
    std::unique_ptr<INotificationListener> m_listener;

    QLocalServer m_hookServer;
    QString m_hookServerName = QStringLiteral("atoll_agent_hook_v1");

    QVector<NoticeItem> m_notices;
    QVector<AgentSessionItem> m_sessions;
    QHash<QString, QPointer<QLocalSocket>> m_waitingHooks; // requestId -> waiting hook socket

    QString m_filter = QStringLiteral("all");
    QString m_mailStatus = QStringLiteral("Not connected");
    QTimer m_mailTimer;
};

} // namespace Atoll
