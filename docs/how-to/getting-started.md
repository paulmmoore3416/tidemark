# Getting started

This takes about ten minutes, from installing Tidemark to a planned week.

## 1. Install

**Omarchy / Arch**

```sh
git clone https://github.com/paulmmoore3416/tidemark
cd tidemark
bin/install          # builds, runs the tests, installs the package
```

**Debian 13 / Ubuntu 25.04 or newer**

```sh
sudo apt install ./tidemark_1.0.0-1_amd64.deb
```

Open **Tidemark** from the launcher (`Super + Space` on Omarchy), or run `tidemark`.

## 2. Write your first entry

Press `Ctrl+N`. Write a few lines, set a mood (the faces) and add a tag or two. It saves by itself.

Try a link: type `[[Weekly review]]` in one entry, then create an entry titled *Weekly review*. Each
entry now shows the other under **Context threads**.

## 3. Add your schedule in plain language

Press `Space`, and add these one at a time:

```
Standup every weekday 9:30 for 15m
Dentist thursday 3pm for 45m @Main St Clinic remind 1h
task: draft proposal by friday !high ~3h ^deep +work
task: renew car registration by next week ~20m
```

## 4. Let Tide Planner place the work

Open **Planner** (`Ctrl+5`). The preview shows where each task would go. Press **Apply plan**: the
blocks appear on **Today**, in the **Calendar** week view, and as notifications when each one starts.

## 5. Optional: lock it down

Open **Settings › Vault**, set a passphrase, and new entries are encrypted from then on. See
[vault](vault.md).

## 6. Optional: bring your phone

Open **Devices**, turn on the server, and scan the code with the Android app. See
[pair your phone](pair-phone.md).

## 7. Optional: a capture key

Add the [Hyprland snippet](hyprland-waybar.md). `Super+Alt+J` then opens a one-line capture window
from anywhere.
