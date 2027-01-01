#include "DatabaseManager.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>
#include <QDebug>

namespace atena {

namespace {
inline QString nonNull(const QString &s) {
    return s.isNull() ? QStringLiteral("") : s;
}
} // namespace

DatabaseManager::DatabaseManager()
    : m_connectionName(QStringLiteral("atena_db_") + QUuid::createUuid().toString(QUuid::WithoutBraces)) {}

DatabaseManager::~DatabaseManager() {
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool DatabaseManager::initialize(const QString &dbPath) {
    if (dbPath.isEmpty()) {
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir dir(dataDir);
        if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
            qWarning() << "Failed to create Atena data directory:" << dataDir;
            return false;
        }
        m_dbPath = dir.filePath(QStringLiteral("atena.db"));
    } else {
        m_dbPath = dbPath;
        if (m_dbPath != QLatin1StringView(":memory:")) {
            const QFileInfo fi(m_dbPath);
            QDir dir = fi.dir();
            if (!dir.exists()) {
                dir.mkpath(QStringLiteral("."));
            }
        }
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_dbPath);
    if (!db.open()) {
        qWarning() << "Failed to open SQLite DB:" << db.lastError().text();
        return false;
    }

    QSqlQuery pragma(db);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
    if (m_dbPath != QLatin1StringView(":memory:")) {
        pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL;"));
    }

    return createSchema();
}

bool DatabaseManager::isOpen() const {
    return QSqlDatabase::contains(m_connectionName) &&
           QSqlDatabase::database(m_connectionName, false).isOpen();
}

bool DatabaseManager::createSchema() {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);

    const QStringList statements = {
        QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS conversations (
                id TEXT PRIMARY KEY,
                title TEXT NOT NULL,
                model TEXT NOT NULL DEFAULT '',
                system_prompt TEXT NOT NULL DEFAULT '',
                created_at INTEGER NOT NULL,
                updated_at INTEGER NOT NULL
            );
        )"),
        QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS messages (
                id TEXT PRIMARY KEY,
                conversation_id TEXT NOT NULL,
                role TEXT NOT NULL,
                content TEXT NOT NULL DEFAULT '',
                thinking TEXT NOT NULL DEFAULT '',
                thinking_duration_ms INTEGER NOT NULL DEFAULT 0,
                attachments_json TEXT NOT NULL DEFAULT '[]',
                model TEXT NOT NULL DEFAULT '',
                created_at INTEGER NOT NULL,
                seq INTEGER NOT NULL,
                FOREIGN KEY (conversation_id) REFERENCES conversations(id) ON DELETE CASCADE
            );
        )"),
        QStringLiteral(R"(
            CREATE INDEX IF NOT EXISTS idx_messages_conv_seq
            ON messages (conversation_id, seq);
        )"),
        QStringLiteral(R"(
            CREATE INDEX IF NOT EXISTS idx_conversations_updated
            ON conversations (updated_at DESC);
        )"),
        QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS settings (
                key TEXT PRIMARY KEY,
                value TEXT NOT NULL
            );
        )")};

    for (const QString &stmt : statements) {
        if (!q.exec(stmt)) {
            qWarning() << "SQLite schema error:" << q.lastError().text();
            return false;
        }
    }
    return true;
}

QVector<ConversationRecord> DatabaseManager::loadConversations(const QString &searchFilter) const {
    QVector<ConversationRecord> result;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);

    const QString trimmed = searchFilter.trimmed();
    if (trimmed.isEmpty()) {
        q.prepare(QStringLiteral(
            "SELECT id, title, model, system_prompt, created_at, updated_at "
            "FROM conversations ORDER BY updated_at DESC"));
    } else {
        q.prepare(QStringLiteral(
            "SELECT DISTINCT c.id, c.title, c.model, c.system_prompt, c.created_at, c.updated_at "
            "FROM conversations c "
            "LEFT JOIN messages m ON m.conversation_id = c.id "
            "WHERE c.title LIKE :pat OR m.content LIKE :pat "
            "ORDER BY c.updated_at DESC"));
        q.bindValue(QStringLiteral(":pat"), QStringLiteral("%") + trimmed + QStringLiteral("%"));
    }

    if (!q.exec()) {
        qWarning() << "loadConversations failed:" << q.lastError().text();
        return result;
    }

    while (q.next()) {
        ConversationRecord rec;
        rec.id = q.value(0).toString();
        rec.title = q.value(1).toString();
        rec.model = q.value(2).toString();
        rec.systemPrompt = q.value(3).toString();
        rec.createdAt = q.value(4).toLongLong();
        rec.updatedAt = q.value(5).toLongLong();
        result.push_back(std::move(rec));
    }
    return result;
}

bool DatabaseManager::createConversation(const ConversationRecord &record) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO conversations (id, title, model, system_prompt, created_at, updated_at) "
        "VALUES (:id, :title, :model, :sys, :created, :updated)"));
    q.bindValue(QStringLiteral(":id"), nonNull(record.id));
    q.bindValue(QStringLiteral(":title"), nonNull(record.title));
    q.bindValue(QStringLiteral(":model"), nonNull(record.model));
    q.bindValue(QStringLiteral(":sys"), nonNull(record.systemPrompt));
    q.bindValue(QStringLiteral(":created"), record.createdAt);
    q.bindValue(QStringLiteral(":updated"), record.updatedAt);
    if (!q.exec()) {
        qWarning() << "createConversation failed:" << q.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::updateConversationTitle(const QString &conversationId, const QString &title) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE conversations SET title = :title WHERE id = :id"));
    q.bindValue(QStringLiteral(":title"), nonNull(title));
    q.bindValue(QStringLiteral(":id"), nonNull(conversationId));
    return q.exec();
}

bool DatabaseManager::updateConversationModel(const QString &conversationId, const QString &model) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE conversations SET model = :model WHERE id = :id"));
    q.bindValue(QStringLiteral(":model"), nonNull(model));
    q.bindValue(QStringLiteral(":id"), nonNull(conversationId));
    return q.exec();
}

bool DatabaseManager::touchConversation(const QString &conversationId, qint64 updatedAtMs) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE conversations SET updated_at = :ts WHERE id = :id"));
    q.bindValue(QStringLiteral(":ts"), updatedAtMs);
    q.bindValue(QStringLiteral(":id"), conversationId);
    return q.exec();
}

bool DatabaseManager::deleteConversation(const QString &conversationId) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM conversations WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), conversationId);
    return q.exec();
}

QVector<MessageRecord> DatabaseManager::loadMessages(const QString &conversationId) const {
    QVector<MessageRecord> result;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT id, conversation_id, role, content, thinking, thinking_duration_ms, "
        "attachments_json, model, created_at, seq "
        "FROM messages WHERE conversation_id = :cid ORDER BY seq ASC"));
    q.bindValue(QStringLiteral(":cid"), conversationId);

    if (!q.exec()) {
        qWarning() << "loadMessages failed:" << q.lastError().text();
        return result;
    }

    while (q.next()) {
        MessageRecord rec;
        rec.id = q.value(0).toString();
        rec.conversationId = q.value(1).toString();
        rec.role = q.value(2).toString();
        rec.content = q.value(3).toString();
        rec.thinking = q.value(4).toString();
        rec.thinkingDurationMs = q.value(5).toLongLong();
        rec.attachmentsJson = q.value(6).toString();
        rec.model = q.value(7).toString();
        rec.createdAt = q.value(8).toLongLong();
        rec.seq = q.value(9).toInt();
        result.push_back(std::move(rec));
    }
    return result;
}

bool DatabaseManager::insertMessage(const MessageRecord &record) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO messages "
        "(id, conversation_id, role, content, thinking, thinking_duration_ms, "
        "attachments_json, model, created_at, seq) "
        "VALUES (:id, :cid, :role, :content, :thinking, :tdur, :att, :model, :created, :seq)"));
    q.bindValue(QStringLiteral(":id"), nonNull(record.id));
    q.bindValue(QStringLiteral(":cid"), nonNull(record.conversationId));
    q.bindValue(QStringLiteral(":role"), nonNull(record.role));
    q.bindValue(QStringLiteral(":content"), nonNull(record.content));
    q.bindValue(QStringLiteral(":thinking"), nonNull(record.thinking));
    q.bindValue(QStringLiteral(":tdur"), record.thinkingDurationMs);
    q.bindValue(QStringLiteral(":att"), nonNull(record.attachmentsJson));
    q.bindValue(QStringLiteral(":model"), nonNull(record.model));
    q.bindValue(QStringLiteral(":created"), record.createdAt);
    q.bindValue(QStringLiteral(":seq"), record.seq);
    if (!q.exec()) {
        qWarning() << "insertMessage failed:" << q.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::updateMessage(const QString &messageId,
                                    const QString &content,
                                    const QString &thinking,
                                    qint64 thinkingDurationMs) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "UPDATE messages SET content = :content, thinking = :thinking, "
        "thinking_duration_ms = :tdur WHERE id = :id"));
    q.bindValue(QStringLiteral(":content"), nonNull(content));
    q.bindValue(QStringLiteral(":thinking"), nonNull(thinking));
    q.bindValue(QStringLiteral(":tdur"), thinkingDurationMs);
    q.bindValue(QStringLiteral(":id"), nonNull(messageId));
    return q.exec();
}

bool DatabaseManager::updateUserMessageContent(const QString &messageId, const QString &content) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE messages SET content = :content WHERE id = :id"));
    q.bindValue(QStringLiteral(":content"), nonNull(content));
    q.bindValue(QStringLiteral(":id"), nonNull(messageId));
    return q.exec();
}

bool DatabaseManager::deleteMessage(const QString &messageId) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM messages WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), messageId);
    return q.exec();
}

bool DatabaseManager::deleteMessagesFromSeq(const QString &conversationId, int minSeqInclusive) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "DELETE FROM messages WHERE conversation_id = :cid AND seq >= :seq"));
    q.bindValue(QStringLiteral(":cid"), conversationId);
    q.bindValue(QStringLiteral(":seq"), minSeqInclusive);
    return q.exec();
}

QString DatabaseManager::getSetting(const QString &key, const QString &defaultValue) const {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key = :key"));
    q.bindValue(QStringLiteral(":key"), key);
    if (q.exec() && q.next()) {
        return q.value(0).toString();
    }
    return defaultValue;
}

bool DatabaseManager::setSetting(const QString &key, const QString &value) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO settings (key, value) VALUES (:key, :value) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    q.bindValue(QStringLiteral(":key"), nonNull(key));
    q.bindValue(QStringLiteral(":value"), nonNull(value));
    return q.exec();
}

QVariantMap DatabaseManager::loadAllSettings() const {
    QVariantMap map;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT key, value FROM settings"))) {
        while (q.next()) {
            map.insert(q.value(0).toString(), q.value(1).toString());
        }
    }
    return map;
}

} // namespace atena
