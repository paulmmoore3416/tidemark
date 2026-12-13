#include "core.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include "ics.h"
#include "insights.h"
#include "nlparse.h"
#include "recurrence.h"

namespace {

QDateTime parseIso(const QVariant &v) { return QDateTime::fromString(v.toString(), Qt::ISODate); }

QString iso(const QDateTime &t) { return t.isValid() ? t.toString(Qt::ISODate) : QString(); }

QString firstLine(const QString &text, int max) {
    QString line = text.trimmed().section('\n', 0, 0);
    line.remove(QRegularExpression("^#+\\s*"));
    return line.size() > max ? line.left(max - 1) + "…" : line;
}

QString htmlEscape(const QString &s) { return s.toHtmlEscaped(); }

} // namespace

Core::Core(const QString &databasePath, QObject *parent)
    : QObject(parent), m_store(databasePath.isEmpty() ? defaultDatabasePath() : databasePath) {
    connect(&m_store, &Store::changed, this, &Core::changed);
}

QString Core::dataDirectory() {
    const QString env = qEnvironmentVariable("TIDEMARK_HOME");
    if (!env.isEmpty())
        return env;
    return QDir::homePath() + "/.local/share/tidemark";
}

QString Core::defaultDatabasePath() { return dataDirectory() + "/tidemark.db"; }

bool Core::open(QString *error) { return m_store.open(error); }

QStringList Core::parseTags(const QVariant &value) {
    QStringList tags;
    if (value.typeId() == QMetaType::QStringList || value.typeId() == QMetaType::QVariantList) {
        for (const auto &t : value.toList())
            tags << t.toString();
    } else {
        const QString text = value.toString().trimmed();
        if (text.startsWith('[')) {
            for (const auto &t : QJsonDocument::fromJson(text.toUtf8()).array())
                tags << t.toString();
        } else {
            tags = text.split(QRegularExpression("[,\\s]+"), Qt::SkipEmptyParts);
        }
    }
    QStringList clean;
    for (QString t : tags) {
        t = t.trimmed().toLower();
        if (t.startsWith('#'))
            t = t.mid(1);
        if (!t.isEmpty() && !clean.contains(t))
            clean << t;
    }
    return clean;
}

int Core::countWords(const QString &text) {
    static const QRegularExpression word("[\\p{L}\\p{N}']+");
    int n = 0;
    for (auto it = word.globalMatch(text); it.hasNext(); it.next())
        ++n;
    return n;
}

// ---------------------------------------------------------------- journal

bool Core::sealedNow(const QVariantMap &row) const {
    const QString until = row.value("capsule_until").toString();
    return !until.isEmpty() && QDate::fromString(until.left(10), Qt::ISODate) > QDate::currentDate();
}

QString Core::plainBody(const QVariantMap &row, bool *locked) {
    if (locked)
        *locked = false;
    const QString body = row.value("body").toString();
    if (!row.value("encrypted").toInt())
        return body;
    QString plain;
    if (m_vault.open(body, &plain))
        return plain;
    if (locked)
        *locked = true;
    return {};
}

QVariantMap Core::present(const QVariantMap &row, bool full) {
    QVariantMap out;
    for (const QString key : {"id", "journal", "title", "mood", "energy", "location", "weather", "favorite",
                              "created", "updated", "encrypted", "capsule_until", "event_id", "word_count"})
        out[key] = row.value(key);
    out["tags"] = parseTags(row.value("tags"));
    const bool sealed = sealedNow(row);
    bool locked = false;
    const QString body = sealed ? QString() : plainBody(row, &locked);
    out["sealed"] = sealed;
    out["locked"] = locked;
    out["mood"] = row.value("mood").isNull() ? QVariant(0) : row.value("mood");
    out["energy"] = row.value("energy").isNull() ? QVariant(0) : row.value("energy");
    out["favorite"] = row.value("favorite").toInt();
    out["encrypted"] = row.value("encrypted").toInt();
    if (full)
        out["body"] = body;
    QString excerpt = body.simplified();
    if (sealed)
        excerpt = tr("Sealed until %1").arg(row.value("capsule_until").toString().left(10));
    else if (locked)
        excerpt = tr("Encrypted — unlock the vault to read");
    out["excerpt"] = excerpt.size() > 180 ? excerpt.left(179) + "…" : excerpt;
    return out;
}

QString Core::saveEntry(const QVariantMap &input, QString *error) {
    QVariantMap row;
    const QString id = input.value("id").toString();
    QVariantMap existing = id.isEmpty() ? QVariantMap{} : m_store.get("entries", id);
    if (!id.isEmpty())
        row["id"] = id;
    for (const QString key : {"journal", "title", "mood", "energy", "location", "weather", "favorite",
                              "capsule_until", "event_id", "created"})
        if (input.contains(key))
            row[key] = input.value(key);
    if (input.contains("tags"))
        row["tags"] = QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(parseTags(input.value("tags")))).toJson(QJsonDocument::Compact));
    if (row.value("journal").toString().isEmpty() && existing.value("journal").toString().isEmpty())
        row["journal"] = tr("Journal");

    if (input.contains("body")) {
        const QString body = input.value("body").toString();
        if (!existing.isEmpty() && existing.value("encrypted").toInt() && !m_vault.unlocked()) {
            if (error)
                *error = tr("This entry is encrypted. Unlock the vault before editing it.");
            return {};
        }
        const bool wantEncrypt = input.contains("encrypt") ? input.value("encrypt").toBool()
                                 : !existing.isEmpty()     ? existing.value("encrypted").toInt() != 0
                                                           : setting("vault.encrypt_new") == "1" && m_vault.unlocked();
        const bool capsule = !input.value("capsule_until", existing.value("capsule_until")).toString().isEmpty();
        row["word_count"] = countWords(body);
        if ((wantEncrypt || (capsule && m_vault.unlocked()))) {
            if (!m_vault.unlocked()) {
                if (error)
                    *error = tr("Unlock or set up the vault to encrypt entries.");
                return {};
            }
            row["body"] = m_vault.seal(body);
            row["encrypted"] = 1;
        } else {
            row["body"] = body;
            row["encrypted"] = 0;
        }
        if (input.value("title").toString().trimmed().isEmpty() && existing.value("title").toString().isEmpty())
            row["title"] = firstLine(body, 70);
    }
    if (row.value("title").toString().trimmed().isEmpty() && existing.value("title").toString().isEmpty())
        row["title"] = tr("Untitled");
    return m_store.upsert("entries", row);
}

QVariantMap Core::entry(const QString &id) {
    const QVariantMap row = m_store.get("entries", id);
    if (row.isEmpty() || row.value("deleted").toInt())
        return {};
    QVariantMap out = present(row, true);
    out["context"] = entryContext(id);
    return out;
}

QVariantList Core::entries(const QVariantMap &filter) {
    QString sql = "SELECT * FROM entries WHERE deleted = 0";
    QVariantList binds;
    const QString q = filter.value("q").toString().trimmed();
    QStringList ids;
    if (!q.isEmpty()) {
        ids = m_store.searchEntryIds(q, 500);
        if (ids.isEmpty())
            return {};
        QStringList marks;
        for (const auto &i : ids) {
            marks << "?";
            binds << i;
        }
        sql += " AND id IN (" + marks.join(',') + ")";
    }
    if (!filter.value("journal").toString().isEmpty()) {
        sql += " AND journal = ?";
        binds << filter.value("journal");
    }
    if (filter.value("favorite").toBool())
        sql += " AND favorite = 1";
    if (!filter.value("from").toString().isEmpty()) {
        sql += " AND created >= ?";
        binds << filter.value("from");
    }
    if (!filter.value("to").toString().isEmpty()) {
        sql += " AND created < ?";
        binds << filter.value("to");
    }
    if (!filter.value("tag").toString().isEmpty()) {
        sql += " AND tags LIKE ?";
        binds << "%\"" + filter.value("tag").toString().toLower() + "\"%";
    }
    sql += " ORDER BY created DESC LIMIT ?";
    binds << (filter.contains("limit") ? filter.value("limit").toInt() : 500);
    QVariantList out;
    const auto rows = m_store.query(sql, binds);
    QHash<QString, QVariantMap> byId;
    for (const auto &r : rows) {
        QVariantMap m = present(r.toMap(), false);
        if (!filter.value("person").toString().isEmpty()) {
            const QString body = plainBody(r.toMap());
            if (!body.contains("@" + filter.value("person").toString(), Qt::CaseInsensitive))
                continue;
        }
        if (ids.isEmpty())
            out << m;
        else
            byId.insert(m.value("id").toString(), m);
    }
    // Search results keep the index's relevance order.
    for (const auto &i : ids)
        if (byId.contains(i))
            out << byId.value(i);
    return out;
}

bool Core::deleteEntry(const QString &id) { return m_store.remove("entries", id); }

QVariantList Core::onThisDay(const QDate &day) {
    QVariantList out;
    const auto rows = m_store.query(
        "SELECT * FROM entries WHERE deleted = 0 AND substr(created, 6, 5) = ? AND substr(created, 1, 4) < ? "
        "ORDER BY created DESC",
        {day.toString("MM-dd"), QString::number(day.year())});
    for (const auto &r : rows) {
        QVariantMap m = present(r.toMap(), false);
        m["years_ago"] = day.year() - m.value("created").toString().left(4).toInt();
        out << m;
    }
    return out;
}

QStringList Core::journals() {
    QStringList out;
    for (const auto &r : m_store.query("SELECT DISTINCT journal FROM entries WHERE deleted = 0 ORDER BY journal"))
        out << r.toMap().value("journal").toString();
    if (out.isEmpty())
        out << tr("Journal");
    return out;
}

QVariantList Core::tags() {
    QHash<QString, int> counts;
    for (const auto &r : m_store.query("SELECT tags FROM entries WHERE deleted = 0 UNION ALL SELECT tags FROM tasks WHERE deleted = 0"))
        for (const auto &t : parseTags(r.toMap().value("tags")))
            counts[t]++;
    QVariantList out;
    for (auto it = counts.begin(); it != counts.end(); ++it)
        out << QVariantMap{{"tag", it.key()}, {"count", it.value()}};
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("count").toInt() > b.toMap().value("count").toInt();
    });
    return out;
}

QVariantList Core::allEntryRows() { return m_store.query("SELECT * FROM entries WHERE deleted = 0 ORDER BY created DESC"); }

QVariantList Core::people() {
    static const QRegularExpression mention("(?<![\\w.])@([A-Za-z][\\w-]{1,30})");
    QHash<QString, QVariantMap> people;
    for (const auto &r : allEntryRows()) {
        const QVariantMap row = r.toMap();
        if (sealedNow(row))
            continue;
        const QString body = plainBody(row);
        QSet<QString> seen;
        for (auto it = mention.globalMatch(body); it.hasNext();) {
            const QString name = it.next().captured(1);
            const QString key = name.toLower();
            if (seen.contains(key))
                continue;
            seen.insert(key);
            QVariantMap p = people.value(key, QVariantMap{{"name", name}, {"count", 0}});
            p["count"] = p.value("count").toInt() + 1;
            if (p.value("last").toString() < row.value("created").toString())
                p["last"] = row.value("created");
            people.insert(key, p);
        }
    }
    QVariantList out;
    for (const auto &p : people)
        out << p;
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("count").toInt() > b.toMap().value("count").toInt();
    });
    return out;
}

QVariantMap Core::entryContext(const QString &id) {
    const QVariantMap row = m_store.get("entries", id);
    if (row.isEmpty())
        return {};
    static const QRegularExpression link("\\[\\[([^\\]\\n]{1,120})\\]\\]");
    static const QRegularExpression mention("(?<![\\w.])@([A-Za-z][\\w-]{1,30})");
    const QString title = row.value("title").toString();
    const QString body = sealedNow(row) ? QString() : plainBody(row);

    QHash<QString, QString> titleToId;
    QVariantList backlinks;
    for (const auto &r : allEntryRows()) {
        const QVariantMap other = r.toMap();
        titleToId.insert(other.value("title").toString().toLower(), other.value("id").toString());
        if (other.value("id") == id || sealedNow(other))
            continue;
        const QString otherBody = plainBody(other);
        if (!title.isEmpty() && otherBody.contains("[[" + title + "]]", Qt::CaseInsensitive))
            backlinks << QVariantMap{{"id", other.value("id")}, {"title", other.value("title")}, {"created", other.value("created")}};
    }
    QVariantList outgoing;
    for (auto it = link.globalMatch(body); it.hasNext();) {
        const QString target = it.next().captured(1).trimmed();
        outgoing << QVariantMap{{"title", target}, {"id", titleToId.value(target.toLower())}};
    }
    QStringList mentioned;
    for (auto it = mention.globalMatch(body); it.hasNext();) {
        const QString n = it.next().captured(1);
        if (!mentioned.contains(n, Qt::CaseInsensitive))
            mentioned << n;
    }
    QVariantMap out{{"outgoing", outgoing}, {"backlinks", backlinks}, {"people", mentioned}};
    const QString eventId = row.value("event_id").toString();
    if (!eventId.isEmpty()) {
        const QVariantMap ev = m_store.get("events", eventId);
        if (!ev.isEmpty())
            out["event"] = QVariantMap{{"id", eventId}, {"title", ev.value("title")}, {"start_at", ev.value("start_at")}};
    }
    // Tasks created on the same day give the entry its working context.
    const QString day = row.value("created").toString().left(10);
    QVariantList done;
    for (const auto &t : m_store.query("SELECT id, title FROM tasks WHERE deleted = 0 AND substr(completed_at, 1, 10) = ?", {day}))
        done << t;
    out["tasks_done_that_day"] = done;
    return out;
}

QVariantList Core::capsules() {
    QVariantList out;
    for (const auto &r : m_store.query("SELECT * FROM entries WHERE deleted = 0 AND capsule_until IS NOT NULL AND capsule_until != '' ORDER BY capsule_until")) {
        const QVariantMap row = r.toMap();
        out << QVariantMap{{"id", row.value("id")}, {"title", row.value("title")}, {"created", row.value("created")},
                           {"capsule_until", row.value("capsule_until")}, {"sealed", sealedNow(row)}};
    }
    return out;
}

QVariantList Core::templates() const {
    auto t = [](const QString &name, const QString &title, const QString &body, const QString &tags) {
        return QVariantMap{{"name", name}, {"title", title}, {"body", body}, {"tags", tags}};
    };
    return {
        t(tr("Blank"), "", "", ""),
        t(tr("Daily journal"), tr("Daily journal"),
          tr("## How I feel\n\n\n## What happened\n\n\n## What I learned\n\n\n## Tomorrow I will\n\n"), "daily"),
        t(tr("Morning pages"), tr("Morning pages"),
          tr("Three pages, no editing, no stopping. Start writing:\n\n"), "morning"),
        t(tr("Gratitude"), tr("Gratitude"), tr("Three things I'm grateful for:\n\n1. \n2. \n3. \n\nOne person I appreciate and why:\n\n"), "gratitude"),
        t(tr("Evening review"), tr("Evening review"),
          tr("## Wins\n\n\n## What drained me\n\n\n## What gave me energy\n\n\n## One thing to let go of\n\n"), "review"),
        t(tr("Thought record (CBT)"), tr("Thought record"),
          tr("**Situation:** \n\n**Automatic thought:** \n\n**Emotion (0–100):** \n\n**Evidence for:** \n\n"
             "**Evidence against:** \n\n**Balanced thought:** \n\n**Emotion now (0–100):** \n"), "cbt"),
        t(tr("Weekly review"), tr("Weekly review"),
          tr("## Highlights\n\n\n## What didn't get done, and why\n\n\n## Patterns I notice\n\n\n## Priorities for next week\n\n1. \n2. \n3. \n"), "weekly"),
        t(tr("Meeting notes"), tr("Meeting notes"),
          tr("**Attendees:** \n\n## Agenda\n\n\n## Notes\n\n\n## Decisions\n\n\n## Action items\n\n- [ ] \n"), "meeting"),
        t(tr("Dream log"), tr("Dream"), tr("**Setting:** \n\n**People:** \n\n**What happened:** \n\n**How it felt:** \n"), "dream"),
        t(tr("Workout log"), tr("Workout"), tr("**Type:** \n**Duration:** \n**Effort (1–10):** \n\n**Notes:** \n"), "health"),
        t(tr("Standup"), tr("Standup"), tr("**Yesterday:** \n\n**Today:** \n\n**Blockers:** \n"), "work"),
    };
}

QString Core::promptFor(const QDate &day) const {
    static const QStringList prompts{
        tr("What made today different from yesterday?"),
        tr("What are you avoiding, and what would it take to face it?"),
        tr("Describe a moment today you'd like to remember in ten years."),
        tr("What drained your energy today? What restored it?"),
        tr("What is one thing you'd tell yourself from a year ago?"),
        tr("Who made your day better, and did they know it?"),
        tr("What did you learn today — about the world or about yourself?"),
        tr("What would make tomorrow a great day?"),
        tr("Which worry turned out smaller than you expected?"),
        tr("What are you proud of this week that nobody noticed?"),
        tr("If today had a title, what would it be?"),
        tr("What do you need more of right now? Less of?"),
        tr("Write about a conversation that stayed with you."),
        tr("What decision are you putting off? Write both sides."),
        tr("What does a good day look like for you, honestly?"),
        tr("What surprised you today?"),
        tr("Where did your time go today, and where did you want it to go?"),
        tr("What habit is quietly shaping your life?"),
        tr("What would you do this week if you weren't afraid?"),
        tr("What small thing brought you joy today?"),
        tr("Which of your values did you live out today?"),
        tr("What's something you changed your mind about recently?"),
        tr("What do you want to remember about this season of your life?"),
        tr("What is your body telling you today?"),
        tr("Write a letter to someone you can't talk to right now."),
        tr("What's the kindest thing you did today, even if small?"),
        tr("What would you stop doing if no one would notice?"),
        tr("Describe your ideal morning in detail."),
        tr("What did today teach you about patience?"),
        tr("What are three things that went right today?"),
    };
    return prompts[day.dayOfYear() % prompts.size()];
}

QVariantList Core::calendarHeat(int days) {
    const QDate start = QDate::currentDate().addDays(-days + 1);
    QHash<QString, QVariantMap> byDay;
    for (const auto &r : m_store.query("SELECT substr(created, 1, 10) AS day, SUM(word_count) AS words, AVG(NULLIF(mood, 0)) AS mood, "
                                       "COUNT(*) AS n FROM entries WHERE deleted = 0 AND created >= ? GROUP BY day",
                                       {start.toString(Qt::ISODate)}))
        byDay.insert(r.toMap().value("day").toString(), r.toMap());
    QVariantList out;
    for (int i = 0; i < days; ++i) {
        const QString d = start.addDays(i).toString(Qt::ISODate);
        const QVariantMap m = byDay.value(d);
        out << QVariantMap{{"date", d}, {"words", m.value("words").toInt()}, {"entries", m.value("n").toInt()},
                           {"mood", m.value("mood").isNull() ? 0.0 : m.value("mood").toDouble()}};
    }
    return out;
}

// ---------------------------------------------------------------- scheduler

QString Core::saveEvent(const QVariantMap &input, QString *error) {
    QVariantMap row;
    for (const QString key : {"id", "title", "start_at", "end_at", "all_day", "location", "notes", "calendar", "color",
                              "rrule", "remind_min", "entry_id", "source_uid"})
        if (input.contains(key))
            row[key] = input.value(key);
    const QString id = input.value("id").toString();
    const QVariantMap existing = id.isEmpty() ? QVariantMap{} : m_store.get("events", id);
    const QDateTime start = parseIso(row.value("start_at", existing.value("start_at")));
    if (!start.isValid()) {
        if (error)
            *error = tr("An event needs a valid start time.");
        return {};
    }
    QDateTime end = parseIso(row.value("end_at", existing.value("end_at")));
    if (!end.isValid() || end < start)
        row["end_at"] = iso(row.value("all_day", existing.value("all_day")).toInt() ? start : start.addSecs(3600));
    if (row.value("title", existing.value("title")).toString().trimmed().isEmpty())
        row["title"] = tr("New event");
    if (existing.isEmpty() && !row.contains("remind_min"))
        row["remind_min"] = setting("remind.default", "10").toInt();
    if (existing.isEmpty() && row.value("calendar").toString().isEmpty())
        row["calendar"] = tr("Personal");
    return m_store.upsert("events", row);
}

bool Core::deleteEvent(const QString &id) { return m_store.remove("events", id); }

QVariantList Core::eventsBetween(const QDateTime &from, const QDateTime &to) {
    QVariantList out;
    const auto rows = m_store.query(
        "SELECT * FROM events WHERE deleted = 0 AND start_at <= ? AND ((rrule IS NOT NULL AND rrule != '') OR end_at >= ?)",
        {iso(to), iso(from)});
    for (const auto &r : rows) {
        const QVariantMap e = r.toMap();
        const QDateTime start = parseIso(e.value("start_at"));
        const QDateTime end = parseIso(e.value("end_at"));
        const qint64 length = start.secsTo(end.isValid() ? end : start);
        // Pull the window back by the event's length so a series instance
        // that started before `from` but is still running is included.
        for (const QDateTime &when :
             Recurrence::occurrences(start, e.value("rrule").toString(), from.addSecs(-length), to)) {
            if (when.addSecs(length) < from && !(length == 0 && when >= from))
                continue;
            QVariantMap instance = e;
            instance["series_id"] = e.value("id");
            instance["start_at"] = iso(when);
            instance["end_at"] = iso(when.addSecs(length));
            instance["recurring"] = !e.value("rrule").toString().isEmpty();
            instance["repeat_text"] = Recurrence::describe(e.value("rrule").toString());
            out << instance;
        }
    }
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("start_at").toString() < b.toMap().value("start_at").toString();
    });
    return out;
}

QString Core::meetingNotes(const QString &eventId, const QString &occurrenceStart) {
    const QVariantMap ev = m_store.get("events", eventId);
    if (ev.isEmpty())
        return {};
    const QString day = occurrenceStart.isEmpty() ? ev.value("start_at").toString() : occurrenceStart;
    // One notes entry per occurrence: reopen it if it already exists.
    for (const auto &r : m_store.query("SELECT id FROM entries WHERE deleted = 0 AND event_id = ? AND substr(created, 1, 10) = ?",
                                       {eventId, day.left(10)}))
        return r.toMap().value("id").toString();
    QString body = templates().value(7).toMap().value("body").toString();
    if (!ev.value("notes").toString().isEmpty())
        body = ev.value("notes").toString() + "\n\n" + body;
    return saveEntry({{"title", ev.value("title").toString() + " — " + tr("notes")},
                      {"body", body},
                      {"tags", QStringList{"meeting"}},
                      {"event_id", eventId},
                      {"created", day}});
}

QString Core::saveTask(const QVariantMap &input, QString *error) {
    QVariantMap row;
    for (const QString key : {"id", "title", "notes", "due", "priority", "duration_min", "energy", "status", "project",
                              "rrule", "plan_start", "plan_end", "plan_blocks"})
        if (input.contains(key))
            row[key] = input.value(key);
    if (input.contains("tags"))
        row["tags"] = QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(parseTags(input.value("tags")))).toJson(QJsonDocument::Compact));
    const QString id = input.value("id").toString();
    const QVariantMap existing = id.isEmpty() ? QVariantMap{} : m_store.get("tasks", id);
    if (row.value("title", existing.value("title")).toString().trimmed().isEmpty()) {
        if (error)
            *error = tr("A task needs a title.");
        return {};
    }
    if (existing.isEmpty() && row.value("status").toString().isEmpty())
        row["status"] = "open";
    return m_store.upsert("tasks", row);
}

bool Core::deleteTask(const QString &id) { return m_store.remove("tasks", id); }

QVariantMap Core::toggleTask(const QString &id) {
    QVariantMap t = m_store.get("tasks", id);
    if (t.isEmpty())
        return {};
    const QString now = Store::nowIso();
    if (t.value("status").toString() == "done") {
        m_store.upsert("tasks", {{"id", id}, {"status", "open"}, {"completed_at", QVariant()}});
        return {{"id", id}, {"status", "open"}};
    }
    m_store.upsert("sessions", {{"task_id", id}, {"start_at", now}, {"minutes", 0}, {"kind", "complete"}});
    const QString rrule = t.value("rrule").toString();
    const QDateTime due = parseIso(t.value("due"));
    if (!rrule.isEmpty()) {
        // A repeating task rolls forward instead of closing.
        const QDateTime base = due.isValid() ? due : QDateTime::currentDateTime();
        const QDateTime next = Recurrence::nextAfter(base, rrule, std::max(base, QDateTime::currentDateTime()));
        if (next.isValid()) {
            m_store.upsert("tasks", {{"id", id}, {"due", iso(next)}, {"completed_at", now}, {"plan_blocks", QVariant()},
                                     {"plan_start", QVariant()}, {"plan_end", QVariant()}});
            return {{"id", id}, {"status", "open"}, {"next_due", iso(next)}};
        }
    }
    m_store.upsert("tasks", {{"id", id}, {"status", "done"}, {"completed_at", now}});
    return {{"id", id}, {"status", "done"}};
}

QVariantList Core::tasks(const QString &filter, const QString &project) {
    QString sql = "SELECT * FROM tasks WHERE deleted = 0";
    QVariantList binds;
    const QString endOfToday = iso(QDateTime(QDate::currentDate(), QTime(23, 59, 59)));
    if (filter == "open")
        sql += " AND status != 'done'";
    else if (filter == "done")
        sql += " AND status = 'done'";
    else if (filter == "today") {
        sql += " AND status != 'done' AND ((due IS NOT NULL AND due != '' AND due <= ?) OR substr(plan_start, 1, 10) = ?)";
        binds << endOfToday << QDate::currentDate().toString(Qt::ISODate);
    } else if (filter == "upcoming") {
        sql += " AND status != 'done' AND due IS NOT NULL AND due != '' AND due > ?";
        binds << endOfToday;
    } else if (filter == "someday") {
        sql += " AND status != 'done' AND (due IS NULL OR due = '')";
    }
    if (!project.isEmpty()) {
        sql += " AND project = ?";
        binds << project;
    }
    sql += filter == "done" ? " ORDER BY completed_at DESC LIMIT 300"
                            : " ORDER BY (due IS NULL OR due = ''), due, priority DESC, created";
    QVariantList out;
    const QDateTime now = QDateTime::currentDateTime();
    for (const auto &r : m_store.query(sql, binds)) {
        QVariantMap t = r.toMap();
        t["tags"] = parseTags(t.value("tags"));
        const QDateTime due = parseIso(t.value("due"));
        t["overdue"] = due.isValid() && due < now && t.value("status") != "done";
        t["repeat_text"] = Recurrence::describe(t.value("rrule").toString());
        t["plan_blocks"] = QJsonDocument::fromJson(t.value("plan_blocks").toString().toUtf8()).array().toVariantList();
        out << t;
    }
    return out;
}

QStringList Core::projects() {
    QStringList out;
    for (const auto &r : m_store.query("SELECT DISTINCT project FROM tasks WHERE deleted = 0 AND project IS NOT NULL AND project != '' ORDER BY project"))
        out << r.toMap().value("project").toString();
    return out;
}

QString Core::saveHabit(const QVariantMap &input) {
    QVariantMap row;
    for (const QString key : {"id", "name", "color", "target"})
        if (input.contains(key))
            row[key] = input.value(key);
    if (row.value("target").toInt() <= 0 && !input.contains("id"))
        row["target"] = 7;
    return m_store.upsert("habits", row);
}

bool Core::deleteHabit(const QString &id) { return m_store.remove("habits", id); }

QVariantList Core::habits(const QDate &today) {
    QVariantList out;
    const QDate from = today.addDays(-59);
    for (const auto &r : m_store.query("SELECT * FROM habits WHERE deleted = 0 ORDER BY created")) {
        QVariantMap h = r.toMap();
        QSet<QString> done;
        for (const auto &l : m_store.query("SELECT day FROM habit_logs WHERE deleted = 0 AND done = 1 AND habit_id = ? AND day >= ?",
                                           {h.value("id"), from.toString(Qt::ISODate)}))
            done.insert(l.toMap().value("day").toString());
        QVariantList week;
        for (int i = 6; i >= 0; --i) {
            const QDate d = today.addDays(-i);
            week << QVariantMap{{"date", d.toString(Qt::ISODate)}, {"done", done.contains(d.toString(Qt::ISODate))}};
        }
        int streak = 0;
        QDate d = done.contains(today.toString(Qt::ISODate)) ? today : today.addDays(-1);
        while (done.contains(d.toString(Qt::ISODate))) {
            ++streak;
            d = d.addDays(-1);
        }
        int lastWeek = 0;
        for (int i = 0; i < 7; ++i)
            lastWeek += done.contains(today.addDays(-i).toString(Qt::ISODate));
        h["week"] = week;
        h["streak"] = streak;
        h["this_week"] = lastWeek;
        h["done_today"] = done.contains(today.toString(Qt::ISODate));
        out << h;
    }
    return out;
}

bool Core::toggleHabit(const QString &habitId, const QDate &day) {
    // The log id is derived from habit and day, so two devices ticking the same
    // box write the same row instead of creating a duplicate.
    const QString id = habitId + ":" + day.toString(Qt::ISODate);
    const QVariantMap existing = m_store.get("habit_logs", id);
    const int done = existing.isEmpty() ? 1 : (existing.value("done").toInt() && !existing.value("deleted").toInt() ? 0 : 1);
    m_store.upsert("habit_logs", {{"id", id}, {"habit_id", habitId}, {"day", day.toString(Qt::ISODate)}, {"done", done}, {"deleted", 0}});
    return done;
}

void Core::logFocus(const QString &taskId, int minutes) {
    if (minutes <= 0)
        return;
    m_store.upsert("sessions", {{"task_id", taskId},
                                {"start_at", iso(QDateTime::currentDateTime().addSecs(-qint64(minutes) * 60))},
                                {"minutes", minutes},
                                {"kind", "focus"}});
}

QVariantMap Core::agenda(const QDate &day) {
    const QDateTime from(day, QTime(0, 0));
    const QDateTime to(day, QTime(23, 59, 59));
    QVariantList dueTasks, planned;
    const bool isToday = day == QDate::currentDate();
    for (const auto &v : tasks("open")) {
        const QVariantMap t = v.toMap();
        const QDateTime due = parseIso(t.value("due"));
        if (due.isValid() && (due.date() == day || (isToday && due.date() < day)))
            dueTasks << t;
        for (const auto &b : t.value("plan_blocks").toList()) {
            const QVariantMap block = b.toMap();
            if (parseIso(block.value("start")).date() == day)
                planned << QVariantMap{{"task_id", t.value("id")}, {"title", t.value("title")}, {"start", block.value("start")},
                                       {"end", block.value("end")}, {"energy", t.value("energy")}, {"priority", t.value("priority")}};
        }
    }
    std::sort(planned.begin(), planned.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("start").toString() < b.toMap().value("start").toString();
    });
    return {{"date", day.toString(Qt::ISODate)},
            {"events", eventsBetween(from, to)},
            {"tasks", dueTasks},
            {"planned", planned},
            {"entries", entries({{"from", day.toString(Qt::ISODate)}, {"to", day.addDays(1).toString(Qt::ISODate)}})}};
}

QVariantMap Core::today() {
    const QDate day = QDate::currentDate();
    QVariantMap out = agenda(day);
    const QVariantMap stats = insights(60);
    out["streak"] = stats.value("streak_current");
    out["prompt"] = promptFor(day);
    out["on_this_day"] = onThisDay(day);
    out["habits"] = habits(day);
    out["open_tasks"] = tasks("open").size();
    out["vault"] = vaultStatus();
    QVariantList unlocked;
    for (const auto &c : capsules()) {
        const QVariantMap m = c.toMap();
        if (!m.value("sealed").toBool() && m.value("capsule_until").toString().left(10) >= day.addDays(-7).toString(Qt::ISODate))
            unlocked << m;
    }
    out["capsules_opened"] = unlocked;
    return out;
}

QVariantMap Core::quickAdd(const QString &text, const QDateTime &now) {
    const QuickParse p = parseQuick(text, now);
    QVariantMap out = p.toMap();
    QString id, error;
    if (p.title.isEmpty() && p.kind != "entry") {
        out["error"] = tr("Nothing to add.");
        return out;
    }
    if (p.kind == "event") {
        QVariantMap e{{"title", p.title}, {"location", p.location}, {"rrule", p.rrule}, {"notes", QString()}};
        if (p.time.isValid()) {
            QDateTime start = p.start(), end = p.end();
            // A series starts on its first real occurrence ("every weekday"
            // said on a Saturday starts on Monday).
            if (!p.rrule.isEmpty()) {
                const QDateTime first = Recurrence::nextAfter(start, p.rrule, start.addSecs(-1));
                if (first.isValid() && first != start) {
                    end = end.addSecs(start.secsTo(first));
                    start = first;
                }
            }
            e["start_at"] = iso(start);
            e["end_at"] = iso(end);
            e["all_day"] = 0;
            out["start"] = iso(start);
        } else {
            e["start_at"] = iso(QDateTime(p.date, QTime(0, 0)));
            e["end_at"] = iso(QDateTime(p.date, QTime(0, 0)));
            e["all_day"] = 1;
        }
        if (p.remindMin >= 0)
            e["remind_min"] = p.remindMin;
        if (!p.tags.isEmpty())
            e["calendar"] = p.tags.first();
        id = saveEvent(e, &error);
        out["summary"] = tr("Event “%1” on %2").arg(p.title, QLocale().toString(parseIso(e.value("start_at")), "ddd d MMM HH:mm"));
    } else if (p.kind == "task") {
        QVariantMap t{{"title", p.title}, {"priority", p.priority}, {"project", p.project}, {"tags", p.tags},
                      {"rrule", p.rrule}, {"energy", p.energy}};
        if (p.date.isValid())
            t["due"] = iso(QDateTime(p.date, p.time.isValid() ? p.time : QTime(17, 0)));
        if (p.estimateMin > 0 || p.durationMin > 0)
            t["duration_min"] = p.estimateMin > 0 ? p.estimateMin : p.durationMin;
        id = saveTask(t, &error);
        out["summary"] = p.date.isValid() ? tr("Task “%1” due %2").arg(p.title, QLocale().toString(p.date, "ddd d MMM"))
                                          : tr("Task “%1”").arg(p.title);
    } else {
        QVariantMap e{{"body", text.section(':', 1).trimmed()}, {"tags", p.tags}};
        id = saveEntry(e, &error);
        out["summary"] = tr("Journal note saved");
    }
    out["id"] = id;
    if (!error.isEmpty())
        out["error"] = error;
    return out;
}

// ---------------------------------------------------------------- planner

Planner::Config Core::plannerConfig() const {
    Planner::Config c;
    auto time = [&](const char *key, QTime fallback) {
        const QTime t = QTime::fromString(setting(key), "HH:mm");
        return t.isValid() ? t : fallback;
    };
    c.dayStart = time("plan.day_start", c.dayStart);
    c.dayEnd = time("plan.day_end", c.dayEnd);
    c.peakStart = time("plan.peak_start", c.peakStart);
    c.peakEnd = time("plan.peak_end", c.peakEnd);
    const QString days = setting("plan.workdays");
    if (!days.isEmpty()) {
        c.workdays.clear();
        for (const auto &d : days.split(',', Qt::SkipEmptyParts))
            c.workdays << d.toInt();
    }
    c.bufferMin = setting("plan.buffer", QString::number(c.bufferMin)).toInt();
    c.maxChunkMin = setting("plan.max_chunk", QString::number(c.maxChunkMin)).toInt();
    c.horizonDays = setting("plan.horizon", QString::number(c.horizonDays)).toInt();
    return c;
}

QVariantMap Core::plan(bool apply) {
    const QDateTime now = QDateTime::currentDateTime();
    const Planner::Config config = plannerConfig();
    QList<Planner::Interval> busy;
    for (const auto &v : eventsBetween(now.addDays(-1), now.addDays(config.horizonDays + 1))) {
        const QVariantMap e = v.toMap();
        if (e.value("all_day").toInt())
            continue;
        busy << Planner::Interval{parseIso(e.value("start_at")), parseIso(e.value("end_at"))};
    }
    QList<Planner::Task> work;
    for (const auto &v : tasks("open")) {
        const QVariantMap t = v.toMap();
        Planner::Task task;
        task.id = t.value("id").toString();
        task.title = t.value("title").toString();
        task.minutes = t.value("duration_min").toInt();
        task.due = parseIso(t.value("due"));
        task.priority = t.value("priority").toInt();
        task.energy = t.value("energy").toString();
        work << task;
    }
    const Planner::Result result = Planner::plan(work, busy, config, now);
    QVariantMap out = result.toMap();
    if (apply) {
        QHash<QString, QJsonArray> blocks;
        for (const auto &p : result.placements)
            blocks[p.taskId].append(QJsonObject{{"start", iso(p.start)}, {"end", iso(p.end)}});
        for (const auto &task : work) {
            const QJsonArray b = blocks.value(task.id);
            m_store.upsert("tasks", {{"id", task.id},
                                     {"plan_blocks", b.isEmpty() ? QVariant() : QVariant(QString::fromUtf8(QJsonDocument(b).toJson(QJsonDocument::Compact)))},
                                     {"plan_start", b.isEmpty() ? QVariant() : b.first().toObject().value("start").toVariant()},
                                     {"plan_end", b.isEmpty() ? QVariant() : b.last().toObject().value("end").toVariant()}});
        }
        setSetting("plan.last_run", iso(now));
    }
    out["applied"] = apply;
    return out;
}

QVariantMap Core::clearPlan() {
    int n = 0;
    for (const auto &r : m_store.query("SELECT id FROM tasks WHERE deleted = 0 AND plan_blocks IS NOT NULL AND plan_blocks != ''")) {
        m_store.upsert("tasks", {{"id", r.toMap().value("id")}, {"plan_blocks", QVariant()}, {"plan_start", QVariant()}, {"plan_end", QVariant()}});
        ++n;
    }
    return {{"cleared", n}};
}

// ---------------------------------------------------------------- insights

QVariantMap Core::insights(int days) {
    const QDate end = QDate::currentDate();
    const QDate start = end.addDays(-days + 1);
    QMap<QDate, Insights::Day> map;
    for (int i = 0; i < days; ++i) {
        Insights::Day d;
        d.date = start.addDays(i);
        map.insert(d.date, d);
    }
    QHash<QDate, QList<double>> moods, energies;
    for (const auto &r : m_store.query("SELECT created, mood, energy, word_count, tags FROM entries WHERE deleted = 0 AND created >= ?",
                                       {start.toString(Qt::ISODate)})) {
        const QVariantMap e = r.toMap();
        const QDate d = QDate::fromString(e.value("created").toString().left(10), Qt::ISODate);
        if (!map.contains(d))
            continue;
        auto &day = map[d];
        day.words += e.value("word_count").toInt();
        if (e.value("mood").toInt() > 0)
            moods[d] << e.value("mood").toDouble();
        if (e.value("energy").toInt() > 0)
            energies[d] << e.value("energy").toDouble();
        for (const auto &t : parseTags(e.value("tags")))
            if (!day.tags.contains(t))
                day.tags << t;
    }
    for (auto it = moods.begin(); it != moods.end(); ++it) {
        double s = 0;
        for (double v : it.value()) s += v;
        map[it.key()].mood = s / it.value().size();
    }
    for (auto it = energies.begin(); it != energies.end(); ++it) {
        double s = 0;
        for (double v : it.value()) s += v;
        map[it.key()].energy = s / it.value().size();
    }
    for (const auto &v : eventsBetween(QDateTime(start, QTime(0, 0)), QDateTime(end, QTime(23, 59, 59)))) {
        const QVariantMap e = v.toMap();
        if (e.value("all_day").toInt())
            continue;
        const QDateTime s = parseIso(e.value("start_at"));
        if (map.contains(s.date()))
            map[s.date()].meetingHours += s.secsTo(parseIso(e.value("end_at"))) / 3600.0;
    }
    for (const auto &r : m_store.query("SELECT start_at, minutes, kind FROM sessions WHERE deleted = 0 AND start_at >= ?",
                                       {start.toString(Qt::ISODate)})) {
        const QVariantMap s = r.toMap();
        const QDate d = QDate::fromString(s.value("start_at").toString().left(10), Qt::ISODate);
        if (!map.contains(d))
            continue;
        if (s.value("kind") == "complete")
            map[d].tasksDone++;
        else
            map[d].focusMin += s.value("minutes").toInt();
    }
    for (const auto &r : m_store.query("SELECT day FROM habit_logs WHERE deleted = 0 AND done = 1 AND day >= ?", {start.toString(Qt::ISODate)})) {
        const QDate d = QDate::fromString(r.toMap().value("day").toString(), Qt::ISODate);
        if (map.contains(d))
            map[d].habitsDone++;
    }
    QVariantMap out = Insights::compute(map.values());
    QVariantList series;
    for (const auto &d : map)
        series << QVariantMap{{"date", d.date.toString(Qt::ISODate)}, {"mood", d.mood}, {"energy", d.energy},
                              {"meeting_hours", d.meetingHours}, {"tasks_done", d.tasksDone}, {"focus_min", d.focusMin},
                              {"words", d.words}, {"habits_done", d.habitsDone}};
    out["series"] = series;
    out["top_tags"] = tags().mid(0, 12);
    return out;
}

QVariantMap Core::digest(const QDate &from, const QDate &to) {
    const auto list = entries({{"from", from.toString(Qt::ISODate)}, {"to", to.addDays(1).toString(Qt::ISODate)}});
    int words = 0, favorites = 0;
    double moodSum = 0;
    int moodN = 0;
    QHash<QString, int> tagCounts;
    QVariantList highlights;
    for (const auto &v : list) {
        const QVariantMap e = v.toMap();
        words += e.value("word_count").toInt();
        if (e.value("mood").toInt() > 0) {
            moodSum += e.value("mood").toDouble();
            ++moodN;
        }
        for (const auto &t : e.value("tags").toStringList())
            tagCounts[t]++;
        if (e.value("favorite").toInt()) {
            ++favorites;
            highlights << QVariantMap{{"title", e.value("title")}, {"created", e.value("created")}};
        }
    }
    QStringList topTags = tagCounts.keys();
    std::sort(topTags.begin(), topTags.end(), [&](const QString &a, const QString &b) { return tagCounts[a] > tagCounts[b]; });
    int done = 0, focus = 0;
    for (const auto &r : m_store.query("SELECT kind, minutes FROM sessions WHERE deleted = 0 AND start_at >= ? AND start_at < ?",
                                       {from.toString(Qt::ISODate), to.addDays(1).toString(Qt::ISODate)})) {
        if (r.toMap().value("kind") == "complete")
            ++done;
        else
            focus += r.toMap().value("minutes").toInt();
    }
    double meetings = 0;
    int eventCount = 0;
    for (const auto &v : eventsBetween(QDateTime(from, QTime(0, 0)), QDateTime(to, QTime(23, 59, 59)))) {
        const QVariantMap e = v.toMap();
        ++eventCount;
        if (!e.value("all_day").toInt())
            meetings += parseIso(e.value("start_at")).secsTo(parseIso(e.value("end_at"))) / 3600.0;
    }
    return {{"from", from.toString(Qt::ISODate)}, {"to", to.toString(Qt::ISODate)}, {"entries", list.size()},
            {"words", words}, {"mood_average", moodN ? moodSum / moodN : 0.0}, {"top_tags", topTags.mid(0, 5)},
            {"favorites", favorites}, {"highlights", highlights}, {"tasks_done", done}, {"focus_minutes", focus},
            {"events", eventCount}, {"event_hours", meetings}, {"open_tasks", tasks("open").size()}};
}

QString Core::digestText(const QDate &from, const QDate &to) {
    const QVariantMap d = digest(from, to);
    QString text = tr("Between %1 and %2 you wrote %3 entries (%4 words), completed %5 tasks, "
                      "logged %6 minutes of focus and spent %7 hours in %8 calendar events.")
                       .arg(QLocale().toString(from, "d MMM"), QLocale().toString(to, "d MMM yyyy"))
                       .arg(d.value("entries").toInt())
                       .arg(d.value("words").toInt())
                       .arg(d.value("tasks_done").toInt())
                       .arg(d.value("focus_minutes").toInt())
                       .arg(QLocale().toString(d.value("event_hours").toDouble(), 'f', 1))
                       .arg(d.value("events").toInt());
    if (d.value("mood_average").toDouble() > 0)
        text += " " + tr("Average mood: %1 of 5.").arg(QLocale().toString(d.value("mood_average").toDouble(), 'f', 1));
    if (!d.value("top_tags").toStringList().isEmpty())
        text += " " + tr("Most frequent themes: %1.").arg("#" + d.value("top_tags").toStringList().join(", #"));
    return text;
}

// ---------------------------------------------------------------- vault

QVariantMap Core::vaultStatus() const {
    return {{"configured", !setting("vault.verifier").isEmpty()},
            {"unlocked", m_vault.unlocked()},
            {"encrypt_new", setting("vault.encrypt_new") == "1"},
            {"auto_lock_min", setting("vault.auto_lock", "15").toInt()}};
}

bool Core::setupVault(const QString &passphrase, QString *error) {
    if (!setting("vault.verifier").isEmpty()) {
        if (error)
            *error = tr("The vault is already set up.");
        return false;
    }
    if (passphrase.size() < 8) {
        if (error)
            *error = tr("Use a passphrase of at least 8 characters.");
        return false;
    }
    // Another device may already have sealed entries with this passphrase.
    const auto sample = m_store.query("SELECT body FROM entries WHERE encrypted = 1 AND deleted = 0 LIMIT 1");
    if (!m_vault.unlock(passphrase, sample.isEmpty() ? QString() : sample.first().toMap().value("body").toString())) {
        if (error)
            *error = tr("That passphrase does not open the encrypted entries synced from your other devices.");
        return false;
    }
    setSetting("vault.verifier", m_vault.seal("tidemark-vault"));
    setSetting("vault.encrypt_new", "1");
    emit vaultChanged();
    return true;
}

bool Core::unlock(const QString &passphrase) {
    QString sample = setting("vault.verifier");
    if (sample.isEmpty()) {
        const auto rows = m_store.query("SELECT body FROM entries WHERE encrypted = 1 AND deleted = 0 LIMIT 1");
        if (!rows.isEmpty())
            sample = rows.first().toMap().value("body").toString();
    }
    const bool ok = m_vault.unlock(passphrase, sample);
    if (ok && setting("vault.verifier").isEmpty())
        setSetting("vault.verifier", m_vault.seal("tidemark-vault"));
    emit vaultChanged();
    if (ok)
        emit changed("entries");
    return ok;
}

void Core::lock() {
    m_vault.lock();
    emit vaultChanged();
    emit changed("entries");
}

int Core::encryptAll() {
    if (!m_vault.unlocked())
        return 0;
    int n = 0;
    for (const auto &r : m_store.query("SELECT id, body FROM entries WHERE deleted = 0 AND (encrypted IS NULL OR encrypted = 0)")) {
        const QVariantMap e = r.toMap();
        m_store.upsert("entries", {{"id", e.value("id")}, {"body", m_vault.seal(e.value("body").toString())}, {"encrypted", 1}});
        ++n;
    }
    return n;
}

bool Core::changePassphrase(const QString &oldPass, const QString &newPass, QString *error) {
    if (!unlock(oldPass)) {
        if (error)
            *error = tr("The current passphrase is wrong.");
        return false;
    }
    if (newPass.size() < 8) {
        if (error)
            *error = tr("Use a passphrase of at least 8 characters.");
        return false;
    }
    QHash<QString, QString> plain;
    for (const auto &r : m_store.query("SELECT id, body FROM entries WHERE encrypted = 1")) {
        QString text;
        if (!m_vault.open(r.toMap().value("body").toString(), &text)) {
            if (error)
                *error = tr("Some entries were sealed with a different passphrase; nothing was changed.");
            return false;
        }
        plain.insert(r.toMap().value("id").toString(), text);
    }
    Vault fresh;
    fresh.unlock(newPass);
    m_vault = fresh;
    for (auto it = plain.begin(); it != plain.end(); ++it)
        m_store.upsert("entries", {{"id", it.key()}, {"body", m_vault.seal(it.value())}});
    setSetting("vault.verifier", m_vault.seal("tidemark-vault"));
    emit vaultChanged();
    return true;
}

// ---------------------------------------------------------------- interchange

QString Core::atomicWrite(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return file.errorString();
    file.write(data);
    if (!file.commit())
        return file.errorString();
    return {};
}

bool Core::exportJson(const QString &path, QString *error) {
    QJsonObject root{{"format", "tidemark-backup"}, {"version", 1}, {"exported", Store::nowIso()}, {"device", m_store.deviceId()}};
    for (const auto &table : Store::syncedTables()) {
        QJsonArray rows;
        for (const auto &r : m_store.query(QString("SELECT * FROM %1").arg(table)))
            rows.append(QJsonObject::fromVariantMap(r.toMap()));
        root[table] = rows;
    }
    const QString e = atomicWrite(path, QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (error)
        *error = e;
    return e.isEmpty();
}

int Core::importJson(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return -1;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value("format").toString() != "tidemark-backup") {
        if (error)
            *error = tr("This is not a Tidemark backup.");
        return -1;
    }
    QVariantList rows;
    for (const auto &table : Store::syncedTables())
        for (const auto &v : root.value(table).toArray()) {
            QVariantMap m = v.toObject().toVariantMap();
            m["_table"] = table;
            rows << m;
        }
    return m_store.applyRemote(rows);
}

int Core::exportMarkdown(const QString &directory, int *skipped, QString *error) {
    int written = 0, locked = 0;
    QDir().mkpath(directory);
    for (const auto &r : allEntryRows()) {
        const QVariantMap row = r.toMap();
        bool isLocked = false;
        const QString body = plainBody(row, &isLocked);
        if (isLocked) {
            ++locked;
            continue;
        }
        QString slug = row.value("title").toString().toLower();
        slug.replace(QRegularExpression("[^a-z0-9]+"), "-");
        slug = slug.left(50).remove(QRegularExpression("^-+|-+$"));
        const QString name = QString("%1-%2-%3.md").arg(row.value("created").toString().left(10), slug.isEmpty() ? "entry" : slug,
                                                        row.value("id").toString().left(6));
        QString md = "---\n";
        md += "title: \"" + row.value("title").toString().replace("\"", "\\\"") + "\"\n";
        md += "date: " + row.value("created").toString() + "\n";
        md += "journal: \"" + row.value("journal").toString() + "\"\n";
        const QStringList tags = parseTags(row.value("tags"));
        if (!tags.isEmpty())
            md += "tags: [" + tags.join(", ") + "]\n";
        if (row.value("mood").toInt())
            md += "mood: " + row.value("mood").toString() + "\n";
        if (row.value("energy").toInt())
            md += "energy: " + row.value("energy").toString() + "\n";
        if (!row.value("location").toString().isEmpty())
            md += "location: \"" + row.value("location").toString() + "\"\n";
        md += "id: " + row.value("id").toString() + "\n---\n\n" + body + "\n";
        const QString e = atomicWrite(directory + "/" + name, md.toUtf8());
        if (!e.isEmpty()) {
            if (error)
                *error = e;
            return -1;
        }
        ++written;
    }
    if (skipped)
        *skipped = locked;
    return written;
}

int Core::importMarkdown(const QString &directory, QString *error) {
    QStringList paths;
    if (QFileInfo(directory).isFile()) {
        paths << directory;
    } else {
        QDirIterator it(directory, {"*.md", "*.markdown", "*.txt"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext())
            paths << it.next();
    }
    int n = 0;
    for (const QString &path : paths) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        QString text = QString::fromUtf8(file.readAll());
        QVariantMap entry{{"created", iso(QFileInfo(path).lastModified())}};
        if (text.startsWith("---")) {
            const int end = text.indexOf("\n---", 3);
            if (end > 0) {
                for (const QString &line : text.mid(3, end - 3).split('\n')) {
                    const QString key = line.section(':', 0, 0).trimmed();
                    QString value = line.section(':', 1).trimmed();
                    if (value.startsWith('"') && value.endsWith('"'))
                        value = value.mid(1, value.size() - 2);
                    if (key == "title")
                        entry["title"] = value;
                    else if (key == "date" || key == "created") {
                        QDateTime d = QDateTime::fromString(value, Qt::ISODate);
                        if (!d.isValid())
                            d = QDateTime(QDate::fromString(value.left(10), Qt::ISODate), QTime(12, 0));
                        if (d.isValid())
                            entry["created"] = iso(d);
                    } else if (key == "tags")
                        entry["tags"] = value.remove('[').remove(']');
                    else if (key == "mood" || key == "energy")
                        entry[key] = value.toInt();
                    else if (key == "journal" || key == "location")
                        entry[key] = value;
                }
                text = text.mid(end + 4).trimmed();
            }
        }
        if (!entry.contains("title"))
            entry["title"] = QFileInfo(path).completeBaseName();
        entry["body"] = text;
        entry["encrypt"] = setting("vault.encrypt_new") == "1" && m_vault.unlocked();
        if (!saveEntry(entry, error).isEmpty())
            ++n;
    }
    return n;
}

int Core::importDayOne(const QString &path, QString *error) {
    QByteArray data;
    if (path.endsWith(".zip", Qt::CaseInsensitive)) {
        // Day One exports a zip of one JSON file per journal; unzip ships with
        // Omarchy and Debian.
        QProcess unzip;
        unzip.start("unzip", {"-p", path, "*.json"});
        if (!unzip.waitForFinished(60000) || unzip.exitCode() != 0) {
            if (error)
                *error = tr("Could not read the zip file (is “unzip” installed?).");
            return -1;
        }
        data = unzip.readAllStandardOutput();
    } else {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            if (error)
                *error = file.errorString();
            return -1;
        }
        data = file.readAll();
    }
    // A zip with several journals concatenates several JSON documents.
    int n = 0;
    int offset = 0;
    while (offset < data.size()) {
        const int start = data.indexOf('{', offset);
        if (start < 0)
            break;
        QJsonParseError parseError;
        int depth = 0, end = start;
        bool inString = false;
        for (; end < data.size(); ++end) {
            const char c = data[end];
            if (inString) {
                if (c == '\\') ++end;
                else if (c == '"') inString = false;
            } else if (c == '"') inString = true;
            else if (c == '{') ++depth;
            else if (c == '}' && --depth == 0) break;
        }
        const QJsonObject root = QJsonDocument::fromJson(data.mid(start, end - start + 1), &parseError).object();
        offset = end + 1;
        const QString journal = root.value("metadata").toObject().value("name").toString(tr("Day One"));
        for (const auto &v : root.value("entries").toArray()) {
            const QJsonObject e = v.toObject();
            QString text = e.value("text").toString();
            text.replace("\\.", ".").replace("\\-", "-").replace("\\!", "!").replace("\\(", "(").replace("\\)", ")");
            text.remove(QRegularExpression("!\\[\\]\\(dayone-moment:[^)]*\\)"));
            QDateTime created = QDateTime::fromString(e.value("creationDate").toString(), Qt::ISODate).toLocalTime();
            QVariantMap entry{{"body", text.trimmed()},
                              {"created", iso(created)},
                              {"journal", journal},
                              {"favorite", e.value("starred").toBool() ? 1 : 0},
                              {"tags", e.value("tags").toVariant()}};
            const QJsonObject loc = e.value("location").toObject();
            if (!loc.isEmpty())
                entry["location"] = loc.value("placeName").toString(loc.value("localityName").toString());
            const QJsonObject weather = e.value("weather").toObject();
            if (!weather.isEmpty())
                entry["weather"] = QString("%1, %2°C").arg(weather.value("conditionsDescription").toString())
                                       .arg(weather.value("temperatureCelsius").toDouble(), 0, 'f', 0);
            entry["encrypt"] = setting("vault.encrypt_new") == "1" && m_vault.unlocked();
            if (!saveEntry(entry, error).isEmpty())
                ++n;
        }
    }
    if (n == 0 && error && error->isEmpty())
        *error = tr("No Day One entries were found in that file.");
    return n;
}

bool Core::exportIcs(const QString &path, QString *error) {
    QVariantList events = m_store.query("SELECT * FROM events WHERE deleted = 0");
    QVariantList tasks = m_store.query("SELECT * FROM tasks WHERE deleted = 0");
    const QString e = atomicWrite(path, Ics::write(events, tasks, "Tidemark").toUtf8());
    if (error)
        *error = e;
    return e.isEmpty();
}

int Core::importIcs(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return -1;
    }
    int n = 0;
    for (const auto &v : Ics::read(QString::fromUtf8(file.readAll()))) {
        QVariantMap item = v.toMap();
        const QString kind = item.take("kind").toString();
        if (kind == "event") {
            // Re-importing the same calendar updates events instead of doubling them.
            const QString uid = item.value("source_uid").toString();
            if (!uid.isEmpty()) {
                const auto existing = m_store.query("SELECT id FROM events WHERE source_uid = ? AND deleted = 0", {uid});
                if (!existing.isEmpty())
                    item["id"] = existing.first().toMap().value("id");
            }
            if (!saveEvent(item).isEmpty())
                ++n;
        } else {
            item.remove("source_uid");
            if (!saveTask(item).isEmpty())
                ++n;
        }
    }
    return n;
}

bool Core::exportHtml(const QString &path, QString *error) {
    QString html = "<!DOCTYPE html><html><head><meta charset='utf-8'><title>Tidemark journal</title><style>"
                   "body{font:16px/1.6 Georgia,serif;max-width:720px;margin:40px auto;padding:0 20px;color:#222}"
                   "h1{font-family:system-ui;font-weight:600}article{border-top:1px solid #ddd;padding:24px 0}"
                   ".meta{font:13px system-ui;color:#777}.tags span{background:#eef;border-radius:4px;padding:1px 6px;margin-right:4px}"
                   "pre{white-space:pre-wrap;font:inherit}@media print{article{page-break-inside:avoid}}</style></head><body>"
                   "<h1>Tidemark journal</h1><p class='meta'>" + htmlEscape(tr("Exported %1").arg(QLocale().toString(QDateTime::currentDateTime(), QLocale::LongFormat))) + "</p>";
    int locked = 0;
    const auto rows = allEntryRows();
    for (auto it = rows.crbegin(); it != rows.crend(); ++it) {
        const QVariantMap row = it->toMap();
        bool isLocked = false;
        const QString body = plainBody(row, &isLocked);
        if (isLocked || sealedNow(row)) {
            ++locked;
            continue;
        }
        html += "<article><h2>" + htmlEscape(row.value("title").toString()) + "</h2><p class='meta'>" +
                htmlEscape(QLocale().toString(parseIso(row.value("created")), QLocale::LongFormat));
        if (row.value("mood").toInt())
            html += " · " + htmlEscape(tr("mood %1/5").arg(row.value("mood").toInt()));
        if (!row.value("location").toString().isEmpty())
            html += " · " + htmlEscape(row.value("location").toString());
        html += "</p><pre>" + htmlEscape(body) + "</pre>";
        const QStringList t = parseTags(row.value("tags"));
        if (!t.isEmpty())
            html += "<p class='tags'><span>#" + t.join("</span><span>#") + "</span></p>";
        html += "</article>";
    }
    if (locked)
        html += "<p class='meta'>" + htmlEscape(tr("%1 encrypted or sealed entries were left out.").arg(locked)) + "</p>";
    html += "</body></html>";
    const QString e = atomicWrite(path, html.toUtf8());
    if (error)
        *error = e;
    return e.isEmpty();
}

QString Core::attach(const QString &entryId, const QString &filePath, QString *error) {
    const QVariantMap row = m_store.get("entries", entryId);
    QFileInfo info(filePath);
    if (row.isEmpty() || !info.isFile()) {
        if (error)
            *error = tr("Can't attach that file.");
        return {};
    }
    // Attachments are copied, never moved: the original stays where it was.
    const QString dir = dataDirectory() + "/attachments/" + entryId;
    QDir().mkpath(dir);
    QString target = dir + "/" + info.fileName();
    if (QFile::exists(target))
        target = dir + "/" + Store::newId().left(6) + "-" + info.fileName();
    if (!QFile::copy(filePath, target)) {
        if (error)
            *error = tr("Copying the file failed.");
        return {};
    }
    QVariantMap update{{"id", entryId}};
    QString body = plainBody(row);
    const bool image = QStringList{"png", "jpg", "jpeg", "gif", "webp", "svg"}.contains(info.suffix().toLower());
    body += QString("\n\n%1[%2](file://%3)").arg(image ? "!" : "", info.fileName(), target);
    update["body"] = body;
    QString e;
    saveEntry(update, &e);
    if (error)
        *error = e;
    return target;
}
