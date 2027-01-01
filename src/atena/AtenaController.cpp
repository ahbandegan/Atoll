#include "AtenaController.h"

#include "core/AppController.h"
#include "core/SettingsManager.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace atena {

AtenaController::AtenaController(Atoll::SettingsManager *atollSettings,
                                 Atoll::AppController *atollController,
                                 QObject *parent)
    : QObject(parent)
    , m_atollSettings(atollSettings)
    , m_atollController(atollController)
    , m_conversationModel(&m_db, this)
    , m_messageModel(this)
{
    connect(&m_ollama, &OllamaClient::modelsFetched, this, [this](const QVariantList &models) {
        m_availableModels = models;
        emit availableModelsChanged();

        bool foundSelected = false;
        for (const QVariant &v : m_availableModels) {
            if (v.toMap().value(QStringLiteral("name")).toString() == m_selectedModel) {
                foundSelected = true;
                break;
            }
        }
        if ((!foundSelected || m_selectedModel.isEmpty()) && !m_availableModels.isEmpty()) {
            const QString firstModel =
                m_availableModels.first().toMap().value(QStringLiteral("name")).toString();
            selectModel(firstModel);
        } else if (foundSelected && !m_selectedModel.isEmpty()) {
            m_ollama.fetchModelInfo(m_selectedModel);
        }
    });

    connect(&m_ollama,
            &OllamaClient::connectionStatusChanged,
            this,
            [this](bool online, const QString &errorMsg) {
                m_isCheckingConnection = false;
                m_isOnline = online;
                m_connectionError = errorMsg;
                emit connectionStateChanged();
            });

    connect(&m_ollama,
            &OllamaClient::modelInfoFetched,
            this,
            [this](const QString &modelName, const QVariantMap &info) {
                if (modelName == m_selectedModel) {
                    m_currentModelInfo = info;
                    emit currentModelInfoChanged();
                }
            });

    connect(&m_ollama, &OllamaClient::tokenReceived, this, &AtenaController::handleTokenReceived);
    connect(&m_ollama, &OllamaClient::chatFinished, this, &AtenaController::handleChatFinished);

    connect(&m_attachmentManager, &AttachmentManager::attachmentError, this, [this](const QString &msg) {
        emit toastNotification(msg, true);
    });

    m_thinkingTickTimer.setInterval(100);
    connect(&m_thinkingTickTimer, &QTimer::timeout, this, [this]() {
        if (m_isGenerating && m_thinkingActive && m_thinkingStarted) {
            m_thinkingDurationMs = m_thinkingElapsed.elapsed();
            if (m_currentConversationId == m_streamingConversationId) {
                m_messageModel.updateStreamingThinkingTimer(m_thinkingDurationMs, true);
            }
        }
    });

    // Coalesce high-frequency streaming tokens to smooth ~40fps UI frames
    m_streamFlushTimer.setSingleShot(true);
    m_streamFlushTimer.setInterval(24);
    connect(&m_streamFlushTimer, &QTimer::timeout, this, &AtenaController::flushPendingStreamDeltas);
}

bool AtenaController::initialize(const QString &dbPath, bool autoFetchModels)
{
    QString effectiveDbPath = dbPath;
    if (effectiveDbPath.isEmpty() && m_atollSettings) {
        effectiveDbPath = m_atollSettings->dataDir() + QStringLiteral("/atena.db");
        // One-time seamless import from standalone Atena database if it exists
        if (!QFileInfo::exists(effectiveDbPath)) {
            const QString genericData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
            const QString legacyPath = genericData + QStringLiteral("/Atena/atena.db");
            if (QFileInfo::exists(legacyPath)) {
                QDir().mkpath(QFileInfo(effectiveDbPath).absolutePath());
                QFile::copy(legacyPath, effectiveDbPath);
            }
        }
    }

    if (!m_db.initialize(effectiveDbPath)) {
        emit toastNotification(QStringLiteral("Failed to initialize Atena local database."), true);
        return false;
    }

    loadSettings();
    m_ollama.setBaseUrl(m_ollamaUrl);
    m_conversationModel.reload();

    if (autoFetchModels) {
        refreshModels();
    }
    return true;
}

void AtenaController::loadSettings()
{
    m_ollamaUrl = m_db.getSetting(QStringLiteral("ollama_url"), QStringLiteral("http://127.0.0.1:11434"));
    m_selectedModel = m_db.getSetting(QStringLiteral("default_model"), QString());
    m_systemPrompt = m_db.getSetting(QStringLiteral("system_prompt"), QString());
    m_temperature = m_db.getSetting(QStringLiteral("temperature"), QStringLiteral("0.7")).toDouble();
    m_topP = m_db.getSetting(QStringLiteral("top_p"), QStringLiteral("0.9")).toDouble();
    m_numCtx = m_db.getSetting(QStringLiteral("num_ctx"), QStringLiteral("8192")).toInt();
    m_keepAlive = m_db.getSetting(QStringLiteral("keep_alive"), QStringLiteral("5m"));
    m_thinkingEnabled =
        m_db.getSetting(QStringLiteral("thinking_enabled"), QStringLiteral("true")) == QLatin1StringView("true");

    emit settingsChanged();
    emit selectedModelChanged();
    emit thinkingEnabledChanged();
}

QString AtenaController::currentConversationTitle() const
{
    if (m_currentConversationId.isEmpty()) {
        return QString();
    }
    return m_conversationModel.titleForId(m_currentConversationId);
}

void AtenaController::setDraftText(const QString &text)
{
    if (m_draftText == text) {
        return;
    }
    m_draftText = text;
    emit draftTextChanged();
}

void AtenaController::setThinkingEnabled(bool enabled)
{
    if (m_thinkingEnabled == enabled) {
        return;
    }
    m_thinkingEnabled = enabled;
    m_db.setSetting(QStringLiteral("thinking_enabled"),
                    enabled ? QStringLiteral("true") : QStringLiteral("false"));
    emit thinkingEnabledChanged();
}

void AtenaController::refreshModels()
{
    m_isCheckingConnection = true;
    m_connectionError.clear();
    emit connectionStateChanged();
    m_ollama.fetchModels();
}

void AtenaController::selectModel(const QString &modelName)
{
    const QString trimmed = modelName.trimmed();
    if (trimmed.isEmpty() || m_selectedModel == trimmed) {
        return;
    }
    m_selectedModel = trimmed;
    m_currentModelInfo.clear();
    m_db.setSetting(QStringLiteral("default_model"), m_selectedModel);

    if (!m_currentConversationId.isEmpty()) {
        m_db.updateConversationModel(m_currentConversationId, m_selectedModel);
        m_conversationModel.updateModel(m_currentConversationId, m_selectedModel);
    }

    emit selectedModelChanged();
    emit currentModelInfoChanged();
    m_ollama.fetchModelInfo(m_selectedModel);
}

void AtenaController::newChat()
{
    if (m_isGenerating) {
        stopGeneration();
    }
    m_currentConversationId.clear();
    m_messageModel.clear();
    m_attachmentManager.clear();
    emit currentConversationChanged();
}

void AtenaController::selectConversation(const QString &conversationId)
{
    if (conversationId.isEmpty() || conversationId == m_currentConversationId) {
        return;
    }
    if (m_isGenerating) {
        stopGeneration();
    }
    m_currentConversationId = conversationId;
    m_attachmentManager.clear();

    const auto messages = m_db.loadMessages(conversationId);
    m_messageModel.setMessages(messages);

    if (const auto conv = m_conversationModel.findById(conversationId)) {
        if (!conv->model.isEmpty()) {
            for (const QVariant &v : m_availableModels) {
                if (v.toMap().value(QStringLiteral("name")).toString() == conv->model) {
                    if (m_selectedModel != conv->model) {
                        m_selectedModel = conv->model;
                        emit selectedModelChanged();
                        m_ollama.fetchModelInfo(m_selectedModel);
                    }
                    break;
                }
            }
        }
    }

    emit currentConversationChanged();
}

void AtenaController::renameConversation(const QString &conversationId, const QString &newTitle)
{
    const QString cleaned = newTitle.trimmed();
    if (conversationId.isEmpty() || cleaned.isEmpty()) {
        return;
    }
    if (m_db.updateConversationTitle(conversationId, cleaned)) {
        m_conversationModel.updateTitle(conversationId, cleaned);
        if (conversationId == m_currentConversationId) {
            emit currentConversationChanged();
        }
    }
}

void AtenaController::deleteConversation(const QString &conversationId)
{
    if (conversationId.isEmpty()) {
        return;
    }
    if (m_isGenerating && conversationId == m_streamingConversationId) {
        stopGeneration();
    }
    if (m_db.deleteConversation(conversationId)) {
        m_conversationModel.removeConversation(conversationId);
        if (conversationId == m_currentConversationId) {
            m_currentConversationId.clear();
            m_messageModel.clear();
            emit currentConversationChanged();
        }
    }
}

QString AtenaController::generateTitleFromPrompt(const QString &prompt,
                                                 const QVector<AttachmentItem> &attachments)
{
    QString cleaned = prompt;
    static const QRegularExpression wsRe(QStringLiteral(R"(\s+)"));
    cleaned.replace(wsRe, QStringLiteral(" "));
    cleaned = cleaned.trimmed();

    if (cleaned.isEmpty()) {
        if (!attachments.isEmpty()) {
            return attachments.first().fileName;
        }
        return QStringLiteral("New Conversation");
    }

    constexpr qsizetype kMaxLen = 46;
    if (cleaned.size() <= kMaxLen) {
        return cleaned;
    }
    qsizetype cut = cleaned.lastIndexOf(QLatin1Char(' '), kMaxLen);
    if (cut < 18) {
        cut = kMaxLen;
    }
    return cleaned.left(cut).trimmed() + QStringLiteral("…");
}

void AtenaController::sendMessage(const QString &text)
{
    const QString trimmedText = text.trimmed();
    const auto attachments = m_attachmentManager.items();
    if (trimmedText.isEmpty() && attachments.isEmpty()) {
        return;
    }
    if (m_isGenerating) {
        return;
    }
    if (m_selectedModel.isEmpty()) {
        const bool fa = m_atollSettings && m_atollSettings->language() == QStringLiteral("fa");
        emit toastNotification(
            fa ? QStringLiteral("هیچ مدل Ollama انتخاب نشده است. از اجرای Ollama مطمئن شوید.")
               : QStringLiteral("No Ollama model selected. Ensure Ollama is running and has models installed."),
            true);
        return;
    }

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();

    if (m_currentConversationId.isEmpty()) {
        ConversationRecord conv;
        conv.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        conv.title = generateTitleFromPrompt(trimmedText, attachments);
        conv.model = m_selectedModel;
        conv.systemPrompt = m_systemPrompt;
        conv.createdAt = nowMs;
        conv.updatedAt = nowMs;

        if (!m_db.createConversation(conv)) {
            emit toastNotification(QStringLiteral("Could not create conversation in database."), true);
            return;
        }
        m_currentConversationId = conv.id;
        m_conversationModel.prependConversation(conv);
        emit currentConversationChanged();
    }

    MessageRecord userMsg;
    userMsg.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    userMsg.conversationId = m_currentConversationId;
    userMsg.role = QStringLiteral("user");
    userMsg.content = trimmedText;
    userMsg.attachmentsJson = AttachmentManager::serializeToJson(attachments);
    userMsg.model = m_selectedModel;
    userMsg.createdAt = nowMs;
    userMsg.seq = m_messageModel.nextSeq();

    m_db.insertMessage(userMsg);
    m_db.touchConversation(m_currentConversationId, nowMs);
    m_conversationModel.bumpToTop(m_currentConversationId, nowMs);
    m_messageModel.appendMessage(userMsg, false);

    m_attachmentManager.clear();
    setDraftText(QString());

    startAssistantGeneration();
}

void AtenaController::startAssistantGeneration()
{
    if (m_currentConversationId.isEmpty() || m_selectedModel.isEmpty()) {
        return;
    }

    QVector<ChatMessagePayload> history;
    history.reserve(m_messageModel.items().size());
    for (const auto &msg : m_messageModel.items()) {
        ChatMessagePayload payload;
        payload.role = msg.role;
        if (msg.role == QLatin1StringView("user")) {
            const auto atts = AttachmentManager::deserializeFromJson(msg.attachmentsJson);
            payload.content = AttachmentManager::composePromptWithAttachments(msg.content, atts);
            payload.images = AttachmentManager::extractImageBase64List(atts);
        } else {
            payload.content = msg.content;
        }
        history.push_back(std::move(payload));
    }

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    MessageRecord assistantMsg;
    assistantMsg.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    assistantMsg.conversationId = m_currentConversationId;
    assistantMsg.role = QStringLiteral("assistant");
    assistantMsg.content = QString();
    assistantMsg.thinking = QString();
    assistantMsg.thinkingDurationMs = 0;
    assistantMsg.model = m_selectedModel;
    assistantMsg.createdAt = nowMs;
    assistantMsg.seq = m_messageModel.nextSeq();

    m_db.insertMessage(assistantMsg);
    m_messageModel.appendMessage(assistantMsg, true);

    m_streamingAssistantMsgId = assistantMsg.id;
    m_streamingConversationId = m_currentConversationId;
    m_pendingContentDelta.clear();
    m_pendingThinkingDelta.clear();
    m_streamFlushTimer.stop();
    m_thinkingDurationMs = 0;
    m_thinkingStarted = false;
    m_thinkingActive = false;
    m_isGenerating = true;
    emit isGeneratingChanged();

    ChatRequestOptions opts;
    opts.model = m_selectedModel;
    opts.systemPrompt = m_systemPrompt;
    opts.temperature = m_temperature;
    opts.topP = m_topP;
    opts.numCtx = m_numCtx;
    opts.keepAlive = m_keepAlive;
    opts.think = m_thinkingEnabled;

    m_ollama.sendChat(history, opts);
}

void AtenaController::handleTokenReceived(const QString &contentDelta, const QString &thinkingDelta)
{
    if (!m_isGenerating) {
        return;
    }

    bool stateTransition = false;
    if (!thinkingDelta.isEmpty()) {
        if (!m_thinkingStarted) {
            m_thinkingStarted = true;
            m_thinkingElapsed.start();
            m_thinkingTickTimer.start();
            stateTransition = true;
        }
        m_thinkingActive = true;
        m_thinkingDurationMs = m_thinkingElapsed.elapsed();
    }

    if (!contentDelta.isEmpty() && m_thinkingActive) {
        m_thinkingDurationMs = m_thinkingElapsed.elapsed();
        m_thinkingActive = false;
        m_thinkingTickTimer.stop();
        stateTransition = true;
    }

    const bool wasEmpty = m_pendingContentDelta.isEmpty() && m_pendingThinkingDelta.isEmpty();
    m_pendingContentDelta.append(contentDelta);
    m_pendingThinkingDelta.append(thinkingDelta);

    if ((wasEmpty && !m_streamFlushTimer.isActive()) || stateTransition) {
        flushPendingStreamDeltas();
        m_streamFlushTimer.start();
    } else if (!m_streamFlushTimer.isActive()) {
        m_streamFlushTimer.start();
    }
}

void AtenaController::flushPendingStreamDeltas()
{
    if (m_pendingContentDelta.isEmpty() && m_pendingThinkingDelta.isEmpty()) {
        return;
    }
    const QString content = std::move(m_pendingContentDelta);
    const QString thinking = std::move(m_pendingThinkingDelta);
    m_pendingContentDelta.clear();
    m_pendingThinkingDelta.clear();

    if (m_currentConversationId == m_streamingConversationId) {
        m_messageModel.appendStreamingDelta(content, thinking, m_thinkingDurationMs, m_thinkingActive);
    }
}

void AtenaController::handleChatFinished(bool aborted,
                                         const QString &errorMessage,
                                         const QVariantMap & /*stats*/)
{
    m_streamFlushTimer.stop();
    flushPendingStreamDeltas();
    m_thinkingTickTimer.stop();
    if (m_thinkingActive && m_thinkingStarted) {
        m_thinkingDurationMs = m_thinkingElapsed.elapsed();
        m_thinkingActive = false;
    }

    const QString convId = m_streamingConversationId;
    const QString msgId = m_streamingAssistantMsgId;

    QString finalContent;
    QString finalThinking;
    if (m_currentConversationId == convId && !m_messageModel.items().isEmpty()) {
        const auto &last = m_messageModel.items().last();
        if (last.id == msgId) {
            finalContent = last.content;
            finalThinking = last.thinking;
        }
        m_messageModel.finishStreaming(aborted ? QString() : errorMessage);
    }

    if (!msgId.isEmpty()) {
        if (!errorMessage.isEmpty() && finalContent.isEmpty() && finalThinking.isEmpty()) {
            m_db.deleteMessage(msgId);
        } else {
            m_db.updateMessage(msgId, finalContent, finalThinking, m_thinkingDurationMs);
            const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
            m_db.touchConversation(convId, nowMs);
            m_conversationModel.bumpToTop(convId, nowMs);
        }
    }

    m_streamingAssistantMsgId.clear();
    m_streamingConversationId.clear();
    m_isGenerating = false;
    emit isGeneratingChanged();

    if (!aborted && !errorMessage.isEmpty()) {
        emit toastNotification(errorMessage, true);
    }
}

void AtenaController::stopGeneration()
{
    if (!m_isGenerating) {
        return;
    }
    m_ollama.abortChat();
}

void AtenaController::regenerateLastResponse()
{
    if (m_isGenerating || m_currentConversationId.isEmpty() || m_messageModel.items().isEmpty()) {
        return;
    }

    while (!m_messageModel.items().isEmpty() &&
           m_messageModel.items().last().role == QLatin1StringView("assistant")) {
        const int lastRow = static_cast<int>(m_messageModel.items().size()) - 1;
        const QString msgId = m_messageModel.items().last().id;
        m_db.deleteMessage(msgId);
        m_messageModel.truncateFromRow(lastRow);
    }

    if (m_messageModel.items().isEmpty()) {
        return;
    }

    startAssistantGeneration();
}

void AtenaController::editAndResend(int messageIndex, const QString &newText)
{
    const QString cleaned = newText.trimmed();
    if (m_isGenerating || m_currentConversationId.isEmpty() || cleaned.isEmpty()) {
        return;
    }
    if (messageIndex < 0 || messageIndex >= m_messageModel.items().size()) {
        return;
    }
    const auto targetMsg = m_messageModel.items().at(messageIndex);
    if (targetMsg.role != QLatin1StringView("user")) {
        return;
    }

    m_db.updateUserMessageContent(targetMsg.id, cleaned);
    m_messageModel.updateUserMessageContent(messageIndex, cleaned);

    if (messageIndex + 1 < m_messageModel.items().size()) {
        const int nextSeq = m_messageModel.items().at(messageIndex + 1).seq;
        m_db.deleteMessagesFromSeq(m_currentConversationId, nextSeq);
        m_messageModel.truncateFromRow(messageIndex + 1);
    }

    if (messageIndex == 0) {
        const auto atts = AttachmentManager::deserializeFromJson(targetMsg.attachmentsJson);
        const QString updatedTitle = generateTitleFromPrompt(cleaned, atts);
        renameConversation(m_currentConversationId, updatedTitle);
    }

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    m_db.touchConversation(m_currentConversationId, nowMs);
    m_conversationModel.bumpToTop(m_currentConversationId, nowMs);

    startAssistantGeneration();
}

void AtenaController::openAttachmentPicker()
{
    const bool fa = m_atollSettings && m_atollSettings->language() == QStringLiteral("fa");
    if (m_atollController)
        m_atollController->setDialogOpen(true);

    const QString filter = QStringLiteral(
        "All Supported (*.png *.jpg *.jpeg *.webp *.txt *.md *.cpp *.cc *.c *.h *.hpp *.py *.js *.ts *.tsx *.jsx *.kt *.java *.rs *.go *.qml *.json *.yaml *.yml *.toml *.xml *.html *.css *.sql *.sh *.cmake *.log);;"
        "Images (*.png *.jpg *.jpeg *.webp);;"
        "Code & Text (*.txt *.md *.cpp *.h *.hpp *.py *.js *.ts *.kt *.json *.yaml *.yml *.log *.qml *.rs *.go *.sql *.sh);;"
        "All Files (*)");

    const QStringList files = QFileDialog::getOpenFileNames(
        nullptr,
        fa ? QStringLiteral("پیوست فایل یا تصویر به آتنا") : QStringLiteral("Attach Files or Images"),
        QDir::homePath(),
        filter);

    if (m_atollController)
        m_atollController->setDialogOpen(false);

    for (const QString &path : files) {
        m_attachmentManager.addFilePath(path);
    }
}

void AtenaController::copyToClipboard(const QString &text) const
{
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
    }
}

void AtenaController::saveSettings(const QVariantMap &settings)
{
    const QString prevUrl = m_ollamaUrl;

    if (settings.contains(QStringLiteral("ollamaUrl"))) {
        QString url = settings.value(QStringLiteral("ollamaUrl")).toString().trimmed();
        if (url.isEmpty()) {
            url = QStringLiteral("http://127.0.0.1:11434");
        }
        m_ollamaUrl = url;
        m_db.setSetting(QStringLiteral("ollama_url"), m_ollamaUrl);
        m_ollama.setBaseUrl(m_ollamaUrl);
    }
    if (settings.contains(QStringLiteral("systemPrompt"))) {
        m_systemPrompt = settings.value(QStringLiteral("systemPrompt")).toString();
        m_db.setSetting(QStringLiteral("system_prompt"), m_systemPrompt);
    }
    if (settings.contains(QStringLiteral("temperature"))) {
        m_temperature = std::clamp(settings.value(QStringLiteral("temperature")).toDouble(), 0.0, 2.0);
        m_db.setSetting(QStringLiteral("temperature"), QString::number(m_temperature, 'f', 2));
    }
    if (settings.contains(QStringLiteral("topP"))) {
        m_topP = std::clamp(settings.value(QStringLiteral("topP")).toDouble(), 0.0, 1.0);
        m_db.setSetting(QStringLiteral("top_p"), QString::number(m_topP, 'f', 2));
    }
    if (settings.contains(QStringLiteral("numCtx"))) {
        m_numCtx = std::clamp(settings.value(QStringLiteral("numCtx")).toInt(), 512, 131072);
        m_db.setSetting(QStringLiteral("num_ctx"), QString::number(m_numCtx));
    }
    if (settings.contains(QStringLiteral("keepAlive"))) {
        m_keepAlive = settings.value(QStringLiteral("keepAlive")).toString().trimmed();
        if (m_keepAlive.isEmpty()) {
            m_keepAlive = QStringLiteral("5m");
        }
        m_db.setSetting(QStringLiteral("keep_alive"), m_keepAlive);
    }
    if (settings.contains(QStringLiteral("thinkingEnabled"))) {
        setThinkingEnabled(settings.value(QStringLiteral("thinkingEnabled")).toBool());
    }

    emit settingsChanged();
    const bool fa = m_atollSettings && m_atollSettings->language() == QStringLiteral("fa");
    emit toastNotification(fa ? QStringLiteral("تنظیمات آتنا ذخیره شد.") : QStringLiteral("Atena settings saved."), false);

    if (m_ollamaUrl != prevUrl || !m_isOnline) {
        refreshModels();
    }
}

} // namespace atena
