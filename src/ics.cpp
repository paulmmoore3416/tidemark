#include "ics.h"

#include <QDateTime>
#include <QRegularExpression>
#include <QStringList>
#include <QTimeZone>
#include <QVariantMap>

namespace Ics {

namespace {

QString stamp(const QDateTime &t) { return t.toUTC().toString("yyyyMMdd'T'HHmmss'Z'"); }

// Lines longer than 75 octets are folded with CRLF + space, as the RFC asks.
QString fold(const QString &line) {
    QByteArray bytes = line.toUtf8();
    if (bytes.size() <= 75)
        return line + "\r\n";
    QString out;
    QString current;
    int size = 0;
    for (const QChar c : line) {
        const int w = QString(c).toUtf8().size();
        if (size + w > (out.isEmpty() ? 75 : 74)) {
            out += current + "\r\n ";
            current.clear();
            size = 0;
        }
        current += c;
        size += w;
    }
    return out + current + "\r\n";
}

QDateTime parseTime(const QString &value, const QString &params, bool *allDay) {
    if (allDay)
        *allDay = params.contains("VALUE=DATE", Qt::CaseInsensitive) && !params.contains("DATE-TIME", Qt::CaseInsensitive);
    if (value.size() == 8) {
        if (allDay)
            *allDay = true;
        return QDateTime(QDate::fromString(value, "yyyyMMdd"), QTime(0, 0));
    }
    if (value.endsWith('Z')) {
        QDateTime t = QDateTime::fromString(value.chopped(1), "yyyyMMdd'T'HHmmss");
        t.setTimeZone(QTimeZone::UTC);
        return t.toLocalTime();
    }
    QDateTime t = QDateTime::fromString(value, "yyyyMMdd'T'HHmmss");
    static const QRegularExpression tzid("TZID=([^;:]+)", QRegularExpression::CaseInsensitiveOption);
    const auto m = tzid.match(params);
    if (m.hasMatch()) {
        const QTimeZone zone(m.captured(1).remove('"').toUtf8());
        if (zone.isValid()) {
            t.setTimeZone(zone);
            return t.toLocalTime();
        }
    }
    return t;
}

} // namespace

QString escape(const QString &text) {
    QString t = text;
    t.replace("\\", "\\\\").replace(";", "\\;").replace(",", "\\,").replace("\r\n", "\\n").replace("\n", "\\n");
    return t;
}

QString unescape(const QString &text) {
    QString out;
    for (int i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            const QChar n = text[++i];
            out += (n == 'n' || n == 'N') ? QChar('\n') : n;
        } else {
            out += text[i];
        }
    }
    return out;
}

QString write(const QVariantList &events, const QVariantList &tasks, const QString &calendarName) {
    QString out;
    out += "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Tidemark//Tidemark 1.0//EN\r\nCALSCALE:GREGORIAN\r\n";
    out += fold("X-WR-CALNAME:" + escape(calendarName));
    const QString now = stamp(QDateTime::currentDateTimeUtc());
    for (const auto &v : events) {
        const QVariantMap e = v.toMap();
        const QDateTime start = QDateTime::fromString(e.value("start_at").toString(), Qt::ISODate);
        const QDateTime end = QDateTime::fromString(e.value("end_at").toString(), Qt::ISODate);
        out += "BEGIN:VEVENT\r\n";
        out += fold("UID:" + (e.value("source_uid").toString().isEmpty() ? e.value("id").toString() + "@tidemark"
                                                                           : e.value("source_uid").toString()));
        out += "DTSTAMP:" + now + "\r\n";
        if (e.value("all_day").toInt()) {
            out += "DTSTART;VALUE=DATE:" + start.date().toString("yyyyMMdd") + "\r\n";
            out += "DTEND;VALUE=DATE:" + (end.isValid() ? end.date() : start.date()).addDays(1).toString("yyyyMMdd") + "\r\n";
        } else {
            out += "DTSTART:" + stamp(start) + "\r\n";
            out += "DTEND:" + stamp(end.isValid() ? end : start.addSecs(3600)) + "\r\n";
        }
        out += fold("SUMMARY:" + escape(e.value("title").toString()));
        if (!e.value("location").toString().isEmpty())
            out += fold("LOCATION:" + escape(e.value("location").toString()));
        if (!e.value("notes").toString().isEmpty())
            out += fold("DESCRIPTION:" + escape(e.value("notes").toString()));
        if (!e.value("rrule").toString().isEmpty())
            out += fold("RRULE:" + e.value("rrule").toString());
        if (!e.value("calendar").toString().isEmpty())
            out += fold("CATEGORIES:" + escape(e.value("calendar").toString()));
        const int remind = e.value("remind_min").isNull() ? -1 : e.value("remind_min").toInt();
        if (remind >= 0)
            out += QString("BEGIN:VALARM\r\nACTION:DISPLAY\r\nDESCRIPTION:Reminder\r\nTRIGGER:-PT%1M\r\nEND:VALARM\r\n").arg(remind);
        out += "END:VEVENT\r\n";
    }
    for (const auto &v : tasks) {
        const QVariantMap t = v.toMap();
        out += "BEGIN:VTODO\r\n";
        out += fold("UID:" + t.value("id").toString() + "@tidemark");
        out += "DTSTAMP:" + now + "\r\n";
        out += fold("SUMMARY:" + escape(t.value("title").toString()));
        const QDateTime due = QDateTime::fromString(t.value("due").toString(), Qt::ISODate);
        if (due.isValid())
            out += "DUE:" + stamp(due) + "\r\n";
        if (!t.value("notes").toString().isEmpty())
            out += fold("DESCRIPTION:" + escape(t.value("notes").toString()));
        const int p = t.value("priority").toInt();
        if (p > 0)
            out += QString("PRIORITY:%1\r\n").arg(p == 3 ? 1 : p == 2 ? 5 : 9);
        out += QString("STATUS:%1\r\n").arg(t.value("status").toString() == "done" ? "COMPLETED" : "NEEDS-ACTION");
        if (!t.value("rrule").toString().isEmpty())
            out += fold("RRULE:" + t.value("rrule").toString());
        out += "END:VTODO\r\n";
    }
    out += "END:VCALENDAR\r\n";
    return out;
}

QVariantList read(const QString &text) {
    // Unfold continuation lines first.
    QString unfolded = text;
    unfolded.replace("\r\n", "\n");
    static const QRegularExpression continuation("\n[ \t]");
    unfolded.replace(continuation, "");

    QVariantList out;
    QVariantMap current;
    QString kind;
    bool inAlarm = false;
    for (const QString &line : unfolded.split('\n')) {
        if (line.isEmpty())
            continue;
        const int colon = line.indexOf(':');
        if (colon < 0)
            continue;
        const QString head = line.left(colon);
        const QString value = line.mid(colon + 1);
        const QString name = head.section(';', 0, 0).toUpper();
        const QString params = head.section(';', 1);
        if (name == "BEGIN") {
            if (value == "VEVENT" || value == "VTODO") {
                kind = value == "VEVENT" ? "event" : "task";
                current = {{"kind", kind}};
            } else if (value == "VALARM") {
                inAlarm = true;
            }
            continue;
        }
        if (name == "END") {
            if (value == "VALARM") {
                inAlarm = false;
            } else if ((value == "VEVENT" || value == "VTODO") && !kind.isEmpty()) {
                if (kind == "event" && !current.contains("end_at") && current.contains("start_at")) {
                    const QDateTime s = QDateTime::fromString(current.value("start_at").toString(), Qt::ISODate);
                    current["end_at"] = (current.value("all_day").toInt() ? s : s.addSecs(3600)).toString(Qt::ISODate);
                }
                out << current;
                kind.clear();
            }
            continue;
        }
        if (kind.isEmpty())
            continue;
        if (inAlarm) {
            if (name == "TRIGGER") {
                static const QRegularExpression dur("-?P(?:(\\d+)D)?T?(?:(\\d+)H)?(?:(\\d+)M)?");
                const auto m = dur.match(value);
                if (m.hasMatch())
                    current["remind_min"] = m.captured(1).toInt() * 1440 + m.captured(2).toInt() * 60 + m.captured(3).toInt();
            }
            continue;
        }
        if (name == "UID")
            current["source_uid"] = value;
        else if (name == "SUMMARY")
            current["title"] = unescape(value);
        else if (name == "DESCRIPTION")
            current["notes"] = unescape(value);
        else if (name == "LOCATION")
            current["location"] = unescape(value);
        else if (name == "RRULE")
            current["rrule"] = value;
        else if (name == "CATEGORIES")
            current["calendar"] = unescape(value).section(',', 0, 0);
        else if (name == "DTSTART") {
            bool allDay = false;
            current["start_at"] = parseTime(value, params, &allDay).toString(Qt::ISODate);
            current["all_day"] = allDay ? 1 : 0;
        } else if (name == "DTEND") {
            bool allDay = false;
            QDateTime end = parseTime(value, params, &allDay);
            if (allDay)
                end = end.addDays(-1); // iCal all-day ends are exclusive.
            current["end_at"] = end.toString(Qt::ISODate);
        } else if (name == "DUE") {
            current["due"] = parseTime(value, params, nullptr).toString(Qt::ISODate);
        } else if (name == "PRIORITY") {
            const int p = value.toInt();
            current["priority"] = p == 0 ? 0 : p <= 4 ? 3 : p == 5 ? 2 : 1;
        } else if (name == "STATUS" && kind == "task") {
            current["status"] = value == "COMPLETED" ? "done" : "open";
        }
    }
    return out;
}

} // namespace Ics
