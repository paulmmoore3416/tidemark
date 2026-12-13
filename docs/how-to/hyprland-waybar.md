# Hyprland and Waybar

## Quick capture from anywhere

Add this to `~/.config/hypr/bindings.conf`. A copy ships in `/usr/share/tidemark/hyprland.conf`.

```ini
bindd = SUPER ALT, J, Tidemark capture, exec, tidemark capture
bindd = SUPER SHIFT, J, Tidemark, exec, omarchy-launch-or-focus tidemark "tidemark open"

windowrule = float, class:^(tidemark-capture)$
windowrule = center, class:^(tidemark-capture)$
windowrule = size 680 220, class:^(tidemark-capture)$
windowrule = pin, class:^(tidemark-capture)$
```

`Super+Alt+J` opens a small floating window. Type one line, using the same syntax as quick add,
and press Enter: it saves and closes. Esc cancels.

The capture window has its own Wayland app id, `tidemark-capture`, so these rules affect only it.

## Waybar

Add `"custom/tidemark"` to a modules list in `~/.config/waybar/config.jsonc`, then this block (also
in `/usr/share/tidemark/waybar-module.jsonc`):

```jsonc
"custom/tidemark": {
  "exec": "tidemark waybar",
  "return-type": "json",
  "interval": 60,
  "on-click": "omarchy-launch-or-focus tidemark 'tidemark open'",
  "on-click-right": "tidemark capture"
}
```

The module shows your next event and the number of tasks due today, with the day's schedule in the
tooltip. Its CSS class is `due` when tasks are due, so you can style it:

```css
#custom-tidemark.due { color: @accent; }
```

## Theme and language

Nothing to configure. Tidemark follows the Omarchy theme, accent, rounding and language live.
