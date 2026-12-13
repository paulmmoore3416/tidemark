#pragma once

#include <QHash>
#include <QObject>
#include <QSqlDatabase>
#include <QStringList>
#include <QVariant>

// The local database. Every synced row carries three bookkeeping columns:
//   hlc     – a hybrid logical clock stamp from the device that last wrote it,
//             used to decide which of two concurrent edits wins;
//   seq     – this device's own change counter, bumped whenever the row
//             changes here (locally or by a merge), which peers use as a
//             cursor so changes that arrive through a third device are still
//             forwarded;
//   deleted – a tombstone, so deletions sync like any other edit.
class Store : public QObject {
    Q_OBJECT

public:
    explicit Store(const QString &path, QObject *parent = nullptr);
    ~Store() override;

    bool open(QString *error = nullptr);
    QString path() const { return m_path; }
    bool hasFullText() const { return m_fts; }

    static const QStringList &syncedTables();
    static QStringList columns(const QString &table);

    QString deviceId() const { return m_deviceId; }
    QString deviceName() const;

    // Hybrid logical clock: "<13-digit ms>.<5-digit counter>.<device>" so a
    // plain string comparison orders stamps, and ties break by device id.
    QString nextHlc();
    void observeHlc(const QString &remote);
    static qint64 hlcMillis(const QString &hlc);

    QVariantMap get(const QString &table, const QString &id) const;
    QVariantList query(const QString &sql, const QVariantList &binds = {}) const;
    bool exec(const QString &sql, const QVariantList &binds = {}, QString *error = nullptr);

    // Writes a row as a local edit: fills id/created/updated, stamps a new
    // hlc and seq, and returns the id.
    QString upsert(const QString &table, QVariantMap row);
    bool remove(const QString &table, const QString &id);

    // Sync: rows changed here after `seq`, oldest first, with table names.
    QVariantList changesSince(qint64 seq, int limit, qint64 *lastSeq) const;
    qint64 currentSeq() const;
    // Merges rows from a peer: last writer (by hlc) wins, per row.
    int applyRemote(const QVariantList &rows);

    QString setting(const QString &key, const QString &fallback = {}) const;
    void setSetting(const QString &key, const QString &value);

    QStringList searchEntryIds(const QString &text, int limit = 200) const;

    static QString newId();
    static QString nowIso();

signals:
    void changed(const QString &table);

private:
    void writeRow(const QString &table, const QVariantMap &row);
    void indexEntry(const QVariantMap &row);
    qint64 bumpSeq();
    QString meta(const QString &key) const;
    void setMeta(const QString &key, const QString &value);

    QString m_path;
    QString m_connection;
    QString m_deviceId;
    qint64 m_hlcMs = 0;
    int m_hlcCounter = 0;
    bool m_fts = false;
};
