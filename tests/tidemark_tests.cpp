#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "core.h"
#include "crypto.h"
#include "ics.h"
#include "insights.h"
#include "nlparse.h"
#include "planner.h"
#include "recurrence.h"
#include "store.h"
#include "sync.h"
#include "theme.h"
#include "translator.h"

class TidemarkTests : public QObject {
    Q_OBJECT

private:
    static void write(const QString &path, const QByteArray &contents) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
    const QDateTime saturdayNoon{QDate(2026, 12, 12), QTime(12, 0)};

private slots:
    // ---------------------------------------------------------- store & sync
    void hlcIsMonotonicAndOrdered() {
        QTemporaryDir dir;
        Store store(dir.filePath("a.db"));
        QVERIFY(store.open());
        QString previous;
        for (int i = 0; i < 200; ++i) {
            const QString next = store.nextHlc();
            QVERIFY2(next > previous, qPrintable(next + " <= " + previous));
            previous = next;
        }
        store.observeHlc("9999999999999.00001.zzzz");
        QVERIFY(store.nextHlc() > "9999999999999.00001.zzzz");
    }

    void lastWriterWinsPerRow() {
        QTemporaryDir dir;
        Store a(dir.filePath("a.db")), b(dir.filePath("b.db"));
        QVERIFY(a.open() && b.open());
        const QString id = a.upsert("tasks", {{"title", "Original"}, {"status", "open"}});
        qint64 seq = 0;
        QCOMPARE(b.applyRemote(a.changesSince(0, 100, &seq)), 1);
        // Both edit; the later stamp wins on both sides regardless of order.
        a.upsert("tasks", {{"id", id}, {"title", "From A"}});
        QTest::qWait(5);
        b.upsert("tasks", {{"id", id}, {"title", "From B"}});
        b.applyRemote(a.changesSince(seq, 100, nullptr));
        a.applyRemote(b.changesSince(0, 100, nullptr));
        QCOMPARE(a.get("tasks", id).value("title").toString(), QString("From B"));
        QCOMPARE(b.get("tasks", id).value("title").toString(), QString("From B"));
        // Re-applying is idempotent.
        QCOMPARE(a.applyRemote(b.changesSince(0, 100, nullptr)), 0);
    }

    void deletionsSyncAsTombstones() {
        QTemporaryDir dir;
        Store a(dir.filePath("a.db")), b(dir.filePath("b.db"));
        QVERIFY(a.open() && b.open());
        const QString id = a.upsert("entries", {{"title", "x"}, {"body", "y"}});
        b.applyRemote(a.changesSince(0, 100, nullptr));
        qint64 seq = a.currentSeq();
        a.remove("entries", id);
        b.applyRemote(a.changesSince(seq, 100, nullptr));
        QCOMPARE(b.get("entries", id).value("deleted").toInt(), 1);
    }

    void fullTextSearchFindsWordsAndHidesEncrypted() {
        QTemporaryDir dir;
        Store s(dir.filePath("a.db"));
        QVERIFY(s.open());
        s.upsert("entries", {{"title", "Hiking"}, {"body", "The mountains were beautiful"}, {"encrypted", 0}});
        s.upsert("entries", {{"title", "Secret"}, {"body", "mountains of ciphertext"}, {"encrypted", 1}});
        QCOMPARE(s.searchEntryIds("mount").size(), 1);
        QCOMPARE(s.searchEntryIds("hik").size(), 1);
        QCOMPARE(s.searchEntryIds("\"weird) OR syntax").size(), 0);
    }

    // ---------------------------------------------------------- crypto
    void aesGcmRoundTripAndTamperDetection() {
        const QByteArray key = Crypto::deriveKey("pass", "salt", 1000);
        const QByteArray sealed = Crypto::encrypt(key, "hello world", "aad");
        QByteArray plain;
        QVERIFY(Crypto::decrypt(key, sealed, &plain, "aad"));
        QCOMPARE(plain, QByteArray("hello world"));
        QVERIFY(!Crypto::decrypt(key, sealed, &plain, "other"));
        QByteArray tampered = sealed;
        tampered[14] = tampered[14] ^ 1;
        QVERIFY(!Crypto::decrypt(key, tampered, &plain, "aad"));
        QVERIFY(!Crypto::decrypt(Crypto::deriveKey("wrong", "salt", 1000), sealed, &plain, "aad"));
    }

    void vaultOpensAcrossDevicesWithSamePassphrase() {
        Vault a, b;
        a.setIterations(1000);
        b.setIterations(1000);
        QVERIFY(a.unlock("correct horse"));
        const QString sealed = a.seal("dear diary");
        QVERIFY(Crypto::isSealed(sealed));
        QVERIFY(!b.unlock("wrong", sealed));
        QVERIFY(b.unlock("correct horse", sealed));
        QString plain;
        QVERIFY(b.open(sealed, &plain));
        QCOMPARE(plain, QString("dear diary"));
        b.lock();
        QVERIFY(!b.open(sealed, &plain));
    }

    void syncEnvelopeRejectsOtherMeshes() {
        const QByteArray key = SyncService::meshKeyFor("TM-AAAA-BBBB-CCCC-DDDD-EEEE-FFFF-GGGG");
        const QByteArray env = SyncService::seal(key, "dev1", "{\"x\":1}");
        QString device;
        QByteArray plain;
        QVERIFY(SyncService::openEnvelope(key, env, &device, &plain));
        QCOMPARE(device, QString("dev1"));
        QVERIFY(!SyncService::openEnvelope(SyncService::meshKeyFor("TM-ZZZZ-BBBB-CCCC-DDDD-EEEE-FFFF-GGGG"), env, &device, &plain));
        // Normalisation: dashes, case and spaces don't matter.
        QCOMPARE(SyncService::meshKeyFor("tm aaaa bbbb cccc dddd eeee ffff gggg"), key);
    }

    void twoDevicesSyncOverTheNetwork() {
        QTemporaryDir dir;
        Core a(dir.filePath("a.db")), b(dir.filePath("b.db"));
        QVERIFY(a.open() && b.open());
        a.setSetting("sync.port", "47490");
        b.setSetting("sync.port", "47491");
        a.setSetting("sync.bind", "local");
        b.setSetting("sync.bind", "local");
        SyncService sa(&a), sb(&b);
        const QString mesh = sa.createMesh();
        QVERIFY(sb.joinMesh(mesh));
        QVERIFY(sa.start());
        QVERIFY(sb.start());
        for (int i = 0; i < 30; ++i)
            a.saveEntry({{"title", QString("Entry %1").arg(i)}, {"body", "Body"}});
        b.saveTask({{"title", "Task on B"}});
        QSignalSpy spy(&sa, &SyncService::synced);
        sa.syncWith("127.0.0.1", 47491);
        QTRY_VERIFY_WITH_TIMEOUT(b.entries({}).size() == 30 && a.tasks("open").size() == 1, 10000);
        // An edit on B flows back on the next exchange.
        const QString id = b.entries({{"q", "Entry 7"}}).first().toMap().value("id").toString();
        b.saveEntry({{"id", id}, {"title", "Edited on B"}});
        sa.syncWith("127.0.0.1", 47491);
        QTRY_COMPARE_WITH_TIMEOUT(a.entry(id).value("title").toString(), QString("Edited on B"), 10000);
        sa.stop();
        sb.stop();
    }

    void companionApiRequiresToken() {
        QTemporaryDir dir;
        Core core(dir.filePath("a.db"));
        QVERIFY(core.open());
        SyncService sync(&core);
        HttpRequest r;
        r.method = "GET";
        r.path = "/api/today";
        QCOMPARE(sync.handle(r).status, 401);
        r.headers.insert("authorization", "Bearer " + sync.companionToken());
        QCOMPARE(sync.handle(r).status, 200);
        r.path = "/index.html";
        r.headers.clear();
        QCOMPARE(sync.handle(r).status, 200); // Static shell holds no data.
    }

    // ---------------------------------------------------------- core
    void encryptedEntriesNeedTheVault() {
        QTemporaryDir dir;
        Core core(dir.filePath("a.db"));
        QVERIFY(core.open());
        core.vault()->setIterations(1000);
        QString error;
        QVERIFY(core.setupVault("long passphrase", &error));
        const QString id = core.saveEntry({{"title", "Private"}, {"body", "my secret thoughts"}});
        QVERIFY(core.store()->get("entries", id).value("body").toString().startsWith("tm1:"));
        QCOMPARE(core.entry(id).value("body").toString(), QString("my secret thoughts"));
        core.lock();
        QVERIFY(core.entry(id).value("locked").toBool());
        QVERIFY(core.saveEntry({{"id", id}, {"body", "overwrite"}}, &error).isEmpty());
        QVERIFY(core.unlock("long passphrase"));
        QVERIFY(!core.unlock("nope"));
    }

    void timeCapsulesStaySealed() {
        QTemporaryDir dir;
        Core core(dir.filePath("a.db"));
        QVERIFY(core.open());
        const QString id = core.saveEntry({{"title", "To future me"}, {"body", "hello from the past"},
                                           {"capsule_until", QDate::currentDate().addDays(30).toString(Qt::ISODate)}});
        QVERIFY(core.entry(id).value("sealed").toBool());
        QVERIFY(core.entry(id).value("body").toString().isEmpty());
        QVERIFY(core.entries({{"q", "past"}}).isEmpty());
        core.saveEntry({{"id", id}, {"capsule_until", QDate::currentDate().toString(Qt::ISODate)}});
        QCOMPARE(core.entry(id).value("body").toString(), QString("hello from the past"));
    }

    void contextThreadsFindLinksAndPeople() {
        QTemporaryDir dir;
        Core core(dir.filePath("a.db"));
        QVERIFY(core.open());
        const QString a = core.saveEntry({{"title", "Project Atlas"}, {"body", "Kickoff with @Dana"}});
        const QString b = core.saveEntry({{"title", "Retro"}, {"body", "Follow-up on [[Project Atlas]] with @dana and @Lee"}});
        const QVariantMap ctx = core.entryContext(a);
        QCOMPARE(ctx.value("backlinks").toList().size(), 1);
        QCOMPARE(core.entryContext(b).value("outgoing").toList().first().toMap().value("id").toString(), a);
        QCOMPARE(core.people().first().toMap().value("count").toInt(), 2);
    }

    void recurringTasksRollForward() {
        QTemporaryDir dir;
        Core core(dir.filePath("a.db"));
        QVERIFY(core.open());
        const QDateTime due(QDate::currentDate(), QTime(9, 0));
        const QString id = core.saveTask({{"title", "Water plants"}, {"due", due.toString(Qt::ISODate)}, {"rrule", "FREQ=DAILY"}});
        const QVariantMap r = core.toggleTask(id);
        QCOMPARE(r.value("status").toString(), QString("open"));
        QVERIFY(QDateTime::fromString(r.value("next_due").toString(), Qt::ISODate) > QDateTime::currentDateTime());
        QCOMPARE(core.insights(7).value("series").toList().last().toMap().value("tasks_done").toInt(), 1);
    }

    void habitTogglesAreIdempotentAcrossDevices() {
        QTemporaryDir dir;
        Core core(dir.filePath("a.db"));
        QVERIFY(core.open());
        const QString h = core.saveHabit({{"name", "Read"}});
        QVERIFY(core.toggleHabit(h, QDate::currentDate()));
        QVERIFY(core.habits(QDate::currentDate()).first().toMap().value("done_today").toBool());
        QVERIFY(!core.toggleHabit(h, QDate::currentDate()));
        QVERIFY(core.toggleHabit(h, QDate::currentDate()));
        QCOMPARE(core.store()->query("SELECT COUNT(*) AS n FROM habit_logs").first().toMap().value("n").toInt(), 1);
    }

    void backupAndMarkdownRoundTrip() {
        QTemporaryDir dir;
        Core a(dir.filePath("a.db"));
        QVERIFY(a.open());
        a.saveEntry({{"title", "First"}, {"body", "Alpha"}, {"tags", "one, two"}, {"mood", 4}});
        a.saveEvent({{"title", "Dentist"}, {"start_at", "2026-12-20T15:00:00"}});
        QVERIFY(a.exportJson(dir.filePath("backup.json")));
        QVERIFY(a.exportMarkdown(dir.filePath("md")) == 1);
        Core b(dir.filePath("b.db"));
        QVERIFY(b.open());
        QCOMPARE(b.importJson(dir.filePath("backup.json")), 2);
        QCOMPARE(b.entries({}).size(), 1);
        Core c(dir.filePath("c.db"));
        QVERIFY(c.open());
        QCOMPARE(c.importMarkdown(dir.filePath("md")), 1);
        const QVariantMap e = c.entries({}).first().toMap();
        QCOMPARE(e.value("title").toString(), QString("First"));
        QCOMPARE(e.value("tags").toStringList(), QStringList({"one", "two"}));
        QCOMPARE(e.value("mood").toInt(), 4);
    }

    void dayOneImport() {
        QTemporaryDir dir;
        // Built as JSON rather than a raw string literal: moc misreads the
        // backslash-escaped Markdown that Day One writes.
        const QVariantMap trip{{"text", QString("# Trip\nWe went to the coast") + QChar('\\') + "."},
                               {"creationDate", "2024-07-01T10:00:00Z"}, {"starred", true},
                               {"tags", QStringList{"travel"}}, {"location", QVariantMap{{"placeName", "Seaside"}}}};
        const QVariantMap second{{"text", "Second"}, {"creationDate", "2024-07-02T10:00:00Z"}};
        write(dir.filePath("Journal.json"),
              QJsonDocument::fromVariant(QVariantMap{{"metadata", QVariantMap{{"name", "Life"}}},
                                                     {"entries", QVariantList{trip, second}}}).toJson());
        Core core(dir.filePath("a.db"));
        QVERIFY(core.open());
        QCOMPARE(core.importDayOne(dir.filePath("Journal.json")), 2);
        const QVariantMap found = core.entries({{"q", "coast"}}).first().toMap();
        QCOMPARE(found.value("title").toString(), QString("Trip"));
        QCOMPARE(found.value("journal").toString(), QString("Life"));
        QCOMPARE(found.value("location").toString(), QString("Seaside"));
        QCOMPARE(found.value("favorite").toInt(), 1);
    }

    // ---------------------------------------------------------- engines
    void recurrenceRules() {
        const QDateTime start(QDate(2026, 12, 14), QTime(9, 30)); // Monday
        auto weekdays = Recurrence::occurrences(start, "FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR", start, start.addDays(13));
        QCOMPARE(weekdays.size(), 10);
        QCOMPARE(Recurrence::occurrences(start, "FREQ=DAILY;COUNT=3", start, start.addDays(30)).size(), 3);
        QCOMPARE(Recurrence::occurrences(start, "FREQ=DAILY;INTERVAL=2", start, start.addDays(6)).size(), 4);
        const QDateTime jan31(QDate(2027, 1, 31), QTime(8, 0));
        auto monthly = Recurrence::occurrences(jan31, "FREQ=MONTHLY", jan31, jan31.addMonths(3));
        QCOMPARE(monthly.size(), 2); // Feb has no 31st; March does.
        QCOMPARE(Recurrence::nextAfter(start, "FREQ=WEEKLY", start), start.addDays(7));
        QVERIFY(!Recurrence::nextAfter(start, "FREQ=DAILY;UNTIL=20261215T235959Z", start.addDays(1)).isValid());
        QCOMPARE(Recurrence::format(Recurrence::parse("FREQ=WEEKLY;BYDAY=FR,MO")), QString("FREQ=WEEKLY;BYDAY=MO,FR"));
    }

    void quickParseEvents() {
        auto p = parseQuick("Lunch with Sam tomorrow 1pm for 1h @Cafe Rio #social remind 15m", saturdayNoon);
        QCOMPARE(p.kind, QString("event"));
        QCOMPARE(p.title, QString("Lunch with Sam"));
        QCOMPARE(p.start(), QDateTime(QDate(2026, 12, 13), QTime(13, 0)));
        QCOMPARE(p.end(), QDateTime(QDate(2026, 12, 13), QTime(14, 0)));
        QCOMPARE(p.location, QString("Cafe Rio"));
        QCOMPARE(p.tags, QStringList{"social"});
        QCOMPARE(p.remindMin, 15);

        p = parseQuick("Design review 3-4:30pm friday", saturdayNoon);
        QCOMPARE(p.start(), QDateTime(QDate(2026, 12, 18), QTime(15, 0)));
        QCOMPARE(p.end(), QDateTime(QDate(2026, 12, 18), QTime(16, 30)));

        p = parseQuick("Standup every weekday 9:30 for 15m", saturdayNoon);
        QCOMPARE(p.rrule, QString("FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR"));
        QCOMPARE(p.durationMin, 15);

        p = parseQuick("Gym every mon and thu 7am", saturdayNoon);
        QCOMPARE(p.rrule, QString("FREQ=WEEKLY;BYDAY=MO,TH"));
        QCOMPARE(p.title, QString("Gym"));

        p = parseQuick("Dinner dec 24 at 7pm", saturdayNoon);
        QCOMPARE(p.start(), QDateTime(QDate(2026, 12, 24), QTime(19, 0)));

        p = parseQuick("Coffee at 9am", saturdayNoon); // Already past today.
        QCOMPARE(p.date, QDate(2026, 12, 13));
    }

    void quickParseTasksAndNotes() {
        auto p = parseQuick("task: file taxes by friday !high ~2h +home ^deep", saturdayNoon);
        QCOMPARE(p.kind, QString("task"));
        QCOMPARE(p.title, QString("File taxes"));
        QCOMPARE(p.date, QDate(2026, 12, 18));
        QVERIFY(p.hasDeadline);
        QCOMPARE(p.priority, 3);
        QCOMPARE(p.estimateMin, 120);
        QCOMPARE(p.project, QString("home"));
        QCOMPARE(p.energy, QString("high"));

        p = parseQuick("Buy milk", saturdayNoon);
        QCOMPARE(p.kind, QString("task"));
        QVERIFY(!p.date.isValid());

        p = parseQuick("Pay rent in 3 days", saturdayNoon);
        QCOMPARE(p.date, QDate(2026, 12, 15));

        p = parseQuick("note: great run today #health", saturdayNoon);
        QCOMPARE(p.kind, QString("entry"));
        QCOMPARE(p.tags, QStringList{"health"});
    }

    void plannerRespectsEventsDeadlinesAndEnergy() {
        Planner::Config config;
        config.horizonDays = 3;
        const QDateTime monday8(QDate(2026, 12, 14), QTime(8, 0));
        QList<Planner::Interval> busy{{QDateTime(QDate(2026, 12, 14), QTime(9, 0)), QDateTime(QDate(2026, 12, 14), QTime(10, 0))}};
        QList<Planner::Task> tasks{
            {"deep", "Deep work", 90, {}, 1, "high"},
            {"light", "Email", 30, {}, 1, "low"},
            {"urgent", "Urgent", 60, QDateTime(QDate(2026, 12, 14), QTime(17, 0)), 3, ""},
        };
        const auto r = Planner::plan(tasks, busy, config, monday8);
        QVERIFY(r.unscheduled.isEmpty());
        QVERIFY(r.atRisk.isEmpty());
        for (const auto &p : r.placements) {
            // Nothing overlaps the meeting or its buffers.
            QVERIFY(p.end <= busy.first().start.addSecs(-600) || p.start >= busy.first().end.addSecs(600));
            if (p.taskId == "urgent")
                QVERIFY(p.end <= QDateTime(QDate(2026, 12, 14), QTime(17, 0)));
            if (p.taskId == "deep") {
                QVERIFY(p.start.time() >= config.peakStart);
                QVERIFY(p.end.time() <= config.peakEnd);
            }
            if (p.taskId == "light")
                QVERIFY(p.start.time() >= config.peakEnd || p.end.time() <= config.peakStart);
        }
        // A task that cannot fit before its deadline is flagged.
        QList<Planner::Task> tooBig{{"big", "Big", 600, QDateTime(QDate(2026, 12, 14), QTime(12, 0)), 3, ""}};
        QCOMPARE(Planner::plan(tooBig, busy, config, monday8).atRisk, QStringList{"big"});
    }

    void insightsFindCorrelations() {
        QList<Insights::Day> days;
        for (int i = 0; i < 20; ++i) {
            Insights::Day d;
            d.date = QDate(2026, 11, 1).addDays(i);
            d.meetingHours = i % 5;
            d.mood = 5 - (i % 5);  // More meetings, lower mood.
            d.focusMin = (i % 3) * 30;
            d.words = 100;
            if (i % 4 == 0)
                d.tags << "run";
            days << d;
        }
        const QVariantMap r = Insights::compute(days);
        bool foundMeetings = false;
        for (const auto &f : r.value("findings").toList())
            if (f.toMap().value("metric") == "meeting_hours") {
                foundMeetings = true;
                QVERIFY(f.toMap().value("r").toDouble() < -0.9);
            }
        QVERIFY(foundMeetings);
        QCOMPARE(r.value("streak_longest").toInt(), 20);
        QVERIFY(qAbs(Insights::pearson({1, 2, 3}, {2, 4, 6}) - 1.0) < 1e-9);
    }

    void icsRoundTrip() {
        const QVariantList events{QVariantMap{{"id", "e1"}, {"title", "Team sync; weekly, important"}, {"start_at", "2026-12-14T10:00:00"},
                                              {"end_at", "2026-12-14T10:30:00"}, {"rrule", "FREQ=WEEKLY;BYDAY=MO"}, {"remind_min", 10},
                                              {"notes", "Line one\nLine two"}, {"all_day", 0}},
                                  QVariantMap{{"id", "e2"}, {"title", "Holiday"}, {"start_at", "2026-12-25T00:00:00"},
                                              {"end_at", "2026-12-25T00:00:00"}, {"all_day", 1}}};
        const QVariantList tasks{QVariantMap{{"id", "t1"}, {"title", "Pay rent"}, {"due", "2026-12-31T17:00:00"}, {"priority", 3}, {"status", "open"}}};
        const QString ics = Ics::write(events, tasks, "Test");
        const QVariantList back = Ics::read(ics);
        QCOMPARE(back.size(), 3);
        const QVariantMap e = back[0].toMap();
        QCOMPARE(e.value("title").toString(), QString("Team sync; weekly, important"));
        QCOMPARE(e.value("start_at").toString(), QString("2026-12-14T10:00:00"));
        QCOMPARE(e.value("notes").toString(), QString("Line one\nLine two"));
        QCOMPARE(e.value("remind_min").toInt(), 10);
        QCOMPARE(e.value("rrule").toString(), QString("FREQ=WEEKLY;BYDAY=MO"));
        QCOMPARE(back[1].toMap().value("all_day").toInt(), 1);
        QCOMPARE(back[1].toMap().value("end_at").toString().left(10), QString("2026-12-25"));
        QCOMPARE(back[2].toMap().value("priority").toInt(), 3);
    }

    // ---------------------------------------------------------- desktop integration
    void themeFallsBackAndReadsPalette() {
        QTemporaryDir dir;
        Theme fallback(dir.path());
        QCOMPARE(fallback.accent(), QString("#FFD60A"));
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\nbackground = \"#010203\"\nred = \"#ff0000\"\n");
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
        QCOMPARE(theme.background(), QString("#010203"));
        QCOMPARE(theme.bad(), QString("#ff0000"));
    }

    void translatorFollowsLanguageAndPlurals() {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
        QCOMPARE(Translator::pluralCategory("ru", 22), QString("few"));
    }
};

QTEST_MAIN(TidemarkTests)
#include "tidemark_tests.moc"
