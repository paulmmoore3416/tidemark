# Pair your phone

## Android app

1. Download `tidemark-1.0.0.apk` from the
   [releases page](https://github.com/paulmmoore3416/tidemark/releases) on the phone and open it.
   Android asks you to allow installs from your browser the first time.
2. On the desktop, open **Devices** and switch on the server.
3. Under **Phone**, choose the **Address for the phone**:
   - the `100.x` Tailscale address works from anywhere your phone has Tailscale;
   - a `192.168.x` address works on the same Wi-Fi only.
4. In the app, tap **Scan pairing code** and scan the **Android app** QR code. You can also scan it
   with the phone's camera, which opens the app through the `tidemark://` link.

The header shows **Linked to <your computer>**. That's it.

### What the app does offline

- It opens with the last data it saw.
- Anything you add (entries, tasks, ticks) goes into an outbox, and syncs when the desktop is
  reachable. *More* shows how many changes are waiting.
- Reminders for the next 72 hours are scheduled on the phone, so they fire without a connection.

### Share into Tidemark

In any app, use **Share → Tidemark**. The text lands in quick add, ready to edit and save.

## Any browser (iPhone, tablet, another laptop)

Scan the **Any browser** QR code, or type the URL shown under it. Add it to your home screen for an
app-like window. A browser can't show native notifications, so use the Android app for reminders.

## Revoking access

A lost phone? On the desktop, click **Revoke phone access (new token)**. Every paired phone and
browser is disconnected until it scans a new code.

## Security notes

- The token in the QR code is a password: anyone with it can read and write your data while the
  server is on.
- Over Tailscale, traffic is end-to-end encrypted by WireGuard. On a plain LAN, the companion API
  uses HTTP, so only pair on networks you trust. Desktop-to-desktop sync is always encrypted by
  Tidemark itself.
