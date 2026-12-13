# Move from another app

All imports add to what you have. Nothing is deleted.

## Day One

In Day One, use **Settings › Import/Export › Export › JSON**. Then drop the `.zip` onto the
Tidemark window, or run:

```sh
tidemark import ~/Downloads/DayOne-export.zip
```

You get one Tidemark journal per Day One journal. Text, dates, tags, stars, places and weather come
across. Photos stay in the zip; attach the ones you want by dropping them onto the entry.

## Obsidian, Joplin, Logseq, Journey, plain Markdown

Drop a folder of `.md` files onto the window, or run `tidemark import ~/Notes/Journal`. Front
matter is read when it's there:

```yaml
---
title: "A day at the lake"
date: 2025-07-04T18:20
tags: [summer, family]
mood: 5
---
```

Without front matter, the title comes from the file name and the date from when the file was last
modified.

## Google Calendar, Apple Calendar, Outlook, Thunderbird

Export to `.ics` (in Google Calendar: **Settings › Import & export › Export**) and drop the file
onto the window. Repeat rules, all-day events, time zones and reminders are kept. Importing the same
file again updates those events instead of duplicating them.

## Todo apps

Most can export iCalendar `VTODO` tasks. Those import as Tidemark tasks with due dates and
priorities. For CSV-only apps, a short script can turn each line into a call to
`tidemark add "task: …"`.

## Leaving Tidemark

You can always take everything with you: **Settings › Import & export**, or

```sh
tidemark export md ~/tidemark-md        # one Markdown file per entry, with front matter
tidemark export ics ~/tidemark.ics      # events and tasks
tidemark export json ~/tidemark.json    # everything, losslessly
```
