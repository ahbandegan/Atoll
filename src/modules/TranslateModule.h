#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariantList>

class QNetworkReply;

namespace Atoll {

class SettingsManager;
class AppController;

class TranslateModule : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString sourceLang READ sourceLang WRITE setSourceLang NOTIFY updated)
    Q_PROPERTY(QString targetLang READ targetLang WRITE setTargetLang NOTIFY updated)
    Q_PROPERTY(QString effectiveTargetLang READ effectiveTargetLang NOTIFY updated)
    Q_PROPERTY(QString detectedLang READ detectedLang NOTIFY updated)
    Q_PROPERTY(QString sourceText READ sourceText WRITE setSourceText NOTIFY sourceTextChanged)
    Q_PROPERTY(QString translatedText READ translatedText NOTIFY updated)
    Q_PROPERTY(QString transliteration READ transliteration NOTIFY updated)
    Q_PROPERTY(QString sourceTranslit READ sourceTranslit NOTIFY updated)
    Q_PROPERTY(QString spellSuggestion READ spellSuggestion NOTIFY updated)
    Q_PROPERTY(QVariantList dictionary READ dictionary NOTIFY updated)
    Q_PROPERTY(QVariantList languages READ languages CONSTANT)
    Q_PROPERTY(QVariantList history READ history NOTIFY updated)
    Q_PROPERTY(bool loading READ loading NOTIFY updated)
    Q_PROPERTY(QString errorText READ errorText NOTIFY updated)
    Q_PROPERTY(bool copiedRecently READ copiedRecently NOTIFY updated)
    Q_PROPERTY(bool smartAutoFlip READ smartAutoFlip WRITE setSmartAutoFlip NOTIFY updated)

public:
    TranslateModule(SettingsManager *settings, AppController *controller, QObject *parent = nullptr);
    ~TranslateModule() override;

    QString sourceLang() const;
    void setSourceLang(const QString &code);

    QString targetLang() const;
    void setTargetLang(const QString &code);

    QString effectiveTargetLang() const;
    QString detectedLang() const;

    QString sourceText() const;
    void setSourceText(const QString &text);

    QString translatedText() const;
    QString transliteration() const;
    QString sourceTranslit() const;
    QString spellSuggestion() const;
    QVariantList dictionary() const;
    QVariantList languages() const;
    QVariantList history() const;
    bool loading() const;
    QString errorText() const;
    bool copiedRecently() const;

    bool smartAutoFlip() const;
    void setSmartAutoFlip(bool enabled);

    Q_INVOKABLE void translateNow();
    Q_INVOKABLE void swapLanguages();
    Q_INVOKABLE void pasteAndTranslate();
    Q_INVOKABLE void copyTranslation();
    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE void applySpellSuggestion();
    Q_INVOKABLE void loadHistoryItem(int index);
    Q_INVOKABLE void removeHistoryItem(int index);
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE bool isRtlLang(const QString &code, const QString &sampleText = QString()) const;
    Q_INVOKABLE QString languageName(const QString &code, bool persian) const;
    Q_INVOKABLE QString languageShort(const QString &code) const;

signals:
    void sourceTextChanged();
    void updated();

private:
    void buildLanguages();
    void loadState();
    void saveState() const;
    void loadHistory();
    void saveHistory() const;
    void recordHistory(const QString &srcText, const QString &dstText,
                       const QString &srcLang, const QString &dstLang);
    void performTranslate(const QString &text, const QString &reqSource,
                          const QString &reqTarget, bool allowAutoFlipRetry);
    void abortActiveReply();

    SettingsManager *m_settings = nullptr;
    AppController *m_controller = nullptr;
    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_activeReply;
    QTimer m_debounceTimer;
    QTimer m_copiedTimer;

    QString m_sourceLang = QStringLiteral("auto");
    QString m_targetLang = QStringLiteral("fa");
    QString m_effectiveTargetLang = QStringLiteral("fa");
    QString m_detectedLang;
    QString m_sourceText;
    QString m_translatedText;
    QString m_transliteration;
    QString m_sourceTranslit;
    QString m_spellSuggestion;
    QVariantList m_dictionary;
    QVariantList m_languages;
    QVariantList m_history;
    bool m_loading = false;
    QString m_errorText;
    bool m_copiedRecently = false;
    bool m_smartAutoFlip = true;
    quint64 m_requestSeq = 0;
};

} // namespace Atoll
