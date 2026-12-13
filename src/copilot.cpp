#include "copilot.h"

#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QUrl>

#include "core.h"

Copilot::Copilot(Core *core, QObject *parent) : QObject(parent), m_core(core) {}

bool Copilot::configured() const { return !m_core->setting("ai.endpoint").isEmpty(); }

bool Copilot::isLocalEndpoint() const {
    const QString host = QUrl(m_core->setting("ai.endpoint")).host();
    return host == "localhost" || host == "127.0.0.1" || host == "::1" || host.startsWith("100.") ||
           host.startsWith("192.168.") || host.startsWith("10.") || host.endsWith(".local") || host.endsWith(".ts.net");
}

void Copilot::ask(const QString &system, const QString &prompt, Callback done) {
    if (!configured()) {
        done({}, tr("Set an AI endpoint in Settings (for example http://localhost:11434/v1 for Ollama)."));
        return;
    }
    QString base = m_core->setting("ai.endpoint");
    while (base.endsWith('/'))
        base.chop(1);
    QNetworkRequest req(QUrl(base + "/chat/completions"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(180000);
    const QString key = m_core->setting("ai.key");
    if (!key.isEmpty())
        req.setRawHeader("Authorization", "Bearer " + key.toUtf8());
    const QJsonObject body{{"model", m_core->setting("ai.model", "llama3.2")},
                           {"temperature", 0.6},
                           {"messages", QJsonArray{QJsonObject{{"role", "system"}, {"content", system}},
                                                   QJsonObject{{"role", "user"}, {"content", prompt}}}}};
    QNetworkReply *reply = m_net.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        if (reply->error() != QNetworkReply::NoError) {
            done({}, root.value("error").toObject().value("message").toString(reply->errorString()));
            return;
        }
        const QString text = root.value("choices").toArray().first().toObject().value("message").toObject().value("content").toString();
        done(text.trimmed(), text.isEmpty() ? tr("The model returned nothing.") : QString());
    });
}

QString Copilot::askSync(const QString &system, const QString &prompt, QString *error) {
    QEventLoop loop;
    QString result;
    ask(system, prompt, [&](const QString &text, const QString &e) {
        result = text;
        if (error)
            *error = e;
        loop.quit();
    });
    loop.exec();
    return result;
}

static const char *kCoach =
    "You are a warm, perceptive journaling companion. You never diagnose, never moralize, and keep replies short. "
    "You notice patterns, ask good questions and reflect the writer's own words back to them.";

void Copilot::reflect(const QString &entryText, Callback done) {
    ask(kCoach,
        "Here is a journal entry. Reply with: one sentence reflecting what seems most important to the writer, "
        "then three open questions that could deepen the entry. Use markdown bullets for the questions.\n\n" + entryText,
        done);
}

void Copilot::weeklyDigest(Callback done) {
    const QDate to = QDate::currentDate();
    QString context = m_core->digestText(to.addDays(-6), to) + "\n\nEntries:\n";
    for (const auto &v : m_core->entries({{"from", to.addDays(-6).toString(Qt::ISODate)}, {"limit", 40}})) {
        const QVariantMap e = m_core->entry(v.toMap().value("id").toString());
        if (e.value("locked").toBool() || e.value("sealed").toBool())
            continue;
        context += "\n## " + e.value("created").toString().left(10) + " — " + e.value("title").toString() + "\n" +
                   e.value("body").toString().left(1500) + "\n";
    }
    ask(kCoach,
        "Write a weekly review for the writer in second person: highlights, recurring themes, what seemed to give and "
        "drain energy, and one gentle suggestion for next week. Under 250 words.\n\n" + context,
        done);
}

void Copilot::planAdvice(Callback done) {
    QString context;
    for (const auto &v : m_core->tasks("open")) {
        const QVariantMap t = v.toMap();
        context += QString("- %1 (priority %2, due %3, %4 min)\n")
                       .arg(t.value("title").toString())
                       .arg(t.value("priority").toInt())
                       .arg(t.value("due").toString().isEmpty() ? "none" : t.value("due").toString())
                       .arg(t.value("duration_min").toInt());
    }
    const QDateTime now = QDateTime::currentDateTime();
    context += "\nCalendar, next 3 days:\n";
    for (const auto &v : m_core->eventsBetween(now, now.addDays(3)))
        context += "- " + v.toMap().value("start_at").toString() + " " + v.toMap().value("title").toString() + "\n";
    ask("You are a calm, practical planning assistant.",
        "Given these open tasks and calendar, name the three things that matter most this week, anything that should be "
        "dropped or delegated, and any day that looks overloaded. Be brief and concrete.\n\n" + context,
        done);
}

void Copilot::askJournal(const QString &question, Callback done) {
    // Retrieval: full-text search picks the most relevant entries to quote.
    QString context;
    for (const auto &v : m_core->entries({{"q", question}, {"limit", 12}})) {
        const QVariantMap e = m_core->entry(v.toMap().value("id").toString());
        if (e.value("locked").toBool() || e.value("sealed").toBool())
            continue;
        context += "\n## " + e.value("created").toString().left(10) + " — " + e.value("title").toString() + "\n" +
                   e.value("body").toString().left(1200) + "\n";
    }
    if (context.isEmpty())
        context = "(No matching entries were found.)";
    ask(kCoach,
        "Answer the question using only these journal entries, citing dates. If they don't contain the answer, say so.\n\n"
        "Question: " + question + "\n\nEntries:" + context,
        done);
}
