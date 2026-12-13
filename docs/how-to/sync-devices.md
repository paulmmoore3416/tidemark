# Sync your devices

Tidemark devices sync **directly with each other**. There is no server, no account and no cloud.
Every message is encrypted with a key derived from your mesh code.

## On the first computer

1. Open **Devices** (`Ctrl+8`).
2. Switch on **Sync and companion server**.
3. Under **Sync mesh**, click **Create a new mesh**, then **Show**, and copy the `TM-…` code.

## On each other computer

1. Open **Devices** and switch the server on.
2. Paste the code under **Sync mesh** and click **Join**.

Devices on the same network find each other within about 30 seconds (UDP broadcast on port 47391)
and sync. After that they sync every 5 minutes, and whenever you press **Sync now**.

## Devices on different networks (Tailscale)

LAN discovery doesn't cross networks. Add the peer by its Tailscale address instead:

1. On machine A, note its `100.x.y.z` address. Tidemark lists Tailscale addresses first under
   **This device**.
2. On machine B, under **Peers**, enter that address and port `47390`, then click **Add**.

Syncing either way is enough: A and B both learn about each other.

## Firewalls (UFW)

Allow the sync port from your LAN and tailnet only, never from the whole internet:

```sh
sudo ufw allow from 192.168.0.0/16 to any port 47390 proto tcp
sudo ufw allow from 192.168.0.0/16 to any port 47391 proto udp
sudo ufw allow in on tailscale0 to any port 47390 proto tcp
```

Change `192.168.0.0/16` to match your LAN.

## Headless machines

A home server can be part of the mesh without a desktop, which gives your phone something that's
always on:

```sh
tidemark mesh join TM-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX
systemctl --user enable --now tidemark.service     # runs `tidemark serve`
loginctl enable-linger "$USER"                     # keep it running after logout
```

## What happens on a conflict

Every row carries a hybrid-logical-clock stamp. If the same entry, event or task is changed on two
devices before they sync, the **later edit wins, per row**: an edit to entry A never overwrites
entry B. Deletions sync too. To keep a copy of conflicting text, duplicate the entry before editing
it offline.

## Checking that it works

- **Peers** shows *last sync* for each device; ⚠ marks an error, with the reason.
- `tidemark sync --host 100.x.y.z` syncs once from a terminal and prints how many changes went each
  way.
- If a peer reports *not in this mesh*, the codes differ. Join again with the right one.
