#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

// A practical subset of RFC 5545 RRULE: FREQ=DAILY|WEEKLY|MONTHLY|YEARLY,
// INTERVAL, BYDAY (for weekly rules), COUNT and UNTIL. That covers what people
// set from a calendar UI and what most .ics files in the wild contain.
namespace Recurrence {

struct Rule {
    QString freq;
    int interval = 1;
    QList<int> byDay; // 1 = Monday … 7 = Sunday
    int count = 0;
    QDateTime until;
    bool valid() const { return !freq.isEmpty(); }
};

Rule parse(const QString &rrule);
QString format(const Rule &rule);
// Occurrence starts inside [from, to], given the series' first start.
QList<QDateTime> occurrences(const QDateTime &start, const QString &rrule, const QDateTime &from,
                             const QDateTime &to, int max = 1000);
// The first occurrence strictly after `after`, or invalid when the series ends.
QDateTime nextAfter(const QDateTime &start, const QString &rrule, const QDateTime &after);
QString describe(const QString &rrule);

} // namespace Recurrence
