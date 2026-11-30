#!/bin/bash
# The Character Editor's no-limits values played on (Tom, 2026-11-30: "Change a character, save it, load it,
# see if it works in View and in 3D mode walking around, and in a battle"). Per game:
#   A: save A loaded, EVERY member's numbers set to their storage's most (EDITMAX=0, or EDITMAX=v; EDITMAXSKIP=
#      labels left alone), a spell learnt, a magic item added and readied, saved to B (the playsim's EDITTEST)
#   B: B loaded, a walk (MOVES)           C: B loaded, View of each member (snapshots kept as <game>_view<n>.ppm)
#   D: B loaded, the start script's fight (RUNAT FIGHT=1)
#   E: B booted by the fight fuzzer (FIGHTS random fights, its rule checks)
# Sanitizer builds: build.sh simsan / fzsan "-fsanitize=address,undefined -fno-omit-frame-pointer" (fzsan with
# -DCYD_TEST_HOOKS, tools/playsim/sweep.cpp). Usage: edit_limits.sh [sim binary] [games...]
# Logs: /tmp/claude-0/elim/<game>_{a,b,c,d,e}.txt
bin=${1:-/tmp/claude-0/ag7/bin/simsan}; shift
games=${*:-poolrad curse secret darkness gateway treasures champions knights queen}
here=$(cd "$(dirname "$0")" && pwd)
out=${OUT:-/tmp/claude-0/elim}; mkdir -p "$out"
fight_at() {   # the start's LOAD MONSTER the fight runs (others: FINDMON's first)
  case $1 in
    poolrad) echo 85F9 ;; curse) echo 8AC2 ;; darkness) echo 85BB ;; champions) echo 8441 ;;
    knights) echo 815B ;; queen) echo 8C11 ;; *) echo "" ;;
  esac
}
faults() { grep -c 'runtime error\|AddressSanitizer\|Segmentation' "$1"; }
for g in $games; do
  G=/tmp/claude-0/games/$g
  folder=$(ls "$G" | grep -v '^_CYD$' | head -1); [ "$g" = poolrad ] && folder=POOLRAD
  ( export TAG=lim PREPARE=1 SAVE=A EDITTEST=1 EDITALL=1 EDITMAX=${EDITMAX-0} EDITNAME=MAXED SAVENOW=B \
      CACHE=/GOLDBOX/_CYD/$folder ASAN_OPTIONS=detect_leaks=0
    timeout 900 bash "$here/run.sh" "$g" "$bin" ) > "$out/${g}_a.txt" 2>&1
  at=$(fight_at $g)
  if [ -z "$at" ]; then
    at=$( export TAG=lim KEEP=1 SAVE=B NOWH=1 FINDMON=1 CACHE=/GOLDBOX/_CYD/$folder ASAN_OPTIONS=detect_leaks=0
          timeout 600 bash "$here/run.sh" "$g" "$bin" 2>&1 | grep -m1 -oE 'LOAD MONSTER at [0-9A-F]{4}' | grep -oE '[0-9A-F]{4}$' )
  fi
  ( export TAG=lim KEEP=1 SAVE=B NOWH=1 CHOICES=0 CACHE=/GOLDBOX/_CYD/$folder ASAN_OPTIONS=detect_leaks=0
    timeout 900 bash "$here/run.sh" "$g" "$bin" ${MOVES-LLFFFRFFLFFRRFFFLFF} ) > "$out/${g}_b.txt" 2>&1
  : > "$out/${g}_c.txt"
  for v in 0 1 2 3 4 5; do
    ( export TAG=lim KEEP=1 SAVE=B NOWH=1 VIEW=$v CACHE=/GOLDBOX/_CYD/$folder ASAN_OPTIONS=detect_leaks=0
      mkdir -p /tmp/claude-0/ag7/run/$g-lim/out
      timeout 600 bash "$here/run.sh" "$g" "$bin" ) >> "$out/${g}_c.txt" 2>&1
    cp /tmp/claude-0/ag7/run/$g-lim/out/*view.ppm "$out/${g}_view$v.ppm" 2>/dev/null
  done
  ( export TAG=lim KEEP=1 SAVE=B NOWH=1 CHOICES=0 ${at:+RUNAT=$at FIGHT=1} CACHE=/GOLDBOX/_CYD/$folder ASAN_OPTIONS=detect_leaks=0
    timeout 900 bash "$here/run.sh" "$g" "$bin" ) > "$out/${g}_d.txt" 2>&1
  ( export TAG=lim KEEP=1 BOOTSLOT=B ASAN_OPTIONS=detect_leaks=0
    timeout 2400 bash "$here/run.sh" "$g" "${FUZZBIN:-/tmp/claude-0/ag7/bin/fzsan}" fightfuzz 7 ${FIGHTS:-8} ) > "$out/${g}_e.txt" 2>&1
  echo "$g: A $(faults "$out/${g}_a.txt") faults, $(grep -o 'saved now (B): [a-z]*' "$out/${g}_a.txt");" \
       "walk $(faults "$out/${g}_b.txt") faults, $(grep -oE 'now [0-9]+,[0-9]+' "$out/${g}_b.txt" | sort -u | wc -l) squares;" \
       "view $(faults "$out/${g}_c.txt") faults;" \
       "fight at ${at:-none} $(faults "$out/${g}_d.txt") faults: $(grep -m1 -oE 'fight over: result [0-9]+' "$out/${g}_d.txt");" \
       "fuzz $(faults "$out/${g}_e.txt") faults, $(grep -c '!! RULE' "$out/${g}_e.txt") rule breaks"
done
