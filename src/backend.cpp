#include "backend.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUrl>

#include "nlparse.h"
#include "recurrence.h"

Backend::Backend(Core *core, QObject *parent)
    : QObject(parent), m_core(core), m_sync(core), m_reminders(core), m_copilot(core) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(40);
    connect(&m_debounce, &QTimer::timeout, this, [this] {
        ++m_revision;
        emit revisionChanged();
    });
    connect(m_core, &Core::changed, this, &Backend::bump);
    connect(m_core, &Core::vaultChanged, this, &Backend::vaultChanged);
    connect(&m_sync, &SyncService::stateChanged, this, &Backend::syncChanged);
    connect(&m_sync, &SyncService::peersChanged, this, &Backend::syncChanged);
    connect(&m_sync, &SyncService::synced, this, [this](const QString &peer, int received, int) {
        if (received > 0)
            emit toast(tr("%n changes from %1", "", received).arg(peer));
    });

    // Other processes (the CLI, the capture window, `tidemark serve`) write to
    // the same database; a cheap poll of the change counter picks them up.
    m_lastSeq = m_core->store()->currentSeq();
    m_poll.setInterval(2500);
    connect(&m_poll, &QTimer::timeout, this, [this] {
        const qint64 seq = m_core->store()->currentSeq();
        if (seq != m_lastSeq) {
            m_lastSeq = seq;
            bump();
        }
    });
    m_poll.start();

    m_autoLock.setSingleShot(true);
    connect(&m_autoLock, &QTimer::timeout, this, [this] {
        if (m_core->vault()->unlocked()) {
            m_core->lock();
            emit toast(tr("Vault locked after inactivity"));
        }
    });
}

QString Backend::version() const { return QCoreApplication::applicationVersion(); }

void Backend::startServices() {
    m_reminders.start();
    if (m_core->setting("sync.enabled") == "1")
        m_sync.start();
    qApp->installEventFilter(this);
}

bool Backend::eventFilter(QObject *watched, QEvent *event) {
    // Any key or click restarts the vault's idle timer.
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::MouseButtonPress) {
        const int minutes = m_core->setting("vault.auto_lock", "15").toInt();
        if (m_core->vault()->unlocked() && minutes > 0)
            m_autoLock.start(minutes * 60 * 1000);
    }
    return QObject::eventFilter(watched, event);
}

void Backend::bump() {
    m_lastSeq = m_core->store()->currentSeq();
    m_debounce.start();
}

void Backend::fail(const QString &message) {
    m_error = message;
    emit errorChanged();
    emit toast(message);
}

void Backend::clearError() {
    m_error.clear();
    emit errorChanged();
}

QVariantMap Backend::today() { return m_core->today(); }
QVariantMap Backend::agenda(const QString &date) {
    const QDate d = QDate::fromString(date.left(10), Qt::ISODate);
    return m_core->agenda(d.isValid() ? d : QDate::currentDate());
}
QVariantList Backend::entries(const QVariantMap &filter) { return m_core->entries(filter); }
QVariantMap Backend::entry(const QString &id) { return m_core->entry(id); }

QString Backend::saveEntry(const QVariantMap &entry) {
    QString error;
    const QString id = m_core->saveEntry(entry, &error);
    if (id.isEmpty())
        fail(error);
    return id;
}

bool Backend::deleteEntry(const QString &id) { return m_core->deleteEntry(id); }
QStringList Backend::journals() { return m_core->journals(); }
QVariantList Backend::tags() { return m_core->tags(); }
QVariantList Backend::people() { return m_core->people(); }
QVariantList Backend::templates() { return m_core->templates(); }
QVariantList Backend::capsules() { return m_core->capsules(); }
QVariantList Backend::heat(int days) { return m_core->calendarHeat(days); }
QString Backend::prompt() { return m_core->promptFor(QDate::currentDate()); }

QString Backend::attachFile(const QString &entryId, const QUrl &url) {
    QString error;
    const QString path = m_core->attach(entryId, url.toLocalFile(), &error);
    if (path.isEmpty())
        fail(error);
    else
        emit toast(tr("Attached %1").arg(QFileInfo(path).fileName()));
    return path;
}

QVariantList Backend::eventsBetween(const QString &from, const QString &to) {
    return m_core->eventsBetween(QDateTime::fromString(from, Qt::ISODate), QDateTime::fromString(to, Qt::ISODate));
}

QString Backend::saveEvent(const QVariantMap &event) {
    QString error;
    const QString id = m_core->saveEvent(event, &error);
    if (id.isEmpty())
        fail(error);
    return id;
}

bool Backend::deleteEvent(const QString &id) { return m_core->deleteEvent(id); }
QString Backend::meetingNotes(const QString &eventId, const QString &start) { return m_core->meetingNotes(eventId, start); }
QVariantList Backend::tasks(const QString &filter, const QString &project) { return m_core->tasks(filter, project); }

QString Backend::saveTask(const QVariantMap &task) {
    QString error;
    const QString id = m_core->saveTask(task, &error);
    if (id.isEmpty())
        fail(error);
    return id;
}

QVariantMap Backend::toggleTask(const QString &id) { return m_core->toggleTask(id); }
bool Backend::deleteTask(const QString &id) { return m_core->deleteTask(id); }
QStringList Backend::projects() { return m_core->projects(); }
QVariantList Backend::habits() { return m_core->habits(QDate::currentDate()); }
QString Backend::saveHabit(const QVariantMap &habit) { return m_core->saveHabit(habit); }
bool Backend::deleteHabit(const QString &id) { return m_core->deleteHabit(id); }
bool Backend::toggleHabit(const QString &id, const QString &day) {
    const QDate d = QDate::fromString(day, Qt::ISODate);
    return m_core->toggleHabit(id, d.isValid() ? d : QDate::currentDate());
}
void Backend::logFocus(const QString &taskId, int minutes) {
    m_core->logFocus(taskId, minutes);
    emit toast(tr("Logged %n focus minutes", "", minutes));
}

QVariantMap Backend::quickAdd(const QString &text) {
    const QVariantMap result = m_core->quickAdd(text);
    if (!result.value("error").toString().isEmpty())
        fail(result.value("error").toString());
    else
        emit toast(result.value("summary").toString());
    return result;
}

QVariantMap Backend::previewQuick(const QString &text) {
    return parseQuick(text, QDateTime::currentDateTime()).toMap();
}

QString Backend::describeRule(const QString &rrule) { return Recurrence::describe(rrule); }

QVariantMap Backend::plan(bool apply) {
    const QVariantMap result = m_core->plan(apply);
    if (apply)
        emit toast(tr("Planned %n blocks", "", result.value("placements").toList().size()));
    return result;
}

QVariantMap Backend::clearPlan() { return m_core->clearPlan(); }
QVariantMap Backend::insights(int days) { return m_core->insights(days); }
QString Backend::digestText(int days) {
    const QDate to = QDate::currentDate();
    return m_core->digestText(to.addDays(-days + 1), to);
}

bool Backend::setupVault(const QString &passphrase) {
    QString error;
    const bool ok = m_core->setupVault(passphrase, &error);
    if (!ok)
        fail(error);
    else
        emit toast(tr("Vault ready. New entries are encrypted."));
    return ok;
}

bool Backend::unlock(const QString &passphrase) {
    const bool ok = m_core->unlock(passphrase);
    if (!ok)
        fail(tr("Wrong passphrase"));
    else
        m_autoLock.start(std::max(1, m_core->setting("vault.auto_lock", "15").toInt()) * 60 * 1000);
    return ok;
}

void Backend::lock() { m_core->lock(); }
int Backend::encryptAll() {
    const int n = m_core->encryptAll();
    emit toast(tr("Encrypted %n entries", "", n));
    return n;
}
bool Backend::changePassphrase(const QString &oldPass, const QString &newPass) {
    QString error;
    const bool ok = m_core->changePassphrase(oldPass, newPass, &error);
    if (!ok)
        fail(error);
    else
        emit toast(tr("Passphrase changed"));
    return ok;
}

QString Backend::setting(const QString &key, const QString &fallback) { return m_core->setting(key, fallback); }
void Backend::setSetting(const QString &key, const QString &value) { m_core->setSetting(key, value); }
QString Backend::deviceName() { return m_core->store()->deviceName(); }

bool Backend::setSyncEnabled(bool enabled) {
    m_core->setSetting("sync.enabled", enabled ? "1" : "0");
    if (!enabled) {
        m_sync.stop();
        return true;
    }
    QString error;
    if (!m_sync.start(&error)) {
        fail(error);
        return false;
    }
    return true;
}

QString Backend::meshSecret() { return m_sync.meshSecret(); }
QString Backend::createMesh() { return m_sync.createMesh(); }
bool Backend::joinMesh(const QString &secret) {
    QString error;
    const bool ok = m_sync.joinMesh(secret, &error);
    if (!ok)
        fail(error);
    return ok;
}
QVariantList Backend::peers() { return m_sync.peers(); }
void Backend::addPeer(const QString &host, int port) { m_sync.addPeer(host, quint16(port > 0 ? port : SyncService::kDefaultPort)); }
void Backend::removePeer(const QString &id) { m_sync.removePeer(id); }
void Backend::syncNow() { m_sync.syncAll(); }
QString Backend::companionUrl() { return m_sync.companionUrl(); }
QString Backend::pairingUrl() { return m_sync.pairingUrl(); }
QString Backend::qr(const QString &text) { return m_sync.qrDataUrl(text); }
QString Backend::rotateToken() { return m_sync.rotateCompanionToken(); }
QStringList Backend::addresses() { return m_sync.addresses(); }

bool Backend::aiConfigured() { return m_copilot.configured(); }
bool Backend::aiLocal() { return m_copilot.isLocalEndpoint(); }

void Backend::handleAi(const QString &kind, const QString &text, const QString &error) {
    m_aiBusy = false;
    emit aiBusyChanged();
    emit aiResult(kind, text, error);
}

void Backend::aiReflect(const QString &text) {
    m_aiBusy = true;
    emit aiBusyChanged();
    m_copilot.reflect(text, [this](const QString &t, const QString &e) { handleAi("reflect", t, e); });
}
void Backend::aiDigest() {
    m_aiBusy = true;
    emit aiBusyChanged();
    m_copilot.weeklyDigest([this](const QString &t, const QString &e) { handleAi("digest", t, e); });
}
void Backend::aiPlan() {
    m_aiBusy = true;
    emit aiBusyChanged();
    m_copilot.planAdvice([this](const QString &t, const QString &e) { handleAi("plan", t, e); });
}
void Backend::aiAsk(const QString &question) {
    m_aiBusy = true;
    emit aiBusyChanged();
    m_copilot.askJournal(question, [this](const QString &t, const QString &e) { handleAi("ask", t, e); });
}

QString Backend::exportAs(const QString &kind) {
    QString base = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (base.isEmpty())
        base = QDir::homePath();
    const QString dir = base + "/Tidemark/" + QDateTime::currentDateTime().toString("yyyy-MM-dd-HHmm");
    QString error, path;
    bool ok = false;
    if (kind == "json") {
        path = dir + "/tidemark-backup.json";
        ok = m_core->exportJson(path, &error);
    } else if (kind == "ics") {
        path = dir + "/tidemark.ics";
        ok = m_core->exportIcs(path, &error);
    } else if (kind == "html") {
        path = dir + "/tidemark-journal.html";
        ok = m_core->exportHtml(path, &error);
    } else if (kind == "md") {
        path = dir + "/markdown";
        int skipped = 0;
        const int n = m_core->exportMarkdown(path, &skipped, &error);
        ok = n >= 0;
        if (ok && skipped)
            emit toast(tr("%1 encrypted entries were skipped; unlock the vault to include them.").arg(skipped));
    }
    if (!ok) {
        fail(error.isEmpty() ? tr("Export failed") : error);
        return {};
    }
    emit toast(tr("Exported to %1").arg(path));
    return path;
}

QString Backend::importPath(const QUrl &url) {
    const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
    QFileInfo info(path);
    QString error;
    int n = -1;
    QString kind;
    if (info.isDir()) {
        kind = tr("Markdown");
        n = m_core->importMarkdown(path, &error);
    } else if (info.suffix().compare("ics", Qt::CaseInsensitive) == 0) {
        kind = tr("Calendar");
        n = m_core->importIcs(path, &error);
    } else if (info.suffix().compare("zip", Qt::CaseInsensitive) == 0) {
        kind = tr("Day One");
        n = m_core->importDayOne(path, &error);
    } else if (info.suffix().compare("md", Qt::CaseInsensitive) == 0 || info.suffix().compare("txt", Qt::CaseInsensitive) == 0) {
        kind = tr("Markdown");
        n = m_core->importMarkdown(path, &error);
    } else if (info.suffix().compare("json", Qt::CaseInsensitive) == 0) {
        QFile f(path);
        const bool tidemark = f.open(QIODevice::ReadOnly) && f.read(4096).contains("tidemark-backup");
        kind = tidemark ? tr("Tidemark backup") : tr("Day One");
        n = tidemark ? m_core->importJson(path, &error) : m_core->importDayOne(path, &error);
    } else {
        fail(tr("Drop a .ics calendar, a Tidemark or Day One .json/.zip export, or a folder of Markdown files."));
        return {};
    }
    if (n < 0) {
        fail(error);
        return {};
    }
    const QString message = tr("Imported %1 items from %2").arg(n).arg(kind);
    emit toast(message);
    return message;
}

void Backend::openPath(const QString &path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); }
