# Tidemark user guide

Tidemark keeps your journal, calendar, tasks and habits in one app on your own computer, and links
your other devices to it directly. This guide walks through every part of the app. For step-by-step
recipes, see the [how-to guides](how-to/); for internals, see the [technical docs](technical/).

- [The window](#the-window)
- [Quick add](#quick-add)
- [Today](#today)
- [Journal](#journal)
- [Calendar](#calendar)
- [Tasks and the focus timer](#tasks-and-the-focus-timer)
- [Tide Planner](#tide-planner)
- [Insights](#insights)
- [Habits](#habits)
- [Devices and sync](#devices-and-sync)
- [Settings](#settings)
- [Phone and browser companion](#phone-and-browser-companion)
- [Notifications](#notifications)
- [Where your data lives](#where-your-data-lives)
- [Privacy](#privacy)

---

## The window

The sidebar lists nine pages, each with a shortcut from `Ctrl+1` to `Ctrl+9`. Below them, a status
card shows whether the vault is locked or unlocked and whether sync is on. Click the vault line to
lock or unlock.

Tidemark follows Omarchy as it changes. When you switch themes, the window picks up the new accent,
background and colors without restarting. Window corners follow Hyprland's rounding, and the
interface follows the language chosen under *Setup › Language*. On other desktops it falls back to
a dark theme with a yellow accent.

Press `?` at any time to see every shortcut.

**Drag and drop.** Drop a file onto the window to import it: a `.ics` calendar, a Day One
`.zip`/`.json` export, a Tidemark backup, or a Markdown file or folder. If a journal entry is open,
dropped files are attached to it instead.

## Quick add

Press `Space` or `Ctrl+K` anywhere and type one line. Tidemark works out what you meant and previews
it as chips before you press Enter.

| You type | You get |
|---|---|
| `Lunch with Sam tomorrow 1pm for 1h @Cafe Rio #social remind 15m` | Event tomorrow 13:00–14:00 at Cafe Rio, tagged, with a reminder 15 minutes before |
| `Design review 3-4:30pm friday` | Event Friday 15:00–16:30 |
| `Standup every weekday 9:30 for 15m` | Repeating event, Monday to Friday |
| `Gym every mon and thu 7am` | Repeating event on Mondays and Thursdays |
| `task: file taxes by friday !high ~2h +home ^deep` | High-priority task due Friday, 2-hour estimate, project *home*, deep-work energy |
| `Pay rent in 3 days` | Task due in three days |
| `Buy milk` | Task with no date (*Someday*) |
| `note: great run today #health` | Journal note, tagged |

**Vocabulary**

| Token | Meaning |
|---|---|
| `today`, `tonight`, `tomorrow`, `monday`…`sunday`, `next week`, `in 3 days`, `dec 24`, `24 dec`, `12/24`, `2026-12-24` | Date |
| `3pm`, `3:30pm`, `15:00`, `at 9`, `noon`, `3-4pm`, `15:00-16:30` | Time or time range |
| `for 45m`, `for 1.5h` | Event length |
| `every day`, `every weekday`, `every week`, `every 2 weeks`, `every mon and wed`, `monthly`, `yearly` | Repeat |
| `by friday`, `due friday`, `before dec 20` | Task deadline |
| `#tag` | Tag (for events, the first tag becomes the calendar name) |
| `+project` | Project |
| `!high` `!med` `!low` (or `!3` `!2` `!1`) | Priority |
| `~45m` | Task estimate, used by the planner |
| `^deep` / `^light` | Energy the task needs, used by the planner |
| `@Place` | Location |
| `remind 15m`, `remind 1h` | Reminder before the event |
| `task:` `note:` `event:` | Force the kind |

If you give a time without a date and that time has already passed today, the item goes to tomorrow.

## Today

Your day at a glance:

- **Today's flow**: events and the focus blocks Tide Planner scheduled, in time order. Events have a
  **Notes** button that opens (or creates) a meeting-notes entry linked to that event.
- **Due**: tasks due today, plus overdue ones. Tick them off here.
- **Prompt of the day**: a reflection question that changes daily. *Write about this* starts an
  entry with the prompt quoted.
- **Writing streak** and **open tasks**.
- **Habits**: one-tap check-ins for today.
- **From your past**: *On this day* entries from previous years, and time capsules that opened
  recently.
- **Written today**: entries you've written today.

**Plan my day** runs Tide Planner and applies the result. **Write** starts a new entry.

## Journal

The left column lists entries, newest first. The search box does full-text search with prefix
matching, so `mount` finds "mountains". Under it are a journal picker, a favorites filter and your
most-used tags. Click a tag to filter by it.

**New entries.** `Ctrl+N` starts a blank entry. The **＋** button offers templates: Daily journal,
Morning pages, Gratitude, Evening review, Thought record (CBT), Weekly review, Meeting notes, Dream
log, Workout log and Standup.

**The editor**

- **Title.** If you leave it empty, the first line of the body is used.
- **Mood** and **Energy**, from 1 to 5. Click the same face again to clear it. These feed Insights.
- **Journal.** Type a new name to create a separate journal (for example *Work* or *Dreams*).
- **Tags**, comma separated, and **Location**.
- **Body** in Markdown. Use the 👁 button to preview it.
- **Autosave** runs a second after you stop typing, and `Ctrl+S` saves immediately.
- **★** marks a favorite. The **⋯** menu has *Reflect with AI* and *Delete*.

**Links and people.** Write `[[Another entry's title]]` to link entries, and `@Name` to mention
someone. The **Context threads** panel under the editor lists:

- outgoing links (→), and backlinks from every entry that links here (←)
- the people mentioned; click one to search for them
- the calendar event the entry belongs to, if it's meeting notes

**Encrypt.** With the vault unlocked, tick 🔒 **Encrypt** to store this entry's body encrypted. If
*Encrypt new entries* is on in Settings, new entries are encrypted automatically. Encrypted entries
show 🔒 in the list. While the vault is locked you can see their titles but not their text.

**Seal until** (a time capsule). Enter a future date as `YYYY-MM-DD`. Until that date the body is
hidden everywhere, including search, export and the phone. On that day it opens and you get a
notification. If the vault is unlocked when you seal it, the body is also encrypted.

**Attachments.** Drag files onto an open entry. They are copied to
`~/.local/share/tidemark/attachments/<entry>/`, and a link is added to the body. Your originals are
never moved.

## Calendar

**Month view** shows up to three events per day. Click a day to see its events, due tasks and
journal entries on the right. Double-click a day to add an event.

**Week view** (the *Week* button) is a 24-hour grid. Events are shown in your accent color and
planned focus blocks in green. Double-click an empty slot to create an event at that hour.

**The event dialog** has title, date, start and end, all-day, repeat (presets or a custom RRULE
such as `FREQ=WEEKLY;BYDAY=MO,WE;COUNT=10`), reminder, location, calendar name and notes.
**Meeting notes** opens the linked notes entry. **Delete** removes the whole series.

Changing a repeating event changes every occurrence. Editing a single occurrence is on the roadmap.

## Tasks and the focus timer

There are five tabs:

- **Today**: due by tonight, or planned for today
- **Upcoming**: due later
- **Someday**: no date
- **All open**
- **Done**

Use the project picker to narrow the list. The inline field at the top adds a task with quick-add
syntax.

Each row shows the due date (⚠ if overdue), estimate, energy, repeat, project, planned slot and
tags. Click ✎ to edit, or the checkbox to complete. A repeating task moves to its next due date
instead of closing.

**Focus timer.** Click ⏱ on a task, pick 15, 25, 50 or 90 minutes, and press **Start**. When the
timer finishes, the minutes are logged against the task. **Stop and log** records the time you've
done so far. Focus minutes feed Insights.

## Tide Planner

Tide Planner fits your open tasks into your free time. It:

1. takes your working hours (default 09:00–17:30, Monday to Friday) for the next 7 days
2. removes events, with a buffer either side (default 10 minutes)
3. orders tasks by urgency: priority, plus how close the deadline is; overdue work comes first
4. places each task in the earliest free slot that fits:
   - **^deep** tasks go into your peak-energy hours (default 09:00–12:00) when possible
   - **^light** tasks stay out of peak hours when possible
   - long tasks are split into blocks of at most 90 minutes, and never shorter than 25
5. flags tasks as **at risk** if any part lands after the deadline, and as **won't fit** if
   there's no room at all.

The page shows a live preview. **Apply plan** saves the blocks to your tasks. They then appear on
Today, in the week view and as notifications. **Clear plan** removes them. Re-run the planner
whenever things change; it is deterministic, so the same inputs give the same plan.

Tips: give tasks an estimate (`~45m`) and a deadline (`by friday`). Tasks without an estimate
count as 30 minutes. You can change hours, peak hours, workdays, buffer, block length and horizon
under **Settings › Planner**.

## Insights

Everything on this page is computed on your device from your own data.

- **Streaks**: consecutive days with writing, current and longest. A streak isn't broken until
  the day is over.
- **Words**, **average mood**, and **mood trend** (change per week, fitted over the period).
- **Writing heatmap** for the last six months; hover a square for that day's details.
- **Mood and energy chart**.
- **What moves your mood**: each finding says what it found, how strong it is, and over how many
  days. The engine looks at:
  - time in meetings, tasks completed, focus minutes, habits kept and words written, compared
    with mood and energy (Pearson correlation; only |r| ≥ 0.3 is shown)
  - tags: your average on days with a tag against days without it
  - weekdays: the day your mood peaks and the day it dips

  You need about a week of entries rated for mood or energy before findings appear. Correlation is
  not causation: treat findings as good questions to ask yourself.
- **Weekly digest**: a plain summary of the last seven days.
- **AI review** and **Ask your journal**, if you've set up the [local AI](how-to/local-ai.md).

## Habits

Add a habit with a target of how many days a week. Each card shows the last seven days. Tap a
day to tick or untick it. You also see this week's count against the target, and your current
streak. If you tick the same day on two devices, sync merges them into one tick.

## Devices and sync

This page connects your devices. See [sync your devices](how-to/sync-devices.md) and
[pair your phone](how-to/pair-phone.md) for step-by-step guides.

- **This device**: switch the sync and companion server on or off. It shows the port (47390) and
  this machine's addresses, with Tailscale addresses first.
- **Sync mesh**: create a mesh on your first computer and join it from the others using the
  `TM-…` code. Treat the code like a password.
- **Peers**: devices in the same mesh on your network appear automatically. You can add others by
  address, for example over Tailscale. Each peer shows its last sync time and any error.
- **Phone**: two QR codes, one for the Android app and one for any browser. Pick which address the
  phone should use. **Revoke phone access** issues a new token, which disconnects every phone and
  browser until they pair again.

## Settings

- **Vault**: set up, unlock or lock, change the passphrase, *Encrypt new entries*, *Encrypt all
  existing entries*, and auto-lock after a number of idle minutes (0 means never). See
  [vault](how-to/vault.md).
- **Planner**: working hours, peak hours, workdays (`1,2,3,4,5`), buffer, longest block and how
  many days ahead to plan.
- **Reminders**: desktop notifications on or off, default event reminder, daily journaling nudge
  (sent only if you haven't written yet that day), device name, sync interval and server port.
- **Local AI copilot**: endpoint, model and optional key. A warning appears if the endpoint is not
  on your machine or network.
- **Import and export**: a full backup (`.json`), Markdown files, a calendar (`.ics`) and a
  printable book (`.html`). Exports go to `~/Documents/Tidemark/<date-time>/`. To import, drop a
  file on the window or paste a path.

## Phone and browser companion

When the server is on, the desktop serves a companion app.

**Android app**: install the APK and scan the pairing code. The app:

- opens instantly from its own copy of the interface
- shows the last data it saw while it's offline
- queues anything you add offline and sends it when the desktop is reachable
- schedules reminder notifications on the phone, which survive reboots
- adds Tidemark to the Android share menu, so you can send text from any app into quick add

**Browser**: scan the browser QR code, or open the URL shown, on any device. It has the same
features, except native notifications and the share menu.

The companion has six tabs: Today (flow, due tasks, prompt, habits, on this day), Journal (search,
read, write with mood and tags), Agenda (next seven days), Tasks, Habits and More (connection
status, pending offline changes, weekly digest).

Encrypted entries can be read on the phone only while the vault is unlocked on the desktop.
Sealed time capsules stay sealed.

## Notifications

On the desktop, Tidemark uses your notification daemon (mako on Omarchy). You get notified for:

- event reminders
- tasks reaching their due time (urgent for `!high`)
- the start of planned focus blocks
- the daily journaling nudge
- time capsules opening

The main window must be open, or `tidemark serve` must be running (see
[automate with the CLI](how-to/automate-cli.md#run-headless)).

## Where your data lives

| Path | Contents |
|---|---|
| `~/.local/share/tidemark/tidemark.db` | Everything: SQLite in WAL mode |
| `~/.local/share/tidemark/attachments/` | Copies of attached files |
| `~/Documents/Tidemark/` | Exports |

Set `TIDEMARK_HOME` to use a different folder, for example a separate test journal.

## Privacy

Tidemark has no account, no telemetry and no cloud. It makes network connections only to:

- peers in your mesh
- phones and browsers you've paired
- an AI endpoint, if you configure one

See [security and threat model](technical/security.md) for exactly what is protected, and how.
