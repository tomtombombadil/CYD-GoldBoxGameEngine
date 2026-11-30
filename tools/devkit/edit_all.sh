#!/bin/bash
# The Character Editor (play_edit.inc) on every game: the playsim's EDITTEST on
# save A's first member - its fields with their bounds (game limits, then none),
# a few steps / sets, the item catalogue (all / magic), a magic item added and
# readied, then saved (SAVENOW) so the original can load it (DOSBox check).
# Usage: edit_all.sh [sim binary] [games...]   output: /tmp/claude-0/edit/<game>.txt
bin=${1:-/tmp/claude-0/ag7/bin/sim}; shift
games=${*:-poolrad curse secret darkness gateway treasures champions knights queen}
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p /tmp/claude-0/edit
for g in $games; do
  G=/tmp/claude-0/games/$g
  folder=$(ls "$G" | grep -v '^_CYD$' | head -1)
  [ "$g" = poolrad ] && folder=POOLRAD
  export PREPARE=1 TAG=edit SAVE=A EDITTEST=1 EDITNAME=${EDITNAME-EDITED} SAVENOW=${SAVENOW-B} CACHE=/GOLDBOX/_CYD/$folder
  timeout 600 bash "$here/run.sh" "$g" "$bin" > /tmp/claude-0/edit/$g.txt 2>&1
  echo "$g: $(grep -c 'EDIT' /tmp/claude-0/edit/$g.txt) lines, $(grep -o 'catalogue: .*' /tmp/claude-0/edit/$g.txt)"
done
