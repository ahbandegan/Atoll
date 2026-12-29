#include "ClipboardShelfModule.h"
#include "../core/AppController.h"
#include "../core/SettingsManager.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDrag>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QRegularExpression>
#include <QUuid>

namespace Atoll {

ClipboardShelfModule::ClipboardShelfModule(SettingsManager *settings,
                                           AppController *controller,
                                           QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
{
    const QString dataDir = m_settings ? m_settings->dataDir() : QDir::tempPath();
    m_imageDir = dataDir + "/shelf";
    QDir().mkpath(m_imageDir);
    m_shelfJsonPath = dataDir + "/shelf.json";

    loadFromDisk();
    pruneByRetention();

    if (auto *cb = QApplication::clipboard()) {
        connect(cb, &QClipboard::dataChanged, this, &ClipboardShelfModule::onClipboardChanged);
    }
}

ClipboardShelfModule::~ClipboardShelfModule()
{
    if (m_settings && m_settings->clipboardRetention() == QStringLiteral("clear_on_exit")) {
        // Keep favorites only
        QVector<ClipboardItem> kept;
        for (const auto &c : m_clips) {
            if (c.favorite) kept.append(c);
        }
        m_clips = std::move(kept);
    }
    saveToDisk();
}

QString ClipboardShelfModule::detectClipKind(const QString &text)
{
    const QString trimmed = text.trimmed();
    static const QRegularExpression urlRe(QStringLiteral(R"(^https?://\S+$)"), QRegularExpression::CaseInsensitiveOption);
    if (urlRe.match(trimmed).hasMatch())
        return QStringLiteral("link");

    static const QRegularExpression colorRe(QStringLiteral(R"(^(#([0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})|rgba?\([^)]+\)|hsla?\([^)]+\))$)"));
    if (colorRe.match(trimmed).hasMatch())
        return QStringLiteral("color");

    // Heuristic code detection
    if (trimmed.contains('\n') && (trimmed.contains('{') || trimmed.contains("function ")
        || trimmed.contains("def ") || trimmed.contains("#include") || trimmed.contains("class ")
        || trimmed.contains("const ") || trimmed.contains("import ") || trimmed.contains("=>")))
        return QStringLiteral("code");

    return QStringLiteral("text");
}

QString ClipboardShelfModule::classifyClipCategory(const QString &kind, const QString &text)
{
    if (kind == "link") return QStringLiteral("Links");
    if (kind == "code") return QStringLiteral("Code");
    if (kind == "color") return QStringLiteral("Colors");
    if (kind == "image") return QStringLiteral("Images");
    if (text.contains('@') && !text.contains(' ') && text.contains('.'))
        return QStringLiteral("Contacts");
    return QStringLiteral("Notes");
}

QString ClipboardShelfModule::classifyFileCategory(const QString &fileName)
{
    const QString ext = QFileInfo(fileName).suffix().toLower();
    if (QStringList{ "png", "jpg", "jpeg", "webp", "gif", "svg", "bmp", "heic" }.contains(ext))
        return QStringLiteral("images");
    if (QStringList{ "pdf", "doc", "docx", "md", "txt", "xls", "xlsx", "ppt", "pptx", "csv" }.contains(ext))
        return QStringLiteral("docs");
    if (QStringList{ "zip", "tar", "gz", "xz", "7z", "rar", "zst" }.contains(ext))
        return QStringLiteral("archives");
    if (QStringList{ "cpp", "cc", "h", "hpp", "qml", "py", "rs", "go", "ts", "js", "json", "cmake", "sh" }.contains(ext))
        return QStringLiteral("code");
    return QStringLiteral("other");
}

QString ClipboardShelfModule::formatFileSize(qint64 bytes)
{
    if (bytes < 1024) return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024) return QStringLiteral("%1 KB").arg(bytes / 1024.0, 0, 'f', 1);
    if (bytes < 1024LL * 1024 * 1024) return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
    return QStringLiteral("%1 GB").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}

void ClipboardShelfModule::onClipboardChanged()
{
    if (m_ignoreNextClipboard) {
        m_ignoreNextClipboard = false;
        return;
    }
    if (m_settings && !m_settings->clipboardRecordEnabled())
        return;

    // Respect excluded apps
    if (m_controller && m_settings) {
        const QString activeApp = m_controller->activeAppName().toLower();
        if (!activeApp.isEmpty()) {
            for (const auto &ex : m_settings->clipboardExcludedApps()) {
                if (!ex.isEmpty() && activeApp.contains(ex.toLower()))
                    return;
            }
        }
    }

    auto *cb = QApplication::clipboard();
    if (!cb) return;
    const QMimeData *mime = cb->mimeData();
    if (!mime) return;

    // Respect standard password-manager privacy hint MIME types
    if (mime->hasFormat(QStringLiteral("x-kde-passwordManagerHint"))
        && mime->data(QStringLiteral("x-kde-passwordManagerHint")) == "secret")
        return;

    // Ignore pure file copies (file transfer uses drag-drop)
    if (mime->hasUrls() && !mime->hasText() && !mime->hasImage())
        return;

    ClipboardItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.copiedAt = QDateTime::currentDateTime();
    item.sourceApp = m_controller ? m_controller->activeAppName() : QString();

    if (mime->hasImage()) {
        const QImage img = qvariant_cast<QImage>(mime->imageData());
        if (img.isNull()) return;
        item.kind = QStringLiteral("image");
        item.pixelWidth = img.width();
        item.pixelHeight = img.height();
        item.category = QStringLiteral("Images");
        item.imagePath = m_imageDir + "/" + item.id + ".png";
        img.save(item.imagePath, "PNG");
        item.text = QStringLiteral("Image %1×%2").arg(img.width()).arg(img.height());
    } else if (mime->hasText()) {
        const QString text = mime->text();
        if (text.isEmpty() || text.size() > 1000000)
            return;
        // Deduplicate & bump to top
        for (int i = 0; i < m_clips.size(); ++i) {
            if (m_clips[i].kind != "image" && m_clips[i].text == text) {
                ClipboardItem existing = m_clips.takeAt(i);
                existing.copiedAt = QDateTime::currentDateTime();
                m_clips.prepend(existing);
                saveToDisk();
                emit updated();
                return;
            }
        }
        item.text = text;
        item.kind = detectClipKind(text);
        item.category = classifyClipCategory(item.kind, text);
    } else {
        return;
    }

    m_clips.prepend(item);
    if (m_clips.size() > 300)
        m_clips.resize(300);

    saveToDisk();
    emit updated();

    if (m_controller && !m_controller->isExpanded()
        && (!m_settings || (m_settings->solarExtrasEnabled() && m_settings->alertCopy()))) {
        const bool fa = m_settings && m_settings->language() == QStringLiteral("fa");
        const QString preview = item.text.simplified().left(48);
        m_controller->showAlert(fa ? QStringLiteral("کپی شد") : QStringLiteral("Copied"),
                                preview, QStringLiteral("info"),
                                m_settings ? m_settings->alertDurationMs() : 2000,
                                QStringLiteral("clipboard"), {}, {}, QStringLiteral("copy"));
    }
}

void ClipboardShelfModule::pruneByRetention()
{
    if (!m_settings) return;
    const QString ret = m_settings->clipboardRetention();
    int maxDays = 0;
    if (ret == "1d") maxDays = 1;
    else if (ret == "7d") maxDays = 7;
    else if (ret == "30d") maxDays = 30;
    else return;

    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-maxDays);
    QVector<ClipboardItem> kept;
    for (const auto &c : m_clips) {
        if (c.favorite || c.copiedAt >= cutoff)
            kept.append(c);
        else if (!c.imagePath.isEmpty())
            QFile::remove(c.imagePath);
    }
    m_clips = std::move(kept);
}

QVariantList ClipboardShelfModule::clips() const
{
    QVariantList out;
    const QString q = m_searchQuery.trimmed().toLower();
    for (const auto &c : m_clips) {
        if (m_clipFilter == "favorites" && !c.favorite) continue;
        if (m_clipFilter != "all" && m_clipFilter != "favorites" && c.kind != m_clipFilter) continue;
        if (!q.isEmpty() && !c.text.toLower().contains(q) && !c.sourceApp.toLower().contains(q)
            && !c.category.toLower().contains(q))
            continue;

        QVariantMap m;
        m["id"] = c.id;
        m["kind"] = c.kind;
        m["text"] = c.text;
        m["preview"] = c.text.section('\n', 0, 0).left(140);
        m["lineCount"] = c.text.count('\n') + 1;
        m["imageUrl"] = c.imagePath.isEmpty() ? QString() : QUrl::fromLocalFile(c.imagePath).toString();
        m["pixelWidth"] = c.pixelWidth;
        m["pixelHeight"] = c.pixelHeight;
        m["sourceApp"] = c.sourceApp;
        m["category"] = c.category;
        m["favorite"] = c.favorite;
        m["timeText"] = c.copiedAt.toString(QStringLiteral("HH:mm"));
        out.append(m);
    }
    return out;
}

QVariantList ClipboardShelfModule::files() const
{
    QVariantList out;
    const QString q = m_searchQuery.trimmed().toLower();
    for (const auto &f : m_files) {
        if (m_fileFilter != "all" && f.category != m_fileFilter) continue;
        if (!q.isEmpty() && !f.fileName.toLower().contains(q) && !f.filePath.toLower().contains(q))
            continue;
        QFileInfo fi(f.filePath);
        QVariantMap m;
        m["id"] = f.id;
        m["filePath"] = f.filePath;
        m["fileName"] = f.fileName;
        m["sizeText"] = fi.isDir() ? QStringLiteral("Folder") : formatFileSize(fi.exists() ? fi.size() : f.sizeBytes);
        m["category"] = f.category;
        m["exists"] = fi.exists();
        m["isDir"] = fi.isDir();
        m["isImage"] = (f.category == "images" && fi.exists());
        m["thumbnailUrl"] = (f.category == "images" && fi.exists()) ? QUrl::fromLocalFile(f.filePath).toString() : QString();
        out.append(m);
    }
    return out;
}

int ClipboardShelfModule::fileCount() const { return m_files.size(); }
QString ClipboardShelfModule::searchQuery() const { return m_searchQuery; }
void ClipboardShelfModule::setSearchQuery(const QString &q) { if (m_searchQuery != q) { m_searchQuery = q; emit updated(); } }
QString ClipboardShelfModule::clipFilter() const { return m_clipFilter; }
void ClipboardShelfModule::setClipFilter(const QString &f) { if (m_clipFilter != f) { m_clipFilter = f; emit updated(); } }
QString ClipboardShelfModule::fileFilter() const { return m_fileFilter; }
void ClipboardShelfModule::setFileFilter(const QString &f) { if (m_fileFilter != f) { m_fileFilter = f; emit updated(); } }

void ClipboardShelfModule::copyClip(const QString &id)
{
    for (int i = 0; i < m_clips.size(); ++i) {
        if (m_clips[i].id == id) {
            if (auto *cb = QApplication::clipboard()) {
                m_ignoreNextClipboard = true;
                if (m_clips[i].kind == "image" && !m_clips[i].imagePath.isEmpty())
                    cb->setImage(QImage(m_clips[i].imagePath));
                else
                    cb->setText(m_clips[i].text);
            }
            ClipboardItem item = m_clips.takeAt(i);
            item.copiedAt = QDateTime::currentDateTime();
            m_clips.prepend(item);
            saveToDisk();
            emit updated();
            return;
        }
    }
}

void ClipboardShelfModule::toggleFavorite(const QString &id)
{
    for (auto &c : m_clips) {
        if (c.id == id) {
            c.favorite = !c.favorite;
            saveToDisk();
            emit updated();
            return;
        }
    }
}

void ClipboardShelfModule::removeClip(const QString &id)
{
    for (int i = 0; i < m_clips.size(); ++i) {
        if (m_clips[i].id == id) {
            if (!m_clips[i].imagePath.isEmpty())
                QFile::remove(m_clips[i].imagePath);
            m_clips.removeAt(i);
            saveToDisk();
            emit updated();
            return;
        }
    }
}

void ClipboardShelfModule::addPhrase(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) return;
    ClipboardItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.kind = detectClipKind(t);
    item.text = t;
    item.category = QStringLiteral("Favorites");
    item.favorite = true;
    item.copiedAt = QDateTime::currentDateTime();
    m_clips.prepend(item);
    saveToDisk();
    emit updated();
}

void ClipboardShelfModule::clearNonFavorites()
{
    QVector<ClipboardItem> kept;
    for (const auto &c : m_clips) {
        if (c.favorite) kept.append(c);
        else if (!c.imagePath.isEmpty()) QFile::remove(c.imagePath);
    }
    m_clips = std::move(kept);
    saveToDisk();
    emit updated();
}

void ClipboardShelfModule::addDroppedUrls(const QList<QUrl> &urls)
{
    for (const auto &url : urls) {
        if (url.isLocalFile())
            addFilePath(url.toLocalFile());
    }
}

void ClipboardShelfModule::addFilePath(const QString &path)
{
    const QString clean = QDir::cleanPath(path);
    if (clean.isEmpty()) return;
    for (const auto &f : m_files) {
        if (f.filePath == clean)
            return;
    }
    QFileInfo fi(clean);
    ShelfFileItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.filePath = clean;
    item.fileName = fi.fileName().isEmpty() ? clean : fi.fileName();
    item.sizeBytes = fi.isDir() ? 0 : fi.size();
    item.category = classifyFileCategory(item.fileName);
    item.addedAt = QDateTime::currentDateTime();
    item.exists = fi.exists();
    m_files.prepend(item);
    saveToDisk();
    emit updated();
}

void ClipboardShelfModule::copyFileToClipboard(const QString &id)
{
    for (const auto &f : m_files) {
        if (f.id == id) {
            if (auto *cb = QApplication::clipboard()) {
                m_ignoreNextClipboard = true;
                auto *mime = new QMimeData();
                mime->setUrls({ QUrl::fromLocalFile(f.filePath) });
                cb->setMimeData(mime);
            }
            return;
        }
    }
}

void ClipboardShelfModule::openFile(const QString &id)
{
    for (const auto &f : m_files) {
        if (f.id == id) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(f.filePath));
            return;
        }
    }
}

void ClipboardShelfModule::showInFolder(const QString &id)
{
    for (const auto &f : m_files) {
        if (f.id == id) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(f.filePath).absolutePath()));
            return;
        }
    }
}

void ClipboardShelfModule::removeFile(const QString &id)
{
    for (int i = 0; i < m_files.size(); ++i) {
        if (m_files[i].id == id) {
            m_files.removeAt(i);
            saveToDisk();
            emit updated();
            return;
        }
    }
}

void ClipboardShelfModule::clearFiles()
{
    m_files.clear();
    saveToDisk();
    emit updated();
}

void ClipboardShelfModule::startDragFile(const QString &id)
{
    for (const auto &f : m_files) {
        if (f.id == id && QFileInfo::exists(f.filePath)) {
            auto *drag = new QDrag(this);
            auto *mime = new QMimeData();
            mime->setUrls({ QUrl::fromLocalFile(f.filePath) });
            drag->setMimeData(mime);
            drag->exec(Qt::CopyAction | Qt::MoveAction);
            return;
        }
    }
}

void ClipboardShelfModule::startDragAllFiles()
{
    QList<QUrl> urls;
    for (const auto &f : m_files) {
        if (QFileInfo::exists(f.filePath))
            urls.append(QUrl::fromLocalFile(f.filePath));
    }
    if (urls.isEmpty()) return;
    auto *drag = new QDrag(this);
    auto *mime = new QMimeData();
    mime->setUrls(urls);
    drag->setMimeData(mime);
    drag->exec(Qt::CopyAction | Qt::MoveAction);
}

void ClipboardShelfModule::loadFromDisk()
{
    QFile file(m_shelfJsonPath);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) return;

    const auto root = doc.object();
    for (const auto &val : root.value("clips").toArray()) {
        const auto o = val.toObject();
        ClipboardItem c;
        c.id = o.value("id").toString();
        c.kind = o.value("kind").toString("text");
        c.text = o.value("text").toString();
        c.imagePath = o.value("imagePath").toString();
        c.pixelWidth = o.value("pixelWidth").toInt();
        c.pixelHeight = o.value("pixelHeight").toInt();
        c.sourceApp = o.value("sourceApp").toString();
        c.category = o.value("category").toString("Notes");
        c.favorite = o.value("favorite").toBool();
        c.copiedAt = QDateTime::fromString(o.value("copiedAt").toString(), Qt::ISODate);
        if (!c.id.isEmpty())
            m_clips.append(c);
    }

    for (const auto &val : root.value("files").toArray()) {
        const auto o = val.toObject();
        ShelfFileItem f;
        f.id = o.value("id").toString();
        f.filePath = o.value("filePath").toString();
        f.fileName = o.value("fileName").toString();
        f.sizeBytes = o.value("sizeBytes").toVariant().toLongLong();
        f.category = o.value("category").toString("other");
        f.addedAt = QDateTime::fromString(o.value("addedAt").toString(), Qt::ISODate);
        if (!f.id.isEmpty() && !f.filePath.isEmpty())
            m_files.append(f);
    }
}

void ClipboardShelfModule::saveToDisk() const
{
    QJsonArray clipsArr;
    for (const auto &c : m_clips) {
        QJsonObject o;
        o["id"] = c.id;
        o["kind"] = c.kind;
        o["text"] = c.text;
        o["imagePath"] = c.imagePath;
        o["pixelWidth"] = c.pixelWidth;
        o["pixelHeight"] = c.pixelHeight;
        o["sourceApp"] = c.sourceApp;
        o["category"] = c.category;
        o["favorite"] = c.favorite;
        o["copiedAt"] = c.copiedAt.toString(Qt::ISODate);
        clipsArr.append(o);
    }

    QJsonArray filesArr;
    for (const auto &f : m_files) {
        QJsonObject o;
        o["id"] = f.id;
        o["filePath"] = f.filePath;
        o["fileName"] = f.fileName;
        o["sizeBytes"] = static_cast<qint64>(f.sizeBytes);
        o["category"] = f.category;
        o["addedAt"] = f.addedAt.toString(Qt::ISODate);
        filesArr.append(o);
    }

    QJsonObject root;
    root["clips"] = clipsArr;
    root["files"] = filesArr;

    QFile file(m_shelfJsonPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

} // namespace Atoll
