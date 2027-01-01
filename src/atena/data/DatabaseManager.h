#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QVariantMap>
#include <QVector>

namespace atena {

struct ConversationRecord {
    QString id;
    QString title;
    QString model;
    QString systemPrompt;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;
};

struct MessageRecord {
    QString id;
    QString conversationId;
    QString role; // "user" | "assistant"
    QString content;
    QString thinking;
    qint64 thinkingDurationMs = 0;
    QString attachmentsJson = QStringLiteral("[]");
    QString model;
    qint64 createdAt = 0;
    int seq = 0;
};

class DatabaseManager {
public:
    DatabaseManager();
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager &) = delete;
    DatabaseManager &operator=(const DatabaseManager &) = delete;

    // Initializes SQLite DB. If dbPath is empty, uses QStandardPaths::AppDataLocation + "/atena.db".
    bool initialize(const QString &dbPath = QString());
    bool isOpen() const;
    QString databasePath() const { return m_dbPath; }

    // Conversations
    QVector<ConversationRecord> loadConversations(const QString &searchFilter = QString()) const;
    bool createConversation(const ConversationRecord &record);
    bool updateConversationTitle(const QString &conversationId, const QString &title);
    bool updateConversationModel(const QString &conversationId, const QString &model);
    bool touchConversation(const QString &conversationId, qint64 updatedAtMs);
    bool deleteConversation(const QString &conversationId);

    // Messages
    QVector<MessageRecord> loadMessages(const QString &conversationId) const;
    bool insertMessage(const MessageRecord &record);
    bool updateMessage(const QString &messageId,
                       const QString &content,
                       const QString &thinking,
                       qint64 thinkingDurationMs);
    bool updateUserMessageContent(const QString &messageId, const QString &content);
    bool deleteMessage(const QString &messageId);
    bool deleteMessagesFromSeq(const QString &conversationId, int minSeqInclusive);

    // Settings
    QString getSetting(const QString &key, const QString &defaultValue = QString()) const;
    bool setSetting(const QString &key, const QString &value);
    QVariantMap loadAllSettings() const;

private:
    bool createSchema();

    QString m_connectionName;
    QString m_dbPath;
};

} // namespace atena
