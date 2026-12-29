#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

namespace Atoll {

class SettingsManager;

class LocalizationManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool isPersian READ isPersian NOTIFY languageChanged)
    Q_PROPERTY(bool isRtl READ isRtl NOTIFY languageChanged)
    Q_PROPERTY(bool persianDigits READ persianDigits WRITE setPersianDigits NOTIFY languageChanged)
    Q_PROPERTY(QVariantMap s READ strings NOTIFY languageChanged)

public:
    explicit LocalizationManager(SettingsManager *settings, QObject *parent = nullptr);

    QString language() const;
    void setLanguage(const QString &lang);
    bool isPersian() const;
    bool isRtl() const;
    bool persianDigits() const;
    void setPersianDigits(bool enabled);

    QVariantMap strings() const;

    Q_INVOKABLE QString tr(const QString &key) const;
    Q_INVOKABLE QString digits(const QString &text) const;
    Q_INVOKABLE QString digitsAlwaysFa(const QString &text) const;
    Q_INVOKABLE void toggleLanguage();

    static QString toPersianDigits(const QString &text);
    static bool containsPersian(const QString &text);

signals:
    void languageChanged();

private:
    void rebuildStrings();

    SettingsManager *m_settings = nullptr;
    QVariantMap m_strings;
};

} // namespace Atoll
