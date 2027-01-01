#pragma once

#include "StreamParser.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <optional>

namespace atena {

struct ChatMessagePayload {
    QString role;
    QString content;
    QStringList images; // Base64 encoded images
};

struct ChatRequestOptions {
    QString model;
    QString systemPrompt;
    double temperature = 0.7;
    double topP = 0.9;
    int numCtx = 8192;
    QString keepAlive = QStringLiteral("5m");
    std::optional<bool> think;
};

class OllamaClient : public QObject {
    Q_OBJECT

public:
    explicit OllamaClient(QObject *parent = nullptr);
    ~OllamaClient() override;

    QString baseUrl() const { return m_baseUrl; }
    void setBaseUrl(const QString &url);

    bool isStreaming() const { return !m_activeChatReply.isNull(); }

    void fetchModels();
    void fetchModelInfo(const QString &modelName);
    void sendChat(const QVector<ChatMessagePayload> &messages, const ChatRequestOptions &options);
    void abortChat();

    static QString formatModelSize(qint64 bytes);

signals:
    void modelsFetched(const QVariantList &models);
    void connectionStatusChanged(bool online, const QString &errorMessage);
    void modelInfoFetched(const QString &modelName, const QVariantMap &info);

    void tokenReceived(const QString &contentDelta, const QString &thinkingDelta);
    void chatFinished(bool aborted, const QString &errorMessage, const QVariantMap &stats);

private:
    void startChatRequest(const QVector<ChatMessagePayload> &messages,
                          const ChatRequestOptions &options,
                          bool allowThinkFallback);
    QUrl buildEndpointUrl(const QString &path) const;

    QNetworkAccessManager m_nam;
    QString m_baseUrl = QStringLiteral("http://127.0.0.1:11434");

    QPointer<QNetworkReply> m_activeChatReply;
    StreamParser m_parser;
    bool m_chatAborted = false;
    bool m_emittedAnyDelta = false;
    QVariantMap m_lastStats;

    // Saved for automatic one-time retry if model doesn't support `think` parameter
    QVector<ChatMessagePayload> m_pendingMessages;
    ChatRequestOptions m_pendingOptions;
    bool m_allowThinkFallback = false;
};

} // namespace atena
