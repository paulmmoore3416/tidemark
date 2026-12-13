# Why Tidemark

People who keep a journal and run a calendar usually use separate apps: one for journaling (Day
One, Journey, Diarium, Obsidian), one for the calendar (Google, Apple, Fantastical), one for tasks
(Todoist, TickTick, Things), and maybe one for auto-scheduling (Motion, Reclaim, Sunsama). Their
reviews and forums show the same complaints again and again. Tidemark is built around them.

## What users ask for, and what Tidemark does

| Common complaint | Tidemark |
|---|---|
| "No real Linux app; the web version is all we get." | A native Qt 6 app for Omarchy (Arch) and Debian/Ubuntu. Follows the desktop theme, keyboard first, with Wayland quick capture. |
| "Subscription just to sync my own journal." | Sync is free and peer to peer: no account, no server, no subscription. |
| "I don't trust the cloud with my diary." / "End-to-end encryption only on the paid plan." | Zero-knowledge per-entry encryption for everyone; the passphrase never leaves your head. Sync traffic is encrypted, and nothing goes to a vendor. |
| "Export is a PDF, or lossy, or paywalled." | JSON (lossless), Markdown with front matter, ICS and HTML, from the app or the CLI. |
| "Journal and calendar don't know about each other." | Meeting notes linked to events, Today's flow mixes events, tasks and planned work, and context threads show what happened around an entry. |
| "Auto-schedulers are $20–$34 a month and cloud only." | Tide Planner runs on your machine, deterministic and explainable. |
| "Mood tracking is just a chart; it never tells me anything." | The Insight Engine reports correlations with strength and sample size, plus tag and weekday effects. |
| "AI features send my journal to a big provider." | The AI copilot is off by default and points at a local model (Ollama, llama.cpp). |
| "Natural-language input is half-baked." | One-line quick add with recurrence, ranges, durations, deadlines, priority, energy, estimates, tags, projects, places and reminders. |
| "No API, no scripting." | A full CLI with `--json`, an HTTP API, a Waybar module and an agent skill. |
| "Can't import my years of Day One." | Day One JSON/zip, Markdown folders (Obsidian, Joplin, Logseq) and ICS import. |
| "Phone app is required for capture." | An Android app (offline queue, local reminders, share target), plus a browser companion for any device. |

## Feature matrix

✓ built in · ◐ partial or paid tier · — not available. Competitor columns summarize publicly listed
features at the end of 2026 and can change. Check each vendor for current details.

| | Tidemark | Day One | Journey | Obsidian (+plugins) | Notion | Todoist | Motion | Google Calendar |
|---|---|---|---|---|---|---|---|---|
| Native Linux app | ✓ | — | ◐ web/PWA | ✓ | ◐ web | ◐ | — | ◐ web |
| Journal with mood and energy | ✓ | ◐ | ✓ | ◐ | ◐ | — | — | — |
| Calendar with recurrence | ✓ | — | — | ◐ | ◐ | ◐ | ✓ | ✓ |
| Tasks with deadlines and estimates | ✓ | — | — | ◐ | ✓ | ✓ | ✓ | ◐ |
| Habit tracking | ✓ | — | ◐ | ◐ | ◐ | — | — | — |
| Auto-scheduling around energy | ✓ | — | — | — | — | — | ◐ | — |
| Data-driven insights | ✓ | ◐ | ◐ | — | — | ◐ | — | — |
| Time capsules | ✓ | — | — | — | — | — | — | — |
| Backlinks and people | ✓ | — | — | ✓ | ◐ | — | — | — |
| Natural-language quick add | ✓ | — | — | — | ◐ | ✓ | ◐ | ◐ |
| E2E encryption, free | ✓ | ◐ | ◐ | ◐ | — | — | — | — |
| Sync without a vendor cloud | ✓ | — | ◐ | ◐ | — | — | — | — |
| Local AI | ✓ | — | — | ◐ | — | — | — | — |
| CLI and API | ✓ | ◐ | — | ◐ | ✓ | ✓ | ✓ | ✓ |
| Open export formats | ✓ | ✓ | ✓ | ✓ | ◐ | ◐ | ◐ | ✓ |
| Price | Free, MIT | Subscription | Subscription | Free + paid sync | Subscription | Subscription | Subscription | Free |

## The four advanced features

### 1. Tide Planner

An auto-scheduler that respects how people actually work.

- Subtracts events plus buffers from your working hours.
- Orders by urgency: priority plus deadline proximity, with overdue work first.
- Puts deep work in your peak-energy window and keeps light work out of it.
- Splits long tasks into blocks (90 minutes at most, 25 minutes at least).
- Flags work as *at risk* or *won't fit*, instead of silently overbooking.
- Deterministic: the same inputs always produce the same plan, so it's predictable and testable.

### 2. Insight Engine

Builds a daily table from everything Tidemark knows:

- meeting minutes and tasks completed
- focus minutes and habits kept
- words written, mood and energy

It runs Pearson correlations, shows only meaningful effects (|r| ≥ 0.3, n ≥ 7), and explains each
one in a sentence with its strength and sample size. Tag effects and weekday patterns are
included. All of it runs on your device.

### 3. Time Capsules

Seal an entry until a date. Until then it is hidden from the list, search, export, the phone and
the AI, and encrypted if your vault is set up. On the day it opens, you get a notification, and it
appears on Today under *From your past*.

### 4. Context Threads

Journaling becomes a knowledge graph of your life:

- `[[links]]` between entries, with backlinks
- `@people` mentions, with search by person
- meeting notes bound to calendar events
- what you finished the day you wrote an entry

## The four advanced capabilities

### 1. Encrypted peer-to-peer sync mesh

Every device is equal: hybrid logical clocks, per-row last-writer-wins, tombstones, cursor-based
deltas and multi-hop forwarding. AES-256-GCM envelopes bound to the sender, discovery over LAN,
and Tailscale-friendly. It works offline indefinitely and converges when devices meet. Details:
[sync protocol](technical/sync-protocol.md).

### 2. Zero-knowledge vault

PBKDF2-SHA256 with 600k rounds, AES-256-GCM per entry, verifier-only storage, idle auto-lock, an
index that never contains encrypted text, ciphertext-only sync, and passphrase rotation with
re-encryption. Details: [security](technical/security.md).

### 3. Agent and automation surface

- every feature as a headless command, with `--json`
- an HTTP API for phones and scripts
- `tidemark serve` as a systemd user service
- a Waybar module
- `tidemark skill install`, which teaches AI coding agents to use your journal and calendar on
  your behalf

### 4. Local AI copilot

Works with any OpenAI-compatible endpoint:

- reflection questions on an entry
- an AI weekly review
- planning advice
- *Ask your journal*, which retrieves entries with full-text search and answers with dates

It is off by default, never sends locked or sealed text, and warns about endpoints that aren't
local.
