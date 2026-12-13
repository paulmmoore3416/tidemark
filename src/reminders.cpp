#include "reminders.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDateTime>
#include <QVariantMap>

#include "core.h"

Reminders::Reminders(Core *core, QObject *parent) : QObject(parent), m_core(core) {
    m_timer.setInterval(30000);
    connect(&m_timer, &QTimer::timeout, this, &Reminders::check);
}

void Reminders::start() {
    m_timer.start();
    check();
}

bool Reminders::notify(const QString &title, const QString &body, const QString &urgency) {
    QDBusMessage message = QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                                                          "org.freedesktop.Notifications", "Notify");
    const uchar level = urgency == "critical" ? 2 : urgency == "low" ? 0 : 1;
    message << QString("Tidemark") << uint(0) << QString("tidemark") << title << body << QStringList()
            << QVariantMap{{"urgency", QVariant::fromValue(level)}, {"desktop-entry", QString("tidemark")}} << int(-1);
    return QDBusConnection::sessionBus().send(message);
}

void Reminders::check() {
    if (m_core->setting("remind.enabled", "1") != "1")
        return;
    const QDateTime now = QDateTime::currentDateTime();
    for (const auto &v : m_core->eventsBetween(now, now.addDays(1))) {
        const QVariantMap e = v.toMap();
        if (e.value("remind_min").isNull() || e.value("remind_min").toInt() < 0)
            continue;
        const QDateTime start = QDateTime::fromString(e.value("start_at").toString(), Qt::ISODate);
        const QDateTime at = start.addSecs(-e.value("remind_min").toLongLong() * 60);
        const QString key = "e:" + e.value("id").toString() + "@" + e.value("start_at").toString();
        if (at <= now && start >= now.addSecs(-60) && !m_sent.contains(key)) {
            m_sent.insert(key);
            const qint64 minutes = now.secsTo(start) / 60;
            QString body = minutes <= 0 ? tr("Starting now") : tr("In %1 min").arg(minutes);
            if (!e.value("location").toString().isEmpty())
                body += " · " + e.value("location").toString();
            notify(e.value("title").toString(), body);
        }
    }
    for (const auto &v : m_core->tasks("open")) {
        const QVariantMap t = v.toMap();
        const QDateTime due = QDateTime::fromString(t.value("due").toString(), Qt::ISODate);
        const QString key = "t:" + t.value("id").toString() + "@" + t.value("due").toString();
        if (due.isValid() && due <= now && due >= now.addSecs(-120) && !m_sent.contains(key)) {
            m_sent.insert(key);
            notify(t.value("title").toString(), tr("Task due now"), t.value("priority").toInt() >= 3 ? "critical" : "normal");
        }
        for (const auto &b : t.value("plan_blocks").toList()) {
            const QDateTime s = QDateTime::fromString(b.toMap().value("start").toString(), Qt::ISODate);
            const QString bk = "p:" + t.value("id").toString() + "@" + b.toMap().value("start").toString();
            if (s.isValid() && s <= now && s >= now.addSecs(-120) && !m_sent.contains(bk)) {
                m_sent.insert(bk);
                notify(tr("Focus block: %1").arg(t.value("title").toString()), tr("Planned by Tide Planner"));
            }
        }
    }
    // The daily nudge fires once, only if nothing was written yet today.
    const QTime nudge = QTime::fromString(m_core->setting("remind.journal_at", "21:00"), "HH:mm");
    const QString nudgeKey = "j:" + now.date().toString(Qt::ISODate);
    if (nudge.isValid() && now.time() >= nudge && now.time() < nudge.addSecs(1800) && !m_sent.contains(nudgeKey)) {
        m_sent.insert(nudgeKey);
        if (m_core->entries({{"from", now.date().toString(Qt::ISODate)}, {"limit", 1}}).isEmpty())
            notify(tr("Time to write"), m_core->promptFor(now.date()), "low");
    }
    for (const auto &c : m_core->capsules()) {
        const QVariantMap m = c.toMap();
        const QString key = "c:" + m.value("id").toString();
        if (!m.value("sealed").toBool() && m.value("capsule_until").toString().left(10) == now.date().toString(Qt::ISODate) &&
            !m_sent.contains(key) && m_core->setting("capsule.notified." + m.value("id").toString()).isEmpty()) {
            m_sent.insert(key);
            m_core->setSetting("capsule.notified." + m.value("id").toString(), "1");
            notify(tr("A time capsule opened"), m.value("title").toString());
        }
    }
}
