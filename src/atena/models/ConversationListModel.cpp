#include "ConversationListModel.h"

#include "atena/core/TextDirectionHelper.h"

#include <QDateTime>

namespace atena {

ConversationListModel::ConversationListModel(DatabaseManager *db, QObject *parent)
    : QAbstractListModel(parent), m_db(db) {}

int ConversationListModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_items.size());
}

QVariant ConversationListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }
    const auto &rec = m_items[index.row()];
    switch (role) {
    case IdRole:
        return rec.id;
    case TitleRole:
        return rec.title;
    case ModelRole:
        return rec.model;
    case SystemPromptRole:
        return rec.systemPrompt;
    case CreatedAtRole:
        return rec.createdAt;
    case UpdatedAtRole:
        return rec.updatedAt;
    case RelativeTimeRole:
        return formatRelativeTime(rec.updatedAt);
    case IsRtlRole:
        return TextDirectionHelper::detectRtl(rec.title);
    default:
        return {};
    }
}

QHash<int, QByteArray> ConversationListModel::roleNames() const {
    return {
        {IdRole, "conversationId"},
        {TitleRole, "title"},
        {ModelRole, "model"},
        {SystemPromptRole, "systemPrompt"},
        {CreatedAtRole, "createdAt"},
        {UpdatedAtRole, "updatedAt"},
        {RelativeTimeRole, "relativeTime"},
        {IsRtlRole, "isRtl"},
    };
}

void ConversationListModel::setSearchQuery(const QString &query) {
    if (m_searchQuery == query) {
        return;
    }
    m_searchQuery = query;
    emit searchQueryChanged();
    reload();
}

void ConversationListModel::reload() {
    if (!m_db || !m_db->isOpen()) {
        return;
    }
    beginResetModel();
    m_items = m_db->loadConversations(m_searchQuery);
    endResetModel();
    emit countChanged();
}

void ConversationListModel::prependConversation(const ConversationRecord &record) {
    if (!m_searchQuery.trimmed().isEmpty()) {
        reload();
        return;
    }
    beginInsertRows(QModelIndex(), 0, 0);
    m_items.prepend(record);
    endInsertRows();
    emit countChanged();
}

void ConversationListModel::updateTitle(const QString &conversationId, const QString &newTitle) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == conversationId) {
            m_items[i].title = newTitle;
            const QModelIndex idx = index(i);
            emit dataChanged(idx, idx, {TitleRole, IsRtlRole});
            return;
        }
    }
}

void ConversationListModel::updateModel(const QString &conversationId, const QString &newModel) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == conversationId) {
            m_items[i].model = newModel;
            const QModelIndex idx = index(i);
            emit dataChanged(idx, idx, {ModelRole});
            return;
        }
    }
}

void ConversationListModel::bumpToTop(const QString &conversationId, qint64 updatedAtMs) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == conversationId) {
            m_items[i].updatedAt = updatedAtMs;
            if (i > 0) {
                beginMoveRows(QModelIndex(), i, i, QModelIndex(), 0);
                m_items.move(i, 0);
                endMoveRows();
            }
            const QModelIndex idx = index(0);
            emit dataChanged(idx, idx, {UpdatedAtRole, RelativeTimeRole});
            return;
        }
    }
}

void ConversationListModel::removeConversation(const QString &conversationId) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == conversationId) {
            beginRemoveRows(QModelIndex(), i, i);
            m_items.removeAt(i);
            endRemoveRows();
            emit countChanged();
            return;
        }
    }
}

std::optional<ConversationRecord> ConversationListModel::findById(const QString &conversationId) const {
    for (const auto &rec : m_items) {
        if (rec.id == conversationId) {
            return rec;
        }
    }
    return std::nullopt;
}

QString ConversationListModel::titleForId(const QString &conversationId) const {
    for (const auto &rec : m_items) {
        if (rec.id == conversationId) {
            return rec.title;
        }
    }
    return QString();
}

QString ConversationListModel::formatRelativeTime(qint64 epochMs) {
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const qint64 diffSec = std::max<qint64>(0, (nowMs - epochMs) / 1000);
    if (diffSec < 60) {
        return QStringLiteral("Just now");
    }
    if (diffSec < 3600) {
        return QStringLiteral("%1m ago").arg(diffSec / 60);
    }
    if (diffSec < 86400) {
        return QStringLiteral("%1h ago").arg(diffSec / 3600);
    }
    if (diffSec < 7 * 86400) {
        return QStringLiteral("%1d ago").arg(diffSec / 86400);
    }
    return QDateTime::fromMSecsSinceEpoch(epochMs).toString(QStringLiteral("MMM d"));
}

} // namespace atena
