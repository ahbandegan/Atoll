#include "MessageListModel.h"

#include "atena/core/AttachmentManager.h"
#include "atena/core/MarkdownParser.h"
#include "atena/core/TextDirectionHelper.h"

namespace atena {

MessageListModel::MessageListModel(QObject *parent)
    : QAbstractListModel(parent) {}

int MessageListModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_items.size());
}

QVariant MessageListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }
    const auto &msg = m_items[index.row()];
    switch (role) {
    case IdRole:
        return msg.id;
    case RoleRole:
        return msg.role;
    case ContentRole:
        return msg.content;
    case ThinkingRole:
        return msg.thinking;
    case ThinkingDurationMsRole:
        return msg.thinkingDurationMs;
    case IsThinkingActiveRole:
        return msg.isThinkingActive;
    case HasThinkingRole:
        return !msg.thinking.isEmpty() || msg.isThinkingActive;
    case IsStreamingRole:
        return msg.isStreaming;
    case AttachmentsRole:
        return msg.attachments;
    case ParsedBlocksRole:
        return msg.parsedBlocks;
    case IsRtlRole:
        return msg.isRtl;
    case ModelRole:
        return msg.model;
    case CreatedAtRole:
        return msg.createdAt;
    case ErrorRole:
        return msg.error;
    case SeqRole:
        return msg.seq;
    default:
        return {};
    }
}

QHash<int, QByteArray> MessageListModel::roleNames() const {
    return {
        {IdRole, "messageId"},
        {RoleRole, "role"},
        {ContentRole, "content"},
        {ThinkingRole, "thinking"},
        {ThinkingDurationMsRole, "thinkingDurationMs"},
        {IsThinkingActiveRole, "isThinkingActive"},
        {HasThinkingRole, "hasThinking"},
        {IsStreamingRole, "isStreaming"},
        {AttachmentsRole, "attachments"},
        {ParsedBlocksRole, "parsedBlocks"},
        {IsRtlRole, "isRtl"},
        {ModelRole, "model"},
        {CreatedAtRole, "createdAt"},
        {ErrorRole, "errorMessage"},
        {SeqRole, "seq"},
    };
}

ChatMessageItem MessageListModel::fromRecord(const MessageRecord &rec, bool streaming) {
    ChatMessageItem item;
    item.id = rec.id;
    item.conversationId = rec.conversationId;
    item.role = rec.role;
    item.content = rec.content;
    item.thinking = rec.thinking;
    item.thinkingDurationMs = rec.thinkingDurationMs;
    item.isThinkingActive = false;
    item.isStreaming = streaming;
    item.attachmentsJson = rec.attachmentsJson;
    item.attachments = AttachmentManager::deserializeToVariantList(rec.attachmentsJson);
    item.parsedBlocks = MarkdownParser::parseBlocks(rec.content);
    item.isRtl = TextDirectionHelper::detectRtl(rec.content);
    item.model = rec.model;
    item.createdAt = rec.createdAt;
    item.seq = rec.seq;
    return item;
}

void MessageListModel::setMessages(const QVector<MessageRecord> &records) {
    beginResetModel();
    m_items.clear();
    m_items.reserve(records.size());
    for (const auto &rec : records) {
        m_items.push_back(fromRecord(rec, false));
    }
    endResetModel();
    emit countChanged();
}

void MessageListModel::clear() {
    if (m_items.isEmpty()) {
        return;
    }
    beginResetModel();
    m_items.clear();
    endResetModel();
    emit countChanged();
}

int MessageListModel::appendMessage(const MessageRecord &record, bool streaming) {
    const int row = static_cast<int>(m_items.size());
    beginInsertRows(QModelIndex(), row, row);
    m_items.push_back(fromRecord(record, streaming));
    endInsertRows();
    emit countChanged();
    return row;
}

void MessageListModel::appendStreamingDelta(const QString &contentDelta,
                                            const QString &thinkingDelta,
                                            qint64 thinkingDurationMs,
                                            bool isThinkingActive) {
    if (m_items.isEmpty()) {
        return;
    }
    const int lastRow = static_cast<int>(m_items.size()) - 1;
    auto &msg = m_items[lastRow];
    QList<int> changedRoles;

    if (!thinkingDelta.isEmpty()) {
        msg.thinking.append(thinkingDelta);
        changedRoles << ThinkingRole << HasThinkingRole;
    }
    if (msg.thinkingDurationMs != thinkingDurationMs) {
        msg.thinkingDurationMs = thinkingDurationMs;
        changedRoles << ThinkingDurationMsRole;
    }
    if (msg.isThinkingActive != isThinkingActive) {
        msg.isThinkingActive = isThinkingActive;
        changedRoles << IsThinkingActiveRole << HasThinkingRole;
    }
    if (!contentDelta.isEmpty()) {
        msg.content.append(contentDelta);
        msg.parsedBlocks = MarkdownParser::parseBlocks(msg.content);
        msg.isRtl = TextDirectionHelper::detectRtl(msg.content);
        changedRoles << ContentRole << ParsedBlocksRole << IsRtlRole;
    }

    if (!changedRoles.isEmpty()) {
        const QModelIndex idx = index(lastRow);
        emit dataChanged(idx, idx, changedRoles);
        emit streamingUpdated();
    }
}

void MessageListModel::updateStreamingThinkingTimer(qint64 thinkingDurationMs, bool isThinkingActive) {
    if (m_items.isEmpty()) {
        return;
    }
    const int lastRow = static_cast<int>(m_items.size()) - 1;
    auto &msg = m_items[lastRow];
    if (!msg.isStreaming) {
        return;
    }
    msg.thinkingDurationMs = thinkingDurationMs;
    msg.isThinkingActive = isThinkingActive;
    const QModelIndex idx = index(lastRow);
    emit dataChanged(idx, idx, {ThinkingDurationMsRole, IsThinkingActiveRole, HasThinkingRole});
}

void MessageListModel::finishStreaming(const QString &errorMessage) {
    if (m_items.isEmpty()) {
        return;
    }
    const int lastRow = static_cast<int>(m_items.size()) - 1;
    auto &msg = m_items[lastRow];
    msg.isStreaming = false;
    msg.isThinkingActive = false;
    msg.error = errorMessage;
    msg.parsedBlocks = MarkdownParser::parseBlocks(msg.content);
    msg.isRtl = TextDirectionHelper::detectRtl(msg.content);

    const QModelIndex idx = index(lastRow);
    emit dataChanged(idx,
                     idx,
                     {IsStreamingRole, IsThinkingActiveRole, ErrorRole, ParsedBlocksRole, IsRtlRole});
}

void MessageListModel::updateUserMessageContent(int row, const QString &newContent) {
    if (row < 0 || row >= m_items.size()) {
        return;
    }
    auto &msg = m_items[row];
    msg.content = newContent;
    msg.parsedBlocks = MarkdownParser::parseBlocks(newContent);
    msg.isRtl = TextDirectionHelper::detectRtl(newContent);
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, {ContentRole, ParsedBlocksRole, IsRtlRole});
}

void MessageListModel::truncateFromRow(int firstRowToRemove) {
    if (firstRowToRemove < 0 || firstRowToRemove >= m_items.size()) {
        return;
    }
    const int lastRow = static_cast<int>(m_items.size()) - 1;
    beginRemoveRows(QModelIndex(), firstRowToRemove, lastRow);
    m_items.remove(firstRowToRemove, m_items.size() - firstRowToRemove);
    endRemoveRows();
    emit countChanged();
}

int MessageListModel::nextSeq() const {
    if (m_items.isEmpty()) {
        return 1;
    }
    return m_items.last().seq + 1;
}

} // namespace atena
