#pragma once

#include <QObject>
#include <QString>

namespace atena {

class TextDirectionHelper : public QObject {
    Q_OBJECT

public:
    explicit TextDirectionHelper(QObject *parent = nullptr);

    static bool detectRtl(const QString &text);
    static bool hasRtlCharacters(const QString &text);

    Q_INVOKABLE bool isRtl(const QString &text) const;
    Q_INVOKABLE int layoutDirection(const QString &text) const;
    Q_INVOKABLE int textAlignment(const QString &text) const;
    Q_INVOKABLE bool containsRtl(const QString &text) const;
};

} // namespace atena
