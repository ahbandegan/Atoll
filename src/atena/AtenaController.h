#pragma once

#include "atena/core/AttachmentManager.h"
#include "atena/core/OllamaClient.h"
#include "atena/core/TextDirectionHelper.h"
#include "atena/data/DatabaseManager.h"
#include "atena/models/ConversationListModel.h"
#include "atena/models/MessageListModel.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace Atoll {
class SettingsManager;
class AppController;
}

namespace atena {

class AtenaController : public QObject {
    Q_OBJECT

    Q_PROPERTY(ConversationListModel *conversationModel READ conversationModel CONSTANT)
    Q_PROPERTY(MessageListModel *messageModel READ messageModel CONSTANT)
    Q_PROPERTY(AttachmentManager *attachmentManager READ attachmentManager CONSTANT)
    Q_PROPERTY(TextDirectionHelper *textDirectionHelper READ textDirectionHelper CONSTANT)

    Q_PROPERTY(QString currentConversationId READ currentConversationId NOTIFY currentConversationChanged)
    Q_PROPERTY(QString currentConversationTitle READ currentConversationTitle NOTIFY currentConversationChanged)
    Q_PROPERTY(QVariantList availableModels READ availableModels NOTIFY availableModelsChanged)
    Q_PROPERTY(QString selectedModel READ selectedModel WRITE selectModel NOTIFY selectedModelChanged)
    Q_PROPERTY(QVariantMap currentModelInfo READ currentModelInfo NOTIFY currentModelInfoChanged)

    Q_PROPERTY(bool isOnline READ isOnline NOTIFY connectionStateChanged)
    Q_PROPERTY(bool isCheckingConnection READ isCheckingConnection NOTIFY connectionStateChanged)
    Q_PROPERTY(QString connectionError READ connectionError NOTIFY connectionStateChanged)
    Q_PROPERTY(bool isGenerating READ isGenerating NOTIFY isGeneratingChanged)
    Q_PROPERTY(QString draftText READ draftText WRITE setDraftText NOTIFY draftTextChanged)

    // Settings properties
    Q_PROPERTY(QString ollamaUrl READ ollamaUrl NOTIFY settingsChanged)
    Q_PROPERTY(QString systemPrompt READ systemPrompt NOTIFY settingsChanged)
    Q_PROPERTY(double temperature READ temperature NOTIFY settingsChanged)
    Q_PROPERTY(double topP READ topP NOTIFY settingsChanged)
    Q_PROPERTY(int numCtx READ numCtx NOTIFY settingsChanged)
    Q_PROPERTY(QString keepAlive READ keepAlive NOTIFY settingsChanged)
    Q_PROPERTY(bool thinkingEnabled READ thinkingEnabled WRITE setThinkingEnabled NOTIFY thinkingEnabledChanged)

public:
    explicit AtenaController(Atoll::SettingsManager *atollSettings = nullptr,
                             Atoll::AppController *atollController = nullptr,
                             QObject *parent = nullptr);
    ~AtenaController() override = default;

    bool initialize(const QString &dbPath = QString(), bool autoFetchModels = true);

    ConversationListModel *conversationModel() { return &m_conversationModel; }
    MessageListModel *messageModel() { return &m_messageModel; }
    AttachmentManager *attachmentManager() { return &m_attachmentManager; }
    TextDirectionHelper *textDirectionHelper() { return &m_textDirectionHelper; }

    QString currentConversationId() const { return m_currentConversationId; }
    QString currentConversationTitle() const;
    QVariantList availableModels() const { return m_availableModels; }
    QString selectedModel() const { return m_selectedModel; }
    QVariantMap currentModelInfo() const { return m_currentModelInfo; }

    bool isOnline() const { return m_isOnline; }
    bool isCheckingConnection() const { return m_isCheckingConnection; }
    QString connectionError() const { return m_connectionError; }
    bool isGenerating() const { return m_isGenerating; }
    QString draftText() const { return m_draftText; }
    void setDraftText(const QString &text);

    QString ollamaUrl() const { return m_ollamaUrl; }
    QString systemPrompt() const { return m_systemPrompt; }
    double temperature() const { return m_temperature; }
    double topP() const { return m_topP; }
    int numCtx() const { return m_numCtx; }
    QString keepAlive() const { return m_keepAlive; }
    bool thinkingEnabled() const { return m_thinkingEnabled; }
    void setThinkingEnabled(bool enabled);

    // Actions exposed to QML
    Q_INVOKABLE void refreshModels();
    Q_INVOKABLE void selectModel(const QString &modelName);

    Q_INVOKABLE void newChat();
    Q_INVOKABLE void selectConversation(const QString &conversationId);
    Q_INVOKABLE void renameConversation(const QString &conversationId, const QString &newTitle);
    Q_INVOKABLE void deleteConversation(const QString &conversationId);

    Q_INVOKABLE void sendMessage(const QString &text);
    Q_INVOKABLE void stopGeneration();
    Q_INVOKABLE void regenerateLastResponse();
    Q_INVOKABLE void editAndResend(int messageIndex, const QString &newText);

    Q_INVOKABLE void openAttachmentPicker();
    Q_INVOKABLE void copyToClipboard(const QString &text) const;
    Q_INVOKABLE void saveSettings(const QVariantMap &settings);

    static QString generateTitleFromPrompt(const QString &prompt,
                                           const QVector<AttachmentItem> &attachments = {});

signals:
    void currentConversationChanged();
    void availableModelsChanged();
    void selectedModelChanged();
    void currentModelInfoChanged();
    void connectionStateChanged();
    void isGeneratingChanged();
    void draftTextChanged();
    void settingsChanged();
    void thinkingEnabledChanged();
    void toastNotification(const QString &message, bool isError);

private:
    void loadSettings();
    void startAssistantGeneration();
    void handleTokenReceived(const QString &contentDelta, const QString &thinkingDelta);
    void flushPendingStreamDeltas();
    void handleChatFinished(bool aborted, const QString &errorMessage, const QVariantMap &stats);

    Atoll::SettingsManager *m_atollSettings = nullptr;
    Atoll::AppController *m_atollController = nullptr;

    DatabaseManager m_db;
    OllamaClient m_ollama;
    AttachmentManager m_attachmentManager;
    TextDirectionHelper m_textDirectionHelper;
    ConversationListModel m_conversationModel;
    MessageListModel m_messageModel;

    QString m_currentConversationId;
    QString m_streamingAssistantMsgId;
    QString m_streamingConversationId;
    QString m_draftText;

    QVariantList m_availableModels;
    QString m_selectedModel;
    QVariantMap m_currentModelInfo;

    bool m_isOnline = false;
    bool m_isCheckingConnection = false;
    QString m_connectionError;
    bool m_isGenerating = false;

    // Settings
    QString m_ollamaUrl = QStringLiteral("http://127.0.0.1:11434");
    QString m_systemPrompt;
    double m_temperature = 0.7;
    double m_topP = 0.9;
    int m_numCtx = 8192;
    QString m_keepAlive = QStringLiteral("5m");
    bool m_thinkingEnabled = true;

    // Live thinking timer & smooth streaming frame coalescing
    QElapsedTimer m_thinkingElapsed;
    QTimer m_thinkingTickTimer;
    QTimer m_streamFlushTimer;
    QString m_pendingContentDelta;
    QString m_pendingThinkingDelta;
    qint64 m_thinkingDurationMs = 0;
    bool m_thinkingStarted = false;
    bool m_thinkingActive = false;
};

} // namespace atena
