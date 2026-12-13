#pragma once

#include <QObject>
#include <QSet>
#include <QTimer>

class Core;

// Desktop notifications for events, due tasks, the daily journaling nudge and
// opened time capsules, through the freedesktop notification service that
// Omarchy (mako) and every Debian desktop provide.
class Reminders : public QObject {
    Q_OBJECT

public:
    explicit Reminders(Core *core, QObject *parent = nullptr);
    void start();
    void check();
    static bool notify(const QString &title, const QString &body, const QString &urgency = "normal");

private:
    Core *m_core;
    QTimer m_timer;
    QSet<QString> m_sent;
};
