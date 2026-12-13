# Security and threat model

## What Tidemark protects

| Asset | Protection |
|---|---|
| Journal bodies at rest | AES-256-GCM per entry with a random 96-bit nonce. The key is PBKDF2-SHA256 (600 000 rounds, 128-bit random salt per device) of your passphrase. Each sealed value carries its salt, so any device with the passphrase can open it. |
| The passphrase | Never written to disk or synced. The vault stores only a verifier: a sealed known string. Derived keys stay in memory and are zeroed on lock. |
| Sync traffic between devices | AES-256-GCM envelopes under a key derived from the 160-bit mesh code; the device id is bound as associated data. |
| The search index | Encrypted and sealed bodies are never indexed. |
| Companion access | A 192-bit random bearer token, compared in constant time. After 20 failures an address is refused. A new token can be issued at any time. |
| AI requests | Off by default. Locked and sealed entries are never sent. A non-local endpoint shows a warning. |

## What it doesn't protect

- **Metadata in the clear**: entry titles, dates, tags, mood, location, and all events, tasks and
  habits are stored unencrypted, so that lists, the calendar and the planner work while the vault
  is locked. Put sensitive text in entry bodies.
- **The companion API on a plain LAN** uses HTTP. Anyone who can watch that network and capture
  the token can use it. Use Tailscale, where traffic is WireGuard-encrypted, or trusted networks
  only.
- **A compromised user account** (malware running as you) can read the database, and can read
  decrypted text while the vault is unlocked.
- **Time capsules** are a commitment device. With the vault unlocked when you seal one, the body is
  also encrypted, but anyone who can edit the database and knows your passphrase could open it
  early. They are not a cryptographic time-lock.
- **Settings are stored in plain text**, including the mesh code and companion token. Protect your
  home directory with disk encryption, which Omarchy sets up by default.

## Choices and why

| Choice | Reason |
|---|---|
| AES-256-GCM | Authenticated encryption: tampering is detected rather than producing garbage. |
| PBKDF2-SHA256 at 600 000 rounds | OWASP's 2023 recommendation for PBKDF2, available in every OpenSSL. (Argon2id is on the roadmap.) |
| OpenSSL `libcrypto` | No hand-rolled primitives. `RAND_bytes` for all randomness; Tidemark exits if the system RNG fails. |
| Per-row LWW with HLC | No server to trust or compromise. Any device can rebuild from any other. |
| No telemetry | Nothing to leak. |

## Network surface

| Port | | Default |
|---|---|---|
| TCP 47390 | HTTP: `/sync/exchange` (encrypted envelopes), `/api/*` (bearer token), static UI | Off until you switch on sync. Binds to all interfaces, or `127.0.0.1` with the setting `sync.bind=local`. |
| UDP 47391 | Discovery broadcasts (mesh hash, device id, name, port) | Only while sync is on and a mesh exists |

Firewall them to your LAN or tailnet. See [sync your devices](../how-to/sync-devices.md#firewalls-ufw).

## Reporting a vulnerability

Please open a private security advisory on the GitHub repository.
