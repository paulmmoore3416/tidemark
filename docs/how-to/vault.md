# The vault: encryption for your journal

The vault encrypts journal **bodies** with AES-256-GCM. The key comes from your passphrase through
PBKDF2-SHA256 with 600,000 rounds. The passphrase itself is never written to disk or sent anywhere.

## Set up

**Settings › Vault**: enter a passphrase of 8 characters or more, twice, and click **Set up vault**.
*Encrypt new entries* is switched on. Optionally, click **Encrypt all existing entries**.

Choose a long passphrase you won't forget. **There is no recovery.** If you lose the passphrase,
the encrypted entries are gone; that is the point.

## Everyday use

- Locked entries show 🔒 and their titles only. Click the vault line in the sidebar, or **Unlock**
  in the entry, to enter the passphrase.
- `Ctrl+L` locks immediately. The vault also locks after 15 idle minutes; change this in Settings.
- Untick **Encrypt** on an entry to keep that one in plain text, for example so its body is
  searchable.

## Across devices

Encrypted text syncs **as ciphertext**. On another computer, unlock with the **same passphrase** to
read it. If you set up the vault on a second computer, Tidemark checks that the passphrase opens
the entries that are already synced, and refuses a different one.

## What is and isn't encrypted

| Encrypted | Not encrypted |
|---|---|
| Entry body | Entry title, date, tags, mood, energy, location |
| | Events, tasks and habits |

Titles stay readable so the list, search and links work while the vault is locked. Keep anything
sensitive in the body. The full-text index never contains encrypted text.

## Changing the passphrase

Enter the current and new passphrases under **Settings › Vault › Change**. Every encrypted entry is
re-encrypted, and the new ciphertext syncs to your other devices. Unlock those with the new
passphrase afterwards.

## Command line

The CLI can't prompt for a passphrase. For scripts that must read encrypted entries, set
`TIDEMARK_PASSPHRASE` in the environment. Be careful: environment variables can be seen by other
processes run by your user.
