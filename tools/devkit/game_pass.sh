#!/bin/bash
# One game's whole check pass (a game's TODO wrap-up): one sweep binary with the
# common suites and the game's own behave part (ASan / UBSan), then behave
# <part> / rules4 / matrix / levels / economy / features, fightfuzz, campfuzz,
# navcheck, saveload and monkey - each on a fresh copy (run.sh), logs in
# $LOGS (default /tmp/claude-0/ag7/logs/pass_<game>), a summary line a run.
# Usage: game_pass.sh <short> [part]   (part: the game's behave part - gateway, secret ...)
#        NOBUILD=1 reuses the binary; SEEDS="1 2 3" the fuzz seeds; FIGHTS=n a seed's fights
D=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$D/../.." && pwd)
g=$1; part=${2:-$1}
L=${LOGS:-/tmp/claude-0/ag7/logs/pass_$g}; mkdir -p "$L"
B=/tmp/claude-0/ag7/bin/pass_$g
PG=$(echo "$part" | tr a-z A-Z)
[ "$PG" = POOL ] && PG="POOL -DBEHAVE_SPELLS"
FL="-fsanitize=address,undefined -DCYD_TEST_HOOKS -DBEHAVE_MATRIX -DBEHAVE_ROUND4 -DBEHAVE_LEVELS -DBEHAVE_ECONOMY -DBEHAVE_FEATURES -DBEHAVE_$PG"
if [ -z "$NOBUILD" ]; then
  bash "$D/build.sh" "pass_$g" "$FL" tools/playsim/sweep.cpp > "$L/build.log" 2>&1 || { echo "build failed: $L/build.log"; exit 1; }
fi
one() {     # one <tag> <args...>
  local t=$1; shift
  TAG=ps$t timeout ${TMO:-2400} bash "$D/run.sh" "$g" "$B" "$@" > "$L/$t.log" 2>&1
  printf '%-10s exit %3s  rules %s  asan %s  %s\n' "$t" "$?" "$(grep -c '!! RULE\|!! [A-Z][0-9]' "$L/$t.log")" \
    "$(grep -c 'ERROR: AddressSanitizer\|runtime error' "$L/$t.log")" \
    "$(grep -h '^== behaviour\|^== .* problems' "$L/$t.log" | tr '\n' ' ' | cut -c1-110)"
}
for s in "behave $part" "behave rules4" "behave matrix" "behave levels" "behave economy" "behave features"; do
  ( one "$(echo "$s" | tr ' ' _)" $s ) &
  while [ "$(jobs -r | wc -l)" -ge 2 ]; do wait -n; done
done
for s in ${SEEDS:-1 2 3}; do
  ( one fz$s fightfuzz $s ${FIGHTS:-20} ) &
  while [ "$(jobs -r | wc -l)" -ge 2 ]; do wait -n; done
done
( one campfuzz campfuzz 5 400 ) &
( one navcheck navcheck 7 400 ) &
wait
( one saveload saveload ) &
( one monkey monkey 11 600 ) &
wait
