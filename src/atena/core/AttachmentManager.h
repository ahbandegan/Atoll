#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVector>

namespace atena {

struct AttachmentItem {
    QString id;
    QString fileName;
    QString filePath;
    QString mimeType;
    QString kind; // "image" or "text"
    qint64 fileSize = 0;
    QString base64Data;
    QString textContent;
    QString language;
    QString previewUrl;

    QVariantMap toVariantMap() const;
    static AttachmentItem fromVariantMap(const QVariantMap &map);
};

class AttachmentManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList pendingAttachments READ pendingAttachmentsVariant NOTIFY pendingAttachmentsChanged)
    Q_PROPERTY(int count READ count NOTIFY pendingAttachmentsChanged)

public:
    explicit AttachmentManager(QObject *parent = nullptr);

    Q_INVOKABLE void addFiles(const QList<QUrl> &urls);
    Q_INVOKABLE bool addFilePath(const QString &localPath);
    Q_INVOKABLE void removeAttachment(const QString &id);
    Q_INVOKABLE void clear();

    QVariantList pendingAttachmentsVariant() const;
    const QVector<AttachmentItem> &items() const { return m_items; }
    int count() const { return static_cast<int>(m_items.size()); }

    // Builds prompt content combining user message text with structured text/code file blocks.
    static QString composePromptWithAttachments(const QString &userText,
                                                const QVector<AttachmentItem> &attachments);

    // Extracts Base64 image payloads for Ollama's `images` array.
    static QStringList extractImageBase64List(const QVector<AttachmentItem> &attachments);

    // Serialization for SQLite storage.
    static QString serializeToJson(const QVector<AttachmentItem> &attachments);
    static QVector<AttachmentItem> deserializeFromJson(const QString &jsonStr);
    static QVariantList deserializeToVariantList(const QString &jsonStr);
    static QString formatFileSize(qint64 bytes);

signals:
    void pendingAttachmentsChanged();
    void attachmentError(const QString &message);

private:
    static bool isImageExtension(const QString &ext);
    static QString mimeTypeForImageExt(const QString &ext);
    static QString languageForFileName(const QString &fileName, const QString &ext);
    static bool isKnownTextFile(const QString &fileName, const QString &ext);

    QVector<AttachmentItem> m_items;
};

} // namespace atena
