#pragma once

#include <QDateTime>
#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

namespace Atoll {

class AppController;
class SettingsManager;

struct ClipboardItem {
    QString id;
    QString kind;        // text | link | code | color | image
    QString text;
    QString imagePath;
    int pixelWidth = 0;
    int pixelHeight = 0;
    QString sourceApp;
    QString category;    // Auto-categorized or user category
    bool favorite = false;
    QDateTime copiedAt;
};

struct ShelfFileItem {
    QString id;
    QString filePath;
    QString fileName;
    qint64 sizeBytes = 0;
    QString category;
    QDateTime addedAt;
    bool exists = true;
};

class ClipboardShelfModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList clips READ clips NOTIFY updated)
    Q_PROPERTY(QVariantList files READ files NOTIFY updated)
    Q_PROPERTY(int fileCount READ fileCount NOTIFY updated)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY updated)
    Q_PROPERTY(QString clipFilter READ clipFilter WRITE setClipFilter NOTIFY updated) // all | favorites | link | code | color | image
    Q_PROPERTY(QString fileFilter READ fileFilter WRITE setFileFilter NOTIFY updated) // all | images | docs | archives | code

public:
    explicit ClipboardShelfModule(SettingsManager *settings,
                                  AppController *controller,
                                  QObject *parent = nullptr);
    ~ClipboardShelfModule() override;

    QVariantList clips() const;
    QVariantList files() const;
    int fileCount() const;
    QString searchQuery() const;
    void setSearchQuery(const QString &q);
    QString clipFilter() const;
    void setClipFilter(const QString &f);
    QString fileFilter() const;
    void setFileFilter(const QString &f);

    Q_INVOKABLE void copyClip(const QString &id);
    Q_INVOKABLE void toggleFavorite(const QString &id);
    Q_INVOKABLE void removeClip(const QString &id);
    Q_INVOKABLE void addPhrase(const QString &text);
    Q_INVOKABLE void clearNonFavorites();

    Q_INVOKABLE void addDroppedUrls(const QList<QUrl> &urls);
    Q_INVOKABLE void addFilePath(const QString &path);
    Q_INVOKABLE void copyFileToClipboard(const QString &id);
    Q_INVOKABLE void openFile(const QString &id);
    Q_INVOKABLE void showInFolder(const QString &id);
    Q_INVOKABLE void removeFile(const QString &id);
    Q_INVOKABLE void clearFiles();
    Q_INVOKABLE void startDragFile(const QString &id);
    Q_INVOKABLE void startDragAllFiles();

signals:
    void updated();

private:
    void onClipboardChanged();
    void loadFromDisk();
    void saveToDisk() const;
    void pruneByRetention();
    static QString detectClipKind(const QString &text);
    static QString classifyClipCategory(const QString &kind, const QString &text);
    static QString classifyFileCategory(const QString &fileName);
    static QString formatFileSize(qint64 bytes);

    SettingsManager *m_settings = nullptr;
    AppController *m_controller = nullptr;

    QVector<ClipboardItem> m_clips;
    QVector<ShelfFileItem> m_files;
    QString m_searchQuery;
    QString m_clipFilter = QStringLiteral("all");
    QString m_fileFilter = QStringLiteral("all");
    bool m_ignoreNextClipboard = false;
    QString m_shelfJsonPath;
    QString m_imageDir;
};

} // namespace Atoll
