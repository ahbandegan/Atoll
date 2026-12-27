#include "SecurityVault.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSysInfo>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dpapi.h>
#endif

#ifdef ATOLL_HAS_OPENSSL
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

namespace Atoll {

SecurityVault::SecurityVault(const QString &vaultDir, QObject *parent)
    : QObject(parent)
{
    QDir().mkpath(vaultDir);
    m_vaultFile = vaultDir + "/secrets.vault";
}

QString SecurityVault::backendName() const
{
#ifdef Q_OS_WIN
    return QStringLiteral("Windows DPAPI");
#elif defined(ATOLL_HAS_OPENSSL)
    return QStringLiteral("Local AES-256-GCM Vault");
#else
    return QStringLiteral("Local Encrypted Vault");
#endif
}

QByteArray SecurityVault::deriveMachineKey(const QByteArray &salt) const
{
    QByteArray seed = QSysInfo::machineUniqueId();
    if (seed.isEmpty())
        seed = QSysInfo::machineHostName().toUtf8();
    seed.append("|atoll-vault-v1|");
    seed.append(qgetenv("USER"));
    seed.append(qgetenv("USERNAME"));

#ifdef ATOLL_HAS_OPENSSL
    QByteArray key(32, '\0');
    PKCS5_PBKDF2_HMAC(seed.constData(), seed.size(),
                      reinterpret_cast<const unsigned char *>(salt.constData()), salt.size(),
                      100000, EVP_sha256(), 32,
                      reinterpret_cast<unsigned char *>(key.data()));
    return key;
#else
    QByteArray h = seed + salt;
    for (int i = 0; i < 4096; ++i)
        h = QCryptographicHash::hash(h, QCryptographicHash::Sha256);
    return h;
#endif
}

QByteArray SecurityVault::encryptPayload(const QByteArray &plaintext) const
{
#ifdef Q_OS_WIN
    DATA_BLOB inBlob{ static_cast<DWORD>(plaintext.size()),
                      reinterpret_cast<BYTE *>(const_cast<char *>(plaintext.data())) };
    DATA_BLOB outBlob{};
    if (!CryptProtectData(&inBlob, L"AtollVault", nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &outBlob))
        return {};
    QByteArray out(reinterpret_cast<const char *>(outBlob.pbData), static_cast<int>(outBlob.cbData));
    LocalFree(outBlob.pbData);
    return QByteArray("DPAPI1") + out;
#elif defined(ATOLL_HAS_OPENSSL)
    QByteArray salt(16, '\0');
    QByteArray iv(12, '\0');
    RAND_bytes(reinterpret_cast<unsigned char *>(salt.data()), salt.size());
    RAND_bytes(reinterpret_cast<unsigned char *>(iv.data()), iv.size());
    const QByteArray key = deriveMachineKey(salt);

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return {};

    QByteArray cipher(plaintext.size() + 16, '\0');
    int outLen = 0, finLen = 0;
    QByteArray tag(16, '\0');

    bool ok = EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1
        && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, iv.size(), nullptr) == 1
        && EVP_EncryptInit_ex(ctx, nullptr, nullptr,
                            reinterpret_cast<const unsigned char *>(key.constData()),
                            reinterpret_cast<const unsigned char *>(iv.constData())) == 1
        && EVP_EncryptUpdate(ctx, reinterpret_cast<unsigned char *>(cipher.data()), &outLen,
                             reinterpret_cast<const unsigned char *>(plaintext.constData()), plaintext.size()) == 1
        && EVP_EncryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(cipher.data()) + outLen, &finLen) == 1
        && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, tag.size(), tag.data()) == 1;

    EVP_CIPHER_CTX_free(ctx);
    if (!ok) return {};

    cipher.resize(outLen + finLen);
    return QByteArray("AGCM01") + salt + iv + tag + cipher;
#else
    QByteArray salt(16, '\0');
    for (int i = 0; i < salt.size(); ++i)
        salt[i] = static_cast<char>(QRandomGenerator::system()->bounded(256));
    const QByteArray key = deriveMachineKey(salt);
    QByteArray cipher = plaintext;
    for (int i = 0; i < cipher.size(); ++i)
        cipher[i] = cipher[i] ^ key[i % key.size()];
    const QByteArray mac = QCryptographicHash::hash(key + cipher, QCryptographicHash::Sha256);
    return QByteArray("AXOR01") + salt + mac + cipher;
#endif
}

QByteArray SecurityVault::decryptPayload(const QByteArray &blob) const
{
    if (blob.size() < 6)
        return {};
    const QByteArray magic = blob.left(6);

#ifdef Q_OS_WIN
    if (magic == "DPAPI1") {
        const QByteArray raw = blob.mid(6);
        DATA_BLOB inBlob{ static_cast<DWORD>(raw.size()),
                          reinterpret_cast<BYTE *>(const_cast<char *>(raw.data())) };
        DATA_BLOB outBlob{};
        if (!CryptUnprotectData(&inBlob, nullptr, nullptr, nullptr, nullptr,
                                CRYPTPROTECT_UI_FORBIDDEN, &outBlob))
            return {};
        QByteArray out(reinterpret_cast<const char *>(outBlob.pbData), static_cast<int>(outBlob.cbData));
        LocalFree(outBlob.pbData);
        return out;
    }
#endif

#ifdef ATOLL_HAS_OPENSSL
    if (magic == "AGCM01" && blob.size() >= 6 + 16 + 12 + 16) {
        const QByteArray salt = blob.mid(6, 16);
        const QByteArray iv = blob.mid(22, 12);
        const QByteArray tag = blob.mid(34, 16);
        const QByteArray cipher = blob.mid(50);
        const QByteArray key = deriveMachineKey(salt);

        EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
        if (!ctx) return {};

        QByteArray plain(cipher.size(), '\0');
        int outLen = 0, finLen = 0;
        bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1
            && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, iv.size(), nullptr) == 1
            && EVP_DecryptInit_ex(ctx, nullptr, nullptr,
                                reinterpret_cast<const unsigned char *>(key.constData()),
                                reinterpret_cast<const unsigned char *>(iv.constData())) == 1
            && EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char *>(plain.data()), &outLen,
                                 reinterpret_cast<const unsigned char *>(cipher.constData()), cipher.size()) == 1
            && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, tag.size(),
                                   const_cast<char *>(tag.constData())) == 1
            && EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(plain.data()) + outLen, &finLen) == 1;

        EVP_CIPHER_CTX_free(ctx);
        if (!ok) return {};
        plain.resize(outLen + finLen);
        return plain;
    }
#endif

    if (magic == "AXOR01" && blob.size() >= 6 + 16 + 32) {
        const QByteArray salt = blob.mid(6, 16);
        const QByteArray mac = blob.mid(22, 32);
        const QByteArray cipher = blob.mid(54);
        const QByteArray key = deriveMachineKey(salt);
        if (QCryptographicHash::hash(key + cipher, QCryptographicHash::Sha256) != mac)
            return {};
        QByteArray plain = cipher;
        for (int i = 0; i < plain.size(); ++i)
            plain[i] = plain[i] ^ key[i % key.size()];
        return plain;
    }
    return {};
}

bool SecurityVault::loadVaultMap(QHash<QString, QString> &map) const
{
    QFile file(m_vaultFile);
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray plain = decryptPayload(file.readAll());
    if (plain.isEmpty())
        return false;
    const auto doc = QJsonDocument::fromJson(plain);
    if (!doc.isObject())
        return false;
    const auto obj = doc.object();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it)
        map.insert(it.key(), it.value().toString());
    return true;
}

bool SecurityVault::saveVaultMap(const QHash<QString, QString> &map) const
{
    QJsonObject obj;
    for (auto it = map.constBegin(); it != map.constEnd(); ++it)
        obj.insert(it.key(), it.value());
    const QByteArray encrypted = encryptPayload(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    if (encrypted.isEmpty())
        return false;

    QFile file(m_vaultFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(encrypted);
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

bool SecurityVault::storeSecret(const QString &key, const QString &secret)
{
    QHash<QString, QString> map;
    loadVaultMap(map);
    map.insert(key, secret);
    return saveVaultMap(map);
}

QString SecurityVault::loadSecret(const QString &key) const
{
    QHash<QString, QString> map;
    if (!loadVaultMap(map))
        return {};
    return map.value(key);
}

bool SecurityVault::removeSecret(const QString &key)
{
    QHash<QString, QString> map;
    if (!loadVaultMap(map))
        return false;
    map.remove(key);
    return saveVaultMap(map);
}

bool SecurityVault::hasSecret(const QString &key) const
{
    return !loadSecret(key).isEmpty();
}

void SecurityVault::setMemoryToken(const QString &key, const QString &token)
{
    if (token.isEmpty())
        m_memoryTokens.remove(key);
    else
        m_memoryTokens.insert(key, token);
}

QString SecurityVault::memoryToken(const QString &key) const
{
    return m_memoryTokens.value(key);
}

void SecurityVault::clearMemoryTokens()
{
    m_memoryTokens.clear();
}

} // namespace Atoll
