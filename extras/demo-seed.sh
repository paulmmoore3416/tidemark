#!/bin/sh
# Fills a Tidemark database with made-up demo data, for screenshots and trying
# the app out. Point TIDEMARK_HOME at an empty directory first:
#   TIDEMARK_HOME=/tmp/tidemark-demo extras/demo-seed.sh
set -eu
T="${TIDEMARK:-tidemark}"
[ -n "${TIDEMARK_HOME:-}" ] || { echo "Set TIDEMARK_HOME to a scratch directory first." >&2; exit 1; }

i=24
while [ "$i" -ge 1 ]; do
  d=$(date -d "-$i day" +%F)
  meetings=$(( (i * 7) % 5 ))
  mood=$(( 5 - meetings )); [ "$mood" -lt 1 ] && mood=1
  energy=$(( (i % 3) + 2 ))
  tags="daily"
  [ $((i % 3)) -eq 0 ] && tags="daily,run" && mood=$(( mood < 5 ? mood + 1 : 5 ))
  "$T" write --date "${d}T21:30" --mood "$mood" --energy "$energy" --tags "$tags" --title "Evening notes" \
    "Day $i of the experiment. Spent about $meetings hours in meetings. Talked with @Rowan about the [[Harbor redesign]]." >/dev/null
  h=0
  while [ "$h" -lt "$meetings" ]; do
    "$T" add "Sync meeting $d at $((10 + h * 2)):00 for 1h" >/dev/null
    h=$((h + 1))
  done
  i=$((i - 1))
done

"$T" write --title "Harbor redesign" --tags work,design --mood 4 \
  "Kickoff for the harbor redesign with @Rowan and @Mei. Goals: calmer navigation, faster capture." >/dev/null
"$T" add "Design review tomorrow 2-3:30pm @Studio B #work" >/dev/null
"$T" add "Standup every weekday 9:30 for 15m" >/dev/null
"$T" add "Gym every mon and thu 7am for 1h" >/dev/null
"$T" add "Dinner with Ana friday 7pm @Lucia's remind 1h" >/dev/null
"$T" add "task: draft quarterly report by friday !high ~2h ^deep +work" >/dev/null
"$T" add "task: renew passport by next week ~45m +home" >/dev/null
"$T" add "task: reply to Mei's design notes today ~30m ^light +work" >/dev/null
"$T" add "task: water the plants every 3 days" >/dev/null
"$T" add "task: book flights for March !med ~1h" >/dev/null
echo "Demo data ready in $TIDEMARK_HOME"
