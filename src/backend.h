#pragma once

#include <QObject>
#include <QTimer>
#include <QVariant>

#include "copilot.h"
#include "core.h"
#include "reminders.h"
#include "sync.h"

// The window's view of Core. QML reads through invokables that return plain
// lists and maps, and re-reads whenever `revision` ticks, which happens after
// any change: from this window, a sync, the CLI, or the capture window.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(bool vaultConfigured READ vaultConfigured NOTIFY vaultChanged)
    Q_PROPERTY(bool vaultUnlocked READ vaultUnlocked NOTIFY vaultChanged)
    Q_PROPERTY(bool syncRunning READ syncRunning NOTIFY syncChanged)
    Q_PROPERTY(QString syncStatus READ syncStatus NOTIFY syncChanged)
    Q_PROPERTY(bool aiBusy READ aiBusy NOTIFY aiBusyChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit Backend(Core *core, QObject *parent = nullptr);

    int revision() const { return m_revision; }
    bool vaultConfigured() const { return m_core->vaultStatus().value("configured").toBool(); }
    bool vaultUnlocked() const { return m_core->vault()->unlocked(); }
    bool syncRunning() const { return m_sync.running(); }
    QString syncStatus() const { return m_sync.status(); }
    bool aiBusy() const { return m_aiBusy; }
    QString version() const;
    QString error() const { return m_error; }

    void startServices();
    bool eventFilter(QObject *watched, QEvent *event) override;

    // Journal
    Q_INVOKABLE QVariantMap today();
    Q_INVOKABLE QVariantMap agenda(const QString &date);
    Q_INVOKABLE QVariantList entries(const QVariantMap &filter);
    Q_INVOKABLE QVariantMap entry(const QString &id);
    Q_INVOKABLE QString saveEntry(const QVariantMap &entry);
    Q_INVOKABLE bool deleteEntry(const QString &id);
    Q_INVOKABLE QStringList journals();
    Q_INVOKABLE QVariantList tags();
    Q_INVOKABLE QVariantList people();
    Q_INVOKABLE QVariantList templates();
    Q_INVOKABLE QVariantList capsules();
    Q_INVOKABLE QVariantList heat(int days);
    Q_INVOKABLE QString prompt();
    Q_INVOKABLE QString attachFile(const QString &entryId, const QUrl &url);

    // Scheduler
    Q_INVOKABLE QVariantList eventsBetween(const QString &from, const QString &to);
    Q_INVOKABLE QString saveEvent(const QVariantMap &event);
    Q_INVOKABLE bool deleteEvent(const QString &id);
    Q_INVOKABLE QString meetingNotes(const QString &eventId, const QString &start);
    Q_INVOKABLE QVariantList tasks(const QString &filter, const QString &project = {});
    Q_INVOKABLE QString saveTask(const QVariantMap &task);
    Q_INVOKABLE QVariantMap toggleTask(const QString &id);
    Q_INVOKABLE bool deleteTask(const QString &id);
    Q_INVOKABLE QStringList projects();
    Q_INVOKABLE QVariantList habits();
    Q_INVOKABLE QString saveHabit(const QVariantMap &habit);
    Q_INVOKABLE bool deleteHabit(const QString &id);
    Q_INVOKABLE bool toggleHabit(const QString &id, const QString &day);
    Q_INVOKABLE void logFocus(const QString &taskId, int minutes);
    Q_INVOKABLE QVariantMap quickAdd(const QString &text);
    Q_INVOKABLE QVariantMap previewQuick(const QString &text);
    Q_INVOKABLE QString describeRule(const QString &rrule);

    // Advanced
    Q_INVOKABLE QVariantMap plan(bool apply);
    Q_INVOKABLE QVariantMap clearPlan();
    Q_INVOKABLE QVariantMap insights(int days);
    Q_INVOKABLE QString digestText(int days);

    // Vault
    Q_INVOKABLE bool setupVault(const QString &passphrase);
    Q_INVOKABLE bool unlock(const QString &passphrase);
    Q_INVOKABLE void lock();
    Q_INVOKABLE int encryptAll();
    Q_INVOKABLE bool changePassphrase(const QString &oldPass, const QString &newPass);

    // Settings
    Q_INVOKABLE QString setting(const QString &key, const QString &fallback = {});
    Q_INVOKABLE void setSetting(const QString &key, const QString &value);
    Q_INVOKABLE QString deviceName();

    // Sync and companion
    Q_INVOKABLE bool setSyncEnabled(bool enabled);
    Q_INVOKABLE QString meshSecret();
    Q_INVOKABLE QString createMesh();
    Q_INVOKABLE bool joinMesh(const QString &secret);
    Q_INVOKABLE QVariantList peers();
    Q_INVOKABLE void addPeer(const QString &host, int port);
    Q_INVOKABLE void removePeer(const QString &id);
    Q_INVOKABLE void syncNow();
    Q_INVOKABLE QString companionUrl();
    Q_INVOKABLE QString pairingUrl();
    Q_INVOKABLE QString qr(const QString &text);
    Q_INVOKABLE QString rotateToken();
    Q_INVOKABLE QStringList addresses();

    // AI
    Q_INVOKABLE bool aiConfigured();
    Q_INVOKABLE bool aiLocal();
    Q_INVOKABLE void aiReflect(const QString &text);
    Q_INVOKABLE void aiDigest();
    Q_INVOKABLE void aiPlan();
    Q_INVOKABLE void aiAsk(const QString &question);

    // Files
    Q_INVOKABLE QString exportAs(const QString &kind);
    Q_INVOKABLE QString importPath(const QUrl &url);
    Q_INVOKABLE void openPath(const QString &path);
    Q_INVOKABLE void clearError();

signals:
    void revisionChanged();
    void vaultChanged();
    void syncChanged();
    void aiBusyChanged();
    void errorChanged();
    void toast(const QString &message);
    void aiResult(const QString &kind, const QString &text, const QString &error);

private:
    void bump();
    void fail(const QString &message);
    void handleAi(const QString &kind, const QString &text, const QString &error);

    Core *m_core;
    SyncService m_sync;
    Reminders m_reminders;
    Copilot m_copilot;
    int m_revision = 0;
    qint64 m_lastSeq = 0;
    bool m_aiBusy = false;
    QString m_error;
    QTimer m_debounce;
    QTimer m_poll;
    QTimer m_autoLock;
};
