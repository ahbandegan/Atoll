#include "OllamaClient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QUrl>

namespace atena {

OllamaClient::OllamaClient(QObject *parent)
    : QObject(parent) {}

OllamaClient::~OllamaClient() {
    abortChat();
}

void OllamaClient::setBaseUrl(const QString &url) {
    QString normalized = url.trimmed();
    if (normalized.isEmpty()) {
        normalized = QStringLiteral("http://127.0.0.1:11434");
    }
    if (!normalized.startsWith(QStringLiteral("http://")) &&
        !normalized.startsWith(QStringLiteral("https://"))) {
        normalized.prepend(QStringLiteral("http://"));
    }
    while (normalized.endsWith(QLatin1Char('/'))) {
        normalized.chop(1);
    }
    m_baseUrl = normalized;
}

QUrl OllamaClient::buildEndpointUrl(const QString &path) const {
    return QUrl(m_baseUrl + path);
}

QString OllamaClient::formatModelSize(qint64 bytes) {
    if (bytes <= 0) {
        return QString();
    }
    constexpr double kGb = 1024.0 * 1024.0 * 1024.0;
    constexpr double kMb = 1024.0 * 1024.0;
    if (bytes >= static_cast<qint64>(kGb)) {
        return QStringLiteral("%1 GB").arg(QString::number(static_cast<double>(bytes) / kGb, 'f', 1));
    }
    return QStringLiteral("%1 MB").arg(QString::number(static_cast<double>(bytes) / kMb, 'f', 0));
}

void OllamaClient::fetchModels() {
    QNetworkRequest req(buildEndpointUrl(QStringLiteral("/api/tags")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(6000);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit connectionStatusChanged(false, reply->errorString());
            return;
        }

        const QByteArray payload = reply->readAll();
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(payload, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            emit connectionStatusChanged(false, QStringLiteral("Invalid response from Ollama server."));
            return;
        }

        QVariantList models;
        const QJsonArray arr = doc.object().value(QStringLiteral("models")).toArray();
        models.reserve(arr.size());
        for (const QJsonValue &val : arr) {
            const QJsonObject obj = val.toObject();
            const QJsonObject details = obj.value(QStringLiteral("details")).toObject();
            const qint64 sizeBytes = obj.value(QStringLiteral("size")).toInteger(0);

            QVariantMap m;
            m.insert(QStringLiteral("name"), obj.value(QStringLiteral("name")).toString());
            m.insert(QStringLiteral("size"), sizeBytes);
            m.insert(QStringLiteral("sizeFormatted"), formatModelSize(sizeBytes));
            m.insert(QStringLiteral("modifiedAt"), obj.value(QStringLiteral("modified_at")).toString());
            m.insert(QStringLiteral("family"), details.value(QStringLiteral("family")).toString());
            m.insert(QStringLiteral("parameterSize"), details.value(QStringLiteral("parameter_size")).toString());
            m.insert(QStringLiteral("quantization"),
                     details.value(QStringLiteral("quantization_level")).toString());
            models.append(m);
        }

        emit connectionStatusChanged(true, QString());
        emit modelsFetched(models);
    });
}

void OllamaClient::fetchModelInfo(const QString &modelName) {
    if (modelName.trimmed().isEmpty()) {
        return;
    }

    QNetworkRequest req(buildEndpointUrl(QStringLiteral("/api/show")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(6000);

    QJsonObject body;
    body.insert(QStringLiteral("name"), modelName);

    QNetworkReply *reply = m_nam.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, modelName]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) {
            return;
        }
        const QJsonObject obj = doc.object();
        const QJsonObject details = obj.value(QStringLiteral("details")).toObject();
        const QJsonArray capabilitiesArr = obj.value(QStringLiteral("capabilities")).toArray();

        QStringList capabilities;
        for (const QJsonValue &cap : capabilitiesArr) {
            capabilities.append(cap.toString());
        }

        QVariantMap info;
        info.insert(QStringLiteral("name"), modelName);
        info.insert(QStringLiteral("family"), details.value(QStringLiteral("family")).toString());
        info.insert(QStringLiteral("parameterSize"), details.value(QStringLiteral("parameter_size")).toString());
        info.insert(QStringLiteral("quantization"),
                    details.value(QStringLiteral("quantization_level")).toString());
        info.insert(QStringLiteral("format"), details.value(QStringLiteral("format")).toString());
        info.insert(QStringLiteral("capabilities"), capabilities);
        info.insert(QStringLiteral("supportsVision"), capabilities.contains(QStringLiteral("vision")));
        info.insert(QStringLiteral("supportsThinking"), capabilities.contains(QStringLiteral("thinking")));

        emit modelInfoFetched(modelName, info);
    });
}

void OllamaClient::sendChat(const QVector<ChatMessagePayload> &messages, const ChatRequestOptions &options) {
    abortChat();
    startChatRequest(messages, options, options.think.has_value());
}

void OllamaClient::startChatRequest(const QVector<ChatMessagePayload> &messages,
                                    const ChatRequestOptions &options,
                                    bool allowThinkFallback) {
    m_parser.reset();
    m_chatAborted = false;
    m_emittedAnyDelta = false;
    m_lastStats.clear();
    m_pendingMessages = messages;
    m_pendingOptions = options;
    m_allowThinkFallback = allowThinkFallback;

    QJsonArray msgArray;
    if (!options.systemPrompt.trimmed().isEmpty()) {
        QJsonObject sysObj;
        sysObj.insert(QStringLiteral("role"), QStringLiteral("system"));
        sysObj.insert(QStringLiteral("content"), options.systemPrompt);
        msgArray.append(sysObj);
    }

    for (const auto &msg : messages) {
        QJsonObject msgObj;
        msgObj.insert(QStringLiteral("role"), msg.role);
        msgObj.insert(QStringLiteral("content"), msg.content);
        if (!msg.images.isEmpty()) {
            QJsonArray imgArr;
            for (const QString &b64 : msg.images) {
                imgArr.append(b64);
            }
            msgObj.insert(QStringLiteral("images"), imgArr);
        }
        msgArray.append(msgObj);
    }

    QJsonObject optObj;
    optObj.insert(QStringLiteral("temperature"), options.temperature);
    optObj.insert(QStringLiteral("top_p"), options.topP);
    if (options.numCtx > 0) {
        optObj.insert(QStringLiteral("num_ctx"), options.numCtx);
    }

    QJsonObject payload;
    payload.insert(QStringLiteral("model"), options.model);
    payload.insert(QStringLiteral("messages"), msgArray);
    payload.insert(QStringLiteral("stream"), true);
    payload.insert(QStringLiteral("options"), optObj);
    if (!options.keepAlive.trimmed().isEmpty()) {
        payload.insert(QStringLiteral("keep_alive"), options.keepAlive.trimmed());
    }
    if (options.think.has_value()) {
        payload.insert(QStringLiteral("think"), *options.think);
    }

    QNetworkRequest req(buildEndpointUrl(QStringLiteral("/api/chat")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    QNetworkReply *reply = m_nam.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    m_activeChatReply = reply;

    connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
        if (reply != m_activeChatReply || m_chatAborted) {
            return;
        }
        const QByteArray chunk = reply->readAll();
        const auto events = m_parser.feed(chunk);
        for (const auto &ev : events) {
            if (!ev.error.isEmpty()) {
                // Handled in finished if HTTP error, or captured directly
                m_lastStats.insert(QStringLiteral("streamError"), ev.error);
            }
            if (!ev.contentDelta.isEmpty() || !ev.thinkingDelta.isEmpty()) {
                m_emittedAnyDelta = true;
                emit tokenReceived(ev.contentDelta, ev.thinkingDelta);
            }
            if (ev.done) {
                if (ev.evalCount > 0) {
                    m_lastStats.insert(QStringLiteral("evalCount"), ev.evalCount);
                }
                if (ev.evalDurationNs > 0) {
                    m_lastStats.insert(QStringLiteral("evalDurationNs"), ev.evalDurationNs);
                }
                if (ev.promptEvalCount > 0) {
                    m_lastStats.insert(QStringLiteral("promptEvalCount"), ev.promptEvalCount);
                }
            }
        }
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        const bool isCurrent = (reply == m_activeChatReply);
        if (isCurrent) {
            m_activeChatReply = nullptr;
        }

        const QByteArray trailing = reply->readAll();
        const QNetworkReply::NetworkError netErr = reply->error();
        const QString netErrStr = reply->errorString();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        reply->deleteLater();

        if (!isCurrent) {
            return;
        }

        if (m_chatAborted) {
            emit chatFinished(true, QString(), m_lastStats);
            return;
        }

        // Process any remaining buffered bytes
        if (!trailing.isEmpty()) {
            const auto events = m_parser.feed(trailing);
            for (const auto &ev : events) {
                if (!ev.error.isEmpty()) {
                    m_lastStats.insert(QStringLiteral("streamError"), ev.error);
                }
                if (!ev.contentDelta.isEmpty() || !ev.thinkingDelta.isEmpty()) {
                    m_emittedAnyDelta = true;
                    emit tokenReceived(ev.contentDelta, ev.thinkingDelta);
                }
            }
        }
        for (const auto &ev : m_parser.flush()) {
            if (!ev.error.isEmpty()) {
                m_lastStats.insert(QStringLiteral("streamError"), ev.error);
            }
            if (!ev.contentDelta.isEmpty() || !ev.thinkingDelta.isEmpty()) {
                m_emittedAnyDelta = true;
                emit tokenReceived(ev.contentDelta, ev.thinkingDelta);
            }
        }

        QString errorMessage = m_lastStats.value(QStringLiteral("streamError")).toString();
        if (errorMessage.isEmpty() && netErr != QNetworkReply::NoError &&
            netErr != QNetworkReply::OperationCanceledError) {
            // Try extracting Ollama's JSON {"error": "..."} from trailing body
            const QJsonDocument errDoc = QJsonDocument::fromJson(trailing);
            if (errDoc.isObject() && errDoc.object().contains(QStringLiteral("error"))) {
                errorMessage = errDoc.object().value(QStringLiteral("error")).toString();
            } else {
                errorMessage = netErrStr;
            }
        }

        // If Ollama returned 400 because this specific model does not support the `think` option,
        // automatically retry once without `think` so non-reasoning models work seamlessly.
        if (!m_emittedAnyDelta && m_allowThinkFallback && httpStatus == 400 &&
            errorMessage.contains(QStringLiteral("think"), Qt::CaseInsensitive)) {
            ChatRequestOptions retryOpts = m_pendingOptions;
            retryOpts.think.reset();
            startChatRequest(m_pendingMessages, retryOpts, false);
            return;
        }

        emit chatFinished(false, errorMessage, m_lastStats);
    });
}

void OllamaClient::abortChat() {
    if (!m_activeChatReply.isNull()) {
        m_chatAborted = true;
        m_activeChatReply->abort();
    }
}

} // namespace atena
