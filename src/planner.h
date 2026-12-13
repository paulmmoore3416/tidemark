#pragma once

#include <QDateTime>
#include <QList>
#include <QStringList>
#include <QVariantMap>

// Tide Planner: places open tasks into the free time between calendar events,
// inside working hours, before their deadlines, matching demanding work to the
// user's peak-energy hours. It is deterministic: the same inputs always give
// the same plan, so re-planning after a change only moves what has to move.
namespace Planner {

struct Config {
    QTime dayStart{9, 0};
    QTime dayEnd{17, 30};
    QList<int> workdays{1, 2, 3, 4, 5};
    QTime peakStart{9, 0};
    QTime peakEnd{12, 0};
    int bufferMin = 10;
    int maxChunkMin = 90;
    int minChunkMin = 25;
    int horizonDays = 7;
    int defaultTaskMin = 30;
};

struct Interval {
    QDateTime start, end;
    int minutes() const { return int(start.secsTo(end) / 60); }
};

struct Task {
    QString id, title;
    int minutes = 0;
    QDateTime due;
    int priority = 0;
    QString energy;
};

struct Placement {
    QString taskId, title;
    QDateTime start, end;
    int part = 1, parts = 1;
    bool late = false;
    int minutes() const { return int(start.secsTo(end) / 60); }
};

struct Result {
    QList<Placement> placements;
    QStringList atRisk;      // Placed, but some of it lands after the deadline.
    QStringList unscheduled; // No room inside the horizon at all.
    int freeMinutes = 0;
    int plannedMinutes = 0;
    QVariantMap toMap() const;
};

QList<Interval> freeTime(const QList<Interval> &busy, const Config &config, const QDateTime &now);
Result plan(QList<Task> tasks, const QList<Interval> &busy, const Config &config, const QDateTime &now);
double urgency(const Task &task, const QDateTime &now);

} // namespace Planner
