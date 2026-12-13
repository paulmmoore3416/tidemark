#include "sync.h"

#include <QCoreApplication>
#include <QFile>
#include <QUrlQuery>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

#include "core.h"
#include "crypto.h"

namespace {

QString base32(const QByteArray &data) {
    static const char *alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; // No I, O, 0, 1.
    QString out;
    int buffer = 0, bits = 0;
    for (unsigned char c : data) {
        buffer = (buffer << 8) | c;
        bits += 8;
        while (bits >= 5) {
            out += alphabet[(buffer >> (bits - 5)) & 31];
            bits -= 5;
        }
    }
    if (bits > 0)
        out += alphabet[(buffer << (5 - bits)) & 31];
    return out;
}

QByteArray toJson(const QVariant &v) { return QJsonDocument::fromVariant(v).toJson(QJsonDocument::Compact); }
QVariantMap fromJson(const QByteArray &b) { return QJsonDocument::fromJson(b).object().toVariantMap(); }

bool constantTimeEquals(const QByteArray &a, const QByteArray &b) {
    if (a.size() != b.size())
        return false;
    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

} // namespace

SyncService::SyncService(Core *core, QObject *parent) : QObject(parent), m_core(core) {
    m_server.setHandler([this](const HttpRequest &r) { return handle(r); });
    m_announce.setInterval(30000);
    connect(&m_announce, &QTimer::timeout, this, &SyncService::announce);
    connect(&m_periodic, &QTimer::timeout, this, &SyncService::syncAll);
    connect(&m_udp, &QUdpSocket::readyRead, this, &SyncService::onDatagram);
    m_clock.start();
    const QString secret = meshSecret();
    if (!secret.isEmpty())
        m_meshKey = meshKeyFor(secret);
}

quint16 SyncService::port() const {
    return quint16(m_core->setting("sync.port", QString::number(kDefaultPort)).toUInt());
}

QByteArray SyncService::meshKeyFor(const QString &secret) {
    QString normalized = secret.toUpper();
    normalized.remove('-').remove(' ');
    if (normalized.startsWith("TM"))
        normalized = normalized.mid(2);
    return Crypto::deriveKey(normalized.toUtf8(), "tidemark-mesh-v1", 200000);
}

QByteArray SyncService::seal(const QByteArray &key, const QString &device, const QByteArray &plain) {
    const QByteArray sealed = Crypto::encrypt(key, plain, device.toUtf8());
    return toJson(QVariantMap{{"v", 1}, {"d", device}, {"c", QString::fromLatin1(sealed.toBase64())}});
}

bool SyncService::openEnvelope(const QByteArray &key, const QByteArray &envelope, QString *device, QByteArray *plain) {
    const QVariantMap m = fromJson(envelope);
    if (m.value("v").toInt() != 1)
        return false;
    const QString d = m.value("d").toString();
    if (!Crypto::decrypt(key, QByteArray::fromBase64(m.value("c").toString().toLatin1()), plain, d.toUtf8()))
        return false;
    if (device)
        *device = d;
    return true;
}

QString SyncService::meshSecret() const { return m_core->setting("sync.mesh_secret"); }

QString SyncService::createMesh() {
    const QString raw = base32(Crypto::randomBytes(20));
    QStringList groups;
    for (int i = 0; i < raw.size(); i += 4)
        groups << raw.mid(i, 4);
    const QString secret = "TM-" + groups.join('-');
    m_core->setSetting("sync.mesh_secret", secret);
    m_meshKey = meshKeyFor(secret);
    emit stateChanged();
    return secret;
}

bool SyncService::joinMesh(const QString &secret, QString *error) {
    QString clean = secret.trimmed().toUpper();
    QString check = clean;
    check.remove('-').remove(' ');
    if (check.startsWith("TM"))
        check = check.mid(2);
    if (check.size() < 24) {
        if (error)
            *error = tr("That doesn't look like a Tidemark mesh code.");
        return false;
    }
    m_core->setSetting("sync.mesh_secret", clean);
    m_meshKey = meshKeyFor(clean);
    emit stateChanged();
    return true;
}

QString SyncService::companionToken() {
    QString token = m_core->setting("companion.token");
    if (token.isEmpty()) {
        // Created on first use, silently: announcing it would re-run the
        // very bindings that asked for it.
        token = QString::fromLatin1(Crypto::randomBytes(24).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
        m_core->setSetting("companion.token", token);
    }
    return token;
}

QString SyncService::rotateCompanionToken() {
    const QString token = QString::fromLatin1(Crypto::randomBytes(24).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    m_core->setSetting("companion.token", token);
    emit stateChanged();
    return token;
}

void SyncService::setStatus(const QString &status) {
    m_status = status;
    emit stateChanged();
}

bool SyncService::start(QString *error) {
    QString e;
    const QHostAddress bind = m_core->setting("sync.bind", "any") == "local" ? QHostAddress::LocalHost : QHostAddress::Any;
    if (!m_server.listen(bind, port(), &e)) {
        setStatus(tr("Could not listen on port %1: %2").arg(port()).arg(e));
        if (error)
            *error = m_status;
        return false;
    }
    m_udp.close();
    if (m_udp.bind(QHostAddress::AnyIPv4, kDiscoveryPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
        m_announce.start();
    announce();
    const int minutes = std::max(1, m_core->setting("sync.interval", "5").toInt());
    m_periodic.start(minutes * 60 * 1000);
    setStatus(tr("Listening on port %1").arg(port()));
    QTimer::singleShot(1500, this, &SyncService::syncAll);
    return true;
}

void SyncService::stop() {
    m_server.close();
    m_udp.close();
    m_announce.stop();
    m_periodic.stop();
    setStatus(tr("Stopped"));
}

QStringList SyncService::addresses() const {
    QStringList out;
    for (const auto &iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp) || (iface.flags() & QNetworkInterface::IsLoopBack))
            continue;
        if (iface.name().startsWith("docker") || iface.name().startsWith("veth") || iface.name().startsWith("podman") ||
            iface.name().startsWith("br-") || iface.name().startsWith("virbr"))
            continue;
        for (const auto &entry : iface.addressEntries())
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol)
                out << entry.ip().toString();
    }
    // Tailscale's 100.x addresses reach the phone from anywhere; list them first.
    std::stable_sort(out.begin(), out.end(), [](const QString &a, const QString &b) {
        return a.startsWith("100.") && !b.startsWith("100.");
    });
    return out;
}

QString SyncService::pairingUrl() const {
    const QString host = m_core->setting("companion.host", addresses().value(0, "127.0.0.1"));
    QUrlQuery q;
    q.addQueryItem("u", QString("http://%1:%2").arg(host).arg(port()));
    q.addQueryItem("t", const_cast<SyncService *>(this)->companionToken());
    q.addQueryItem("n", m_core->store()->deviceName());
    return "tidemark://pair?" + q.toString(QUrl::FullyEncoded);
}

QString SyncService::companionUrl() const {
    const QString host = m_core->setting("companion.host", addresses().value(0, "127.0.0.1"));
    return QString("http://%1:%2/#t=%3").arg(host).arg(port()).arg(const_cast<SyncService *>(this)->companionToken());
}

QString SyncService::qrDataUrl(const QString &text) const {
    const QString qrencode = QStandardPaths::findExecutable("qrencode");
    if (qrencode.isEmpty())
        return {};
    QProcess p;
    p.start(qrencode, {"-t", "PNG", "-s", "8", "-m", "2", "-o", "-", text});
    if (!p.waitForFinished(5000) || p.exitCode() != 0)
        return {};
    return "data:image/png;base64," + QString::fromLatin1(p.readAllStandardOutput().toBase64());
}

// ---------------------------------------------------------------- peers

QVariantList SyncService::peers() const {
    QVariantList out;
    const QVariantMap all = fromJson(m_core->setting("sync.peers", "{}").toUtf8());
    for (const auto &v : all)
        out << v;
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("name").toString() < b.toMap().value("name").toString();
    });
    return out;
}

QVariantMap SyncService::peer(const QString &deviceId) const {
    return fromJson(m_core->setting("sync.peers", "{}").toUtf8()).value(deviceId).toMap();
}

void SyncService::savePeer(const QVariantMap &p) {
    QVariantMap all = fromJson(m_core->setting("sync.peers", "{}").toUtf8());
    const QString id = p.value("id").toString();
    QVariantMap merged = all.value(id).toMap();
    for (auto it = p.begin(); it != p.end(); ++it)
        merged.insert(it.key(), it.value());
    // A peer first added by address is re-keyed once its device id is known.
    for (auto it = all.begin(); it != all.end();) {
        const QVariantMap other = it.value().toMap();
        if (it.key() != id && other.value("pending").toBool() && other.value("host") == merged.value("host") &&
            other.value("port") == merged.value("port"))
            it = all.erase(it);
        else
            ++it;
    }
    merged.remove("pending");
    all.insert(id, merged);
    m_core->setSetting("sync.peers", QString::fromUtf8(toJson(all)));
    emit peersChanged();
}

void SyncService::addPeer(const QString &host, quint16 port) {
    QVariantMap all = fromJson(m_core->setting("sync.peers", "{}").toUtf8());
    const QString key = QString("%1:%2").arg(host).arg(port);
    all.insert(key, QVariantMap{{"id", key}, {"name", host}, {"host", host}, {"port", port}, {"pending", true}});
    m_core->setSetting("sync.peers", QString::fromUtf8(toJson(all)));
    emit peersChanged();
    syncWith(host, port);
}

void SyncService::removePeer(const QString &deviceId) {
    QVariantMap all = fromJson(m_core->setting("sync.peers", "{}").toUtf8());
    all.remove(deviceId);
    m_core->setSetting("sync.peers", QString::fromUtf8(toJson(all)));
    emit peersChanged();
}

void SyncService::syncAll() {
    if (m_meshKey.isEmpty())
        return;
    for (const auto &v : peers()) {
        const QVariantMap p = v.toMap();
        syncWith(p.value("host").toString(), quint16(p.value("port").toUInt()));
    }
}

QVariantMap SyncService::buildBatch(const QString &peerId, qint64 *upto) {
    constexpr int kBatch = 1000;
    const qint64 since = peer(peerId).value("sent").toLongLong();
    const QVariantList raw = m_core->store()->changesSince(since, kBatch, upto);
    QVariantList changes;
    // A row whose last writer is the peer itself is already there (or newer).
    for (const auto &r : raw)
        if (!r.toMap().value("hlc").toString().endsWith("." + peerId))
            changes << r;
    return {{"changes", changes}, {"more", raw.size() >= kBatch}};
}

void SyncService::syncWith(const QString &host, quint16 port, int round) {
    if (m_meshKey.isEmpty()) {
        setStatus(tr("Create or join a mesh before syncing."));
        return;
    }
    QString peerId;
    for (const auto &v : peers()) {
        const QVariantMap p = v.toMap();
        if (p.value("host") == host && p.value("port").toUInt() == port)
            peerId = p.value("id").toString();
    }
    const QVariantMap p = peer(peerId);
    qint64 upto = 0;
    const QVariantMap batch = p.value("pending").toBool() || peerId.isEmpty() ? QVariantMap{{"changes", QVariantList{}}, {"more", true}}
                                                                              : buildBatch(peerId, &upto);
    if (p.value("pending").toBool() || peerId.isEmpty())
        upto = p.value("sent").toLongLong();
    const QVariantMap request{{"device", m_core->store()->deviceId()},
                              {"name", m_core->store()->deviceName()},
                              {"port", this->port()},
                              {"recv", p.value("recv").toLongLong()},
                              {"changes", batch.value("changes")},
                              {"upto", upto}};
    QNetworkRequest req(QUrl(QString("http://%1:%2/sync/exchange").arg(host).arg(port)));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(20000);
    QNetworkReply *reply = m_net.post(req, seal(m_meshKey, m_core->store()->deviceId(), toJson(request)));
    const bool myMore = batch.value("more").toBool();
    const int sentCount = batch.value("changes").toList().size();
    connect(reply, &QNetworkReply::finished, this, [this, reply, host, port, round, myMore, sentCount, peerId] {
        reply->deleteLater();
        const QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            if (!peerId.isEmpty())
                savePeer({{"id", peerId}, {"last_error", reply->errorString()}});
            setStatus(tr("Sync with %1 failed: %2").arg(host, reply->errorString()));
            return;
        }
        QString device;
        QByteArray plain;
        if (!openEnvelope(m_meshKey, data, &device, &plain)) {
            setStatus(tr("%1 is not in this mesh (the codes differ).").arg(host));
            return;
        }
        const QVariantMap response = fromJson(plain);
        const int received = m_core->store()->applyRemote(response.value("changes").toList());
        savePeer({{"id", device},
                  {"name", response.value("name")},
                  {"host", host},
                  {"port", port},
                  {"recv", response.value("upto")},
                  {"sent", response.value("ack")},
                  {"last_sync", Store::nowIso()},
                  {"last_error", QString()}});
        emit synced(response.value("name").toString(), received, sentCount);
        setStatus(tr("Synced with %1").arg(response.value("name").toString()));
        if ((myMore || response.value("more").toBool()) && round < 50)
            syncWith(host, port, round + 1);
    });
}

void SyncService::announce() {
    if (m_meshKey.isEmpty() || !m_udp.isOpen())
        return;
    const QByteArray meshId = Crypto::sha256(m_meshKey).toHex().left(16);
    const QByteArray message = toJson(QVariantMap{{"app", "tidemark"}, {"mesh", QString::fromLatin1(meshId)},
                                                  {"device", m_core->store()->deviceId()},
                                                  {"name", m_core->store()->deviceName()}, {"port", port()}});
    m_udp.writeDatagram(message, QHostAddress::Broadcast, kDiscoveryPort);
}

void SyncService::onDatagram() {
    while (m_udp.hasPendingDatagrams()) {
        QByteArray data(int(m_udp.pendingDatagramSize()), Qt::Uninitialized);
        QHostAddress sender;
        m_udp.readDatagram(data.data(), data.size(), &sender);
        const QVariantMap m = fromJson(data);
        if (m.value("app") != "tidemark" || m_meshKey.isEmpty())
            continue;
        if (m.value("mesh").toString().toLatin1() != Crypto::sha256(m_meshKey).toHex().left(16))
            continue;
        const QString device = m.value("device").toString();
        if (device == m_core->store()->deviceId() || device.isEmpty())
            continue;
        const QString host = QHostAddress(sender.toIPv4Address()).toString();
        const QVariantMap existing = peer(device);
        savePeer({{"id", device}, {"name", m.value("name")}, {"host", host}, {"port", m.value("port")}, {"discovered", true}});
        if (existing.isEmpty())
            syncWith(host, quint16(m.value("port").toUInt()));
    }
}

// ---------------------------------------------------------------- server

HttpResponse SyncService::handle(const HttpRequest &request) {
    if (request.method == "OPTIONS") {
        HttpResponse r;
        r.status = 204;
        return r;
    }
    if (request.path == "/sync/exchange" && request.method == "POST")
        return handleSync(request);
    if (request.path.startsWith("/api/"))
        return handleApi(request);
    return handleStatic(request);
}

HttpResponse SyncService::handleSync(const HttpRequest &request) {
    if (m_meshKey.isEmpty())
        return HttpResponse::error(403, "This device is not in a mesh");
    QString device;
    QByteArray plain;
    if (!openEnvelope(m_meshKey, request.body, &device, &plain))
        return HttpResponse::error(403, "Wrong mesh");
    const QVariantMap req = fromJson(plain);
    if (req.value("device").toString() != device)
        return HttpResponse::error(403, "Device mismatch");
    const int received = m_core->store()->applyRemote(req.value("changes").toList());
    // The client tells us what it has applied from us (recv), and how far our
    // copy of its changes now reaches (upto).
    savePeer({{"id", device},
              {"name", req.value("name")},
              {"host", QHostAddress(request.peer.toIPv4Address()).toString()},
              {"port", req.value("port")},
              {"recv", std::max(peer(device).value("recv").toLongLong(), req.value("upto").toLongLong())},
              {"sent", req.value("recv")},
              {"last_sync", Store::nowIso()}});
    qint64 upto = 0;
    const QVariantMap batch = buildBatch(device, &upto);
    const QVariantMap response{{"device", m_core->store()->deviceId()},
                               {"name", m_core->store()->deviceName()},
                               {"changes", batch.value("changes")},
                               {"more", batch.value("more")},
                               {"upto", upto},
                               {"ack", req.value("upto")}};
    if (received)
        emit synced(req.value("name").toString(), received, batch.value("changes").toList().size());
    HttpResponse r;
    r.body = seal(m_meshKey, m_core->store()->deviceId(), toJson(response));
    return r;
}

bool SyncService::authorized(const HttpRequest &request) {
    const QString ip = request.peer.toString();
    if (m_failures.value(ip) > 20)
        return false;
    QString token = request.headers.value("authorization");
    if (token.startsWith("Bearer ", Qt::CaseInsensitive))
        token = token.mid(7).trimmed();
    if (token.isEmpty())
        token = request.query.queryItemValue("t");
    const bool ok = !token.isEmpty() && constantTimeEquals(token.toUtf8(), companionToken().toUtf8());
    if (!ok)
        m_failures[ip]++;
    return ok;
}

HttpResponse SyncService::handleApi(const HttpRequest &r) {
    if (!authorized(r))
        return HttpResponse::error(m_failures.value(r.peer.toString()) > 20 ? 429 : 401, "Unauthorized");
    const QVariantMap body = fromJson(r.body);
    const QString p = r.path;
    auto q = [&](const char *k) { return r.query.queryItemValue(k, QUrl::FullyDecoded); };
    auto dateArg = [&](const char *k) {
        const QDate d = QDate::fromString(q(k), Qt::ISODate);
        return d.isValid() ? d : QDate::currentDate();
    };
    QString error;

    if (p == "/api/ping")
        return HttpResponse::json(QVariantMap{{"ok", true}, {"app", "tidemark"}, {"version", QCoreApplication::applicationVersion()},
                                              {"name", m_core->store()->deviceName()}, {"device", m_core->store()->deviceId()}});
    if (p == "/api/today")
        return HttpResponse::json(m_core->today());
    if (p == "/api/agenda")
        return HttpResponse::json(m_core->agenda(dateArg("date")));
    if (p == "/api/entries")
        return HttpResponse::json(m_core->entries({{"q", q("q")}, {"tag", q("tag")}, {"limit", q("limit").isEmpty() ? 100 : q("limit").toInt()}}));
    if (p == "/api/entry" && r.method == "GET")
        return HttpResponse::json(m_core->entry(q("id")));
    if (p == "/api/entry" && r.method == "POST") {
        const QString id = m_core->saveEntry(body, &error);
        return id.isEmpty() ? HttpResponse::error(400, error) : HttpResponse::json(m_core->entry(id));
    }
    if (p == "/api/entry/delete" && r.method == "POST")
        return HttpResponse::json(QVariantMap{{"ok", m_core->deleteEntry(body.value("id").toString())}});
    if (p == "/api/quick" && r.method == "POST")
        return HttpResponse::json(m_core->quickAdd(body.value("text").toString()));
    if (p == "/api/tasks")
        return HttpResponse::json(m_core->tasks(q("filter").isEmpty() ? "open" : q("filter"), q("project")));
    if (p == "/api/task" && r.method == "POST") {
        const QString id = m_core->saveTask(body, &error);
        return id.isEmpty() ? HttpResponse::error(400, error) : HttpResponse::json(QVariantMap{{"id", id}});
    }
    if (p == "/api/task/toggle" && r.method == "POST")
        return HttpResponse::json(m_core->toggleTask(body.value("id").toString()));
    if (p == "/api/task/delete" && r.method == "POST")
        return HttpResponse::json(QVariantMap{{"ok", m_core->deleteTask(body.value("id").toString())}});
    if (p == "/api/events") {
        const QDate from = dateArg("from");
        QDate to = QDate::fromString(q("to"), Qt::ISODate);
        if (!to.isValid())
            to = from.addDays(7);
        return HttpResponse::json(m_core->eventsBetween(QDateTime(from, QTime(0, 0)), QDateTime(to, QTime(23, 59, 59))));
    }
    if (p == "/api/event" && r.method == "POST") {
        const QString id = m_core->saveEvent(body, &error);
        return id.isEmpty() ? HttpResponse::error(400, error) : HttpResponse::json(QVariantMap{{"id", id}});
    }
    if (p == "/api/event/delete" && r.method == "POST")
        return HttpResponse::json(QVariantMap{{"ok", m_core->deleteEvent(body.value("id").toString())}});
    if (p == "/api/habits")
        return HttpResponse::json(m_core->habits(QDate::currentDate()));
    if (p == "/api/habit/toggle" && r.method == "POST") {
        QDate day = QDate::fromString(body.value("day").toString(), Qt::ISODate);
        return HttpResponse::json(QVariantMap{{"done", m_core->toggleHabit(body.value("id").toString(), day.isValid() ? day : QDate::currentDate())}});
    }
    if (p == "/api/insights")
        return HttpResponse::json(m_core->insights(q("days").isEmpty() ? 60 : q("days").toInt()));
    if (p == "/api/plan" && r.method == "POST")
        return HttpResponse::json(m_core->plan(body.value("apply").toBool()));
    if (p == "/api/focus" && r.method == "POST") {
        m_core->logFocus(body.value("task_id").toString(), body.value("minutes").toInt());
        return HttpResponse::json(QVariantMap{{"ok", true}});
    }
    if (p == "/api/upcoming") {
        // What the Android app schedules as local notifications.
        const int hours = q("hours").isEmpty() ? 48 : q("hours").toInt();
        const QDateTime now = QDateTime::currentDateTime();
        QVariantList out;
        for (const auto &v : m_core->eventsBetween(now, now.addSecs(qint64(hours) * 3600))) {
            const QVariantMap e = v.toMap();
            if (e.value("remind_min").isNull() || e.value("remind_min").toInt() < 0)
                continue;
            const QDateTime at = QDateTime::fromString(e.value("start_at").toString(), Qt::ISODate).addSecs(-e.value("remind_min").toLongLong() * 60);
            if (at > now)
                out << QVariantMap{{"id", e.value("id").toString() + "@" + e.value("start_at").toString()}, {"title", e.value("title")},
                                   {"body", e.value("location")}, {"at", at.toString(Qt::ISODate)}, {"kind", "event"}};
        }
        for (const auto &v : m_core->tasks("open")) {
            const QVariantMap t = v.toMap();
            const QDateTime due = QDateTime::fromString(t.value("due").toString(), Qt::ISODate);
            if (due.isValid() && due > now && due < now.addSecs(qint64(hours) * 3600))
                out << QVariantMap{{"id", t.value("id")}, {"title", t.value("title")}, {"body", tr("Task due")},
                                   {"at", due.toString(Qt::ISODate)}, {"kind", "task"}};
        }
        return HttpResponse::json(out);
    }
    if (p == "/api/templates")
        return HttpResponse::json(m_core->templates());
    if (p == "/api/people")
        return HttpResponse::json(m_core->people());
    if (p == "/api/digest") {
        const QDate to = QDate::currentDate();
        return HttpResponse::json(QVariantMap{{"text", m_core->digestText(to.addDays(-6), to)}, {"data", m_core->digest(to.addDays(-6), to)}});
    }
    return HttpResponse::error(404, "Not found");
}

HttpResponse SyncService::handleStatic(const HttpRequest &request) {
    QString path = request.path;
    if (path == "/" || path.isEmpty())
        path = "/index.html";
    static const QHash<QString, QByteArray> types{{"html", "text/html; charset=utf-8"},
                                                  {"js", "text/javascript; charset=utf-8"},
                                                  {"css", "text/css; charset=utf-8"},
                                                  {"svg", "image/svg+xml"},
                                                  {"png", "image/png"},
                                                  {"webmanifest", "application/manifest+json"},
                                                  {"json", "application/json"}};
    if (path.contains(".."))
        return HttpResponse::error(400, "Bad path");
    QFile file(":/web" + path);
    if (!file.open(QIODevice::ReadOnly))
        return HttpResponse::error(404, "Not found");
    HttpResponse r;
    r.body = file.readAll();
    r.contentType = types.value(path.section('.', -1), "application/octet-stream");
    return r;
}
