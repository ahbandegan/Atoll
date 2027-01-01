#include "AttachmentManager.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUuid>

namespace atena {

namespace {

constexpr qint64 kMaxImageBytes = 20 * 1024 * 1024; // 20 MB
constexpr qint64 kMaxTextBytes = 512 * 1024;        // 512 KB

bool looksLikePlainText(const QByteArray &bytes) {
    const qsizetype sampleLen = std::min<qsizetype>(bytes.size(), 4096);
    for (qsizetype i = 0; i < sampleLen; ++i) {
        if (bytes[i] == '\0') {
            return false;
        }
    }
    return true;
}

} // namespace

QVariantMap AttachmentItem::toVariantMap() const {
    QVariantMap map;
    map.insert(QStringLiteral("id"), id);
    map.insert(QStringLiteral("fileName"), fileName);
    map.insert(QStringLiteral("filePath"), filePath);
    map.insert(QStringLiteral("mimeType"), mimeType);
    map.insert(QStringLiteral("kind"), kind);
    map.insert(QStringLiteral("fileSize"), fileSize);
    map.insert(QStringLiteral("fileSizeFormatted"), AttachmentManager::formatFileSize(fileSize));
    map.insert(QStringLiteral("language"), language);
    map.insert(QStringLiteral("previewUrl"), previewUrl);
    return map;
}

AttachmentItem AttachmentItem::fromVariantMap(const QVariantMap &map) {
    AttachmentItem item;
    item.id = map.value(QStringLiteral("id")).toString();
    item.fileName = map.value(QStringLiteral("fileName")).toString();
    item.filePath = map.value(QStringLiteral("filePath")).toString();
    item.mimeType = map.value(QStringLiteral("mimeType")).toString();
    item.kind = map.value(QStringLiteral("kind")).toString();
    item.fileSize = map.value(QStringLiteral("fileSize")).toLongLong();
    item.base64Data = map.value(QStringLiteral("base64Data")).toString();
    item.textContent = map.value(QStringLiteral("textContent")).toString();
    item.language = map.value(QStringLiteral("language")).toString();
    item.previewUrl = map.value(QStringLiteral("previewUrl")).toString();
    return item;
}

AttachmentManager::AttachmentManager(QObject *parent)
    : QObject(parent) {}

void AttachmentManager::addFiles(const QList<QUrl> &urls) {
    for (const QUrl &url : urls) {
        const QString localPath = url.isLocalFile() ? url.toLocalFile() : url.toString();
        if (!localPath.isEmpty()) {
            addFilePath(localPath);
        }
    }
}

bool AttachmentManager::addFilePath(const QString &localPath) {
    QFileInfo info(localPath);
    if (!info.exists() || !info.isFile()) {
        emit attachmentError(QStringLiteral("File not found: %1").arg(localPath));
        return false;
    }

    const QString fileName = info.fileName();
    const QString ext = info.suffix().toLower();

    // Avoid duplicate attachment of the exact same path
    for (const auto &existing : m_items) {
        if (existing.filePath == info.absoluteFilePath()) {
            return true;
        }
    }

    QFile file(info.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        emit attachmentError(QStringLiteral("Cannot open file: %1").arg(fileName));
        return false;
    }

    if (isImageExtension(ext)) {
        if (info.size() > kMaxImageBytes) {
            emit attachmentError(QStringLiteral("Image '%1' exceeds 20 MB limit.").arg(fileName));
            return false;
        }
        const QByteArray bytes = file.readAll();
        QBuffer buf;
        buf.setData(bytes);
        buf.open(QIODevice::ReadOnly);
        QImageReader reader(&buf);
        if (!reader.canRead()) {
            emit attachmentError(QStringLiteral("Invalid or corrupted image: %1").arg(fileName));
            return false;
        }

        AttachmentItem item;
        item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        item.fileName = fileName;
        item.filePath = info.absoluteFilePath();
        item.kind = QStringLiteral("image");
        item.mimeType = mimeTypeForImageExt(ext);
        item.fileSize = bytes.size();
        item.base64Data = QString::fromLatin1(bytes.toBase64());
        item.previewUrl = QStringLiteral("data:%1;base64,%2").arg(item.mimeType, item.base64Data);

        m_items.push_back(std::move(item));
        emit pendingAttachmentsChanged();
        return true;
    }

    // Text / code files
    if (info.size() > kMaxTextBytes) {
        emit attachmentError(QStringLiteral("Text file '%1' exceeds 512 KB limit.").arg(fileName));
        return false;
    }

    const QByteArray bytes = file.readAll();
    if (!isKnownTextFile(fileName, ext) && !looksLikePlainText(bytes)) {
        emit attachmentError(QStringLiteral("Unsupported binary file: %1").arg(fileName));
        return false;
    }

    AttachmentItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.fileName = fileName;
    item.filePath = info.absoluteFilePath();
    item.kind = QStringLiteral("text");
    item.mimeType = QStringLiteral("text/plain");
    item.fileSize = bytes.size();
    item.textContent = QString::fromUtf8(bytes);
    item.language = languageForFileName(fileName, ext);

    m_items.push_back(std::move(item));
    emit pendingAttachmentsChanged();
    return true;
}

void AttachmentManager::removeAttachment(const QString &id) {
    for (qsizetype i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == id) {
            m_items.removeAt(i);
            emit pendingAttachmentsChanged();
            return;
        }
    }
}

void AttachmentManager::clear() {
    if (m_items.isEmpty()) {
        return;
    }
    m_items.clear();
    emit pendingAttachmentsChanged();
}

QVariantList AttachmentManager::pendingAttachmentsVariant() const {
    QVariantList list;
    list.reserve(m_items.size());
    for (const auto &item : m_items) {
        list.append(item.toVariantMap());
    }
    return list;
}

QString AttachmentManager::composePromptWithAttachments(const QString &userText,
                                                         const QVector<AttachmentItem> &attachments) {
    QStringList blocks;
    for (const auto &att : attachments) {
        if (att.kind == QLatin1StringView("text")) {
            // Choose a fence that doesn't collide with backticks inside the file content
            QString fence = QStringLiteral("```");
            while (att.textContent.contains(fence)) {
                fence.append(QLatin1Char('`'));
            }
            blocks.append(QStringLiteral("### Attached File: `%1`\n%2%3\n%4\n%2")
                              .arg(att.fileName, fence, att.language, att.textContent));
        }
    }

    if (blocks.isEmpty()) {
        return userText;
    }

    const QString contextSection = blocks.join(QStringLiteral("\n\n"));
    if (userText.trimmed().isEmpty()) {
        return contextSection;
    }
    return contextSection + QStringLiteral("\n\n") + userText;
}

QStringList AttachmentManager::extractImageBase64List(const QVector<AttachmentItem> &attachments) {
    QStringList images;
    for (const auto &att : attachments) {
        if (att.kind == QLatin1StringView("image") && !att.base64Data.isEmpty()) {
            images.append(att.base64Data);
        }
    }
    return images;
}

QString AttachmentManager::serializeToJson(const QVector<AttachmentItem> &attachments) {
    QJsonArray arr;
    for (const auto &att : attachments) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), att.id);
        obj.insert(QStringLiteral("fileName"), att.fileName);
        obj.insert(QStringLiteral("filePath"), att.filePath);
        obj.insert(QStringLiteral("mimeType"), att.mimeType);
        obj.insert(QStringLiteral("kind"), att.kind);
        obj.insert(QStringLiteral("fileSize"), att.fileSize);
        obj.insert(QStringLiteral("language"), att.language);
        if (att.kind == QLatin1StringView("image")) {
            obj.insert(QStringLiteral("base64Data"), att.base64Data);
            obj.insert(QStringLiteral("previewUrl"), att.previewUrl);
        } else {
            obj.insert(QStringLiteral("textContent"), att.textContent);
        }
        arr.append(obj);
    }
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QVector<AttachmentItem> AttachmentManager::deserializeFromJson(const QString &jsonStr) {
    QVector<AttachmentItem> result;
    if (jsonStr.trimmed().isEmpty() || jsonStr == QLatin1StringView("[]")) {
        return result;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
    if (!doc.isArray()) {
        return result;
    }
    for (const QJsonValue &val : doc.array()) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        AttachmentItem item;
        item.id = obj.value(QStringLiteral("id")).toString();
        item.fileName = obj.value(QStringLiteral("fileName")).toString();
        item.filePath = obj.value(QStringLiteral("filePath")).toString();
        item.mimeType = obj.value(QStringLiteral("mimeType")).toString();
        item.kind = obj.value(QStringLiteral("kind")).toString();
        item.fileSize = obj.value(QStringLiteral("fileSize")).toInteger(0);
        item.language = obj.value(QStringLiteral("language")).toString();
        item.base64Data = obj.value(QStringLiteral("base64Data")).toString();
        item.textContent = obj.value(QStringLiteral("textContent")).toString();
        item.previewUrl = obj.value(QStringLiteral("previewUrl")).toString();
        if (item.kind == QLatin1StringView("image") && item.previewUrl.isEmpty() && !item.base64Data.isEmpty()) {
            item.previewUrl = QStringLiteral("data:%1;base64,%2").arg(item.mimeType, item.base64Data);
        }
        result.push_back(std::move(item));
    }
    return result;
}

QVariantList AttachmentManager::deserializeToVariantList(const QString &jsonStr) {
    const auto items = deserializeFromJson(jsonStr);
    QVariantList list;
    list.reserve(items.size());
    for (const auto &item : items) {
        list.append(item.toVariantMap());
    }
    return list;
}

QString AttachmentManager::formatFileSize(qint64 bytes) {
    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return QStringLiteral("%1 KB").arg(QString::number(static_cast<double>(bytes) / 1024.0, 'f', 1));
    }
    return QStringLiteral("%1 MB").arg(QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0), 'f', 1));
}

bool AttachmentManager::isImageExtension(const QString &ext) {
    return ext == QLatin1StringView("png") || ext == QLatin1StringView("jpg") ||
           ext == QLatin1StringView("jpeg") || ext == QLatin1StringView("webp") ||
           ext == QLatin1StringView("gif") || ext == QLatin1StringView("bmp");
}

QString AttachmentManager::mimeTypeForImageExt(const QString &ext) {
    if (ext == QLatin1StringView("png")) {
        return QStringLiteral("image/png");
    }
    if (ext == QLatin1StringView("jpg") || ext == QLatin1StringView("jpeg")) {
        return QStringLiteral("image/jpeg");
    }
    if (ext == QLatin1StringView("webp")) {
        return QStringLiteral("image/webp");
    }
    if (ext == QLatin1StringView("gif")) {
        return QStringLiteral("image/gif");
    }
    if (ext == QLatin1StringView("bmp")) {
        return QStringLiteral("image/bmp");
    }
    return QStringLiteral("application/octet-stream");
}

QString AttachmentManager::languageForFileName(const QString &fileName, const QString &ext) {
    const QString lowerName = fileName.toLower();
    if (lowerName == QLatin1StringView("cmakelists.txt")) {
        return QStringLiteral("cmake");
    }
    if (lowerName == QLatin1StringView("dockerfile")) {
        return QStringLiteral("dockerfile");
    }
    if (lowerName == QLatin1StringView("makefile")) {
        return QStringLiteral("makefile");
    }

    if (ext == QLatin1StringView("cpp") || ext == QLatin1StringView("cc") ||
        ext == QLatin1StringView("cxx") || ext == QLatin1StringView("hpp") ||
        ext == QLatin1StringView("hh") || ext == QLatin1StringView("h")) {
        return QStringLiteral("cpp");
    }
    if (ext == QLatin1StringView("c")) {
        return QStringLiteral("c");
    }
    if (ext == QLatin1StringView("py")) {
        return QStringLiteral("python");
    }
    if (ext == QLatin1StringView("js") || ext == QLatin1StringView("mjs") || ext == QLatin1StringView("jsx")) {
        return QStringLiteral("javascript");
    }
    if (ext == QLatin1StringView("ts") || ext == QLatin1StringView("tsx")) {
        return QStringLiteral("typescript");
    }
    if (ext == QLatin1StringView("kt") || ext == QLatin1StringView("kts")) {
        return QStringLiteral("kotlin");
    }
    if (ext == QLatin1StringView("qml")) {
        return QStringLiteral("qml");
    }
    if (ext == QLatin1StringView("rs")) {
        return QStringLiteral("rust");
    }
    if (ext == QLatin1StringView("go")) {
        return QStringLiteral("go");
    }
    if (ext == QLatin1StringView("md") || ext == QLatin1StringView("markdown")) {
        return QStringLiteral("markdown");
    }
    if (ext == QLatin1StringView("yml")) {
        return QStringLiteral("yaml");
    }
    if (ext == QLatin1StringView("sh") || ext == QLatin1StringView("zsh")) {
        return QStringLiteral("bash");
    }
    if (!ext.isEmpty()) {
        return ext;
    }
    return QStringLiteral("text");
}

bool AttachmentManager::isKnownTextFile(const QString &fileName, const QString &ext) {
    static const QSet<QString> kTextExts = {
        QStringLiteral("txt"),  QStringLiteral("md"),   QStringLiteral("markdown"),
        QStringLiteral("cpp"),  QStringLiteral("cc"),   QStringLiteral("cxx"),
        QStringLiteral("c"),    QStringLiteral("h"),    QStringLiteral("hpp"),
        QStringLiteral("hh"),   QStringLiteral("py"),   QStringLiteral("js"),
        QStringLiteral("jsx"),  QStringLiteral("mjs"),  QStringLiteral("ts"),
        QStringLiteral("tsx"),  QStringLiteral("kt"),   QStringLiteral("kts"),
        QStringLiteral("java"), QStringLiteral("rs"),   QStringLiteral("go"),
        QStringLiteral("rb"),   QStringLiteral("php"),  QStringLiteral("cs"),
        QStringLiteral("swift"),QStringLiteral("sh"),   QStringLiteral("bash"),
        QStringLiteral("zsh"),  QStringLiteral("qml"),  QStringLiteral("cmake"),
        QStringLiteral("json"), QStringLiteral("yaml"), QStringLiteral("yml"),
        QStringLiteral("toml"), QStringLiteral("xml"),  QStringLiteral("html"),
        QStringLiteral("htm"),  QStringLiteral("css"),  QStringLiteral("scss"),
        QStringLiteral("sql"),  QStringLiteral("log"),  QStringLiteral("ini"),
        QStringLiteral("cfg"),  QStringLiteral("conf"), QStringLiteral("csv"),
        QStringLiteral("env"),  QStringLiteral("diff"), QStringLiteral("patch")};

    if (kTextExts.contains(ext)) {
        return true;
    }
    const QString lower = fileName.toLower();
    return lower == QLatin1StringView("cmakelists.txt") || lower == QLatin1StringView("makefile") ||
           lower == QLatin1StringView("dockerfile") || lower == QLatin1StringView(".gitignore") ||
           lower == QLatin1StringView("readme") || lower == QLatin1StringView("license");
}

} // namespace atena
