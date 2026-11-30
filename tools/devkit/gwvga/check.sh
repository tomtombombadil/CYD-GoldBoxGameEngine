#!/bin/bash
# Gateway's VGA mode, engine against the original (2026-11-30). DOSBox shots with GAME.CFG's first line V, the
# playsim with VGA=1 on the same saves; every pixel compared (6-bit colours). Scratch only: /tmp/claude-0/gwvga.
#   check.sh dosbox   - the original's shots: titles 1/3/5 (t*), 4 (f3), the version line / party menu / loaded
#                       party (a*), the start's 3D view (b1), the camp fire (c3-c5), the wilderness from save D
#                       (q0-q39, 100 ms apart: the water's steps)
#   check.sh engine   - the playsim's: titles, party menu, start, camp frames (PICTURE=29), save D's wilderness
#                       after 0 / 200 / 300 / 600 ms (ENDWAIT), and a fight in VGA and in EGA
#   check.sh compare  - the counts (0 = the same in every pixel)
# Save D: the playsim's SAVE=A RUNAT=84F3 RUNSET=C04D=3 SAVENOW=D (Yartar's west gate, out to the wilderness).
# DOSBox keys: tools/devkit/dosbox/dosrun.sh, `GAME UseStart`; Load = 2 downs + Enter, Begin = 5 downs + Enter.
set -e
here=$(cd "$(dirname "$0")" && pwd); repo=$(cd "$here/../../.." && pwd)
S=/tmp/claude-0/gwvga; G="/tmp/claude-0/games/gateway/Gateway to the Savage Frontier"; mkdir -p $S; cd $S
sim=${SIM:-/tmp/claude-0/ag7/bin/sim}
copy() { rm -rf "$S/g$1"; cp -r "$G" "$S/g$1"; sed -i "1s/^./$1/" "$S/g$1/GAME.CFG"; }
dos() { rm -rf "$S/$2"; TL=300 bash "$repo/tools/devkit/dosbox/dosrun.sh" "$S/gV" "GAME UseStart" "$S/$1" "$S/$2" >/dev/null; }
load='wait 3000
key enter
wait 2500
key enter
wait 3000
key down
key down
key enter
wait 2500'
case $1 in
dosbox)
  copy V
  (cd "$repo" && TAG=gwd SAVE=A RUNAT=84F3 RUNSET=C04D=3 SAVENOW=D timeout 300 bash tools/devkit/run.sh gateway $sim "" >/dev/null 2>&1)
  cp /tmp/claude-0/ag7/run/gateway-gwd/"Gateway to the Savage Frontier"/SAVE/* "$S/gV/SAVE/"
  printf 'wait 2500\nshot t1b\nwait 4500\nshot t3\nwait 2500\nshot f3\nwait 11500\nshot t5\nquit\n' > s_titles.txt; dos s_titles.txt shotV
  { echo "$load"; echo "shot a2x"; echo "key enter"; echo "wait 4000"; echo "shot a4"; for k in 1 2 3 4 5; do echo "key down"; done
    echo "key enter"; echo "wait 5000"; echo "shot b1"; echo "key e"; echo "wait 3000"; echo "shot c3"; echo "wait 700"; echo "shot c4"
    echo "wait 700"; echo "shot c5"; echo quit; } > s_game.txt; dos s_game.txt sh_game
  { echo "$load"; echo "key d"; echo "wait 4000"; for k in 1 2 3 4 5; do echo "key down"; done; echo "key enter"; echo "wait 5000"
    for i in $(seq 0 39); do echo "wait 100"; echo "shot q$i"; done; echo quit; } > s_wild.txt; dos s_wild.txt sh_wild ;;
engine)
  cd "$repo"
  run() { W=/tmp/claude-0/ag7/run/gateway-$1; rm -rf $W; (TAG=$1 timeout 300 bash tools/devkit/run.sh gateway $sim >/dev/null 2>&1)
          cp "$S/gV/SAVE/"*D* "$W/Gateway to the Savage Frontier/SAVE/" 2>/dev/null || true; mkdir -p $W/out; shift
          (export "$@"; TAG=$T KEEP=1 timeout 900 bash tools/devkit/run.sh gateway $sim "${MOVES-LR}" >/dev/null 2>&1) ; }
  T=gve; run gve VGA=1 TITLESHOTS=1 SAVE=A
  T=gvc; run gvc VGA=1 SAVE=A CAMPRUN=E PICTURE=29
  for ms in 0 200 300 600; do T=gvw$ms; MOVES= run gvw$ms VGA=1 SAVE=D ENDWAIT=$ms; done
  T=gvf; MOVES= run gvf VGA=1 SAVE=A RUNAT=89D2 FIGHT=1
  T=gef; MOVES= run gef SAVE=A RUNAT=89D2 FIGHT=1 ;;
compare)
  R=/tmp/claude-0/ag7/run
  python3 - "$S" "$R" <<'PY'
import sys, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(sys.argv[0])) if False else '.')
S, R = sys.argv[1], sys.argv[2]
def ppm(p):
    b = open(p, 'rb').read(); i = b.index(b'\n'); _, w, h, _m = b[:i].split(); return int(w), int(h), b[i + 1:]
def diff(a, b, box=(0, 0, 320, 200)):
    W, H, x = ppm(a); _, _, y = ppm(b); n = 0
    for yy in range(box[1], box[3]):
        for xx in range(box[0], box[2]):
            i = (yy * W + xx) * 3
            if tuple(v // 4 for v in x[i:i + 3]) != tuple(v // 4 for v in y[i:i + 3]): n += 1
    return n
E = R + '/gateway-gve/out/'
for e, d in [('00_title_0', 'shotV/t1b'), ('02_title_2', 'shotV/t3'), ('03_title_3', 'shotV/f3'), ('04_title_4', 'shotV/t5'),
             ('07_party_loaded', 'sh_game/a4'), ('08_start', 'sh_game/b1')]:
    print(e, d, diff(E + e + '.ppm', f'{S}/{d}.ppm'))
fr = sorted(glob.glob(R + '/gateway-gvc/out/*frame*'))
for d in ('c3', 'c4', 'c5'): print('camp', d, 'best frame', min(diff(f, f'{S}/sh_game/{d}.ppm', (24, 24, 112, 112)) for f in fr))
for ms in (0, 200, 300, 600):
    f = R + f'/gateway-gvw{ms}/out/03_end.ppm'
    d = [diff(f, f'{S}/sh_wild/q{n}.ppm') for n in range(40)]
    print('wild', ms, 'ms: the closest of DOSBox\'s 40 frames', min(d), '- the frames it equals', [n for n in range(40) if d[n] == 0][:8])
A, B = R + '/gateway-gvf/out', R + '/gateway-gef/out'
print('fight VGA vs EGA, the field inside the frame:', max(diff(f'{A}/{f}', f'{B}/{f}', (8, 8, 176, 176)) for f in os.listdir(A) if 'fpage' in f))
PY
  ;;
esac
