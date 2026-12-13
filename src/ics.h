#pragma once

#include <QString>
#include <QVariantList>

// iCalendar (RFC 5545) for events (VEVENT) and tasks (VTODO), enough to move
// a calendar in and out of Google Calendar, Thunderbird, Apple Calendar and
// Outlook exports.
namespace Ics {

QString write(const QVariantList &events, const QVariantList &tasks, const QString &calendarName);
// Returns maps with "kind" = "event" or "task" and Tidemark column names.
QVariantList read(const QString &text);

QString escape(const QString &text);
QString unescape(const QString &text);

} // namespace Ics
