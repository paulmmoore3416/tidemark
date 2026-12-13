#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <functional>

class Core;

// Local AI copilot. Talks to any OpenAI-compatible chat endpoint — Ollama,
// llama.cpp server, LM Studio, vLLM — which by default is on this machine, so
// journal text never leaves it. Off until the user sets an endpoint.
class Copilot : public QObject {
    Q_OBJECT

public:
    using Callback = std::function<void(const QString &text, const QString &error)>;

    explicit Copilot(Core *core, QObject *parent = nullptr);

    bool configured() const;
    bool isLocalEndpoint() const;
    void ask(const QString &system, const QString &prompt, Callback done);

    void reflect(const QString &entryText, Callback done);
    void weeklyDigest(Callback done);
    void planAdvice(Callback done);
    void askJournal(const QString &question, Callback done);

    // Blocking variant for the command line.
    QString askSync(const QString &system, const QString &prompt, QString *error);

private:
    Core *m_core;
    QNetworkAccessManager m_net;
};
