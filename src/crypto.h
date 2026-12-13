#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

// AES-256-GCM with PBKDF2-SHA256 key derivation, through OpenSSL's libcrypto.
// Sealed strings are self-describing:
//   tm1:<salt b64>:<nonce + ciphertext + tag, b64>
// so any device that knows the passphrase can open them, whichever device
// sealed them, without sharing a salt through the sync channel.
namespace Crypto {

constexpr int kIterations = 600000; // OWASP 2023 guidance for PBKDF2-SHA256.

QByteArray randomBytes(int count);
QByteArray deriveKey(const QByteArray &secret, const QByteArray &salt, int iterations = kIterations);
// Raw AEAD: returns nonce(12) | ciphertext | tag(16), or empty on failure.
QByteArray encrypt(const QByteArray &key, const QByteArray &plain, const QByteArray &aad = {});
bool decrypt(const QByteArray &key, const QByteArray &sealed, QByteArray *plain, const QByteArray &aad = {});
QByteArray hmacSha256(const QByteArray &key, const QByteArray &data);
QByteArray sha256(const QByteArray &data);

bool isSealed(const QString &text);

} // namespace Crypto

// The journal vault: holds derived keys in memory while unlocked.
class Vault {
public:
    bool unlocked() const { return !m_passphrase.isEmpty(); }
    // Verifies the passphrase against a known sealed sample (if any) and keeps
    // it in memory. Returns false for a wrong passphrase.
    bool unlock(const QString &passphrase, const QString &sample = {});
    void lock();

    QString seal(const QString &plain);
    // Opens a sealed string; false when locked or the key does not fit.
    bool open(const QString &sealed, QString *plain);

    // Iterations are lowered by tests so they run quickly.
    void setIterations(int iterations) { m_iterations = iterations; }

private:
    QByteArray keyFor(const QByteArray &salt);

    QByteArray m_passphrase;
    QByteArray m_salt; // This device's salt for new seals.
    QHash<QByteArray, QByteArray> m_keys;
    int m_iterations = Crypto::kIterations;
};
