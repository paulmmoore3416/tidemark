# Companion API

Base URL: `http://<desktop>:47390`. Every `/api/*` call needs
`Authorization: Bearer <token>` (or `?t=<token>`). Bodies and responses are JSON. CORS is open
(`*`), because the bearer token is the credential and the Android app calls from its own origin.

| Method | Path | Body / query | Returns |
|---|---|---|---|
| GET | `/api/ping` | | `{ok, app, version, name, device}` |
| GET | `/api/today` | | Agenda for today plus `prompt`, `streak`, `habits`, `on_this_day`, `open_tasks`, `vault`, `capsules_opened` |
| GET | `/api/agenda` | `date=YYYY-MM-DD` | `{date, events[], tasks[], planned[], entries[]}` |
| GET | `/api/entries` | `q`, `tag`, `limit` | Entry summaries: id, title, excerpt, created, mood, tags, locked, sealed… |
| GET | `/api/entry` | `id` | Full entry with `body` and `context` (links, backlinks, people, event) |
| POST | `/api/entry` | Entry fields (`id` to update), `encrypt` | The saved entry |
| POST | `/api/entry/delete` | `{id}` | `{ok}` |
| POST | `/api/quick` | `{text}` | Parsed fields plus `{kind, id, summary}` or `{error}` |
| GET | `/api/tasks` | `filter=open\|today\|upcoming\|someday\|done\|all`, `project` | Tasks |
| POST | `/api/task` | Task fields | `{id}` |
| POST | `/api/task/toggle` | `{id}` | `{id, status, next_due?}` |
| POST | `/api/task/delete` | `{id}` | `{ok}` |
| GET | `/api/events` | `from`, `to` (dates) | Expanded event instances |
| POST | `/api/event` | Event fields | `{id}` |
| POST | `/api/event/delete` | `{id}` | `{ok}` |
| GET | `/api/habits` | | Habits with `week[]`, `streak`, `done_today` |
| POST | `/api/habit/toggle` | `{id, day?}` | `{done}` |
| GET | `/api/insights` | `days` | Streaks, averages, trends, `findings[]`, `series[]` |
| POST | `/api/plan` | `{apply: bool}` | `{placements[], at_risk[], unscheduled[], free_minutes, planned_minutes}` |
| POST | `/api/focus` | `{task_id, minutes}` | `{ok}` |
| GET | `/api/upcoming` | `hours` (default 48) | `[{id, title, body, at, kind}]`, which the Android app schedules as notifications |
| GET | `/api/templates` | | Entry templates |
| GET | `/api/people` | | `[{name, count, last}]` from `@mentions` |
| GET | `/api/digest` | | `{text, data}` for the last 7 days |

Errors: `{"error": "…"}` with status 400, 401, 404, 413 or 429.

## Example

```sh
T=$(tidemark companion --json | jq -r .browser | sed 's/.*#t=//')
curl -s -H "Authorization: Bearer $T" http://localhost:47390/api/today | jq .prompt
curl -s -H "Authorization: Bearer $T" -d '{"text":"task: call the bank by monday"}' http://localhost:47390/api/quick
```

`POST /sync/exchange` is the [peer protocol](sync-protocol.md). It doesn't use the token.
