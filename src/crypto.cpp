#include "crypto.h"

#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

namespace Crypto {

QByteArray randomBytes(int count) {
    QByteArray out(count, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char *>(out.data()), count) != 1)
        qFatal("tidemark: the system random number generator failed");
    return out;
}

QByteArray deriveKey(const QByteArray &secret, const QByteArray &salt, int iterations) {
    QByteArray key(32, Qt::Uninitialized);
    PKCS5_PBKDF2_HMAC(secret.constData(), secret.size(), reinterpret_cast<const unsigned char *>(salt.constData()),
                      salt.size(), iterations, EVP_sha256(), key.size(),
                      reinterpret_cast<unsigned char *>(key.data()));
    return key;
}

QByteArray encrypt(const QByteArray &key, const QByteArray &plain, const QByteArray &aad) {
    if (key.size() != 32)
        return {};
    const QByteArray nonce = randomBytes(12);
    QByteArray out(plain.size() + 16, Qt::Uninitialized);
    QByteArray tag(16, Qt::Uninitialized);
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int len = 0, total = 0;
    bool ok = EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
              EVP_EncryptInit_ex(ctx, nullptr, nullptr, reinterpret_cast<const unsigned char *>(key.constData()),
                                 reinterpret_cast<const unsigned char *>(nonce.constData())) == 1;
    if (ok && !aad.isEmpty())
        ok = EVP_EncryptUpdate(ctx, nullptr, &len, reinterpret_cast<const unsigned char *>(aad.constData()),
                               aad.size()) == 1;
    ok = ok && EVP_EncryptUpdate(ctx, reinterpret_cast<unsigned char *>(out.data()), &len,
                                 reinterpret_cast<const unsigned char *>(plain.constData()), plain.size()) == 1;
    total = len;
    ok = ok && EVP_EncryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(out.data()) + total, &len) == 1;
    total += len;
    ok = ok && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, 16, tag.data()) == 1;
    EVP_CIPHER_CTX_free(ctx);
    if (!ok)
        return {};
    out.resize(total);
    return nonce + out + tag;
}

bool decrypt(const QByteArray &key, const QByteArray &sealed, QByteArray *plain, const QByteArray &aad) {
    if (key.size() != 32 || sealed.size() < 28)
        return false;
    const QByteArray nonce = sealed.left(12);
    const QByteArray tag = sealed.right(16);
    const QByteArray body = sealed.mid(12, sealed.size() - 28);
    QByteArray out(body.size() + 16, Qt::Uninitialized);
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int len = 0, total = 0;
    bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
              EVP_DecryptInit_ex(ctx, nullptr, nullptr, reinterpret_cast<const unsigned char *>(key.constData()),
                                 reinterpret_cast<const unsigned char *>(nonce.constData())) == 1;
    if (ok && !aad.isEmpty())
        ok = EVP_DecryptUpdate(ctx, nullptr, &len, reinterpret_cast<const unsigned char *>(aad.constData()),
                               aad.size()) == 1;
    ok = ok && EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char *>(out.data()), &len,
                                 reinterpret_cast<const unsigned char *>(body.constData()), body.size()) == 1;
    total = len;
    ok = ok && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, const_cast<char *>(tag.constData())) == 1;
    // Final fails when the tag does not match: wrong key or tampered data.
    ok = ok && EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(out.data()) + total, &len) == 1;
    total += len;
    EVP_CIPHER_CTX_free(ctx);
    if (!ok)
        return false;
    out.resize(total);
    if (plain)
        *plain = out;
    return true;
}

QByteArray hmacSha256(const QByteArray &key, const QByteArray &data) {
    unsigned int len = 32;
    QByteArray out(32, Qt::Uninitialized);
    HMAC(EVP_sha256(), key.constData(), key.size(), reinterpret_cast<const unsigned char *>(data.constData()),
         data.size(), reinterpret_cast<unsigned char *>(out.data()), &len);
    return out;
}

QByteArray sha256(const QByteArray &data) {
    QByteArray out(32, Qt::Uninitialized);
    SHA256(reinterpret_cast<const unsigned char *>(data.constData()), data.size(),
           reinterpret_cast<unsigned char *>(out.data()));
    return out;
}

bool isSealed(const QString &text) { return text.startsWith("tm1:"); }

} // namespace Crypto

QByteArray Vault::keyFor(const QByteArray &salt) {
    auto it = m_keys.find(salt);
    if (it != m_keys.end())
        return it.value();
    const QByteArray key = Crypto::deriveKey(m_passphrase, salt, m_iterations);
    m_keys.insert(salt, key);
    return key;
}

bool Vault::unlock(const QString &passphrase, const QString &sample) {
    if (passphrase.isEmpty())
        return false;
    m_passphrase = passphrase.toUtf8();
    m_keys.clear();
    if (!sample.isEmpty()) {
        QString ignored;
        if (!open(sample, &ignored)) {
            lock();
            return false;
        }
    }
    if (m_salt.isEmpty())
        m_salt = Crypto::randomBytes(16);
    return true;
}

void Vault::lock() {
    m_passphrase.fill(0);
    m_passphrase.clear();
    for (auto &k : m_keys)
        k.fill(0);
    m_keys.clear();
}

QString Vault::seal(const QString &plain) {
    if (!unlocked())
        return {};
    const QByteArray sealed = Crypto::encrypt(keyFor(m_salt), plain.toUtf8(), "tidemark");
    return QString("tm1:%1:%2").arg(QString::fromLatin1(m_salt.toBase64()), QString::fromLatin1(sealed.toBase64()));
}

bool Vault::open(const QString &sealed, QString *plain) {
    if (!unlocked() || !Crypto::isSealed(sealed))
        return false;
    const QStringList parts = sealed.split(':');
    if (parts.size() != 3)
        return false;
    const QByteArray salt = QByteArray::fromBase64(parts[1].toLatin1());
    QByteArray out;
    if (!Crypto::decrypt(keyFor(salt), QByteArray::fromBase64(parts[2].toLatin1()), &out, "tidemark"))
        return false;
    if (plain)
        *plain = QString::fromUtf8(out);
    return true;
}
