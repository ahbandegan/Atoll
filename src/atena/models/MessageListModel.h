#pragma once

#include "atena/data/DatabaseManager.h"

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QVector>

namespace atena {

struct ChatMessageItem {
    QString id;
    QString conversationId;
    QString role; // "user" | "assistant"
    QString content;
    QString thinking;
    qint64 thinkingDurationMs = 0;
    bool isThinkingActive = false;
    bool isStreaming = false;
    QString attachmentsJson = QStringLiteral("[]");
    QVariantList attachments;
    QVariantList parsedBlocks;
    bool isRtl = false;
    QString model;
    qint64 createdAt = 0;
    int seq = 0;
    QString error;
};

class MessageListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        RoleRole,
        ContentRole,
        ThinkingRole,
        ThinkingDurationMsRole,
        IsThinkingActiveRole,
        HasThinkingRole,
        IsStreamingRole,
        AttachmentsRole,
        ParsedBlocksRole,
        IsRtlRole,
        ModelRole,
        CreatedAtRole,
        ErrorRole,
        SeqRole
    };

    explicit MessageListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setMessages(const QVector<MessageRecord> &records);
    void clear();

    int appendMessage(const MessageRecord &record, bool streaming = false);

    // Live streaming updates without resetting the ListView!
    void appendStreamingDelta(const QString &contentDelta,
                              const QString &thinkingDelta,
                              qint64 thinkingDurationMs,
                              bool isThinkingActive);
    void updateStreamingThinkingTimer(qint64 thinkingDurationMs, bool isThinkingActive);
    void finishStreaming(const QString &errorMessage = QString());

    void updateUserMessageContent(int row, const QString &newContent);
    void truncateFromRow(int firstRowToRemove);

    const QVector<ChatMessageItem> &items() const { return m_items; }
    int nextSeq() const;

signals:
    void countChanged();
    void streamingUpdated();

private:
    static ChatMessageItem fromRecord(const MessageRecord &rec, bool streaming);

    QVector<ChatMessageItem> m_items;
};

} // namespace atena
