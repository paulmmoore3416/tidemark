# Troubleshooting

| Symptom | Fix |
|---|---|
| *Could not listen on port 47390* | Another process has the port, often `tidemark serve` while the window also has sync on. Stop one of them, or change **Settings › Server port**. |
| Peers never appear | Discovery needs UDP 47391 open and both devices on the same subnet. Add the peer by address instead (**Devices › Peers**). |
| *x is not in this mesh* | The mesh codes differ. Copy the code from one device and **Join** on the other. |
| Phone says *Offline* | Is the server on? Is the phone on the same Wi-Fi, or on Tailscale? From the phone's browser, try `http://<address>:47390/`: you should see the companion page. Check UFW ([sync guide](sync-devices.md#firewalls-ufw)). |
| Phone says *Token rejected* | The token was revoked. Scan the new code under **Devices › Phone**. |
| No QR codes | Install `qrencode` (it's a package dependency; on a source build, run `omarchy-pkg-add qrencode`). |
| No notifications | Is a notification daemon running? Omarchy uses mako. Check **Settings › Reminders**. Reminders need the window or `tidemark serve` to be running. |
| *Unlock or set up the vault to encrypt entries* | Encrypt is ticked but the vault is locked. Unlock it (`Ctrl+L` locks; click the sidebar vault line to unlock). |
| Forgot the vault passphrase | Encrypted bodies can't be recovered. Titles, events and tasks are unaffected. |
| Day One import finds nothing | Export **JSON** (not PDF or plain text). Zips need `unzip`. |
| An event repeats on the wrong days | Open it and check the custom rule. `BYDAY=MO,WE` uses two-letter day codes. |
| Times are off after travelling | Tidemark stores wall-clock times, so 09:00 stays 09:00 wherever you are. Imported `.ics` times are converted to the time zone you're in when you import. |
| The window looks unthemed | Outside Omarchy, Tidemark uses its built-in dark palette. Inside Omarchy, check that `~/.local/state/omarchy/current/theme/colors.toml` exists. |

## Getting logs

```sh
QT_FORCE_STDERR_LOGGING=1 tidemark open     # QML and app warnings to the terminal
journalctl --user -u tidemark -f            # the headless service
```

Please include the output when you
[open an issue](https://github.com/paulmmoore3416/tidemark/issues).
