#pragma once

#include <QDate>
#include <QList>
#include <QStringList>
#include <QVariantMap>

// Insight Engine: finds how the shape of a day (meetings, focus, habits,
// writing, tags) moves with mood and energy, from the user's own data, on the
// device. It reports correlations with their strength and sample size, and
// never claims more than the numbers show.
namespace Insights {

struct Day {
    QDate date;
    double mood = -1;   // 1..5, -1 when not recorded
    double energy = -1; // 1..5
    double meetingHours = 0;
    int tasksDone = 0;
    int words = 0;
    int focusMin = 0;
    int habitsDone = 0;
    QStringList tags;
};

double pearson(const QList<double> &x, const QList<double> &y);
double slope(const QList<double> &y);
QVariantMap compute(const QList<Day> &days, int minSamples = 7);

} // namespace Insights
