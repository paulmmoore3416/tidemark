#include "store.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHostInfo>
#include <QRegularExpression>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QUuid>

namespace {

// Column lists per synced table. Bookkeeping columns (hlc, seq, deleted) are
// appended by columns(). Names avoid SQL keywords (start/end), and every
// column is untyped so SQLite stores what it is given.
const QHash<QString, QStringList> &schema() {
    static const QHash<QString, QStringList> tables{
        {"entries", {"id", "journal", "title", "body", "mood", "energy", "tags", "location", "weather",
                     "favorite", "created", "updated", "encrypted", "capsule_until", "event_id", "word_count"}},
        {"events", {"id", "title", "start_at", "end_at", "all_day", "location", "notes", "calendar", "color",
                    "rrule", "remind_min", "entry_id", "source_uid", "created", "updated"}},
        {"tasks", {"id", "title", "notes", "due", "priority", "duration_min", "energy", "status", "project",
                   "tags", "rrule", "plan_start", "plan_end", "plan_blocks", "completed_at", "created", "updated"}},
        {"habits", {"id", "name", "color", "target", "created", "updated"}},
        {"habit_logs", {"id", "habit_id", "day", "done", "created", "updated"}},
        {"sessions", {"id", "task_id", "start_at", "minutes", "kind", "created", "updated"}},
    };
    return tables;
}

} // namespace

Store::Store(const QString &path, QObject *parent)
    : QObject(parent), m_path(path), m_connection("tidemark-" + newId()) {}

Store::~Store() {
    {
        QSqlDatabase db = QSqlDatabase::database(m_connection, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

const QStringList &Store::syncedTables() {
    static const QStringList tables{"entries", "events", "tasks", "habits", "habit_logs", "sessions"};
    return tables;
}

QStringList Store::columns(const QString &table) {
    return schema().value(table) + QStringList{"hlc", "seq", "deleted"};
}

QString Store::newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

QString Store::nowIso() { return QDateTime::currentDateTime().toString(Qt::ISODate); }

bool Store::open(QString *error) {
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", m_connection);
    db.setDatabaseName(m_path);
    if (!db.open()) {
        if (error)
            *error = tr("Could not open the database at %1: %2").arg(m_path, db.lastError().text());
        return false;
    }
    QSqlQuery pragma(db);
    // WAL keeps the GUI, the CLI and the sync server from blocking each other.
    pragma.exec("PRAGMA journal_mode=WAL");
    pragma.exec("PRAGMA busy_timeout=5000");
    pragma.exec("PRAGMA foreign_keys=OFF");

    QStringList ddl{"CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT)",
                    "CREATE TABLE IF NOT EXISTS settings (key TEXT PRIMARY KEY, value TEXT)"};
    for (const auto &table : syncedTables()) {
        QStringList cols;
        for (const auto &c : columns(table))
            cols << (c == "id" ? "id TEXT PRIMARY KEY" : c);
        ddl << QString("CREATE TABLE IF NOT EXISTS %1 (%2)").arg(table, cols.join(", "));
        ddl << QString("CREATE INDEX IF NOT EXISTS %1_seq ON %1(seq)").arg(table);
    }
    ddl << "CREATE INDEX IF NOT EXISTS entries_created ON entries(created)"
        << "CREATE INDEX IF NOT EXISTS events_start ON events(start_at)"
        << "CREATE INDEX IF NOT EXISTS tasks_due ON tasks(due)";
    for (const auto &statement : ddl) {
        QString e;
        if (!exec(statement, {}, &e)) {
            if (error)
                *error = e;
            return false;
        }
    }
    // Older databases gain new columns without a migration step.
    for (const auto &table : syncedTables()) {
        QSqlRecord record = db.record(table);
        for (const auto &c : columns(table))
            if (record.indexOf(c) < 0)
                exec(QString("ALTER TABLE %1 ADD COLUMN %2").arg(table, c));
    }

    m_fts = exec("CREATE VIRTUAL TABLE IF NOT EXISTS entries_fts USING fts5(id UNINDEXED, title, body, "
                 "tokenize='porter unicode61')");

    m_deviceId = meta("device_id");
    if (m_deviceId.isEmpty()) {
        m_deviceId = QUuid::createUuid().toString(QUuid::Id128).left(12);
        setMeta("device_id", m_deviceId);
    }
    const QString last = meta("hlc");
    if (!last.isEmpty())
        observeHlc(last);
    return true;
}

QString Store::deviceName() const {
    const QString name = setting("device_name");
    return name.isEmpty() ? QHostInfo::localHostName() : name;
}

QString Store::nextHlc() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now > m_hlcMs) {
        m_hlcMs = now;
        m_hlcCounter = 0;
    } else {
        ++m_hlcCounter;
    }
    const QString stamp = QString("%1.%2.%3")
                              .arg(m_hlcMs, 13, 10, QChar('0'))
                              .arg(m_hlcCounter, 5, 10, QChar('0'))
                              .arg(m_deviceId);
    setMeta("hlc", stamp);
    return stamp;
}

void Store::observeHlc(const QString &remote) {
    const QStringList parts = remote.split('.');
    if (parts.size() < 2)
        return;
    const qint64 ms = parts[0].toLongLong();
    const int counter = parts[1].toInt();
    if (ms > m_hlcMs || (ms == m_hlcMs && counter > m_hlcCounter)) {
        m_hlcMs = ms;
        m_hlcCounter = counter;
    }
}

qint64 Store::hlcMillis(const QString &hlc) { return hlc.section('.', 0, 0).toLongLong(); }

QVariantMap Store::get(const QString &table, const QString &id) const {
    if (!schema().contains(table))
        return {};
    const QVariantList rows = query(QString("SELECT * FROM %1 WHERE id = ?").arg(table), {id});
    return rows.isEmpty() ? QVariantMap{} : rows.first().toMap();
}

QVariantList Store::query(const QString &sql, const QVariantList &binds) const {
    QVariantList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(sql);
    for (const auto &b : binds)
        q.addBindValue(b);
    if (!q.exec()) {
        qWarning("tidemark: query failed: %s (%s)", qPrintable(q.lastError().text()), qPrintable(sql));
        return out;
    }
    while (q.next()) {
        QVariantMap row;
        const QSqlRecord r = q.record();
        for (int i = 0; i < r.count(); ++i)
            row.insert(r.fieldName(i), q.value(i));
        out << row;
    }
    return out;
}

bool Store::exec(const QString &sql, const QVariantList &binds, QString *error) {
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(sql);
    for (const auto &b : binds)
        q.addBindValue(b);
    if (!q.exec()) {
        if (error)
            *error = q.lastError().text();
        return false;
    }
    return true;
}

QString Store::meta(const QString &key) const {
    const auto rows = query("SELECT value FROM meta WHERE key = ?", {key});
    return rows.isEmpty() ? QString() : rows.first().toMap().value("value").toString();
}

void Store::setMeta(const QString &key, const QString &value) {
    exec("INSERT INTO meta(key, value) VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value",
         {key, value});
}

QString Store::setting(const QString &key, const QString &fallback) const {
    const auto rows = query("SELECT value FROM settings WHERE key = ?", {key});
    return rows.isEmpty() ? fallback : rows.first().toMap().value("value").toString();
}

void Store::setSetting(const QString &key, const QString &value) {
    exec("INSERT INTO settings(key, value) VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value",
         {key, value});
    emit changed("settings");
}

qint64 Store::currentSeq() const { return meta("seq").toLongLong(); }

qint64 Store::bumpSeq() {
    const qint64 next = currentSeq() + 1;
    setMeta("seq", QString::number(next));
    return next;
}

void Store::writeRow(const QString &table, const QVariantMap &row) {
    const QStringList cols = columns(table);
    QStringList marks;
    QVariantList values;
    for (const auto &c : cols) {
        marks << "?";
        values << row.value(c);
    }
    QStringList updates;
    for (const auto &c : cols)
        if (c != "id")
            updates << QString("%1 = excluded.%1").arg(c);
    QString error;
    if (!exec(QString("INSERT INTO %1 (%2) VALUES (%3) ON CONFLICT(id) DO UPDATE SET %4")
                  .arg(table, cols.join(", "), marks.join(", "), updates.join(", ")),
              values, &error))
        qWarning("tidemark: write to %s failed: %s", qPrintable(table), qPrintable(error));
    if (table == "entries")
        indexEntry(row);
}

void Store::indexEntry(const QVariantMap &row) {
    if (!m_fts)
        return;
    const QString id = row.value("id").toString();
    exec("DELETE FROM entries_fts WHERE id = ?", {id});
    if (row.value("deleted").toInt())
        return;
    // Encrypted and sealed bodies are never indexed: the index would leak them.
    const bool hidden = row.value("encrypted").toInt() || !row.value("capsule_until").toString().isEmpty();
    exec("INSERT INTO entries_fts(id, title, body) VALUES(?, ?, ?)",
         {id, row.value("title").toString(), hidden ? QString() : row.value("body").toString()});
}

QString Store::upsert(const QString &table, QVariantMap row) {
    if (!schema().contains(table))
        return {};
    QString id = row.value("id").toString();
    QVariantMap merged;
    if (!id.isEmpty())
        merged = get(table, id);
    if (id.isEmpty())
        id = newId();
    for (auto it = row.begin(); it != row.end(); ++it)
        merged.insert(it.key(), it.value());
    merged["id"] = id;
    const QString now = nowIso();
    if (merged.value("created").toString().isEmpty())
        merged["created"] = now;
    merged["updated"] = now;
    merged["hlc"] = nextHlc();
    merged["seq"] = bumpSeq();
    if (!merged.contains("deleted") || merged.value("deleted").isNull())
        merged["deleted"] = 0;
    writeRow(table, merged);
    emit changed(table);
    return id;
}

bool Store::remove(const QString &table, const QString &id) {
    QVariantMap row = get(table, id);
    if (row.isEmpty())
        return false;
    row["deleted"] = 1;
    upsert(table, row);
    return true;
}

QVariantList Store::changesSince(qint64 seq, int limit, qint64 *lastSeq) const {
    // Collect from every table, then keep the oldest `limit` so a cursor that
    // stops partway never skips a row.
    QVariantList all;
    for (const auto &table : syncedTables()) {
        const auto rows = query(QString("SELECT * FROM %1 WHERE seq > ? ORDER BY seq LIMIT ?").arg(table),
                                {seq, limit});
        for (const auto &r : rows) {
            QVariantMap m = r.toMap();
            m["_table"] = table;
            all << m;
        }
    }
    std::sort(all.begin(), all.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("seq").toLongLong() < b.toMap().value("seq").toLongLong();
    });
    if (all.size() > limit)
        all = all.mid(0, limit);
    qint64 last = seq;
    for (const auto &r : all)
        last = std::max(last, r.toMap().value("seq").toLongLong());
    if (lastSeq)
        *lastSeq = last;
    return all;
}

int Store::applyRemote(const QVariantList &rows) {
    int applied = 0;
    QSet<QString> touched;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    for (const auto &value : rows) {
        QVariantMap row = value.toMap();
        const QString table = row.take("_table").toString();
        const QString id = row.value("id").toString();
        const QString hlc = row.value("hlc").toString();
        if (!schema().contains(table) || id.isEmpty() || hlc.isEmpty())
            continue;
        observeHlc(hlc);
        const QVariantMap local = get(table, id);
        if (!local.isEmpty() && local.value("hlc").toString() >= hlc)
            continue;
        QVariantMap clean;
        for (const auto &c : columns(table))
            clean.insert(c, row.value(c));
        clean["seq"] = bumpSeq();
        writeRow(table, clean);
        touched.insert(table);
        ++applied;
    }
    db.commit();
    if (applied)
        setMeta("hlc", QString("%1.%2.%3").arg(m_hlcMs, 13, 10, QChar('0')).arg(m_hlcCounter, 5, 10, QChar('0')).arg(m_deviceId));
    for (const auto &t : touched)
        emit changed(t);
    return applied;
}

QStringList Store::searchEntryIds(const QString &text, int limit) const {
    QStringList ids;
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
        return ids;
    if (m_fts) {
        // Each word becomes a quoted prefix term, so user input can't inject
        // FTS syntax and partial words still match while typing.
        QStringList terms;
        static const QRegularExpression split("\\s+");
        for (QString word : trimmed.split(split, Qt::SkipEmptyParts)) {
            word.replace('"', "");
            if (!word.isEmpty())
                terms << QString("\"%1\"*").arg(word);
        }
        const auto rows = query("SELECT id FROM entries_fts WHERE entries_fts MATCH ? ORDER BY rank LIMIT ?",
                                {terms.join(' '), limit});
        for (const auto &r : rows)
            ids << r.toMap().value("id").toString();
        return ids;
    }
    const auto rows = query("SELECT id FROM entries WHERE deleted = 0 AND (title LIKE ? OR (encrypted = 0 AND body LIKE ?)) "
                            "ORDER BY created DESC LIMIT ?",
                            {"%" + trimmed + "%", "%" + trimmed + "%", limit});
    for (const auto &r : rows)
        ids << r.toMap().value("id").toString();
    return ids;
}
