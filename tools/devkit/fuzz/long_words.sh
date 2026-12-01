#!/bin/bash
# C1's check (the code review, 2026-12-01): a copy of Curse's GAME.OVR with its fight menu's words made 70 letters
# each (the file's size unchanged), a fight opened by hand in a sanitizer playsim - it must not overflow.
#   long_words.sh <sanitizer playsim>      (LDEXTRA="-fsanitize=address,undefined" build.sh simsan "-fsanitize=..." sim.cpp)
D=$(cd "$(dirname "$0")/.." && pwd)
TAG=lw bash "$D/run.sh" curse /bin/true x > /dev/null 2>&1
W=/tmp/claude-0/ag7/run/curse-lw; F=$(ls -d "$W"/*/ | grep -v _CYD | head -1)
python3 - "$F/GAME.OVR" <<'PY'
import sys
p = sys.argv[1]; d = bytearray(open(p, 'rb').read())
at = d.find(b'\x05Move \x09View Aim ')
assert at > 0, 'the fight words not found'
for i in range(at, at + 180): d[i] = 70
open(p, 'wb').write(d)
PY
cd "$W" && GAME=2 SAVE=A RUNAT=8AC2 FIGHT=1 FIGHTOPS="v" ASAN_OPTIONS=detect_leaks=0 timeout 200 "$1" "$F" > "$W/lw.log" 2>&1
if grep -q "AddressSanitizer\|buffer overflow detected\|stack smashing" "$W/lw.log"; then
  echo "FAIL: $(grep -m1 'AddressSanitizer\|buffer overflow detected\|stack smashing' "$W/lw.log")"; exit 1
fi
grep -q "a fight: " "$W/lw.log" || { echo "FAIL: no fight opened"; exit 1; }
echo "OK: the long words' fight ran ($(grep -c 'error:' "$W/lw.log") error lines)"
