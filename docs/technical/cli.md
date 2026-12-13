# CLI reference

```
tidemark [command] [options]
```

With no command, the window opens. Read commands accept `--json`. Commands exit with 0 on success,
and with 1 on failure with the message on stderr.

| Command | Description |
|---|---|
| `open` | Open the window. |
| `capture` | Open the one-line capture window (Wayland app id `tidemark-capture`). |
| `add <text…>` | Quick add: [syntax](../user-guide.md#quick-add). Prints the summary and a short id. |
| `write [--title T] [--tags a,b] [--mood 1-5] [--energy 1-5] [--journal J] [--date D] [text…]` | Write an entry. Without text, it reads stdin. `--date` takes `YYYY-MM-DD` or `YYYY-MM-DDTHH:MM`. |
| `today` | Today's agenda, prompt and streak. |
| `agenda [--days N]` | The next N days (default 7). |
| `search <query…>` | Full-text journal search. |
| `tasks [open\|today\|upcoming\|someday\|done\|all]` | List tasks with their short ids. |
| `done <id-prefix>` | Complete a task, or advance a repeating one. |
| `plan [--apply]` | Preview Tide Planner's placements, or save them. |
| `insights [--days N]` | Streaks and findings (default 90 days). |
| `digest [--days N] [--ai]` | A summary of the period, or an AI-written review. |
| `ask <question…>` | Ask your journal (needs an AI endpoint). |
| `export json\|md\|ics\|html <path>` | Export. `md` writes a folder. |
| `import <path>` | `.ics`, Tidemark `.json`, Day One `.json`/`.zip`, a Markdown file or a folder. |
| `serve` | Run sync, the companion server and reminders headless. |
| `sync [--host H] [--port P]` | Sync now with known peers or one host, then exit. |
| `mesh create\|show\|join <code>` | Manage the sync mesh. |
| `companion` | Print the pairing link and a terminal QR code. |
| `waybar` | One line of Waybar JSON: `{text, tooltip, class}`. |
| `skill install` | Install the agent skill at `~/.claude/skills/tidemark/SKILL.md`. |
| `version`, `help` | |

## Environment

| Variable | Effect |
|---|---|
| `TIDEMARK_HOME` | Data directory (default `~/.local/share/tidemark`). |
| `TIDEMARK_PASSPHRASE` | Unlocks the vault for this command. |
| `QT_FORCE_STDERR_LOGGING=1` | Print Qt and QML warnings to the terminal. |
