#pragma once

#include <QHash>
#include <QObject>
#include <QString>

namespace Atoll {

// Encrypted local secret storage:
// - Windows: DPAPI (CryptProtectData / CryptUnprotectData)
// - Linux: libsecret (if available at build/runtime) with authenticated OpenSSL AES-256-GCM local vault fallback
// - AI tool sign-in tokens are kept strictly in-memory (read-only cache, never written to disk).
class SecurityVault : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString backendName READ backendName CONSTANT)

public:
    explicit SecurityVault(const QString &vaultDir, QObject *parent = nullptr);

    QString backendName() const;

    // Persistent encrypted secrets (user-entered API keys, IMAP credentials)
    Q_INVOKABLE bool storeSecret(const QString &key, const QString &secret);
    Q_INVOKABLE QString loadSecret(const QString &key) const;
    Q_INVOKABLE bool removeSecret(const QString &key);
    Q_INVOKABLE bool hasSecret(const QString &key) const;

    // Ephemeral in-memory only tokens (for AI tool sign-ins read from local app configs)
    void setMemoryToken(const QString &key, const QString &token);
    QString memoryToken(const QString &key) const;
    void clearMemoryTokens();

private:
    QByteArray deriveMachineKey(const QByteArray &salt) const;
    QByteArray encryptPayload(const QByteArray &plaintext) const;
    QByteArray decryptPayload(const QByteArray &blob) const;
    bool loadVaultMap(QHash<QString, QString> &map) const;
    bool saveVaultMap(const QHash<QString, QString> &map) const;

    QString m_vaultFile;
    QHash<QString, QString> m_memoryTokens;
};

} // namespace Atoll
