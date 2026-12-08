#!/bin/bash
# Armour class and to-hit at the edges (Tom, 2026-12-08): the playsim's ACMAX on save A's first member of every game -
# no limits, every number at its most (stats 25, levels to the last), the strongest armour / shield / weapon / rings /
# cloaks of the game's own catalogue, each plus as far as the editor goes, Stacked AC Bonuses on - then the game's
# known fight with every to-hit roll by or against the member printed, and ac_check.py over it.
# Usage: ac_all.sh [sim built with -DCYD_TEST_HOOKS] [mode] [games...]
#   mode: max (default), min (every plus down, Str / Dex at their least), nostack (max, the cheat off)
#   build: tools/devkit/build.sh simh "-DCYD_TEST_HOOKS" tools/playsim/sim.cpp
# Output: /tmp/claude-0/acmax/<mode>_<game>.txt (game screens' text: scratch only)
bin=${1:-/tmp/claude-0/ag7/bin/simh}; mode=${2:-max}; shift 2
games=${*:-poolrad curse secret darkness gateway treasures champions knights queen}
here=$(cd "$(dirname "$0")" && pwd)
declare -A AT=([curse]="RUNAT=8AC2" [poolrad]="RUNAT=85F9" [secret]="RUNAT=848A" [darkness]="CHOICES=0 RUNAT=85BB"
  [gateway]="RUNAT=9209 WHO=1 ACITEMS=Plate_Mail,Shield,Long_Sword_+5,Ring_Of_Prot,Ring_Of_Prot,Cloak_Of_Prot,Cloak_of_Displacement,Bracers" [treasures]="RUNAT=9C1D" [champions]="AREA=2 BLOCK=34 RUNAT=8441"
  [knights]="AREA=1 BLOCK=36 RUNAT=815B" [queen]="RUNAT=8C11")
extra=""
[ "$mode" = min ] && extra="ACMIN=1"
[ "$mode" = nostack ] && extra="ACSTACK=0"
mkdir -p /tmp/claude-0/acmax
for g in $games; do
  G=/tmp/claude-0/games/$g
  folder=$(ls "$G" | grep -v '^_CYD$' | head -1)
  [ "$g" = poolrad ] && folder=POOLRAD
  out=/tmp/claude-0/acmax/${mode}_$g.txt
  env ${AT[$g]} $extra ${MONSWAP:+MONSWAP=$MONSWAP} ACMAX=1 ACROLLS=1 PREPARE=1 TAG=ac$mode SAVE=A FIGHT=1 \
    CACHE="/GOLDBOX/_CYD/$folder" timeout 1200 bash "$here/run.sh" "$g" "$bin" > "$out" 2>&1
  echo "== $g ($mode, rc $?): $(grep -m1 -o 'AC -\?[0-9]* (byte [0-9]*).*' "$out")"
  python3 "$here/ac_check.py" "$out"
done
