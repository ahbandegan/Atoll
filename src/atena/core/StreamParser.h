#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

namespace atena {

struct StreamEvent {
    QString contentDelta;
    QString thinkingDelta;
    bool done = false;
    QString doneReason;
    QString error;
    qint64 evalCount = 0;
    qint64 evalDurationNs = 0;
    qint64 promptEvalCount = 0;
};

class StreamParser {
public:
    StreamParser() = default;

    void reset();

    // Feed raw incoming HTTP chunk bytes; returns zero or more parsed events.
    QVector<StreamEvent> feed(const QByteArray &chunk);

    // Flush any remaining buffered partial line or tag prefix at EOF.
    QVector<StreamEvent> flush();

    bool isInsideThinkTag() const { return m_inThinkTag; }

private:
    void parseNdjsonLine(const QByteArray &line, QVector<StreamEvent> &outEvents);
    void processInlineContent(const QString &text, QString &contentOut, QString &thinkingOut, bool isFinalFlush);

    QByteArray m_lineBuffer;
    QString m_tagBuffer;
    bool m_inThinkTag = false;
    bool m_trimLeadingAfterThink = false;
};

} // namespace atena
