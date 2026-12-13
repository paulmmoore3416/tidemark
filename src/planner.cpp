#include "planner.h"

#include <QVariantList>
#include <algorithm>

namespace Planner {

namespace {

QDateTime roundUp(const QDateTime &t, int minutes) {
    const qint64 step = qint64(minutes) * 60;
    const qint64 secs = t.toSecsSinceEpoch();
    return QDateTime::fromSecsSinceEpoch(((secs + step - 1) / step) * step);
}

// Removes [cut.start, cut.end) from every interval in `freeSlots`.
void subtract(QList<Interval> &freeSlots, const Interval &cut) {
    QList<Interval> out;
    for (const auto &s : freeSlots) {
        if (cut.end <= s.start || cut.start >= s.end) {
            out << s;
            continue;
        }
        if (cut.start > s.start)
            out << Interval{s.start, cut.start};
        if (cut.end < s.end)
            out << Interval{cut.end, s.end};
    }
    freeSlots = out;
}

Interval peakOf(const QDate &day, const Config &c) {
    return {QDateTime(day, c.peakStart), QDateTime(day, c.peakEnd)};
}

} // namespace

QList<Interval> freeTime(const QList<Interval> &busy, const Config &config, const QDateTime &now) {
    QList<Interval> freeSlots;
    const QDate today = now.date();
    for (int i = 0; i < config.horizonDays; ++i) {
        const QDate day = today.addDays(i);
        if (!config.workdays.contains(day.dayOfWeek()))
            continue;
        QDateTime start(day, config.dayStart);
        const QDateTime end(day, config.dayEnd);
        if (i == 0)
            start = std::max(start, roundUp(now, 15));
        if (start < end)
            freeSlots << Interval{start, end};
    }
    for (const auto &b : busy) {
        // Padding on both sides keeps a little air between meetings and work.
        subtract(freeSlots, Interval{b.start.addSecs(-qint64(config.bufferMin) * 60), b.end.addSecs(qint64(config.bufferMin) * 60)});
    }
    QList<Interval> usable;
    for (const auto &s : freeSlots)
        if (s.minutes() >= config.minChunkMin)
            usable << s;
    std::sort(usable.begin(), usable.end(), [](const Interval &a, const Interval &b) { return a.start < b.start; });
    return usable;
}

double urgency(const Task &task, const QDateTime &now) {
    double score = task.priority * 25.0;
    if (task.due.isValid()) {
        const double hours = now.secsTo(task.due) / 3600.0;
        // Overdue work outranks everything; within two weeks the pull grows
        // steadily as the deadline approaches.
        score += hours <= 0 ? 200.0 : std::max(0.0, 120.0 - hours / 2.8);
    }
    return score;
}

Result plan(QList<Task> tasks, const QList<Interval> &busy, const Config &config, const QDateTime &now) {
    Result result;
    QList<Interval> freeSlots = freeTime(busy, config, now);
    for (const auto &s : freeSlots)
        result.freeMinutes += s.minutes();

    for (auto &t : tasks)
        if (t.minutes <= 0)
            t.minutes = config.defaultTaskMin;
    std::stable_sort(tasks.begin(), tasks.end(), [&](const Task &a, const Task &b) {
        const double ua = urgency(a, now), ub = urgency(b, now);
        if (ua != ub)
            return ua > ub;
        return a.minutes < b.minutes;
    });

    for (const auto &task : tasks) {
        int remaining = task.minutes;
        QList<Placement> pieces;
        // Passes, in order of preference: inside the energy-matched window and
        // before the deadline; anywhere before the deadline; anywhere at all.
        for (int pass = 0; pass < 3 && remaining > 0; ++pass) {
            for (int i = 0; i < freeSlots.size() && remaining > 0; ++i) {
                Interval window = freeSlots[i];
                if (pass == 0 && !task.energy.isEmpty()) {
                    const Interval peak = peakOf(window.start.date(), config);
                    if (task.energy == "high") {
                        window.start = std::max(window.start, peak.start);
                        window.end = std::min(window.end, peak.end);
                    } else if (task.energy == "low" && window.start < peak.end && window.end > peak.start) {
                        // Light work stays out of the peak when it can.
                        if (window.start < peak.start)
                            window.end = peak.start;
                        else
                            window.start = peak.end;
                    }
                }
                if (pass < 2 && task.due.isValid())
                    window.end = std::min(window.end, task.due);
                if (window.minutes() < std::min(config.minChunkMin, remaining))
                    continue;
                const int chunk = std::min({remaining, config.maxChunkMin, window.minutes()});
                if (chunk < config.minChunkMin && chunk < remaining)
                    continue;
                Placement p{task.id, task.title, window.start, window.start.addSecs(qint64(chunk) * 60)};
                p.late = task.due.isValid() && p.end > task.due;
                pieces << p;
                remaining -= chunk;
                subtract(freeSlots, Interval{p.start, p.end.addSecs(qint64(config.bufferMin) * 60)});
                --i; // The slot list changed; look at this position again.
            }
        }
        if (pieces.isEmpty()) {
            result.unscheduled << task.id;
            continue;
        }
        std::sort(pieces.begin(), pieces.end(), [](const Placement &a, const Placement &b) { return a.start < b.start; });
        bool late = remaining > 0;
        for (int i = 0; i < pieces.size(); ++i) {
            pieces[i].part = i + 1;
            pieces[i].parts = pieces.size();
            late = late || pieces[i].late;
            result.plannedMinutes += pieces[i].minutes();
        }
        if (late)
            result.atRisk << task.id;
        result.placements << pieces;
    }
    std::sort(result.placements.begin(), result.placements.end(),
              [](const Placement &a, const Placement &b) { return a.start < b.start; });
    return result;
}

QVariantMap Result::toMap() const {
    QVariantList list;
    for (const auto &p : placements)
        list << QVariantMap{{"task_id", p.taskId}, {"title", p.title}, {"start", p.start.toString(Qt::ISODate)},
                            {"end", p.end.toString(Qt::ISODate)}, {"part", p.part}, {"parts", p.parts},
                            {"late", p.late}};
    return {{"placements", list},
            {"at_risk", atRisk},
            {"unscheduled", unscheduled},
            {"free_minutes", freeMinutes},
            {"planned_minutes", plannedMinutes}};
}

} // namespace Planner
