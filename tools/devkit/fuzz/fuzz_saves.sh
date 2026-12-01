#!/bin/bash
# Damaged saves through the game itself (code review, 2026-12-01): a fresh copy of a game's folder, a few bytes of
# its saved game and character files changed, then sweep's monkey plays it under ASan / UBSan. A sanitizer report is
# a bug - the engine must cope with a save a player (or a save editor, or a worn card) has changed.
#   fuzz_saves.sh <short> <sanitizer sweep binary> <runs> [monkey steps] [first seed]
#   MODE=fightfuzz: sweep's random fights with the damaged party / files (the 4th argument: fights) - default monkey
#   WHAT=files: the game's own files instead (a worn card, a patched program of the same size) - a few bytes of
#   its program / overlay and of three of its DAX / TLB / GLB files; sizes kept
# The binary: LDEXTRA="-fsanitize=address,undefined" tools/devkit/build.sh swsan
#             "-fsanitize=address,undefined -fno-omit-frame-pointer" tools/playsim/sweep.cpp
# Reports land in /tmp/claude-0/fuzz/saves_<short>_<seed>.log (scratch: they quote the game).
s=$1; bin=$2; runs=${3:-20}; steps=${4:-120}; first=${5:-1}
D=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p /tmp/claude-0/fuzz
bad=0
for ((i = first; i < first + runs; i++)); do
  TAG=${FZTAG:-fz} bash "$D/run.sh" $s /bin/true x > /dev/null 2>&1            # (a fresh copy of the folder)
  W=/tmp/claude-0/ag7/run/$s-${FZTAG:-fz}
  python3 - "$W" $i "${WHAT:-saves}" <<'PY'
import os, random, sys
root, seed, what = sys.argv[1], int(sys.argv[2]), sys.argv[3]
rnd = random.Random(seed)
if what == 'files':
    prog, data = [], []
    for d, _, fs in os.walk(root):
        if '_CYD' in d: continue
        for f in fs:
            u = f.upper()
            if u in ('START.EXE', 'GAME.EXE', 'GAME.OVR', 'DQK.EXE'): prog.append(os.path.join(d, f))
            elif u.endswith(('.DAX', '.TLB', '.GLB')): data.append(os.path.join(d, f))
    prog.sort(); data.sort()
    for p in prog + rnd.sample(data, min(3, len(data))):
        b = bytearray(open(p, 'rb').read())
        if len(b) < 64: continue
        for _ in range(rnd.randint(1, 4)):
            at = rnd.randrange(len(b))
            b[at] = rnd.choice([0, 0xFF, 0x7F, rnd.randrange(256), b[at] ^ (1 << rnd.randrange(8))])
        open(p, 'wb').write(b)
    sys.exit(0)
saves = []
for d, _, fs in os.walk(root):
    if '_CYD' in d: continue
    for f in fs:
        u = f.upper()
        if u.startswith(('SAVGAM', 'CHRDAT')) or u.endswith(('.GUY', '.SWG', '.FX', '.CHA', '.QSV', '.PTY', '.THG', '.EFX', '.SFX', '.STF', '.WHO', '.ITM', '.SPC')):
            saves.append(os.path.join(d, f))
saves.sort()
for p in saves:
    b = bytearray(open(p, 'rb').read())
    if not b: continue
    for _ in range(rnd.randint(0, 6)):
        at = rnd.randrange(len(b))
        b[at] = rnd.choice([0, 0xFF, 0x80, rnd.randrange(256), b[at] ^ (1 << rnd.randrange(8))])
    if rnd.random() < 0.08: b = b[:rnd.randrange(len(b))]          # cut short
    open(p, 'wb').write(b)
PY
  log=/tmp/claude-0/fuzz/${WHAT:-saves}_${MODE:-monkey}_${s}_$i.log
  KEEP=1 TAG=${FZTAG:-fz} ASAN_OPTIONS=detect_leaks=0 timeout 300 bash "$D/run.sh" $s "$bin" ${MODE:-monkey} $i $steps > "$log" 2>&1
  rc=$?
  if grep -q "ERROR: AddressSanitizer\|runtime error:\|buffer overflow detected\|stack smashing" "$log"; then
    bad=$((bad + 1)); echo "seed $i: SANITIZER REPORT ($(grep -m1 'ERROR: AddressSanitizer\|runtime error:\|buffer overflow detected\|stack smashing' "$log" | cut -c1-160))"
  elif [ $rc -ge 124 ]; then echo "seed $i: rc $rc (timeout or signal)"; bad=$((bad + 1))
  else rm -f "$log"; fi
done
echo "$s ${WHAT:-saves} ${MODE:-monkey}: $runs damaged copies played, $bad with a report"
