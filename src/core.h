#pragma once

#include <QDateTime>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include "crypto.h"
#include "planner.h"
#include "store.h"

// Everything Tidemark knows how to do, in one place, for the window, the
// command line and the sync/companion server alike. Methods take and return
// JSON-shaped maps so each front end can pass them straight through.
class Core : public QObject {
    Q_OBJECT

public:
    explicit Core(const QString &databasePath = {}, QObject *parent = nullptr);

    bool open(QString *error = nullptr);
    Store *store() { return &m_store; }
    static QString defaultDatabasePath();
    static QString dataDirectory();

    QString setting(const QString &key, const QString &fallback = {}) const { return m_store.setting(key, fallback); }
    void setSetting(const QString &key, const QString &value) { m_store.setSetting(key, value); }

    // Journal
    QString saveEntry(const QVariantMap &input, QString *error = nullptr);
    QVariantMap entry(const QString &id);
    QVariantList entries(const QVariantMap &filter = {});
    bool deleteEntry(const QString &id);
    QVariantList onThisDay(const QDate &day);
    QStringList journals();
    QVariantList tags();
    QVariantList people();
    QVariantMap entryContext(const QString &id);
    QVariantList capsules();
    QVariantList templates() const;
    QString promptFor(const QDate &day) const;
    QVariantList calendarHeat(int days);

    // Scheduler
    QString saveEvent(const QVariantMap &input, QString *error = nullptr);
    bool deleteEvent(const QString &id);
    QVariantList eventsBetween(const QDateTime &from, const QDateTime &to);
    QString meetingNotes(const QString &eventId, const QString &occurrenceStart);

    QString saveTask(const QVariantMap &input, QString *error = nullptr);
    bool deleteTask(const QString &id);
    QVariantMap toggleTask(const QString &id);
    QVariantList tasks(const QString &filter = "open", const QString &project = {});
    QStringList projects();

    QString saveHabit(const QVariantMap &input);
    bool deleteHabit(const QString &id);
    QVariantList habits(const QDate &today);
    bool toggleHabit(const QString &habitId, const QDate &day);

    void logFocus(const QString &taskId, int minutes);

    QVariantMap agenda(const QDate &day);
    QVariantMap today();
    QVariantMap quickAdd(const QString &text, const QDateTime &now = QDateTime::currentDateTime());

    // Advanced
    Planner::Config plannerConfig() const;
    QVariantMap plan(bool apply);
    QVariantMap clearPlan();
    QVariantMap insights(int days);
    QVariantMap digest(const QDate &from, const QDate &to);
    QString digestText(const QDate &from, const QDate &to);

    // Vault
    QVariantMap vaultStatus() const;
    bool setupVault(const QString &passphrase, QString *error = nullptr);
    bool unlock(const QString &passphrase);
    void lock();
    int encryptAll();
    bool changePassphrase(const QString &oldPass, const QString &newPass, QString *error = nullptr);
    Vault *vault() { return &m_vault; }

    // Interchange
    bool exportJson(const QString &path, QString *error = nullptr);
    int exportMarkdown(const QString &directory, int *skipped = nullptr, QString *error = nullptr);
    bool exportIcs(const QString &path, QString *error = nullptr);
    bool exportHtml(const QString &path, QString *error = nullptr);
    int importJson(const QString &path, QString *error = nullptr);
    int importIcs(const QString &path, QString *error = nullptr);
    int importDayOne(const QString &path, QString *error = nullptr);
    int importMarkdown(const QString &directory, QString *error = nullptr);
    QString attach(const QString &entryId, const QString &filePath, QString *error = nullptr);

    static QStringList parseTags(const QVariant &value);
    static int countWords(const QString &text);

signals:
    void changed(const QString &table);
    void vaultChanged();

private:
    QVariantMap present(const QVariantMap &row, bool full);
    QString plainBody(const QVariantMap &row, bool *locked = nullptr);
    bool sealedNow(const QVariantMap &row) const;
    QVariantList allEntryRows();
    QString atomicWrite(const QString &path, const QByteArray &data);

    Store m_store;
    Vault m_vault;
};
