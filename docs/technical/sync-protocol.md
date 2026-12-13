# Sync protocol

## Goals

No server and no account. Works on a LAN, over Tailscale, and through a third device. Tolerates
any device being offline for any length of time. Converges to the same state everywhere.

## Clock and merge rule

Each write stamps its row with a **hybrid logical clock**: wall-clock milliseconds, a counter
for writes in the same millisecond, and the device id. When a device sees a remote stamp it moves
its own clock forward past it, so a later edit always gets a larger stamp even if clocks disagree
by a little.

A row is merged when `incoming.hlc > local.hlc`, compared as strings. This is **last writer wins,
per row**. Ties are impossible because the device id is part of the stamp. Merging is
commutative, associative and idempotent, so the order of exchanges doesn't matter and repeating
one is harmless.

## Cursors

Each device keeps a monotonic `seq` and assigns the next value to every row that changes locally,
**including rows changed by a merge**. For each peer it stores:

| | |
|---|---|
| `sent` | The highest local `seq` the peer has acknowledged |
| `recv` | The highest remote `seq` this device has applied from the peer |

Because merged rows get a new local `seq`, a change that A received from C is forwarded to B on the
next A↔B exchange. That is multi-hop propagation without a global log.

As an optimization, rows whose stamp ends in the peer's own device id aren't sent back to it: the
peer wrote that version, so it already has it or something newer.

## One exchange

```
A ──POST /sync/exchange─────────────────────────────────────────────▶ B
     envelope(A, { device:A, name, port, recv:A.recv[B],
                   changes: rows with seq > A.sent[B] (≤1000), upto })
                                               B applies changes (LWW)
                                               B.recv[A] = upto, B.sent[A] = recv
A ◀─────────────────────────────────────────────────── envelope(B, …)
     { device:B, name, changes: rows with seq > recv (≤1000), upto, ack, more }
A applies changes; A.recv[B] = upto; A.sent[B] = ack
if either side hit the batch limit: repeat (up to 50 rounds)
```

The first contact with an address added by hand sends no changes; it only learns the peer's device
id. The next round sends everything.

## Envelope

```json
{ "v": 1, "d": "<sender device id>", "c": "<base64(nonce12 ‖ AES-256-GCM ciphertext ‖ tag16)>" }
```

| | |
|---|---|
| Key | `PBKDF2-SHA256(normalized mesh code, salt "tidemark-mesh-v1", 200 000 rounds)` |
| Associated data | The sender's device id, so an envelope can't be replayed as coming from another device |
| Normalized code | Upper-case, without dashes, spaces or the `TM` prefix |
| Mesh code | 160 random bits, base32 without ambiguous characters, shown as `TM-XXXX-…` |

A request that doesn't decrypt is answered `403 Wrong mesh`. The inner `device` must match the
envelope's `d`.

## Discovery

Every 30 s each device broadcasts to UDP port 47391:

```json
{ "app": "tidemark", "mesh": "<first 16 hex of SHA-256(mesh key)>", "device": "…", "name": "…", "port": 47390 }
```

The mesh field reveals neither the code nor the key: it's a hash of the derived key. A device that
hears its own mesh id from a new device records it as a peer and syncs straight away.

## Limits and future work

- LWW is per row, not per field or character. Two offline edits to the *same entry* keep the
  later one. A CRDT for entry bodies is on the roadmap.
- Clocks would have to be wrong by more than the time between two edits to misorder them.
- Peers are identified by the mesh secret, not by per-device keys. Removing a device from a mesh
  means creating a new mesh code on the remaining devices.
