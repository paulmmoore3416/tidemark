#include "recurrence.h"

#include <QCoreApplication>
#include <QLocale>
#include <QStringList>
#include <QTimeZone>
#include <functional>

namespace Recurrence {

namespace {
const QStringList kDays{"MO", "TU", "WE", "TH", "FR", "SA", "SU"};

// Walks the series in order and calls `visit` for each start until it
// returns false. Every caller stops on its own condition; the hard cap keeps
// a malformed rule from looping forever.
void walk(const QDateTime &start, const Rule &rule, const std::function<bool(const QDateTime &)> &visit) {
    if (!rule.valid() || !start.isValid())
        return;
    int produced = 0;
    auto emitOne = [&](const QDateTime &when) {
        if (rule.until.isValid() && when > rule.until)
            return false;
        if (rule.count > 0 && produced >= rule.count)
            return false;
        ++produced;
        return visit(when);
    };
    const int step = std::max(1, rule.interval);
    for (int i = 0; i < 20000; ++i) {
        if (rule.freq == "DAILY") {
            if (!emitOne(start.addDays(qint64(i) * step)))
                return;
        } else if (rule.freq == "WEEKLY") {
            const QList<int> days = rule.byDay.isEmpty() ? QList<int>{start.date().dayOfWeek()} : rule.byDay;
            const QDate weekStart = start.date().addDays(1 - start.date().dayOfWeek()).addDays(qint64(i) * 7 * step);
            for (int d : days) {
                const QDateTime when(weekStart.addDays(d - 1), start.time(), start.timeZone());
                if (when < start)
                    continue;
                if (!emitOne(when))
                    return;
            }
        } else if (rule.freq == "MONTHLY") {
            const QDate first(start.date().year(), start.date().month(), 1);
            const QDate month = first.addMonths(i * step);
            // A rule on the 31st skips months that have no 31st, as RFC 5545 does.
            if (start.date().day() > month.daysInMonth())
                continue;
            if (!emitOne(QDateTime(QDate(month.year(), month.month(), start.date().day()), start.time(), start.timeZone())))
                return;
        } else if (rule.freq == "YEARLY") {
            const QDate date = start.date().addYears(i * step);
            if (!emitOne(QDateTime(date, start.time(), start.timeZone())))
                return;
        } else {
            return;
        }
    }
}
} // namespace

Rule parse(const QString &text) {
    Rule rule;
    QString rrule = text.trimmed();
    if (rrule.startsWith("RRULE:", Qt::CaseInsensitive))
        rrule = rrule.mid(6);
    for (const QString &part : rrule.split(';', Qt::SkipEmptyParts)) {
        const QString key = part.section('=', 0, 0).trimmed().toUpper();
        const QString value = part.section('=', 1).trimmed().toUpper();
        if (key == "FREQ" && QStringList{"DAILY", "WEEKLY", "MONTHLY", "YEARLY"}.contains(value))
            rule.freq = value;
        else if (key == "INTERVAL")
            rule.interval = std::max(1, value.toInt());
        else if (key == "COUNT")
            rule.count = std::max(0, value.toInt());
        else if (key == "BYDAY") {
            for (QString d : value.split(',', Qt::SkipEmptyParts)) {
                d = d.right(2); // "1MO" style positions are treated as plain days.
                const int index = kDays.indexOf(d);
                if (index >= 0 && !rule.byDay.contains(index + 1))
                    rule.byDay << index + 1;
            }
            std::sort(rule.byDay.begin(), rule.byDay.end());
        } else if (key == "UNTIL") {
            QDateTime until = QDateTime::fromString(value, "yyyyMMdd'T'HHmmss'Z'");
            if (until.isValid())
                until.setTimeZone(QTimeZone::UTC);
            if (!until.isValid())
                until = QDateTime::fromString(value, "yyyyMMdd'T'HHmmss");
            if (!until.isValid())
                until = QDateTime(QDate::fromString(value, "yyyyMMdd"), QTime(23, 59, 59));
            if (!until.isValid())
                until = QDateTime::fromString(value, Qt::ISODate);
            rule.until = until;
        }
    }
    return rule;
}

QString format(const Rule &rule) {
    if (!rule.valid())
        return {};
    QStringList parts{"FREQ=" + rule.freq};
    if (rule.interval > 1)
        parts << QString("INTERVAL=%1").arg(rule.interval);
    if (!rule.byDay.isEmpty()) {
        QStringList days;
        for (int d : rule.byDay)
            days << kDays.value(d - 1);
        parts << "BYDAY=" + days.join(',');
    }
    if (rule.count > 0)
        parts << QString("COUNT=%1").arg(rule.count);
    if (rule.until.isValid())
        parts << "UNTIL=" + rule.until.toUTC().toString("yyyyMMdd'T'HHmmss'Z'");
    return parts.join(';');
}

QList<QDateTime> occurrences(const QDateTime &start, const QString &rrule, const QDateTime &from,
                             const QDateTime &to, int max) {
    QList<QDateTime> out;
    const Rule rule = parse(rrule);
    if (!rule.valid()) {
        if (start >= from && start <= to)
            out << start;
        return out;
    }
    walk(start, rule, [&](const QDateTime &when) {
        if (when > to)
            return false;
        if (when >= from)
            out << when;
        return out.size() < max;
    });
    return out;
}

QDateTime nextAfter(const QDateTime &start, const QString &rrule, const QDateTime &after) {
    QDateTime found;
    walk(start, parse(rrule), [&](const QDateTime &when) {
        if (when > after) {
            found = when;
            return false;
        }
        return true;
    });
    return found;
}

QString describe(const QString &rrule) {
    const Rule rule = parse(rrule);
    if (!rule.valid())
        return {};
    const auto tr = [](const char *s) { return QCoreApplication::translate("Recurrence", s); };
    QString text;
    if (rule.freq == "DAILY")
        text = rule.interval > 1 ? tr("Every %1 days").arg(rule.interval) : tr("Every day");
    else if (rule.freq == "WEEKLY") {
        if (rule.byDay == QList<int>{1, 2, 3, 4, 5})
            text = tr("Every weekday");
        else {
            QStringList names;
            for (int d : rule.byDay)
                names << QLocale().dayName(d, QLocale::ShortFormat);
            text = rule.interval > 1 ? tr("Every %1 weeks").arg(rule.interval) : tr("Every week");
            if (!names.isEmpty())
                text += " · " + names.join(", ");
        }
    } else if (rule.freq == "MONTHLY")
        text = rule.interval > 1 ? tr("Every %1 months").arg(rule.interval) : tr("Every month");
    else
        text = rule.interval > 1 ? tr("Every %1 years").arg(rule.interval) : tr("Every year");
    if (rule.count > 0)
        text += " · " + tr("%1 times").arg(rule.count);
    if (rule.until.isValid())
        text += " · " + tr("until %1").arg(QLocale().toString(rule.until.date(), "d MMM yyyy"));
    return text;
}

} // namespace Recurrence
