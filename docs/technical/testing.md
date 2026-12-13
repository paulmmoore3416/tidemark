# Testing

```sh
bin/test                 # all cases
bin/test lastWriterWinsPerRow    # one case
```

The suite (`tests/tidemark_tests.cpp`) compiles the app's sources directly and runs offscreen. Each
test uses its own temporary databases.

| Area | Cases |
|---|---|
| Store | HLC monotonic and ordered; last writer wins per row, converging both ways, idempotent; tombstones sync; FTS prefix search, injection-safe, encrypted bodies hidden |
| Crypto | AES-GCM round trip; wrong key, wrong associated data and tampering detected; vault across devices; mesh envelope rejects other meshes; code normalization |
| Network | **Two real `SyncService`s over localhost** exchange 30 entries and a task both ways, then propagate an edit; the companion API refuses requests without the token and serves the static shell |
| Core | Encrypted entries need the vault; time capsules stay sealed and unindexed; context threads (backlinks, links, people); recurring tasks roll forward and count completions; habit ticks are idempotent; JSON backup and Markdown round trip; Day One import |
| Engines | RRULE (weekdays, COUNT, INTERVAL, the 31st of short months, UNTIL); quick add (11 phrasings); planner (meetings and buffers, deadlines, energy windows, at-risk); insights (correlation sign and size, streaks, Pearson); ICS round trip with escaping, all-day events, alarms and VTODO |
| Desktop | Omarchy palette and fallback; translator language, regional fallback and plural rules |

## UI checks

Pages are rendered offscreen by a small harness that loads `qrc:/qml/Main.qml`, visits each page
and saves `grabWindow()` images. The screenshots in `docs/img/` come from it, using
`extras/demo-seed.sh` data. Run with `QT_FORCE_STDERR_LOGGING=1` to catch QML binding warnings.
