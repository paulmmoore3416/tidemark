# Automate with the command line

Every command works without a display, over SSH and from scripts. Add `--json` for machine output.
Commands exit with 0 on success and 1 on failure, with the reason on stderr. The full list is in
the [CLI reference](../technical/cli.md).

## Recipes

**Log your shell's working day**

```sh
tidemark write --title "Shipped" --tags work "Merged $(git log --oneline -1)"
```

**Morning briefing in the terminal**

```sh
tidemark today
```

**Turn a meeting invite into an event**

```sh
tidemark import ~/Downloads/invite.ics
```

**A cron job for the weekly review**

```cron
0 18 * * FRI  tidemark digest --days 7 | notify-send "Your week" "$(cat)"
```

**Capture from anything that can run a command** (Raycast-style launchers, Elephant, scripts)

```sh
tidemark add "$*"
```

**Feed a dashboard**

```sh
tidemark insights --days 90 --json | jq '.findings[] | .text'
tidemark agenda --days 7 --json  | jq '.[].events[] | {title, start_at}'
```

## Run headless

`tidemark serve` runs sync, the companion server and desktop reminders without a window. A
systemd user unit ships with the package:

```sh
systemctl --user enable --now tidemark.service
journalctl --user -u tidemark -f
```

Run *either* the window *or* `tidemark serve` with sync switched on, not both: they would compete
for the same port. The window keeps working alongside the service. With sync switched off in the
window, the service does the networking and the window picks up changes within a few seconds.

## AI agents

```sh
tidemark skill install
```

This writes a skill to `~/.claude/skills/tidemark/SKILL.md`, so Claude Code (and other agents that
read skills) know how to log, schedule, search and plan with Tidemark on your behalf.
