#include "NoticesAgentsModule.h"
#include "../core/AppController.h"
#include "../core/SecurityVault.h"
#include "../core/SettingsManager.h"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QRegularExpression>
#include <QUuid>

namespace Atoll {

NoticesAgentsModule::NoticesAgentsModule(SettingsManager *settings,
                                         SecurityVault *vault,
                                         AppController *controller,
                                         std::unique_ptr<INotificationListener> listener,
                                         QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_vault(vault)
    , m_controller(controller)
    , m_listener(std::move(listener))
{
    if (m_listener) {
        connect(m_listener.get(), &INotificationListener::notificationReceived,
                this, &NoticesAgentsModule::onOsNotification);
        m_listener->start();
    }

    if (m_controller) {
        connect(m_controller, &AppController::alertButtonClicked,
                this, &NoticesAgentsModule::onAlertButtonClicked);
    }

    startHookServer();

    connect(&m_mailTimer, &QTimer::timeout, this, &NoticesAgentsModule::pollImapReadOnly);
    m_mailTimer.start(60 * 1000);
    if (m_vault && m_vault->hasSecret(QStringLiteral("mail.imap.pass"))) {
        m_mailStatus = QStringLiteral("Configured (IMAP TLS 993)");
        QTimer::singleShot(3000, this, &NoticesAgentsModule::pollImapReadOnly);
    }
}

NoticesAgentsModule::~NoticesAgentsModule()
{
    if (m_listener)
        m_listener->stop();
    m_hookServer.close();
}

QString NoticesAgentsModule::extractOtpCode(const QString &title, const QString &body)
{
    const QString text = title + " " + body;
    static const QRegularExpression kwRe(
        QStringLiteral(R"((?:code|otp|verification|verify|passcode|pin|验证码|校验码)[^\d]{0,18}(\d{4,8})\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if (auto m = kwRe.match(text); m.hasMatch())
        return m.captured(1);

    static const QRegularExpression revRe(
        QStringLiteral(R"(\b(\d{4,8})[^\d]{0,18}(?:is your|verification|code|otp|验证码))"),
        QRegularExpression::CaseInsensitiveOption);
    if (auto m = revRe.match(text); m.hasMatch())
        return m.captured(1);
    return {};
}

void NoticesAgentsModule::onOsNotification(const OsNotification &n)
{
    NoticeItem item;
    item.id = n.id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : n.id;
    item.source = (n.category == QStringLiteral("mail")) ? QStringLiteral("mail") : QStringLiteral("apps");
    item.appName = n.appName;
    item.title = n.title;
    item.body = n.body;
    item.otpCode = extractOtpCode(n.title, n.body);
    item.timestamp = n.timestamp.isValid() ? n.timestamp : QDateTime::currentDateTime();
    item.unread = true;

    m_notices.prepend(item);
    if (m_notices.size() > 200)
        m_notices.resize(200);

    emit updated();

    if (m_controller && !m_controller->isExpanded()) {
        QVariantList btns;
        if (!item.otpCode.isEmpty()) {
            btns.append(QVariantMap{ { "key", "otp:" + item.otpCode }, { "label", "Copy " + item.otpCode }, { "primary", true } });
        }
        m_controller->showAlert(
            item.appName + (item.title.isEmpty() ? QString() : (": " + item.title)),
            item.body.simplified().left(80),
            QStringLiteral("info"), 4000, QStringLiteral("notices"),
            QStringLiteral("notice:") + item.id, btns);
    }
}

void NoticesAgentsModule::startHookServer()
{
    QLocalServer::removeServer(m_hookServerName);
    m_hookServer.listen(m_hookServerName);
    connect(&m_hookServer, &QLocalServer::newConnection, this, [this]() {
        while (auto *sock = m_hookServer.nextPendingConnection())
            handleHookClient(sock);
    });
}

void NoticesAgentsModule::handleHookClient(QLocalSocket *sock)
{
    auto buffer = std::make_shared<QByteArray>();
    connect(sock, &QLocalSocket::readyRead, this, [this, sock, buffer]() {
        buffer->append(sock->readAll());
        while (true) {
            const int nl = buffer->indexOf('\n');
            if (nl < 0) break;
            const QByteArray line = buffer->left(nl).trimmed();
            buffer->remove(0, nl + 1);
            if (line.isEmpty()) continue;
            const auto doc = QJsonDocument::fromJson(line);
            if (doc.isObject())
                processHookPayload(sock, doc.object());
        }
    });
    connect(sock, &QLocalSocket::disconnected, sock, &QObject::deleteLater);
}

void NoticesAgentsModule::processHookPayload(QLocalSocket *sock, const QJsonObject &obj)
{
    const QString toolId = obj.value("appId").toString(obj.value("tool").toString("claude"));
    const QString toolName = obj.value("appName").toString(toolId == "codex" ? QStringLiteral("Codex") : QStringLiteral("Claude Code"));
    const QString sessionId = obj.value("session").toString(QStringLiteral("default"));
    const QString state = obj.value("state").toString(QStringLiteral("working"));
    const QString key = toolId + ":" + sessionId;

    int idx = -1;
    for (int i = 0; i < m_sessions.size(); ++i) {
        if (m_sessions[i].key == key) { idx = i; break; }
    }
    if (idx < 0) {
        AgentSessionItem s;
        s.key = key;
        s.toolId = toolId;
        s.toolName = toolName;
        s.sessionId = sessionId;
        m_sessions.prepend(s);
        idx = 0;
    }

    auto &s = m_sessions[idx];
    s.state = state;
    if (obj.contains("context")) s.project = obj.value("context").toString();
    if (obj.contains("title")) s.title = obj.value("title").toString();
    if (obj.contains("body")) s.detail = obj.value("body").toString();
    if (obj.contains("code")) s.codeSnippet = obj.value("code").toString();
    s.updatedAt = QDateTime::currentDateTime();

    const bool waitForAnswer = obj.value("wait").toBool(state == "approval" || state == "question");
    if (waitForAnswer && (state == "approval" || state == "question")) {
        const QString reqId = obj.value("requestId").toString(QUuid::createUuid().toString(QUuid::WithoutBraces));
        s.pendingRequestId = reqId;
        s.questionOptions.clear();
        for (const auto &opt : obj.value("options").toArray())
            s.questionOptions.append(opt.toString());

        m_waitingHooks.insert(reqId, sock);

        if (m_controller) {
            QVariantList btns;
            if (state == "approval") {
                btns.append(QVariantMap{ { "key", "allow" }, { "label", "Allow" }, { "primary", true } });
                btns.append(QVariantMap{ { "key", "deny" },  { "label", "Deny" },  { "primary", false } });
            } else {
                for (int i = 0; i < std::min<int>(3, s.questionOptions.size()); ++i)
                    btns.append(QVariantMap{ { "key", "answer:" + s.questionOptions[i] }, { "label", s.questionOptions[i] }, { "primary", i == 0 } });
            }
            m_controller->showAlert(
                s.toolName + (state == "approval" ? QStringLiteral(" needs approval") : QStringLiteral(" asks a question")),
                !s.codeSnippet.isEmpty() ? s.codeSnippet.left(72) : s.title.left(72),
                QStringLiteral("approval"), 0, QStringLiteral("notices"),
                QStringLiteral("agent:") + reqId, btns);
        }
    } else {
        // Non-waiting status update: ack immediately
        sock->write("{\"type\":\"reply\",\"result\":\"ok\"}\n");
        sock->flush();

        if (state == "done" || state == "failed") {
            NoticeItem ni;
            ni.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            ni.source = QStringLiteral("agents");
            ni.appName = s.toolName;
            ni.title = state == "done" ? QStringLiteral("Turn finished") : QStringLiteral("Stopped with error");
            ni.body = !s.detail.isEmpty() ? s.detail : s.title;
            ni.timestamp = QDateTime::currentDateTime();
            m_notices.prepend(ni);
            if (m_controller && !m_controller->isExpanded()) {
                m_controller->showAlert(s.toolName + ": " + ni.title, ni.body.left(70),
                                        state == "failed" ? QStringLiteral("critical") : QStringLiteral("info"),
                                        4000, QStringLiteral("notices"));
            }
        }
    }
    emit updated();
}

void NoticesAgentsModule::onAlertButtonClicked(const QString &actionId, const QString &buttonKey)
{
    if (buttonKey.startsWith(QStringLiteral("otp:"))) {
        copyOtp(buttonKey.mid(4));
        return;
    }
    if (actionId.startsWith(QStringLiteral("agent:"))) {
        const QString reqId = actionId.mid(6);
        if (buttonKey.startsWith(QStringLiteral("answer:")))
            respondToAgent(reqId, QStringLiteral("answer"), buttonKey.mid(7));
        else
            respondToAgent(reqId, buttonKey);
    }
}

void NoticesAgentsModule::respondToAgent(const QString &requestId, const QString &decision, const QString &answerText)
{
    QJsonObject reply;
    reply["type"] = QStringLiteral("result");
    reply["actionKey"] = decision;
    if (!answerText.isEmpty())
        reply["answer"] = answerText;

    if (auto sock = m_waitingHooks.take(requestId); sock && sock->state() == QLocalSocket::ConnectedState) {
        sock->write(QJsonDocument(reply).toJson(QJsonDocument::Compact) + "\n");
        sock->flush();
    }

    for (auto &s : m_sessions) {
        if (s.pendingRequestId == requestId) {
            s.pendingRequestId.clear();
            s.state = (decision == QStringLiteral("deny")) ? QStringLiteral("idle") : QStringLiteral("working");
            s.updatedAt = QDateTime::currentDateTime();
            break;
        }
    }
    if (m_controller && m_controller->alertActionId() == QStringLiteral("agent:") + requestId)
        m_controller->dismissAlert();

    emit updated();
}

QString NoticesAgentsModule::hookSnippetFor(const QString &toolId) const
{
    const QString exe = QCoreApplication::applicationFilePath();
    if (toolId == "codex")
        return QStringLiteral("\"%1\" hook codex").arg(exe);
    return QStringLiteral("\"%1\" hook claude").arg(exe);
}

void NoticesAgentsModule::configureImap(const QString &host, const QString &email, const QString &appPassword)
{
    if (!m_vault || host.trimmed().isEmpty() || email.trimmed().isEmpty())
        return;
    m_vault->storeSecret(QStringLiteral("mail.imap.host"), host.trimmed());
    m_vault->storeSecret(QStringLiteral("mail.imap.user"), email.trimmed());
    if (!appPassword.isEmpty())
        m_vault->storeSecret(QStringLiteral("mail.imap.pass"), appPassword);
    m_mailStatus = QStringLiteral("Connecting to %1:993...").arg(host.trimmed());
    emit updated();
    pollImapReadOnly();
}

void NoticesAgentsModule::checkMailNow() { pollImapReadOnly(); }

void NoticesAgentsModule::pollImapReadOnly()
{
    if (!m_vault) return;
    const QString host = m_vault->loadSecret(QStringLiteral("mail.imap.host"));
    const QString user = m_vault->loadSecret(QStringLiteral("mail.imap.user"));
    const QString pass = m_vault->loadSecret(QStringLiteral("mail.imap.pass"));
    if (host.isEmpty() || user.isEmpty() || pass.isEmpty())
        return;

    // Non-blocking TLS IMAP port 993 read-only EXAMINE check
    auto *sock = new QSslSocket(this);
    auto step = std::make_shared<int>(0);
    connect(sock, &QSslSocket::encrypted, this, [this, sock, user, pass, step]() {
        *step = 1;
        QString safeUser = user; safeUser.replace('"', QString());
        QString safePass = pass; safePass.replace('"', QString());
        sock->write(QStringLiteral("A1 LOGIN \"%1\" \"%2\"\r\n").arg(safeUser, safePass).toUtf8());
    });
    connect(sock, &QSslSocket::readyRead, this, [this, sock, host, step]() {
        const QString resp = QString::fromUtf8(sock->readAll());
        if (*step == 1 && resp.contains(QStringLiteral("A1 OK"))) {
            *step = 2;
            m_mailStatus = QStringLiteral("Connected (%1)").arg(host);
            sock->write("A2 EXAMINE INBOX\r\n");
            emit updated();
        } else if (*step == 1 && (resp.contains(QStringLiteral("A1 NO")) || resp.contains(QStringLiteral("A1 BAD")))) {
            m_mailStatus = QStringLiteral("Sign-in refused");
            sock->disconnectFromHost();
            emit updated();
        } else if (*step == 2 && resp.contains(QStringLiteral("A2 OK"))) {
            *step = 3;
            sock->write("A3 LOGOUT\r\n");
            sock->disconnectFromHost();
        }
    });
    connect(sock, &QSslSocket::errorOccurred, this, [this, sock]() {
        m_mailStatus = QStringLiteral("Connection lost");
        sock->deleteLater();
        emit updated();
    });
    connect(sock, &QSslSocket::disconnected, sock, &QObject::deleteLater);
    sock->connectToHostEncrypted(host, 993);
}

QVariantList NoticesAgentsModule::notices() const
{
    QVariantList out;
    for (const auto &n : m_notices) {
        if (m_filter != "all" && n.source != m_filter)
            continue;
        QVariantMap m;
        m["id"] = n.id;
        m["source"] = n.source;
        m["appName"] = n.appName;
        m["title"] = n.title;
        m["body"] = n.body;
        m["otpCode"] = n.otpCode;
        m["timeText"] = n.timestamp.toString(QStringLiteral("HH:mm"));
        m["unread"] = n.unread;
        out.append(m);
    }
    return out;
}

QVariantList NoticesAgentsModule::agentSessions() const
{
    QVariantList out;
    for (const auto &s : m_sessions) {
        QVariantMap m;
        m["key"] = s.key;
        m["toolId"] = s.toolId;
        m["toolName"] = s.toolName;
        m["sessionId"] = s.sessionId;
        m["project"] = s.project;
        m["state"] = s.state;
        m["title"] = s.title;
        m["detail"] = s.detail;
        m["codeSnippet"] = s.codeSnippet;
        m["pendingRequestId"] = s.pendingRequestId;
        m["questionOptions"] = s.questionOptions;
        m["timeText"] = s.updatedAt.toString(QStringLiteral("HH:mm"));
        out.append(m);
    }
    return out;
}

int NoticesAgentsModule::unreadCount() const
{
    int c = 0;
    for (const auto &n : m_notices) if (n.unread) ++c;
    return c;
}

int NoticesAgentsModule::activeAgentCount() const
{
    int c = 0;
    for (const auto &s : m_sessions)
        if (s.state == "working" || s.state == "approval" || s.state == "question") ++c;
    return c;
}

int NoticesAgentsModule::pendingApprovalCount() const
{
    int c = 0;
    for (const auto &s : m_sessions)
        if (!s.pendingRequestId.isEmpty() && (s.state == "approval" || s.state == "question")) ++c;
    return c;
}

QString NoticesAgentsModule::filter() const { return m_filter; }
void NoticesAgentsModule::setFilter(const QString &f) { if (m_filter != f) { m_filter = f; emit updated(); } }
QString NoticesAgentsModule::listenerStatus() const { return m_listener ? m_listener->statusMessage() : QStringLiteral("Disabled"); }
QString NoticesAgentsModule::mailStatus() const { return m_mailStatus; }
QString NoticesAgentsModule::hookServerName() const { return m_hookServerName; }

void NoticesAgentsModule::markAllRead()
{
    for (auto &n : m_notices) n.unread = false;
    emit updated();
}

void NoticesAgentsModule::markRead(const QString &id)
{
    for (auto &n : m_notices) {
        if (n.id == id) { n.unread = false; emit updated(); return; }
    }
}

void NoticesAgentsModule::removeNotice(const QString &id)
{
    for (int i = 0; i < m_notices.size(); ++i) {
        if (m_notices[i].id == id) { m_notices.removeAt(i); emit updated(); return; }
    }
}

void NoticesAgentsModule::clearNotices()
{
    m_notices.clear();
    emit updated();
}

void NoticesAgentsModule::copyOtp(const QString &code)
{
    if (auto *cb = QApplication::clipboard())
        cb->setText(code);
}

} // namespace Atoll
