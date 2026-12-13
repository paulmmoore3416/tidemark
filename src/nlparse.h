#pragma once

#include <QDateTime>
#include <QStringList>
#include <QVariantMap>

// Natural-language quick capture. One line becomes an event, a task, or a
// journal note:
//   "Lunch with Sam tomorrow 1pm for 1h @Cafe Rio #social remind 15m"
//   "task: file taxes by friday !high ~2h +home"
//   "Standup every weekday 9:30 for 15m"
//   "note: felt great after the run #health"
struct QuickParse {
    QString kind; // "event", "task" or "entry"
    QString title;
    QDate date;
    QTime time;
    QTime endTime;
    int durationMin = 0;
    int estimateMin = 0;
    int remindMin = -1;
    int priority = 0; // 0 none, 1 low, 2 medium, 3 high
    QString energy;   // "high" or "low", for the planner
    QString rrule;
    QString location;
    QString project;
    QStringList tags;
    bool hasDeadline = false;

    QDateTime start() const { return QDateTime(date, time); }
    QDateTime end() const;
    QVariantMap toMap() const;
};

QuickParse parseQuick(const QString &text, const QDateTime &now);
