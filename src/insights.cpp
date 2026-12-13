#include "insights.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>
#include <QVariantList>
#include <cmath>
#include <functional>

namespace Insights {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("Insights", s); }

QString strengthOf(double r) {
    const double a = std::fabs(r);
    return a >= 0.6 ? "strong" : a >= 0.4 ? "moderate" : "weak";
}

double mean(const QList<double> &v) {
    if (v.isEmpty())
        return 0;
    double s = 0;
    for (double x : v)
        s += x;
    return s / v.size();
}

} // namespace

double pearson(const QList<double> &x, const QList<double> &y) {
    const int n = std::min(x.size(), y.size());
    if (n < 3)
        return 0;
    const double mx = mean(x.mid(0, n)), my = mean(y.mid(0, n));
    double sxy = 0, sxx = 0, syy = 0;
    for (int i = 0; i < n; ++i) {
        sxy += (x[i] - mx) * (y[i] - my);
        sxx += (x[i] - mx) * (x[i] - mx);
        syy += (y[i] - my) * (y[i] - my);
    }
    if (sxx <= 0 || syy <= 0)
        return 0;
    return sxy / std::sqrt(sxx * syy);
}

double slope(const QList<double> &y) {
    const int n = y.size();
    if (n < 2)
        return 0;
    double mx = (n - 1) / 2.0, my = mean(y), num = 0, den = 0;
    for (int i = 0; i < n; ++i) {
        num += (i - mx) * (y[i] - my);
        den += (i - mx) * (i - mx);
    }
    return den > 0 ? num / den : 0;
}

QVariantMap compute(const QList<Day> &days, int minSamples) {
    QVariantMap out;
    QVariantList findings;

    // Writing streaks count consecutive days with any words, ending today or
    // yesterday (a streak is not broken until the day is over).
    int longest = 0, run = 0, current = 0, totalWords = 0, journaled = 0;
    QDate previous;
    for (const auto &d : days) {
        totalWords += d.words;
        if (d.words > 0) {
            ++journaled;
            run = (previous.isValid() && previous.addDays(1) == d.date) ? run + 1 : 1;
            previous = d.date;
            longest = std::max(longest, run);
        }
    }
    if (previous.isValid() && previous >= QDate::currentDate().addDays(-1))
        current = run;
    out["streak_current"] = current;
    out["streak_longest"] = longest;
    out["total_words"] = totalWords;
    out["days_journaled"] = journaled;
    out["days"] = days.size();

    struct Metric {
        QString key, label;
        std::function<double(const Day &)> value;
    };
    const QList<Metric> metrics{
        {"meeting_hours", tr("time in meetings"), [](const Day &d) { return d.meetingHours; }},
        {"tasks_done", tr("tasks completed"), [](const Day &d) { return double(d.tasksDone); }},
        {"focus_min", tr("focus time"), [](const Day &d) { return double(d.focusMin); }},
        {"habits_done", tr("habits kept"), [](const Day &d) { return double(d.habitsDone); }},
        {"words", tr("words written"), [](const Day &d) { return double(d.words); }},
    };

    for (const QString &target : {QString("mood"), QString("energy")}) {
        QList<Day> rated;
        for (const auto &d : days)
            if ((target == "mood" ? d.mood : d.energy) >= 0)
                rated << d;
        auto score = [&](const Day &d) { return target == "mood" ? d.mood : d.energy; };
        QList<double> ys;
        for (const auto &d : rated)
            ys << score(d);
        out[target + "_samples"] = rated.size();
        out[target + "_average"] = rated.isEmpty() ? QVariant() : QVariant(mean(ys));
        if (rated.size() >= minSamples) {
            const double s = slope(ys) * 7; // Change per week of entries.
            out[target + "_trend_per_week"] = s;
        }
        if (rated.size() < minSamples)
            continue;
        const QString targetLabel = target == "mood" ? tr("mood") : tr("energy");
        for (const auto &m : metrics) {
            QList<double> xs;
            for (const auto &d : rated)
                xs << m.value(d);
            const double r = pearson(xs, ys);
            if (std::fabs(r) < 0.3)
                continue;
            findings << QVariantMap{
                {"target", target}, {"metric", m.key}, {"r", r}, {"n", rated.size()}, {"strength", strengthOf(r)},
                {"text", (r > 0 ? tr("Your %1 tends to be higher on days with more %2.")
                                : tr("Your %1 tends to be lower on days with more %2."))
                             .arg(targetLabel, m.label)}};
        }
        // Tags: compare the average on days with the tag against days without.
        QHash<QString, int> tagCounts;
        for (const auto &d : rated)
            for (const auto &t : d.tags)
                tagCounts[t]++;
        for (auto it = tagCounts.begin(); it != tagCounts.end(); ++it) {
            if (it.value() < 3 || it.value() > rated.size() - 3)
                continue;
            QList<double> with, without, xs;
            for (const auto &d : rated) {
                const bool has = d.tags.contains(it.key());
                (has ? with : without) << score(d);
                xs << (has ? 1.0 : 0.0);
            }
            const double r = pearson(xs, ys);
            if (std::fabs(r) < 0.3)
                continue;
            findings << QVariantMap{
                {"target", target}, {"metric", "#" + it.key()}, {"r", r}, {"n", rated.size()},
                {"strength", strengthOf(r)},
                {"text", tr("On days tagged #%1 your %2 averages %3, against %4 on other days.")
                             .arg(it.key(), targetLabel, QLocale().toString(mean(with), 'f', 1),
                                  QLocale().toString(mean(without), 'f', 1))}};
        }
        // Best and hardest weekday.
        QHash<int, QList<double>> byWeekday;
        for (const auto &d : rated)
            byWeekday[d.date.dayOfWeek()] << score(d);
        int best = 0, worst = 0;
        double bestMean = -1, worstMean = 99;
        for (auto it = byWeekday.begin(); it != byWeekday.end(); ++it) {
            if (it.value().size() < 2)
                continue;
            const double m = mean(it.value());
            if (m > bestMean) { bestMean = m; best = it.key(); }
            if (m < worstMean) { worstMean = m; worst = it.key(); }
        }
        if (best && worst && best != worst && bestMean - worstMean >= 0.5)
            findings << QVariantMap{{"target", target}, {"metric", "weekday"}, {"r", 0}, {"n", rated.size()},
                                    {"strength", "pattern"},
                                    {"text", tr("Your %1 peaks on %2 and dips on %3.")
                                                 .arg(targetLabel, QLocale().dayName(best), QLocale().dayName(worst))}};
    }
    std::sort(findings.begin(), findings.end(), [](const QVariant &a, const QVariant &b) {
        return std::fabs(a.toMap().value("r").toDouble()) > std::fabs(b.toMap().value("r").toDouble());
    });
    out["findings"] = findings;
    return out;
}

} // namespace Insights
