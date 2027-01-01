#include "StreamParser.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace atena {

namespace {

constexpr QStringView kOpenTag = u"<think>";
constexpr QStringView kCloseTag = u"</think>";

// Returns the length of the longest suffix of `text` that is a proper prefix of `tag`.
qsizetype trailingPartialTagMatch(QStringView text, QStringView tag) {
    const qsizetype maxLen = std::min(text.size(), tag.size() - 1);
    for (qsizetype len = maxLen; len > 0; --len) {
        if (text.endsWith(tag.left(len))) {
            return len;
        }
    }
    return 0;
}

} // namespace

void StreamParser::reset() {
    m_lineBuffer.clear();
    m_tagBuffer.clear();
    m_inThinkTag = false;
    m_trimLeadingAfterThink = false;
}

QVector<StreamEvent> StreamParser::feed(const QByteArray &chunk) {
    QVector<StreamEvent> events;
    if (chunk.isEmpty()) {
        return events;
    }

    m_lineBuffer.append(chunk);

    qsizetype newlineIdx = -1;
    while ((newlineIdx = m_lineBuffer.indexOf('\n')) != -1) {
        const QByteArray line = m_lineBuffer.left(newlineIdx).trimmed();
        m_lineBuffer.remove(0, newlineIdx + 1);
        if (!line.isEmpty()) {
            parseNdjsonLine(line, events);
        }
    }

    return events;
}

QVector<StreamEvent> StreamParser::flush() {
    QVector<StreamEvent> events;

    const QByteArray remaining = m_lineBuffer.trimmed();
    m_lineBuffer.clear();
    if (!remaining.isEmpty()) {
        parseNdjsonLine(remaining, events);
    }

    if (!m_tagBuffer.isEmpty()) {
        StreamEvent ev;
        processInlineContent(QString(), ev.contentDelta, ev.thinkingDelta, true);
        if (!ev.contentDelta.isEmpty() || !ev.thinkingDelta.isEmpty()) {
            events.push_back(std::move(ev));
        }
    }

    return events;
}

void StreamParser::parseNdjsonLine(const QByteArray &line, QVector<StreamEvent> &outEvents) {
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        return;
    }

    const QJsonObject obj = doc.object();
    StreamEvent ev;

    if (obj.contains(QStringLiteral("error"))) {
        ev.error = obj.value(QStringLiteral("error")).toString();
        ev.done = true;
        outEvents.push_back(std::move(ev));
        return;
    }

    if (obj.contains(QStringLiteral("message")) && obj.value(QStringLiteral("message")).isObject()) {
        const QJsonObject msg = obj.value(QStringLiteral("message")).toObject();

        // Native Ollama thinking field (e.g., DeepSeek-R1, Qwen3)
        if (msg.contains(QStringLiteral("thinking"))) {
            ev.thinkingDelta += msg.value(QStringLiteral("thinking")).toString();
        }

        // Content field (may also contain inline <think>...</think> blocks)
        const QString rawContent = msg.value(QStringLiteral("content")).toString();
        if (!rawContent.isEmpty()) {
            processInlineContent(rawContent, ev.contentDelta, ev.thinkingDelta, false);
        }
    } else if (obj.contains(QStringLiteral("response"))) {
        // Fallback for /api/generate compatibility if ever used
        const QString rawContent = obj.value(QStringLiteral("response")).toString();
        if (!rawContent.isEmpty()) {
            processInlineContent(rawContent, ev.contentDelta, ev.thinkingDelta, false);
        }
    }

    ev.done = obj.value(QStringLiteral("done")).toBool(false);
    if (ev.done) {
        ev.doneReason = obj.value(QStringLiteral("done_reason")).toString();
        ev.evalCount = obj.value(QStringLiteral("eval_count")).toInteger(0);
        ev.evalDurationNs = obj.value(QStringLiteral("eval_duration")).toInteger(0);
        ev.promptEvalCount = obj.value(QStringLiteral("prompt_eval_count")).toInteger(0);

        if (!m_tagBuffer.isEmpty()) {
            processInlineContent(QString(), ev.contentDelta, ev.thinkingDelta, true);
        }
    }

    if (!ev.contentDelta.isEmpty() || !ev.thinkingDelta.isEmpty() || ev.done || !ev.error.isEmpty()) {
        outEvents.push_back(std::move(ev));
    }
}

void StreamParser::processInlineContent(const QString &text,
                                        QString &contentOut,
                                        QString &thinkingOut,
                                        bool isFinalFlush) {
    m_tagBuffer.append(text);

    while (!m_tagBuffer.isEmpty()) {
        if (!m_inThinkTag) {
            const qsizetype openIdx = m_tagBuffer.indexOf(kOpenTag);
            if (openIdx != -1) {
                QString before = m_tagBuffer.left(openIdx);
                if (m_trimLeadingAfterThink) {
                    qsizetype i = 0;
                    while (i < before.size() && (before[i] == QLatin1Char('\n') || before[i] == QLatin1Char('\r'))) {
                        ++i;
                    }
                    before.remove(0, i);
                    if (!before.isEmpty()) {
                        m_trimLeadingAfterThink = false;
                    }
                }
                contentOut.append(before);
                m_tagBuffer.remove(0, openIdx + kOpenTag.size());
                m_inThinkTag = true;
                continue;
            }

            if (isFinalFlush) {
                QString rem = std::move(m_tagBuffer);
                m_tagBuffer.clear();
                if (m_trimLeadingAfterThink) {
                    qsizetype i = 0;
                    while (i < rem.size() && (rem[i] == QLatin1Char('\n') || rem[i] == QLatin1Char('\r'))) {
                        ++i;
                    }
                    rem.remove(0, i);
                    if (!rem.isEmpty()) {
                        m_trimLeadingAfterThink = false;
                    }
                }
                contentOut.append(rem);
                break;
            }

            const qsizetype partial = trailingPartialTagMatch(m_tagBuffer, kOpenTag);
            const qsizetype emitLen = m_tagBuffer.size() - partial;
            if (emitLen > 0) {
                QString safePart = m_tagBuffer.left(emitLen);
                m_tagBuffer.remove(0, emitLen);
                if (m_trimLeadingAfterThink) {
                    qsizetype i = 0;
                    while (i < safePart.size() &&
                           (safePart[i] == QLatin1Char('\n') || safePart[i] == QLatin1Char('\r'))) {
                        ++i;
                    }
                    safePart.remove(0, i);
                    if (!safePart.isEmpty()) {
                        m_trimLeadingAfterThink = false;
                    }
                }
                contentOut.append(safePart);
            }
            break;
        } else {
            const qsizetype closeIdx = m_tagBuffer.indexOf(kCloseTag);
            if (closeIdx != -1) {
                thinkingOut.append(m_tagBuffer.left(closeIdx));
                m_tagBuffer.remove(0, closeIdx + kCloseTag.size());
                m_inThinkTag = false;
                m_trimLeadingAfterThink = true;
                continue;
            }

            if (isFinalFlush) {
                thinkingOut.append(m_tagBuffer);
                m_tagBuffer.clear();
                break;
            }

            const qsizetype partial = trailingPartialTagMatch(m_tagBuffer, kCloseTag);
            const qsizetype emitLen = m_tagBuffer.size() - partial;
            if (emitLen > 0) {
                thinkingOut.append(m_tagBuffer.left(emitLen));
                m_tagBuffer.remove(0, emitLen);
            }
            break;
        }
    }
}

} // namespace atena
