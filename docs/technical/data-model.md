# Data model

The database is `~/.local/share/tidemark/tidemark.db` (or `$TIDEMARK_HOME/tidemark.db`).

## Synced tables

Every synced table has `id TEXT PRIMARY KEY` and three bookkeeping columns:

| Column | Meaning |
|---|---|
| `hlc` | Hybrid logical clock stamp from the device that last wrote the row: `<13-digit ms>.<5-digit counter>.<device id>`. Comparing two stamps as strings orders them. |
| `seq` | This device's change counter at the time the row last changed here, by a local edit or a merge. Peers use it as a cursor. |
| `deleted` | `1` for a tombstone. Deleted rows sync like edits and are filtered from every view. |

Columns are untyped, using SQLite's dynamic typing. A newer build adds missing columns with
`ALTER TABLE … ADD COLUMN` at startup, so there is no migration step.

### entries

| Column | |
|---|---|
| `journal` | Journal name (default *Journal*) |
| `title`, `body` | Body is Markdown, or `tm1:<salt>:<sealed>` when encrypted |
| `mood`, `energy` | 0 (unset), or 1–5 |
| `tags` | JSON array of lower-case strings |
| `location`, `weather` | Free text |
| `favorite`, `encrypted` | 0 or 1 |
| `capsule_until` | `YYYY-MM-DD`; while it's in the future, the body is hidden |
| `event_id` | Links meeting notes to an event |
| `word_count` | Computed from the plain text on save |
| `created`, `updated` | Local ISO-8601 |

### events

`title, start_at, end_at, all_day, location, notes, calendar, color, rrule, remind_min, entry_id,
source_uid, created, updated`.

A repeating event is stored once, and `Core::eventsBetween` expands it into instances. Each
instance carries `series_id` and its own `start_at`/`end_at`. `source_uid` keeps the iCal UID, so
re-imports update rather than duplicate.

### tasks

`title, notes, due, priority (0–3), duration_min, energy ('', 'high', 'low'), status
('open'|'done'), project, tags, rrule, plan_start, plan_end, plan_blocks (JSON array of
{start,end}), completed_at, created, updated`.

### habits and habit_logs

`habits(name, color, target)`. The `habit_logs` id is `<habit id>:<YYYY-MM-DD>`, built from the
habit and the day, so a tick on two devices converges on one row.

### sessions

`task_id, start_at, minutes, kind ('focus'|'complete')`. Completing a task writes a `complete`
row. Recurring tasks have no lasting *done* state, so this is how completions are counted for
Insights.

## Local-only tables

| Table | Contents |
|---|---|
| `meta` | `device_id`, `seq`, last `hlc` |
| `settings` | Key/value preferences: planner hours, vault verifier, mesh secret, companion token, peers (JSON), AI endpoint. They do not sync, so each device can differ. |
| `entries_fts` | FTS5 (`porter unicode61`) over `title` and `body`. Encrypted and sealed bodies are indexed as empty. |

## Indexes

`<table>_seq` on every synced table (for sync cursors), `entries(created)`, `events(start_at)` and
`tasks(due)`.
