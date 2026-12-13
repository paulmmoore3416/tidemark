#include "httpserver.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <memory>

HttpResponse HttpResponse::json(const QVariant &value, int status) {
    HttpResponse r;
    r.status = status;
    r.body = QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact);
    return r;
}

HttpResponse HttpResponse::error(int status, const QString &message) {
    return json(QVariantMap{{"error", message}}, status);
}

HttpServer::HttpServer(QObject *parent) : QObject(parent) {
    connect(&m_server, &QTcpServer::newConnection, this, &HttpServer::onConnection);
}

bool HttpServer::listen(const QHostAddress &address, quint16 port, QString *error) {
    if (m_server.isListening())
        m_server.close();
    if (!m_server.listen(address, port)) {
        if (error)
            *error = m_server.errorString();
        return false;
    }
    return true;
}

void HttpServer::close() { m_server.close(); }

static QByteArray reason(int status) {
    switch (status) {
    case 200: return "OK";
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 413: return "Payload Too Large";
    case 429: return "Too Many Requests";
    default: return "Error";
    }
}

void HttpServer::onConnection() {
    while (QTcpSocket *socket = m_server.nextPendingConnection()) {
        auto buffer = std::make_shared<QByteArray>();
        auto done = std::make_shared<bool>(false);
        QPointer<QTcpSocket> guard(socket);
        // Slow or stalled clients are dropped rather than held open.
        QTimer::singleShot(30000, socket, [guard] {
            if (guard)
                guard->abort();
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket, buffer, done] {
            if (*done)
                return;
            buffer->append(socket->readAll());
            const int headerEnd = buffer->indexOf("\r\n\r\n");
            if (headerEnd < 0) {
                if (buffer->size() > 64 * 1024)
                    socket->abort();
                return;
            }
            HttpRequest request;
            const QList<QByteArray> lines = buffer->left(headerEnd).split('\n');
            const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
            if (first.size() < 2) {
                socket->abort();
                return;
            }
            request.method = QString::fromLatin1(first[0]).toUpper();
            const QByteArray target = first[1];
            const int q = target.indexOf('?');
            request.path = QUrl::fromPercentEncoding(q < 0 ? target : target.left(q));
            if (q >= 0)
                request.query = QUrlQuery(QString::fromUtf8(target.mid(q + 1)));
            for (int i = 1; i < lines.size(); ++i) {
                const int colon = lines[i].indexOf(':');
                if (colon > 0)
                    request.headers.insert(QString::fromLatin1(lines[i].left(colon)).trimmed().toLower(),
                                           QString::fromUtf8(lines[i].mid(colon + 1)).trimmed());
            }
            const qint64 length = request.headers.value("content-length").toLongLong();
            HttpResponse response;
            if (length > kMaxBody) {
                response = HttpResponse::error(413, "Request too large");
            } else {
                if (buffer->size() - (headerEnd + 4) < length)
                    return; // Wait for the rest of the body.
                request.body = buffer->mid(headerEnd + 4, length);
                request.peer = socket->peerAddress();
                response = m_handler ? m_handler(request) : HttpResponse::error(404, "Not found");
            }
            *done = true;
            QByteArray out = "HTTP/1.1 " + QByteArray::number(response.status) + " " + reason(response.status) + "\r\n";
            out += "Content-Type: " + response.contentType + "\r\n";
            out += "Content-Length: " + QByteArray::number(response.body.size()) + "\r\n";
            out += "Connection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n";
            // The Android app loads its UI from its own package and calls
            // this server cross-origin; the bearer token is what guards data.
            out += "Access-Control-Allow-Origin: *\r\n";
            out += "Access-Control-Allow-Headers: Authorization, Content-Type\r\n";
            out += "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n";
            out += "Access-Control-Allow-Private-Network: true\r\n";
            for (auto it = response.headers.begin(); it != response.headers.end(); ++it)
                out += it.key() + ": " + it.value() + "\r\n";
            out += "\r\n" + response.body;
            socket->write(out);
            socket->disconnectFromHost();
        });
    }
}
