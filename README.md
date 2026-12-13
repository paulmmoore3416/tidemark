<p align="center"><img src="brand/wordmark.png" alt="Tidemark" width="560"></p>

<p align="center"><b>Your journal and your schedule, in one place you own.</b><br>
Native on Omarchy and Debian · Android companion · encrypted peer-to-peer sync · no account, no cloud.</p>

<p align="center"><img src="docs/img/today.png" alt="Tidemark's Today view" width="900"></p>

Tidemark is a local-first **journal, calendar, task list, habit tracker and auto-planner** that
treats your days as one thing. What you planned, what you did and how you felt sit side by side,
so the app can plan your week around real energy and tell you, from your own data, what makes a
good day.

## Highlights

- **Write**: Markdown journal with templates, prompts, mood and energy, tags, people (`@Name`),
  `[[wiki links]]` with backlinks, favorites, attachments, full-text search, *On this day*.
- **Schedule**: month and week calendar, recurring events (RRULE), reminders, meeting notes
  linked to events, iCal import and export.
- **Do**: tasks with deadlines, priorities, estimates, energy, projects, repeats, and a focus timer.
- **Capture anything in one line**: `Lunch with Sam tomorrow 1pm for 1h @Cafe #social remind 15m`.
- **Own it**: SQLite on your disk, Markdown/JSON/ICS/HTML export, Day One and Obsidian import.
- **Fits Omarchy**: follows the live theme, accent, rounding and language; keyboard first; Hyprland
  quick-capture key; Waybar module; desktop notifications.

### Four advanced features

| | |
|---|---|
| **Tide Planner** | Places your open tasks into the free time between events, before deadlines, with deep work in your peak-energy hours, split into sensible blocks. Flags work that won't fit. |
| **Insight Engine** | Finds how meetings, focus time, habits, writing and tags move your mood and energy, using correlation with strength and sample size. Runs on your device. |
| **Time Capsules** | Seal an entry until a future date. It stays hidden and out of search until the day it opens, and then it notifies you. |
| **Context Threads** | Every entry shows what links to it, what it links to, the people in it, the meeting it came from and the tasks you finished that day. |

### Four advanced capabilities

| | |
|---|---|
| **Encrypted P2P sync mesh** | Devices sync directly over LAN or Tailscale. AES-256-GCM, hybrid logical clocks, last-writer-wins per row, tombstones, multi-hop forwarding, automatic LAN discovery. No server. |
| **Zero-knowledge vault** | Per-entry AES-256-GCM with PBKDF2-SHA256 (600k rounds). Your passphrase is never stored or synced. Auto-lock, and encrypted text is never indexed. |
| **Agent and automation API** | A headless CLI with `--json` for everything, a companion HTTP API, `tidemark serve` for servers, and `tidemark skill install` for AI agents. |
| **Local AI copilot** | Reflection questions, weekly reviews, planning advice and *Ask your journal* through any OpenAI-compatible endpoint, such as Ollama on your own machine. Off by default. |

## Install

| Platform | |
|---|---|
| **Omarchy / Arch** | `git clone https://github.com/paulmmoore3416/tidemark && cd tidemark && bin/install` |
| **Debian / Ubuntu** | Download `tidemark_1.0.0-1_amd64.deb` from [Releases](https://github.com/paulmmoore3416/tidemark/releases), then `sudo apt install ./tidemark_1.0.0-1_amd64.deb` |
| **Android** | Download `tidemark-1.0.0.apk` from [Releases](https://github.com/paulmmoore3416/tidemark/releases) and open it on the phone |
| **Any browser** | Turn on the server under *Devices* and scan the browser QR code |

Then open **Tidemark** from the launcher (`Super + Space`), or run `tidemark`.

## Documentation

- [User guide](docs/user-guide.md): everything in the app, page by page
- How-to guides: [getting started](docs/how-to/getting-started.md) ·
  [sync your devices](docs/how-to/sync-devices.md) · [pair your phone](docs/how-to/pair-phone.md) ·
  [vault and encryption](docs/how-to/vault.md) · [plan your week](docs/how-to/plan-week.md) ·
  [move from another app](docs/how-to/migrate.md) · [Hyprland and Waybar](docs/how-to/hyprland-waybar.md) ·
  [local AI](docs/how-to/local-ai.md) · [automate with the CLI](docs/how-to/automate-cli.md) ·
  [back up and restore](docs/how-to/backup-restore.md) · [troubleshooting](docs/how-to/troubleshooting.md)
- Technical: [architecture](docs/technical/architecture.md) · [data model](docs/technical/data-model.md) ·
  [sync protocol](docs/technical/sync-protocol.md) · [security and threat model](docs/technical/security.md) ·
  [companion API](docs/technical/api.md) · [CLI reference](docs/technical/cli.md) ·
  [building and packaging](docs/technical/building.md) · [testing](docs/technical/testing.md)
- [Why Tidemark: features and comparison](docs/features.md) · [Brand](docs/brand.md)
- Website: **https://paulmmoore3416.github.io/tidemark/**

## Keyboard

| Keys | Action |
|---|---|
| `Space` / `Ctrl+K` | Quick add anything |
| `Ctrl+N` | New journal entry |
| `Ctrl+S` | Save the entry (it also autosaves) |
| `Ctrl+F` | Search the journal |
| `Ctrl+1` … `Ctrl+9` | Switch page |
| `Ctrl+T` | Today |
| `Ctrl+L` | Lock the vault |
| `Ctrl+Enter` | Save in dialogs |
| `?` | Shortcut overlay |
| `Q` / `Ctrl+Q` | Quit |
| `Super+Alt+J` | Quick capture from anywhere (with the [Hyprland snippet](extras/hyprland.conf)) |

## Build from source

```sh
bin/build                     # build/tidemark  (Qt 6, OpenSSL)
bin/test                      # 26 Qt Test cases, offscreen
bin/install                   # makepkg -fsi: installs into the Omarchy launcher
packaging/build-deb.sh        # .deb built inside a Debian container
cd android && ./gradlew assembleRelease   # the Android APK
```

## License

MIT. See [LICENSE](LICENSE).
