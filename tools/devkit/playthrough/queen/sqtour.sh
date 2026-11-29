#!/bin/bash
# sqtour.sh <save file> <x,y ...>: from a Queen save (put in slot J of a copy of the qcard folder), walk to each
# square (MAPPATH), its events played (Quick fights, AUTOHEAL); the texts per square to crypt/<x>_<y>.txt
SV=$1; shift
W=/tmp/claude-0/champ/crypt/work$$; rm -rf "$W"; mkdir -p "$W"; cp -r /tmp/claude-0/champ/qcard/"The Dark Queen of Krynn" "$W/"; cp -r /tmp/claude-0/champ/qcard/_CYD "$W/" 2>/dev/null
cp "$SV" "$W/The Dark Queen of Krynn/SAVE/SAVGAMJ.QSV"
cd "$W"
for t in "$@"; do
  P=$(GAME=7 SAVE=J MAPPATH=$t timeout 300 /tmp/claude-0/ag7/bin/sim "$W/The Dark Queen of Krynn" "?" 2>&1 | grep MAPPATH | sed 's/.*: //')
  [ -z "$P" ] && { echo "$t: no way" > /tmp/claude-0/champ/crypt/${t/,/_}.txt; continue; }
  AUTOHEAL=1 GAME=7 SAVE=J AUTOTOK=80 AUTOFIGHT=1 timeout 900 /tmp/claude-0/ag7/bin/sim "$W/The Dark Queen of Krynn" "$P?" > run.log 2>&1
  { echo "$t: $P"; grep -E "TEXT|MENU prompt|WHO|a fight|won|lost|RULE|JOURNAL|^   now" run.log | cut -c1-200 | tail -12; } > /tmp/claude-0/champ/crypt/${t/,/_}.txt
done
