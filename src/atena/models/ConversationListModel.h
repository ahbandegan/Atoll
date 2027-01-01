#pragma once

#include "atena/data/DatabaseManager.h"

#include <QAbstractListModel>
#include <QString>
#include <QVector>

namespace atena {

class ConversationListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        ModelRole,
        SystemPromptRole,
        CreatedAtRole,
        UpdatedAtRole,
        RelativeTimeRole,
        IsRtlRole
    };

    explicit ConversationListModel(DatabaseManager *db, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);

    void reload();
    void prependConversation(const ConversationRecord &record);
    void updateTitle(const QString &conversationId, const QString &newTitle);
    void updateModel(const QString &conversationId, const QString &newModel);
    void bumpToTop(const QString &conversationId, qint64 updatedAtMs);
    void removeConversation(const QString &conversationId);

    std::optional<ConversationRecord> findById(const QString &conversationId) const;
    Q_INVOKABLE QString titleForId(const QString &conversationId) const;

signals:
    void searchQueryChanged();
    void countChanged();

private:
    static QString formatRelativeTime(qint64 epochMs);

    DatabaseManager *m_db = nullptr;
    QVector<ConversationRecord> m_items;
    QString m_searchQuery;
};

} // namespace atena
