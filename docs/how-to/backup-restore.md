# Back up and restore

## What to back up

Everything is in `~/.local/share/tidemark/`: the database and your attachments. If you back up
your home directory, you're covered. The database uses SQLite's WAL mode, so copy it with
Tidemark closed, or use the JSON export, which is always consistent.

## A full backup

**Settings › Import & export › Full backup (.json)**, or:

```sh
tidemark export json ~/Backups/tidemark-$(date +%F).json
```

The JSON has every row with its sync metadata. Encrypted entries stay encrypted in it.

## Restore

On a fresh install, run `tidemark import ~/Backups/tidemark-2026-12-01.json`, or drop the file
onto the window. Restoring merges by sync stamp: rows that are newer on this device are kept, and
importing the same file twice changes nothing.

## Sync as a backup

Every device in your mesh holds a full copy. A small always-on machine running `tidemark serve` is
a live, encrypted-in-transit replica. Sync is not a substitute for backups, though: a deletion
syncs too.

## A nightly snapshot

```sh
systemd-run --user --on-calendar=daily --unit=tidemark-backup \
  sh -c 'tidemark export json "$HOME/Backups/tidemark-$(date +%%F).json"'
```
