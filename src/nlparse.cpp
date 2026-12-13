#include "nlparse.h"

#include <QRegularExpression>

namespace {

const QStringList kWeekdays{"monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"};
const QStringList kMonths{"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
const QStringList kRuleDays{"MO", "TU", "WE", "TH", "FR", "SA", "SU"};

int weekdayIndex(const QString &word) {
    const QString w = word.toLower();
    for (int i = 0; i < kWeekdays.size(); ++i)
        if (w.size() >= 3 && (kWeekdays[i].startsWith(w) || w == kWeekdays[i] + "s"))
            return i + 1;
    return 0;
}

int monthIndex(const QString &word) {
    const QString w = word.toLower().left(3);
    const int i = kMonths.indexOf(w);
    return i < 0 ? 0 : i + 1;
}

int minutesFrom(const QString &amount, const QString &unit) {
    const double value = amount.toDouble();
    const QString u = unit.toLower();
    if (u.startsWith('h'))
        return int(value * 60 + 0.5);
    if (u.startsWith('d'))
        return int(value * 24 * 60 + 0.5);
    return int(value + 0.5);
}

// Removes the first match of `pattern` from `text` and returns the match.
QRegularExpressionMatch take(QString &text, const QString &pattern) {
    const QRegularExpression re(pattern, QRegularExpression::CaseInsensitiveOption);
    const auto match = re.match(text);
    if (match.hasMatch())
        text.remove(match.capturedStart(), match.capturedLength());
    return match;
}

QTime parseClock(const QString &hourText, const QString &minuteText, const QString &meridiem) {
    int hour = hourText.toInt();
    const int minute = minuteText.isEmpty() ? 0 : minuteText.toInt();
    const QString m = meridiem.toLower();
    if (m.startsWith('p') && hour < 12)
        hour += 12;
    if (m.startsWith('a') && hour == 12)
        hour = 0;
    return QTime(hour, minute);
}

// Resolves a date phrase relative to today; returns an invalid date if the
// phrase is not a date.
QDate resolveDate(const QString &phrase, const QDate &today) {
    const QString p = phrase.trimmed().toLower();
    if (p == "today" || p == "tonight")
        return today;
    if (p == "tomorrow" || p == "tmrw" || p == "tmr")
        return today.addDays(1);
    if (p == "day after tomorrow")
        return today.addDays(2);
    if (p == "next week")
        return today.addDays(8 - today.dayOfWeek());
    if (p == "next month")
        return QDate(today.year(), today.month(), 1).addMonths(1);
    if (p == "weekend" || p == "this weekend")
        return today.addDays((6 - today.dayOfWeek() + 7) % 7);
    static const QRegularExpression inN("^in (\\d+) (day|days|week|weeks|month|months)$");
    auto m = inN.match(p);
    if (m.hasMatch()) {
        const int n = m.captured(1).toInt();
        if (m.captured(2).startsWith("day"))
            return today.addDays(n);
        if (m.captured(2).startsWith("week"))
            return today.addDays(7 * n);
        return today.addMonths(n);
    }
    static const QRegularExpression weekday("^(next |this |on )?([a-z]+)$");
    m = weekday.match(p);
    if (m.hasMatch()) {
        const int d = weekdayIndex(m.captured(2));
        if (d > 0) {
            int delta = (d - today.dayOfWeek() + 7) % 7;
            if (delta == 0)
                delta = 7; // "friday" said on a Friday means next Friday.
            return today.addDays(delta);
        }
    }
    QDate iso = QDate::fromString(p, "yyyy-MM-dd");
    if (iso.isValid())
        return iso;
    static const QRegularExpression monthDay("^([a-z]{3,9})\\.? (\\d{1,2})(st|nd|rd|th)?$");
    static const QRegularExpression dayMonth("^(\\d{1,2})(st|nd|rd|th)? ([a-z]{3,9})$");
    static const QRegularExpression slash("^(\\d{1,2})/(\\d{1,2})$");
    int month = 0, day = 0;
    if ((m = monthDay.match(p)).hasMatch()) {
        month = monthIndex(m.captured(1));
        day = m.captured(2).toInt();
    } else if ((m = dayMonth.match(p)).hasMatch()) {
        month = monthIndex(m.captured(3));
        day = m.captured(1).toInt();
    } else if ((m = slash.match(p)).hasMatch()) {
        month = m.captured(1).toInt();
        day = m.captured(2).toInt();
    }
    if (month > 0 && QDate::isValid(today.year(), month, day)) {
        QDate date(today.year(), month, day);
        if (date < today)
            date = date.addYears(1);
        return date;
    }
    return {};
}

} // namespace

QDateTime QuickParse::end() const {
    if (!date.isValid() || !time.isValid())
        return {};
    if (endTime.isValid()) {
        QDateTime e(date, endTime);
        return e > start() ? e : e.addDays(1);
    }
    return start().addSecs(qint64(durationMin > 0 ? durationMin : 60) * 60);
}

QVariantMap QuickParse::toMap() const {
    QVariantMap map{{"kind", kind},       {"title", title},       {"priority", priority},
                    {"tags", tags},       {"rrule", rrule},       {"location", location},
                    {"project", project}, {"energy", energy},     {"remind_min", remindMin},
                    {"estimate_min", estimateMin}, {"duration_min", durationMin}};
    if (date.isValid())
        map["date"] = date.toString(Qt::ISODate);
    if (time.isValid()) {
        map["start"] = start().toString(Qt::ISODate);
        map["end"] = end().toString(Qt::ISODate);
    }
    return map;
}

QuickParse parseQuick(const QString &input, const QDateTime &now) {
    QuickParse r;
    QString text = " " + input.trimmed() + " ";
    const QDate today = now.date();

    // Explicit kind prefixes win over guessing.
    QRegularExpressionMatch m;
    if ((m = take(text, "^\\s*(task|todo|t)\\s*:")).hasMatch())
        r.kind = "task";
    else if ((m = take(text, "^\\s*(note|journal|j)\\s*:")).hasMatch())
        r.kind = "entry";
    else if ((m = take(text, "^\\s*(event|e|meeting)\\s*:")).hasMatch())
        r.kind = "event";

    static const QRegularExpression tag("(?:^|\\s)#([\\w-]+)");
    for (auto it = tag.globalMatch(text); it.hasNext();)
        r.tags << it.next().captured(1).toLower();
    text.replace(tag, " ");

    if ((m = take(text, "\\s\\+([\\w-]+)")).hasMatch())
        r.project = m.captured(1);
    if ((m = take(text, "\\s!(high|hi|h|3|urgent|med|medium|m|2|low|lo|l|1)\\b")).hasMatch()) {
        const QString p = m.captured(1).toLower();
        r.priority = (p.startsWith('h') || p == "3" || p == "urgent") ? 3 : (p.startsWith('m') || p == "2") ? 2 : 1;
    }
    if ((m = take(text, "\\s\\^(high|deep|low|light|shallow)\\b")).hasMatch())
        r.energy = (m.captured(1).toLower() == "high" || m.captured(1).toLower() == "deep") ? "high" : "low";
    if ((m = take(text, "\\sremind(?: me)?(?: in| before)? (\\d+(?:\\.\\d+)?)\\s?(m|min|mins|minutes|h|hr|hrs|hours?|d|days?)\\b")).hasMatch())
        r.remindMin = minutesFrom(m.captured(1), m.captured(2));
    if ((m = take(text, "\\s~(\\d+(?:\\.\\d+)?)\\s?(m|min|mins|minutes|h|hr|hrs|hours?)\\b")).hasMatch())
        r.estimateMin = minutesFrom(m.captured(1), m.captured(2));
    if ((m = take(text, "\\sfor (\\d+(?:\\.\\d+)?)\\s?(m|min|mins|minutes|h|hr|hrs|hours?)\\b")).hasMatch())
        r.durationMin = minutesFrom(m.captured(1), m.captured(2));
    if ((m = take(text, "\\s@([^#!+~^@]+?)(?=\\s(?:today|tomorrow|at|on|every|for|by|remind|in|next)\\b|\\s*$)")).hasMatch())
        r.location = m.captured(1).trimmed();

    // Recurrence.
    if ((m = take(text, "\\s(every ?weekday|weekdays|every workday)\\b")).hasMatch())
        r.rrule = "FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR";
    else if ((m = take(text, "\\s(?:every|each) (\\d+) (day|week|month|year)s?\\b")).hasMatch())
        r.rrule = QString("FREQ=%1;INTERVAL=%2").arg(m.captured(2).toUpper() == "DAY" ? "DAILY" : m.captured(2).toUpper() + "LY", m.captured(1));
    else if ((m = take(text, "\\s(?:every|each) ((?:mon|tue|tues|wed|thu|thur|thurs|fri|sat|sun)[a-z]*(?:(?:,\\s*|\\s+and\\s+|\\s*&\\s*)(?:mon|tue|tues|wed|thu|thur|thurs|fri|sat|sun)[a-z]*)*)\\b")).hasMatch()) {
        QStringList days;
        static const QRegularExpression sep("\\s*(?:,|and|&)\\s*");
        for (const QString &d : m.captured(1).split(sep, Qt::SkipEmptyParts)) {
            const int i = weekdayIndex(d);
            if (i > 0)
                days << kRuleDays[i - 1];
        }
        r.rrule = "FREQ=WEEKLY;BYDAY=" + days.join(',');
        if (!r.date.isValid() && !days.isEmpty()) {
            const int first = kRuleDays.indexOf(days.first()) + 1;
            r.date = today.addDays((first - today.dayOfWeek() + 7) % 7);
        }
    } else if ((m = take(text, "\\s(every day|daily|every week|weekly|every month|monthly|every year|yearly|annually)\\b")).hasMatch()) {
        const QString w = m.captured(1).toLower();
        r.rrule = w.contains("day") || w == "daily" ? "FREQ=DAILY"
                  : w.contains("week")              ? "FREQ=WEEKLY"
                  : w.contains("month")             ? "FREQ=MONTHLY"
                                                    : "FREQ=YEARLY";
    }

    // Time ranges first ("3-4pm", "15:00-16:30"), then single times.
    if ((m = take(text, "\\s(?:from |at )?(\\d{1,2})(?::(\\d{2}))?\\s?(am|pm)?\\s?(?:-|–|to|until)\\s?(\\d{1,2})(?::(\\d{2}))?\\s?(am|pm)?\\b")).hasMatch()) {
        const QString endMeridiem = m.captured(6);
        r.time = parseClock(m.captured(1), m.captured(2), m.captured(3).isEmpty() ? endMeridiem : m.captured(3));
        r.endTime = parseClock(m.captured(4), m.captured(5), endMeridiem);
    } else if ((m = take(text, "\\s(?:at )?(noon|midnight)\\b")).hasMatch()) {
        r.time = m.captured(1).toLower() == "noon" ? QTime(12, 0) : QTime(0, 0);
    } else if ((m = take(text, "\\s(?:at )?(\\d{1,2})(?::(\\d{2}))?\\s?(am|pm|a|p)\\b")).hasMatch()) {
        r.time = parseClock(m.captured(1), m.captured(2), m.captured(3));
    } else if ((m = take(text, "\\s(?:at )?(\\d{1,2}):(\\d{2})\\b")).hasMatch()) {
        r.time = parseClock(m.captured(1), m.captured(2), {});
    } else if ((m = take(text, "\\sat (\\d{1,2})\\b")).hasMatch()) {
        int hour = m.captured(1).toInt();
        // "at 3" means 3pm during the working day; "at 9" means 9am.
        if (hour >= 1 && hour <= 7)
            hour += 12;
        r.time = QTime(hour, 0);
    }
    if (!r.time.isValid() && (m = take(text, "\\s(tonight)\\b")).hasMatch()) {
        r.time = QTime(20, 0);
        r.date = today;
    }

    // Deadlines ("by friday") make a task with a due date.
    const QString datePhrase =
        "(today|tonight|tomorrow|tmrw|tmr|day after tomorrow|next week|next month|this weekend|weekend|"
        "in \\d+ (?:days?|weeks?|months?)|(?:next |this |on )?(?:mon|tue|tues|wed|thu|thur|thurs|fri|sat|sun)[a-z]*|"
        "\\d{4}-\\d{2}-\\d{2}|[a-z]{3,9}\\.? \\d{1,2}(?:st|nd|rd|th)?|\\d{1,2}(?:st|nd|rd|th)? [a-z]{3,9}|\\d{1,2}/\\d{1,2})";
    if ((m = take(text, "\\s(?:by|due|before) " + datePhrase + "(?=\\s|$)")).hasMatch()) {
        const QDate d = resolveDate(m.captured(1), today);
        if (d.isValid()) {
            r.date = d;
            r.hasDeadline = true;
        }
    }
    if (!r.date.isValid() || r.time.isValid()) {
        // Try every date-looking phrase; keep the first that resolves.
        const QRegularExpression re("\\s(?:on )?" + datePhrase + "(?=\\s|$)", QRegularExpression::CaseInsensitiveOption);
        for (auto it = re.globalMatch(text); it.hasNext();) {
            const auto dm = it.next();
            const QDate d = resolveDate(dm.captured(1), today);
            if (d.isValid()) {
                if (!r.date.isValid() || !r.hasDeadline)
                    r.date = d;
                text.remove(dm.capturedStart(), dm.capturedLength());
                break;
            }
        }
    }

    if (r.time.isValid() && !r.date.isValid()) {
        r.date = today;
        // A time already past today, with no date given, means tomorrow.
        if (QDateTime(today, r.time) < now && r.rrule.isEmpty())
            r.date = today.addDays(1);
    }
    if (!r.rrule.isEmpty() && !r.date.isValid())
        r.date = today;

    if (r.kind.isEmpty())
        r.kind = (r.time.isValid() && !r.hasDeadline) ? "event" : "task";
    if (r.kind == "event" && !r.time.isValid() && !r.date.isValid())
        r.date = today;

    static const QRegularExpression spaces("\\s+");
    r.title = text.simplified().replace(spaces, " ");
    static const QRegularExpression trailing("\\s+(at|on|by|for|in)$", QRegularExpression::CaseInsensitiveOption);
    r.title.remove(trailing);
    if (!r.title.isEmpty())
        r.title[0] = r.title[0].toUpper();
    return r;
}
