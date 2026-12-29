#include "TranslateModule.h"

#include "core/AppController.h"
#include "core/LocalizationManager.h"
#include "core/SettingsManager.h"

#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

namespace Atoll {

namespace {

QString stripHtmlTags(QString s)
{
    static const QRegularExpression tagRe(QStringLiteral("<[^>]*>"));
    s.remove(tagRe);
    s.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    s.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    return s.trimmed();
}

bool codeIsRtl(const QString &code)
{
    const QString lc = code.toLower();
    return lc == QLatin1String("fa") || lc == QLatin1String("ar")
        || lc == QLatin1String("he") || lc == QLatin1String("iw")
        || lc == QLatin1String("ur") || lc == QLatin1String("ps")
        || lc == QLatin1String("ku");
}

} // namespace

TranslateModule::TranslateModule(SettingsManager *settings, AppController *controller, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_controller(controller)
{
    buildLanguages();
    loadState();
    loadHistory();

    m_debounceTimer.setSingleShot(true);
    m_debounceTimer.setInterval(380);
    connect(&m_debounceTimer, &QTimer::timeout, this, &TranslateModule::translateNow);

    m_copiedTimer.setSingleShot(true);
    m_copiedTimer.setInterval(1600);
    connect(&m_copiedTimer, &QTimer::timeout, this, [this]() {
        if (m_copiedRecently) {
            m_copiedRecently = false;
            emit updated();
        }
    });
}

TranslateModule::~TranslateModule()
{
    abortActiveReply();
}

void TranslateModule::buildLanguages()
{
    struct LangDef {
        const char *code;
        const char *shortLbl;
        const char *nameEn;
        const char *nameFa;
        bool rtl;
        bool quick;
    };

    static const LangDef kLangs[] = {
        { "auto",  "AUTO", "Auto Detect", "تشخیص خودکار", false, true  },
        { "fa",    "FA",   "Persian",     "فارسی",        true,  true  },
        { "en",    "EN",   "English",     "انگلیسی",      false, true  },
        { "ar",    "AR",   "Arabic",      "عربی",         true,  true  },
        { "tr",    "TR",   "Turkish",     "ترکی",         false, true  },
        { "de",    "DE",   "German",      "آلمانی",       false, true  },
        { "fr",    "FR",   "French",      "فرانسوی",      false, true  },
        { "es",    "ES",   "Spanish",     "اسپانیایی",    false, true  },
        { "ru",    "RU",   "Russian",     "روسی",         false, true  },
        { "zh-CN", "ZH",   "Chinese",     "چینی",         false, false },
        { "ja",    "JA",   "Japanese",    "ژاپنی",        false, false },
        { "ko",    "KO",   "Korean",      "کره‌ای",        false, false },
        { "it",    "IT",   "Italian",     "ایتالیایی",    false, false },
        { "pt",    "PT",   "Portuguese",  "پرتغالی",      false, false },
        { "hi",    "HI",   "Hindi",       "هندی",         false, false },
        { "nl",    "NL",   "Dutch",       "هلندی",        false, false },
        { "sv",    "SV",   "Swedish",     "سوئدی",        false, false },
        { "pl",    "PL",   "Polish",      "لهستانی",      false, false },
        { "uk",    "UK",   "Ukrainian",   "اوکراینی",     false, false },
        { "ur",    "UR",   "Urdu",        "اردو",         true,  false },
    };

    m_languages.clear();
    for (const auto &l : kLangs) {
        QVariantMap m;
        m["code"] = QString::fromLatin1(l.code);
        m["short"] = QString::fromLatin1(l.shortLbl);
        m["nameEn"] = QString::fromUtf8(l.nameEn);
        m["nameFa"] = QString::fromUtf8(l.nameFa);
        m["rtl"] = l.rtl;
        m["quick"] = l.quick;
        m_languages.append(m);
    }
}

void TranslateModule::loadState()
{
    if (!m_settings) return;
    QFile f(m_settings->dataDir() + QStringLiteral("/translate_state.json"));
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto obj = QJsonDocument::fromJson(f.readAll()).object();
    const QString src = obj.value(QStringLiteral("sourceLang")).toString();
    const QString dst = obj.value(QStringLiteral("targetLang")).toString();
    if (!src.isEmpty()) m_sourceLang = src;
    if (!dst.isEmpty() && dst != QLatin1String("auto")) m_targetLang = dst;
    m_effectiveTargetLang = m_targetLang;
    if (obj.contains(QStringLiteral("smartAutoFlip")))
        m_smartAutoFlip = obj.value(QStringLiteral("smartAutoFlip")).toBool(true);
}

void TranslateModule::saveState() const
{
    if (!m_settings) return;
    QFile f(m_settings->dataDir() + QStringLiteral("/translate_state.json"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    QJsonObject obj;
    obj["sourceLang"] = m_sourceLang;
    obj["targetLang"] = m_targetLang;
    obj["smartAutoFlip"] = m_smartAutoFlip;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void TranslateModule::loadHistory()
{
    if (!m_settings) return;
    QFile f(m_settings->dataDir() + QStringLiteral("/translate_history.json"));
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto arr = QJsonDocument::fromJson(f.readAll()).array();
    m_history.clear();
    for (const auto &v : arr) {
        const auto o = v.toObject();
        if (o.value("sourceText").toString().isEmpty()) continue;
        QVariantMap m;
        m["sourceText"] = o.value("sourceText").toString();
        m["translatedText"] = o.value("translatedText").toString();
        m["sourceLang"] = o.value("sourceLang").toString(QStringLiteral("auto"));
        m["targetLang"] = o.value("targetLang").toString(QStringLiteral("fa"));
        m["timeText"] = o.value("timeText").toString();
        m_history.append(m);
        if (m_history.size() >= 25) break;
    }
}

void TranslateModule::saveHistory() const
{
    if (!m_settings) return;
    QFile f(m_settings->dataDir() + QStringLiteral("/translate_history.json"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    QJsonArray arr;
    for (const auto &v : m_history) {
        const auto m = v.toMap();
        QJsonObject o;
        o["sourceText"] = m.value("sourceText").toString();
        o["translatedText"] = m.value("translatedText").toString();
        o["sourceLang"] = m.value("sourceLang").toString();
        o["targetLang"] = m.value("targetLang").toString();
        o["timeText"] = m.value("timeText").toString();
        arr.append(o);
    }
    f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

void TranslateModule::recordHistory(const QString &srcText, const QString &dstText,
                                    const QString &srcLang, const QString &dstLang)
{
    const QString cleanSrc = srcText.trimmed();
    const QString cleanDst = dstText.trimmed();
    if (cleanSrc.isEmpty() || cleanDst.isEmpty() || cleanSrc == cleanDst)
        return;

    // Remove duplicate entry if already present
    for (int i = m_history.size() - 1; i >= 0; --i) {
        const auto m = m_history.at(i).toMap();
        if (m.value("sourceText").toString() == cleanSrc && m.value("targetLang").toString() == dstLang) {
            m_history.removeAt(i);
        }
    }

    QVariantMap item;
    item["sourceText"] = cleanSrc;
    item["translatedText"] = cleanDst;
    item["sourceLang"] = srcLang.isEmpty() ? QStringLiteral("auto") : srcLang;
    item["targetLang"] = dstLang;
    item["timeText"] = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm"));
    m_history.prepend(item);
    while (m_history.size() > 25)
        m_history.removeLast();
    saveHistory();
}

QString TranslateModule::sourceLang() const { return m_sourceLang; }
void TranslateModule::setSourceLang(const QString &code)
{
    if (code.isEmpty() || m_sourceLang == code) return;
    if (code != QLatin1String("auto") && code == m_targetLang) {
        // Flip target automatically when user sets source == target
        m_targetLang = (m_sourceLang != QLatin1String("auto")) ? m_sourceLang
                                                               : (code == QLatin1String("fa") ? QStringLiteral("en") : QStringLiteral("fa"));
    }
    m_sourceLang = code;
    m_effectiveTargetLang = m_targetLang;
    saveState();
    emit updated();
    if (!m_sourceText.trimmed().isEmpty())
        translateNow();
}

QString TranslateModule::targetLang() const { return m_targetLang; }
void TranslateModule::setTargetLang(const QString &code)
{
    if (code.isEmpty() || code == QLatin1String("auto") || m_targetLang == code) return;
    if (m_sourceLang != QLatin1String("auto") && m_sourceLang == code) {
        m_sourceLang = m_targetLang;
    }
    m_targetLang = code;
    m_effectiveTargetLang = m_targetLang;
    saveState();
    emit updated();
    if (!m_sourceText.trimmed().isEmpty())
        translateNow();
}

QString TranslateModule::effectiveTargetLang() const { return m_effectiveTargetLang; }
QString TranslateModule::detectedLang() const { return m_detectedLang; }

QString TranslateModule::sourceText() const { return m_sourceText; }
void TranslateModule::setSourceText(const QString &text)
{
    const QString clipped = (text.size() > 5000) ? text.left(5000) : text;
    if (m_sourceText == clipped) return;
    m_sourceText = clipped;
    emit sourceTextChanged();

    if (m_sourceText.trimmed().isEmpty()) {
        m_debounceTimer.stop();
        abortActiveReply();
        m_translatedText.clear();
        m_transliteration.clear();
        m_sourceTranslit.clear();
        m_spellSuggestion.clear();
        m_dictionary.clear();
        m_detectedLang.clear();
        m_errorText.clear();
        m_effectiveTargetLang = m_targetLang;
        m_loading = false;
        emit updated();
        return;
    }

    m_errorText.clear();
    m_debounceTimer.start();
}

QString TranslateModule::translatedText() const { return m_translatedText; }
QString TranslateModule::transliteration() const { return m_transliteration; }
QString TranslateModule::sourceTranslit() const { return m_sourceTranslit; }
QString TranslateModule::spellSuggestion() const { return m_spellSuggestion; }
QVariantList TranslateModule::dictionary() const { return m_dictionary; }
QVariantList TranslateModule::languages() const { return m_languages; }
QVariantList TranslateModule::history() const { return m_history; }
bool TranslateModule::loading() const { return m_loading; }
QString TranslateModule::errorText() const { return m_errorText; }
bool TranslateModule::copiedRecently() const { return m_copiedRecently; }

bool TranslateModule::smartAutoFlip() const { return m_smartAutoFlip; }
void TranslateModule::setSmartAutoFlip(bool enabled)
{
    if (m_smartAutoFlip == enabled) return;
    m_smartAutoFlip = enabled;
    saveState();
    emit updated();
    if (!m_sourceText.trimmed().isEmpty())
        translateNow();
}

void TranslateModule::abortActiveReply()
{
    if (m_activeReply) {
        QNetworkReply *old = m_activeReply;
        m_activeReply = nullptr;
        old->disconnect(this);
        old->abort();
        old->deleteLater();
    }
}

void TranslateModule::translateNow()
{
    m_debounceTimer.stop();
    const QString text = m_sourceText.trimmed();
    if (text.isEmpty()) {
        abortActiveReply();
        m_loading = false;
        emit updated();
        return;
    }

    QString reqTarget = m_targetLang;
    // Fast client-side pre-flip for bilingual Persian <-> English when source is Auto
    if (m_sourceLang == QLatin1String("auto") && m_smartAutoFlip) {
        if (reqTarget == QLatin1String("fa") && LocalizationManager::containsPersian(text))
            reqTarget = QStringLiteral("en");
    }

    performTranslate(text, m_sourceLang, reqTarget, true);
}

void TranslateModule::performTranslate(const QString &text, const QString &reqSource,
                                       const QString &reqTarget, bool allowAutoFlipRetry)
{
    abortActiveReply();

    const quint64 seq = ++m_requestSeq;
    m_loading = true;
    m_errorText.clear();
    m_effectiveTargetLang = reqTarget;
    emit updated();

    QUrl url(QStringLiteral("https://translate.googleapis.com/translate_a/single"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client"), QStringLiteral("gtx"));
    query.addQueryItem(QStringLiteral("sl"), reqSource);
    query.addQueryItem(QStringLiteral("tl"), reqTarget);
    query.addQueryItem(QStringLiteral("hl"), QStringLiteral("en"));
    query.addQueryItem(QStringLiteral("dt"), QStringLiteral("t"));
    query.addQueryItem(QStringLiteral("dt"), QStringLiteral("bd"));
    query.addQueryItem(QStringLiteral("dt"), QStringLiteral("rm"));
    query.addQueryItem(QStringLiteral("dt"), QStringLiteral("qca"));
    query.addQueryItem(QStringLiteral("dj"), QStringLiteral("1"));
    url.setQuery(query);

    QNetworkRequest req(url);
    req.setTransferTimeout(10000);
    req.setHeader(QNetworkRequest::ContentTypeHeader,
                  QStringLiteral("application/x-www-form-urlencoded; charset=UTF-8"));
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) Atoll/1.0"));

    const QByteArray body = QByteArrayLiteral("q=") + QUrl::toPercentEncoding(text);
    QNetworkReply *reply = m_nam.post(req, body);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this,
            [this, reply, seq, text, reqSource, reqTarget, allowAutoFlipRetry]() {
        const bool isCurrent = (seq == m_requestSeq && reply == m_activeReply);
        if (reply == m_activeReply)
            m_activeReply = nullptr;

        const auto netErr = reply->error();
        const QString errStr = reply->errorString();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();

        if (!isCurrent)
            return;

        if (netErr != QNetworkReply::NoError) {
            m_loading = false;
            m_errorText = errStr.isEmpty() ? QStringLiteral("Network error") : errStr;
            emit updated();
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(payload);
        if (!doc.isObject()) {
            m_loading = false;
            m_errorText = QStringLiteral("Invalid response from Google Translate");
            emit updated();
            return;
        }

        const QJsonObject obj = doc.object();
        const QString detected = obj.value(QStringLiteral("src")).toString();

        // If Auto Detect matched the target language (e.g. target=EN and user typed English), auto-flip once!
        if (reqSource == QLatin1String("auto") && m_smartAutoFlip && allowAutoFlipRetry
            && !detected.isEmpty() && detected.compare(reqTarget, Qt::CaseInsensitive) == 0) {
            const QString flipped = (reqTarget == QLatin1String("fa"))
                                        ? QStringLiteral("en")
                                        : QStringLiteral("fa");
            performTranslate(text, reqSource, flipped, false);
            return;
        }

        QString translated;
        QString translit;
        QString srcTranslit;
        const QJsonArray sentences = obj.value(QStringLiteral("sentences")).toArray();
        for (const auto &sv : sentences) {
            const auto so = sv.toObject();
            if (so.contains(QStringLiteral("trans")))
                translated += so.value(QStringLiteral("trans")).toString();
            if (so.contains(QStringLiteral("translit")) && translit.isEmpty())
                translit = so.value(QStringLiteral("translit")).toString();
            if (so.contains(QStringLiteral("src_translit")) && srcTranslit.isEmpty())
                srcTranslit = so.value(QStringLiteral("src_translit")).toString();
        }

        QString spellSug;
        const QJsonObject spellObj = obj.value(QStringLiteral("spell")).toObject();
        if (spellObj.contains(QStringLiteral("spell_res"))) {
            const QString cleaned = stripHtmlTags(spellObj.value(QStringLiteral("spell_res")).toString());
            if (!cleaned.isEmpty() && cleaned.compare(text, Qt::CaseInsensitive) != 0)
                spellSug = cleaned;
        }

        QVariantList dictList;
        const QJsonArray dictArr = obj.value(QStringLiteral("dict")).toArray();
        for (const auto &dv : dictArr) {
            const auto dobj = dv.toObject();
            const QString pos = dobj.value(QStringLiteral("pos")).toString();
            const QJsonArray termsArr = dobj.value(QStringLiteral("terms")).toArray();
            QStringList terms;
            for (const auto &tv : termsArr) {
                const QString t = tv.toString().trimmed();
                if (!t.isEmpty() && !terms.contains(t))
                    terms.append(t);
                if (terms.size() >= 6) break;
            }
            if (!terms.isEmpty()) {
                QVariantMap dm;
                dm["pos"] = pos;
                dm["terms"] = terms;
                dictList.append(dm);
            }
            if (dictList.size() >= 4) break;
        }

        m_loading = false;
        m_errorText.clear();
        m_detectedLang = detected;
        m_effectiveTargetLang = reqTarget;
        m_translatedText = translated;
        m_transliteration = translit;
        m_sourceTranslit = srcTranslit;
        m_spellSuggestion = spellSug;
        m_dictionary = dictList;

        recordHistory(text, translated, detected.isEmpty() ? reqSource : detected, reqTarget);
        emit updated();
    });
}

void TranslateModule::swapLanguages()
{
    QString newSource = m_effectiveTargetLang.isEmpty() ? m_targetLang : m_effectiveTargetLang;
    QString newTarget;
    if (m_sourceLang != QLatin1String("auto")) {
        newTarget = m_sourceLang;
    } else if (!m_detectedLang.isEmpty() && m_detectedLang != newSource) {
        newTarget = m_detectedLang;
    } else {
        newTarget = (newSource == QLatin1String("fa")) ? QStringLiteral("en") : QStringLiteral("fa");
    }

    m_sourceLang = newSource;
    m_targetLang = newTarget;
    m_effectiveTargetLang = newTarget;
    saveState();

    const QString prevTranslated = m_translatedText;
    if (!prevTranslated.trimmed().isEmpty()) {
        m_sourceText = prevTranslated;
        emit sourceTextChanged();
        emit updated();
        translateNow();
    } else {
        emit updated();
    }
}

void TranslateModule::pasteAndTranslate()
{
    if (auto *cb = QGuiApplication::clipboard()) {
        const QString txt = cb->text().trimmed();
        if (!txt.isEmpty()) {
            m_sourceText = (txt.size() > 5000) ? txt.left(5000) : txt;
            emit sourceTextChanged();
            translateNow();
        }
    }
}

void TranslateModule::copyTranslation()
{
    copyText(m_translatedText);
}

void TranslateModule::copyText(const QString &text)
{
    if (text.isEmpty()) return;
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        m_copiedRecently = true;
        m_copiedTimer.start();
        emit updated();
    }
}

void TranslateModule::clearAll()
{
    m_debounceTimer.stop();
    abortActiveReply();
    const bool hadSource = !m_sourceText.isEmpty();
    m_sourceText.clear();
    m_translatedText.clear();
    m_transliteration.clear();
    m_sourceTranslit.clear();
    m_spellSuggestion.clear();
    m_dictionary.clear();
    m_detectedLang.clear();
    m_errorText.clear();
    m_effectiveTargetLang = m_targetLang;
    m_loading = false;
    if (hadSource)
        emit sourceTextChanged();
    emit updated();
}

void TranslateModule::applySpellSuggestion()
{
    if (m_spellSuggestion.isEmpty()) return;
    m_sourceText = m_spellSuggestion;
    m_spellSuggestion.clear();
    emit sourceTextChanged();
    translateNow();
}

void TranslateModule::loadHistoryItem(int index)
{
    if (index < 0 || index >= m_history.size()) return;
    const auto m = m_history.at(index).toMap();
    const QString src = m.value("sourceLang").toString();
    const QString dst = m.value("targetLang").toString();
    if (!src.isEmpty()) m_sourceLang = src;
    if (!dst.isEmpty() && dst != QLatin1String("auto")) {
        m_targetLang = dst;
        m_effectiveTargetLang = dst;
    }
    m_sourceText = m.value("sourceText").toString();
    m_translatedText = m.value("translatedText").toString();
    m_detectedLang = src;
    m_errorText.clear();
    saveState();
    emit sourceTextChanged();
    emit updated();
    translateNow();
}

void TranslateModule::removeHistoryItem(int index)
{
    if (index < 0 || index >= m_history.size()) return;
    m_history.removeAt(index);
    saveHistory();
    emit updated();
}

void TranslateModule::clearHistory()
{
    if (m_history.isEmpty()) return;
    m_history.clear();
    saveHistory();
    emit updated();
}

bool TranslateModule::isRtlLang(const QString &code, const QString &sampleText) const
{
    if (codeIsRtl(code))
        return true;
    if (!sampleText.isEmpty() && LocalizationManager::containsPersian(sampleText))
        return true;
    return false;
}

QString TranslateModule::languageName(const QString &code, bool persian) const
{
    for (const auto &v : m_languages) {
        const auto m = v.toMap();
        if (m.value("code").toString().compare(code, Qt::CaseInsensitive) == 0)
            return m.value(persian ? "nameFa" : "nameEn").toString();
    }
    return code.toUpper();
}

QString TranslateModule::languageShort(const QString &code) const
{
    for (const auto &v : m_languages) {
        const auto m = v.toMap();
        if (m.value("code").toString().compare(code, Qt::CaseInsensitive) == 0)
            return m.value("short").toString();
    }
    return code.left(2).toUpper();
}

} // namespace Atoll
