#!/bin/bash
# Spell Areas (CYD_AREA_PREVIEW): snapshots of a caster aiming a spell by hand.
# Usage: aim_shots.sh <game> <member> <spell hex> <out dir> [moves]
#   moves: the fight pad's steps after Manual, '#' a snapshot (default: two
#   east, two south, then north-east and west sweeps)
# Env as run.sh's; FIGHTAT-style RUNAT / SAVE from the caller (Curse: SAVE=A
# RUNAT=8AC2). PNGs of game screens: scratch only.
set -e
game=$1; m=$2; sp=$3; out=$4
moves=${5:-">2>2#>4>4#>0>0>0>2#>6>6>6>6>6#"}
here=$(cd "$(dirname "$0")" && pwd)
W=/tmp/claude-0/ag7/run/$game-aim
mkdir -p "$out"
# (run.sh makes the game folder's copy on the first run; out/ must be there before the sim starts)
TAG=aim bash "$here/run.sh" "$game" /bin/true > /dev/null 2>&1 || true     # (a fresh copy, nothing run)
mkdir -p "$W/out"
find "$W/out" -name '*.ppm' -delete
TAG=aim KEEP=1 FORCESPELL=$m:$sp FIGHT=1 FIGHTOPS="@${m}CC@${m}#M#${moves}" \
  bash "$here/run.sh" "$game" "${SIM:-/tmp/claude-0/ag7/bin/sim}" sim > "$out/log_$sp.txt" 2>&1 || true
for f in "$W/out"/*fops*.ppm; do
  [ -e "$f" ] && convert "$f" -scale 200% "$out/${sp}_$(basename "${f%.ppm}").png"
done
ls "$out" | grep "^${sp}_" || echo "no snapshots (see $out/log_$sp.txt)"
