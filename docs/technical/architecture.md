# Architecture

Tidemark is one C++17/Qt 6 binary with three faces (a window, a command line and a network
server) over one core. The Android app and the browser companion are a thin client written once in
JavaScript.

```
                    ┌─────────────────────── tidemark (single binary) ───────────────────────┐
                    │                                                                         │
 QML window ───────▶│  Backend (QML facade, revision counter, auto-lock, toasts)              │
 (Qt Quick,         │        │                                                                │
  Material, theme)  │        ▼                                                                │
                    │  ┌────────────────────────── Core ──────────────────────────────┐       │
 CLI ──────────────▶│  │ journal · events · tasks · habits · sessions · quick add      │       │
 (QCoreApplication, │  │ planner ─ Planner::plan      insights ─ Insights::compute     │       │
  --json)           │  │ recurrence ─ RRULE engine    nlparse ─ quick-add parser       │       │
                    │  │ vault ─ Crypto (OpenSSL AES-256-GCM, PBKDF2)                  │       │
                    │  │ interchange ─ ICS · Markdown · Day One · JSON · HTML          │       │
                    │  └─────────────────────────────┬────────────────────────────────┘       │
                    │                                ▼                                        │
                    │  Store: SQLite (WAL) · HLC stamps · per-device seq · tombstones · FTS5   │
                    │                                                                         │
 peers ◀──────────▶ │  SyncService: HttpServer :47390 ─ /sync/exchange (AES-GCM envelopes)    │
 phones/browsers ◀─▶│               companion /api/* (bearer token) · static web UI          │
                    │               UDP :47391 discovery · QNetworkAccessManager client      │
                    │  Reminders: D-Bus org.freedesktop.Notifications                         │
                    │  Copilot: OpenAI-compatible chat client (optional)                      │
                    └─────────────────────────────────────────────────────────────────────────┘
```

## Source map

| File | Responsibility |
|---|---|
| `src/main.cpp` | Picks the face: CLI commands run on `QCoreApplication` with no display; `open` and `capture` run the GUI. |
| `src/store.{h,cpp}` | Schema, migrations by column, HLC, sequence counter, generic upsert, LWW merge, FTS5 index. |
| `src/core.{h,cpp}` | All domain behavior, as JSON-shaped `QVariantMap`/`QVariantList` in and out. |
| `src/crypto.{h,cpp}` | AES-256-GCM, PBKDF2-SHA256, HMAC, SHA-256 (libcrypto); `Vault` key cache. |
| `src/recurrence.{h,cpp}` | RRULE subset: expansion, next occurrence, formatting, description. |
| `src/nlparse.{h,cpp}` | The quick-add grammar. |
| `src/planner.{h,cpp}` | Free-time computation and the placement algorithm. |
| `src/insights.{h,cpp}` | Streaks, Pearson correlation, trends, tag and weekday effects. |
| `src/ics.{h,cpp}` | RFC 5545 writer and reader (folding, escaping, TZID, VALARM, VTODO). |
| `src/httpserver.{h,cpp}` | A minimal HTTP/1.1 server on `QTcpServer`. |
| `src/sync.{h,cpp}` | The mesh, peers, discovery, the exchange protocol, the companion API and static files. |
| `src/reminders.{h,cpp}` | Polls the next 24 hours and sends freedesktop notifications. |
| `src/copilot.{h,cpp}` | Prompts and HTTP calls for the AI features. |
| `src/backend.{h,cpp}` | The QML-facing object. Bumps `revision` on any change, so bindings re-read. |
| `src/theme.*`, `src/translator.*` | Omarchy integration: live palette, rounding, language and plurals. |
| `src/cli.{h,cpp}` | Every headless command, and the bundled agent skill. |
| `src/qml/*.qml` | One file per page or dialog; `Util.js` holds the date helpers. |
| `src/web/*` | The companion SPA, compiled into the binary and symlinked into the APK's assets. |
| `android/` | Kotlin shell: WebView with `WebViewAssetLoader`, QR scanner, alarms, share target. |

## Design decisions

**One process model, three faces.** The CLI, GUI and server share `Core`, so a feature exists once
and is automatically scriptable. CLI commands never need a display, which matters for SSH and
systemd.

**JSON-shaped core API.** `Core` returns `QVariantMap`, which QML reads directly, the HTTP layer
serializes with one call, and the CLI prints with `--json`. That costs a little type safety and
saves three translation layers.

**Revision-driven UI.** Rather than many fine-grained models, `Backend::revision` ticks (debounced
by 40 ms) whenever `Store` emits `changed`, or when a 2.5 s poll of the sequence counter sees
writes from another process. QML bindings read `backend.revision` and re-query. At journal scale
(thousands of rows) that is cheap and can't go stale.

**SQLite in WAL mode** lets the window, the CLI, the capture window and `tidemark serve` read and
write concurrently. `busy_timeout` absorbs brief write contention.

**Local wall-clock times.** Times are stored as ISO-8601 without an offset, the way people think
about a 9:00 standup. `.ics` imports are converted to local time on import, and exports write UTC.

**Minimal HTTP server.** Qt's HTTP server module isn't in every distribution's base Qt, so a small
`QTcpServer` implementation keeps the dependency list to `qt6-base`, `qt6-declarative` and OpenSSL.
It accepts one request per connection, caps bodies at 32 MiB and headers at 64 KiB, and drops
stalled connections after 30 s.

**The companion is a web app.** One SPA serves every browser and the Android app. Native code is
limited to what the web can't do: QR scanning, background alarms, the share target and deep links.

## Threads and timers

Everything runs on the Qt event loop:

| Timer | Interval | Job |
|---|---|---|
| Reminders | 30 s | Check for anything due |
| Sync | every *n* minutes | Exchange with known peers |
| Discovery | 30 s | UDP broadcast |
| Change poll | 2.5 s | Pick up writes from other processes |

PBKDF2 (about 0.3 s at 600k rounds) runs on the GUI thread when you unlock. Derived keys are cached
per salt, so it runs once per session per salt.
