#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>
#include <QVariantList>

#include "httpserver.h"

class Core;

// Peer-to-peer sync and the companion API, on one port.
//
// Desktops in the same "mesh" share a secret. Every sync message between them
// is sealed with AES-256-GCM under a key derived from that secret, so the
// network (or anyone on it) sees only ciphertext, with no server in between.
// Phones and browsers use the companion API with a bearer token instead.
class SyncService : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)

public:
    static constexpr quint16 kDefaultPort = 47390;
    static constexpr quint16 kDiscoveryPort = 47391;

    explicit SyncService(Core *core, QObject *parent = nullptr);

    bool start(QString *error = nullptr);
    void stop();
    bool running() const { return m_server.isListening(); }
    QString status() const { return m_status; }
    quint16 port() const;

    QString meshSecret() const;
    QString createMesh();
    bool joinMesh(const QString &secret, QString *error = nullptr);
    QString companionToken();
    QString rotateCompanionToken();

    QVariantList peers() const;
    void addPeer(const QString &host, quint16 port);
    void removePeer(const QString &deviceId);
    void syncAll();
    void syncWith(const QString &host, quint16 port, int round = 0);

    QStringList addresses() const;
    QString pairingUrl() const;      // tidemark://pair?... for the Android app.
    QString companionUrl() const;    // http://ip:port/#t=... for a browser.
    QString qrDataUrl(const QString &text) const; // PNG via qrencode, or empty.

    // Exposed for tests: the sealed envelope used between peers.
    static QByteArray meshKeyFor(const QString &secret);
    static QByteArray seal(const QByteArray &key, const QString &device, const QByteArray &plain);
    static bool openEnvelope(const QByteArray &key, const QByteArray &envelope, QString *device, QByteArray *plain);

    HttpResponse handle(const HttpRequest &request);

signals:
    void stateChanged();
    void synced(const QString &peerName, int received, int sent);
    void peersChanged();

private:
    HttpResponse handleSync(const HttpRequest &request);
    HttpResponse handleApi(const HttpRequest &request);
    HttpResponse handleStatic(const HttpRequest &request);
    bool authorized(const HttpRequest &request);
    QVariantMap buildBatch(const QString &peerId, qint64 *upto);
    void savePeer(const QVariantMap &peer);
    QVariantMap peer(const QString &deviceId) const;
    void announce();
    void onDatagram();
    void setStatus(const QString &status);

    Core *m_core;
    HttpServer m_server;
    QUdpSocket m_udp;
    QTimer m_announce;
    QTimer m_periodic;
    QNetworkAccessManager m_net;
    QByteArray m_meshKey;
    QString m_status;
    QHash<QString, int> m_failures;
    QElapsedTimer m_clock;
};
