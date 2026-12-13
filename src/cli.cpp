#include "cli.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>

#include "copilot.h"
#include "core.h"
#include "reminders.h"
#include "sync.h"

namespace Cli {

namespace {

QTextStream out(stdout);
QTextStream err(stderr);

const char *kSkill = R"(---
name: tidemark
description: Read and write the user's Tidemark journal, calendar and tasks from the command line. Use when the user asks to log something, add an event or task, check their agenda, search their journal, plan their week, or see mood/productivity insights.
---

# Tidemark

Tidemark is the user's local-first journal and scheduler. Drive it with the
`tidemark` command; add `--json` to any read command for machine output.

| Goal | Command |
| --- | --- |
| Anything in plain language | `tidemark add "Dentist tue 3pm for 45m remind 1h"` |
| Task with deadline | `tidemark add "task: send invoice by friday !high ~30m"` |
| Journal note | `tidemark write --title "Title" --tags a,b --mood 4 "Body text"` |
| Today / agenda | `tidemark today --json`, `tidemark agenda --days 7 --json` |
| Search the journal | `tidemark search "query" --json` |
| Tasks | `tidemark tasks open --json`, `tidemark done <id-prefix>` |
| Auto-plan the week | `tidemark plan --json` (preview), `tidemark plan --apply` |
| Insights | `tidemark insights --days 90 --json` |
| Weekly digest | `tidemark digest --days 7` |

Rules: never delete entries without asking; journal content is private, so
don't send it anywhere the user hasn't approved. Encrypted entries stay locked
for the CLI unless the user has set TIDEMARK_PASSPHRASE.
)";

void printJson(const QVariant &value) {
    out << QJsonDocument::fromVariant(value).toJson(QJsonDocument::Indented);
    out.flush();
}

QString option(QStringList &args, const QString &name, const QString &fallback = {}) {
    const int i = args.indexOf(name);
    if (i < 0 || i + 1 >= args.size())
        return fallback;
    const QString value = args.at(i + 1);
    args.remove(i, 2);
    return value;
}

bool flag(QStringList &args, const QString &name) { return args.removeAll(name) > 0; }

QString hhmm(const QString &iso) { return QDateTime::fromString(iso, Qt::ISODate).toString("HH:mm"); }

void printAgenda(const QVariantMap &a) {
    const QDate d = QDate::fromString(a.value("date").toString(), Qt::ISODate);
    out << "\n" << QLocale().toString(d, "dddd d MMMM") << "\n";
    for (const auto &v : a.value("events").toList()) {
        const QVariantMap e = v.toMap();
        out << "  " << (e.value("all_day").toInt() ? QString("all day    ") : hhmm(e.value("start_at").toString()) + "–" + hhmm(e.value("end_at").toString()) + " ")
            << e.value("title").toString();
        if (!e.value("location").toString().isEmpty())
            out << "  @" << e.value("location").toString();
        out << "\n";
    }
    for (const auto &v : a.value("planned").toList()) {
        const QVariantMap p = v.toMap();
        out << "  " << hhmm(p.value("start").toString()) << "–" << hhmm(p.value("end").toString()) << " ▸ " << p.value("title").toString() << " (planned)\n";
    }
    for (const auto &v : a.value("tasks").toList()) {
        const QVariantMap t = v.toMap();
        out << "  [ ] " << t.value("title").toString() << (t.value("overdue").toBool() ? "  (overdue)" : "") << "  #" << t.value("id").toString().left(8) << "\n";
    }
}

} // namespace

QString usage() {
    return QStringLiteral(
        "Tidemark %1 — journal and scheduler\n\n"
        "Usage: tidemark [command] [options]\n\n"
        "  open                     Open the window (default)\n"
        "  capture                  Open the quick-capture window\n"
        "  add <text>               Add an event, task or note from plain language\n"
        "  write [--title T] [--tags a,b] [--mood 1-5] [--energy 1-5] [--journal J] [--date D] [text]\n"
        "                           Write a journal entry (reads stdin when no text)\n"
        "  today                    Today's agenda, prompt and streak\n"
        "  agenda [--days N]        The next N days\n"
        "  search <query>           Full-text search of the journal\n"
        "  tasks [open|today|upcoming|someday|done|all]\n"
        "  done <id>                Complete a task (id or unique prefix)\n"
        "  plan [--apply]           Tide Planner: schedule open tasks into free time\n"
        "  insights [--days N]      Mood and energy correlations, streaks\n"
        "  digest [--days N] [--ai] A summary of the period\n"
        "  ask <question>           Ask your journal (needs an AI endpoint)\n"
        "  export json|md|ics|html <path>\n"
        "  import <path>            .ics, Tidemark/Day One .json/.zip, Markdown file or folder\n"
        "  serve                    Run sync, the companion server and reminders headless\n"
        "  sync [--host H] [--port P]  Sync now with known peers (or one host)\n"
        "  mesh create|show|join <code>\n"
        "  companion                Show the phone pairing link and QR code\n"
        "  waybar                   One-line JSON status for Waybar\n"
        "  skill install            Install the agent skill for Claude Code\n"
        "  version | help\n\n"
        "Add --json to any read command for machine-readable output.\n")
        .arg(QCoreApplication::applicationVersion());
}

bool handles(const QString &command) {
    static const QStringList commands{"add", "write", "today", "agenda", "search", "tasks", "done", "plan", "insights",
                                      "digest", "ask", "export", "import", "serve", "sync", "mesh", "companion",
                                      "waybar", "skill", "version", "--version", "help", "--help", "-h"};
    return commands.contains(command);
}

int run(const QStringList &arguments) {
    QStringList args = arguments;
    const QString command = args.isEmpty() ? QString("help") : args.takeFirst();
    const bool json = flag(args, "--json");

    if (command == "help" || command == "--help" || command == "-h") {
        out << usage();
        return 0;
    }
    if (command == "version" || command == "--version") {
        out << "tidemark " << QCoreApplication::applicationVersion() << "\n";
        return 0;
    }
    if (command == "skill") {
        if (args.value(0) != "install") {
            err << "Usage: tidemark skill install\n";
            return 1;
        }
        const QString path = QDir::homePath() + "/.claude/skills/tidemark/SKILL.md";
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(kSkill) < 0 || !f.commit()) {
            err << "Could not write " << path << "\n";
            return 1;
        }
        out << "Installed " << path << "\n";
        return 0;
    }

    Core core;
    QString error;
    if (!core.open(&error)) {
        err << error << "\n";
        return 1;
    }
    const QString pass = qEnvironmentVariable("TIDEMARK_PASSPHRASE");
    if (!pass.isEmpty() && !core.unlock(pass))
        err << "warning: TIDEMARK_PASSPHRASE did not unlock the vault\n";

    if (command == "add") {
        const QString text = args.join(' ').trimmed();
        if (text.isEmpty()) {
            err << "Usage: tidemark add <text>\n";
            return 1;
        }
        const QVariantMap r = core.quickAdd(text);
        if (!r.value("error").toString().isEmpty()) {
            err << r.value("error").toString() << "\n";
            return 1;
        }
        json ? printJson(r) : void(out << r.value("summary").toString() << "  (" << r.value("id").toString().left(8) << ")\n");
        return 0;
    }
    if (command == "write") {
        QVariantMap e;
        e["title"] = option(args, "--title");
        e["tags"] = option(args, "--tags");
        e["mood"] = option(args, "--mood").toInt();
        e["energy"] = option(args, "--energy").toInt();
        const QString date = option(args, "--date");
        if (!date.isEmpty()) {
            QDateTime when = QDateTime::fromString(date, Qt::ISODate);
            if (!when.isValid())
                when = QDateTime(QDate::fromString(date, Qt::ISODate), QTime(21, 0));
            if (!when.isValid()) {
                err << "Use --date YYYY-MM-DD or YYYY-MM-DDTHH:MM\n";
                return 1;
            }
            e["created"] = when.toString(Qt::ISODate);
        }
        const QString journal = option(args, "--journal");
        if (!journal.isEmpty())
            e["journal"] = journal;
        QString body = args.join(' ');
        if (body.isEmpty()) {
            QFile in;
            if (in.open(stdin, QIODevice::ReadOnly))
                body = QString::fromUtf8(in.readAll());
        }
        if (body.trimmed().isEmpty()) {
            err << "Nothing to write.\n";
            return 1;
        }
        e["body"] = body;
        const QString id = core.saveEntry(e, &error);
        if (id.isEmpty()) {
            err << error << "\n";
            return 1;
        }
        json ? printJson(core.entry(id)) : void(out << "Saved " << id.left(8) << "\n");
        return 0;
    }
    if (command == "today") {
        const QVariantMap t = core.today();
        if (json) {
            printJson(t);
            return 0;
        }
        printAgenda(t);
        out << "\n  Prompt: " << t.value("prompt").toString() << "\n";
        out << "  Streak: " << t.value("streak").toInt() << (t.value("streak").toInt() == 1 ? " day · " : " days · ") << t.value("open_tasks").toInt() << " open tasks\n";
        return 0;
    }
    if (command == "agenda") {
        const int days = option(args, "--days", "7").toInt();
        QVariantList all;
        for (int i = 0; i < days; ++i) {
            const QVariantMap a = core.agenda(QDate::currentDate().addDays(i));
            all << a;
            if (!json)
                printAgenda(a);
        }
        if (json)
            printJson(all);
        return 0;
    }
    if (command == "search") {
        const QVariantList r = core.entries({{"q", args.join(' ')}, {"limit", 50}});
        if (json) {
            printJson(r);
            return 0;
        }
        for (const auto &v : r) {
            const QVariantMap e = v.toMap();
            out << e.value("created").toString().left(10) << "  " << e.value("title").toString() << "\n    " << e.value("excerpt").toString().left(120) << "\n";
        }
        return 0;
    }
    if (command == "tasks") {
        const QVariantList r = core.tasks(args.value(0, "open"));
        if (json) {
            printJson(r);
            return 0;
        }
        for (const auto &v : r) {
            const QVariantMap t = v.toMap();
            out << (t.value("status") == "done" ? "[x] " : "[ ] ") << t.value("id").toString().left(8) << "  "
                << QString("!").repeated(t.value("priority").toInt()) << t.value("title").toString();
            if (!t.value("due").toString().isEmpty())
                out << "  due " << t.value("due").toString().left(16).replace('T', ' ');
            out << "\n";
        }
        return 0;
    }
    if (command == "done") {
        const QString prefix = args.value(0);
        QStringList matches;
        for (const auto &v : core.tasks("all"))
            if (!prefix.isEmpty() && v.toMap().value("id").toString().startsWith(prefix))
                matches << v.toMap().value("id").toString();
        if (matches.size() != 1) {
            err << (matches.isEmpty() ? "No task matches that id.\n" : "That prefix matches several tasks.\n");
            return 1;
        }
        const QVariantMap r = core.toggleTask(matches.first());
        json ? printJson(r) : void(out << "Task " << r.value("status").toString() << "\n");
        return 0;
    }
    if (command == "plan") {
        const QVariantMap r = core.plan(flag(args, "--apply"));
        if (json) {
            printJson(r);
            return 0;
        }
        QString lastDay;
        for (const auto &v : r.value("placements").toList()) {
            const QVariantMap p = v.toMap();
            // Print the day once, so a column of times is easy to scan.
            const QDateTime start = QDateTime::fromString(p.value("start").toString().left(19), Qt::ISODate);
            const QString day = QLocale().toString(start.date(), "ddd d MMM");
            out << (day == lastDay ? QString(day.size(), ' ') : day) << "  " << start.toString("HH:mm") << "–" << hhmm(p.value("end").toString()) << "  "
                << p.value("title").toString() << (p.value("parts").toInt() > 1 ? QString(" (%1/%2)").arg(p.value("part").toInt()).arg(p.value("parts").toInt()) : "")
                << (p.value("late").toBool() ? "  ⚠ after deadline" : "") << "\n";
            lastDay = day;
        }
        out << "\nFree: " << r.value("free_minutes").toInt() / 60 << " h · planned: " << QString::number(r.value("planned_minutes").toInt() / 60.0, 'f', 1) << " h"
            << (r.value("applied").toBool() ? " · applied\n" : " · preview (use --apply)\n");
        return 0;
    }
    if (command == "insights") {
        const QVariantMap r = core.insights(option(args, "--days", "90").toInt());
        if (json) {
            printJson(r);
            return 0;
        }
        out << "Streak: " << r.value("streak_current").toInt() << " (best " << r.value("streak_longest").toInt() << ") · "
            << r.value("total_words").toInt() << " words · " << r.value("days_journaled").toInt() << " days journaled\n";
        for (const auto &f : r.value("findings").toList())
            out << " • " << f.toMap().value("text").toString() << QString("  (r=%1, n=%2)\n").arg(f.toMap().value("r").toDouble(), 0, 'f', 2).arg(f.toMap().value("n").toInt());
        if (r.value("findings").toList().isEmpty())
            out << "Not enough rated days yet: log mood on at least 7 days.\n";
        return 0;
    }
    if (command == "digest") {
        const int days = option(args, "--days", "7").toInt();
        if (flag(args, "--ai")) {
            Copilot copilot(&core);
            QString e;
            QString text;
            QEventLoop loop;
            copilot.weeklyDigest([&](const QString &t, const QString &er) { text = t; e = er; loop.quit(); });
            loop.exec();
            if (!e.isEmpty()) {
                err << e << "\n";
                return 1;
            }
            out << text << "\n";
            return 0;
        }
        const QDate to = QDate::currentDate();
        json ? printJson(core.digest(to.addDays(-days + 1), to)) : void(out << core.digestText(to.addDays(-days + 1), to) << "\n");
        return 0;
    }
    if (command == "ask") {
        Copilot copilot(&core);
        QString text, e;
        QEventLoop loop;
        copilot.askJournal(args.join(' '), [&](const QString &t, const QString &er) { text = t; e = er; loop.quit(); });
        loop.exec();
        if (!e.isEmpty()) {
            err << e << "\n";
            return 1;
        }
        out << text << "\n";
        return 0;
    }
    if (command == "export") {
        const QString kind = args.value(0), path = args.value(1);
        if (path.isEmpty()) {
            err << "Usage: tidemark export json|md|ics|html <path>\n";
            return 1;
        }
        bool ok = false;
        if (kind == "json") ok = core.exportJson(path, &error);
        else if (kind == "ics") ok = core.exportIcs(path, &error);
        else if (kind == "html") ok = core.exportHtml(path, &error);
        else if (kind == "md") {
            int skipped = 0;
            const int n = core.exportMarkdown(path, &skipped, &error);
            ok = n >= 0;
            if (ok)
                out << n << " entries written" << (skipped ? QString(", %1 encrypted skipped").arg(skipped) : QString()) << "\n";
        } else
            error = "Unknown export format: " + kind;
        if (!ok) {
            err << error << "\n";
            return 1;
        }
        out << "Exported " << path << "\n";
        return 0;
    }
    if (command == "import") {
        const QString path = args.value(0);
        QFileInfo info(path);
        int n = -1;
        if (info.isDir() || info.suffix() == "md" || info.suffix() == "txt") n = core.importMarkdown(path, &error);
        else if (info.suffix() == "ics") n = core.importIcs(path, &error);
        else if (info.suffix() == "zip") n = core.importDayOne(path, &error);
        else if (info.suffix() == "json") {
            QFile f(path);
            n = f.open(QIODevice::ReadOnly) && f.read(4096).contains("tidemark-backup") ? core.importJson(path, &error)
                                                                                         : core.importDayOne(path, &error);
        } else
            error = "Unsupported file: " + path;
        if (n < 0) {
            err << error << "\n";
            return 1;
        }
        json ? printJson(QVariantMap{{"imported", n}}) : void(out << "Imported " << n << " items\n");
        return 0;
    }
    if (command == "mesh") {
        SyncService sync(&core);
        const QString sub = args.value(0, "show");
        if (sub == "create") {
            out << sync.createMesh() << "\n";
            return 0;
        }
        if (sub == "join") {
            if (!sync.joinMesh(args.value(1), &error)) {
                err << error << "\n";
                return 1;
            }
            out << "Joined. Enable sync in the app or run `tidemark serve`.\n";
            return 0;
        }
        const QString secret = sync.meshSecret();
        if (secret.isEmpty()) {
            err << "No mesh yet. Run `tidemark mesh create`.\n";
            return 1;
        }
        out << secret << "\n";
        return 0;
    }
    if (command == "companion") {
        SyncService sync(&core);
        const QVariantMap info{{"browser", sync.companionUrl()}, {"android", sync.pairingUrl()}, {"addresses", sync.addresses()}};
        if (json) {
            printJson(info);
            return 0;
        }
        out << "Android app: scan this code, or open the link on the phone.\n" << sync.pairingUrl() << "\n";
        out.flush();
        QProcess::execute("qrencode", {"-t", "ANSIUTF8", "-m", "2", sync.pairingUrl()});
        out << "\nBrowser (any device): " << sync.companionUrl() << "\n";
        if (core.setting("sync.enabled") != "1")
            out << "\nThe server is off: enable Sync in Settings, or run `tidemark serve`.\n";
        return 0;
    }
    if (command == "waybar") {
        const QDateTime now = QDateTime::currentDateTime();
        QString next, tooltip;
        for (const auto &v : core.eventsBetween(now, now.addDays(1))) {
            const QVariantMap e = v.toMap();
            if (e.value("all_day").toInt())
                continue;
            const QDateTime s = QDateTime::fromString(e.value("start_at").toString(), Qt::ISODate);
            if (next.isEmpty() && s >= now.addSecs(-300))
                next = s.toString("HH:mm") + " " + e.value("title").toString().left(24);
            tooltip += s.toString("HH:mm") + "  " + e.value("title").toString() + "\n";
        }
        const int due = core.tasks("today").size();
        const QString text = next.isEmpty() ? QString("󰃭 %1").arg(due) : QString("󰃭 %1 · %2").arg(next).arg(due);
        out << QJsonDocument::fromVariant(QVariantMap{{"text", text}, {"tooltip", tooltip.trimmed() + QString("\n%1 tasks due today").arg(due)},
                                                      {"class", due > 0 ? "due" : "clear"}})
                   .toJson(QJsonDocument::Compact)
            << "\n";
        return 0;
    }
    if (command == "sync") {
        SyncService sync(&core);
        const QString host = option(args, "--host");
        const quint16 port = quint16(option(args, "--port", QString::number(SyncService::kDefaultPort)).toUInt());
        int peers = 0;
        QObject::connect(&sync, &SyncService::synced, [&](const QString &name, int received, int sent) {
            out << "Synced with " << name << ": " << received << " in, " << sent << " out\n";
            out.flush();
        });
        if (!host.isEmpty()) {
            sync.syncWith(host, port);
            peers = 1;
        } else {
            peers = sync.peers().size();
            sync.syncAll();
        }
        if (peers == 0) {
            err << "No peers known. Use --host, or enable sync on two devices in the same mesh.\n";
            return 1;
        }
        QTimer::singleShot(15000, qApp, &QCoreApplication::quit);
        qApp->exec();
        out << sync.status() << "\n";
        return 0;
    }
    if (command == "serve") {
        SyncService sync(&core);
        Reminders reminders(&core);
        if (!sync.start(&error)) {
            err << error << "\n";
            return 1;
        }
        reminders.start();
        out << "Tidemark serving on port " << sync.port() << " (" << sync.addresses().join(", ") << "). Ctrl+C to stop.\n";
        out.flush();
        return qApp->exec();
    }
    err << "Unknown command: " << command << "\n\n" << usage();
    return 1;
}

} // namespace Cli
