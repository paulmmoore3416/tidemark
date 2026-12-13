#pragma once

#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QTcpServer>
#include <QUrlQuery>
#include <functional>

struct HttpRequest {
    QString method;
    QString path;
    QUrlQuery query;
    QHash<QString, QString> headers; // Lower-case names.
    QByteArray body;
    QHostAddress peer;
};

struct HttpResponse {
    int status = 200;
    QByteArray contentType = "application/json";
    QByteArray body;
    QHash<QByteArray, QByteArray> headers;

    static HttpResponse json(const QVariant &value, int status = 200);
    static HttpResponse error(int status, const QString &message);
};

// A deliberately small HTTP/1.1 server: one request per connection, bodies
// capped, no keep-alive. It serves the sync protocol and the companion app,
// both of which send a handful of small requests.
class HttpServer : public QObject {
    Q_OBJECT

public:
    using Handler = std::function<HttpResponse(const HttpRequest &)>;

    explicit HttpServer(QObject *parent = nullptr);
    bool listen(const QHostAddress &address, quint16 port, QString *error = nullptr);
    void close();
    bool isListening() const { return m_server.isListening(); }
    quint16 port() const { return m_server.serverPort(); }
    void setHandler(Handler handler) { m_handler = std::move(handler); }

    static constexpr qint64 kMaxBody = 32 * 1024 * 1024;

private:
    void onConnection();

    QTcpServer m_server;
    Handler m_handler;
};
