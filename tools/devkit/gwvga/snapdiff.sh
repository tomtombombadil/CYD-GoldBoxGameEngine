#!/bin/bash
# Usage: build the playsim from the commit before a change as simbase (git stash; build.sh simbase "" tools/playsim/sim.cpp;
# git stash pop), the current one as sim; then each run here makes both sets of snapshots and counts those that differ.
# old vs new playsim snapshots, same runs: game, env
cd /home/claude/cyd-goldboxgameengine
run() { # tag game env...
  local tag=$1 g=$2; shift 2
  for b in simbase sim; do
    W=/tmp/claude-0/ag7/run/$g-rg$tag$b; rm -rf $W; (TAG=rg$tag$b timeout 300 bash tools/devkit/run.sh $g /tmp/claude-0/ag7/bin/$b >/dev/null 2>&1); rm -rf $W/out; mkdir -p $W/out
    (export "$@"; TAG=rg$tag$b KEEP=1 timeout 900 bash tools/devkit/run.sh $g /tmp/claude-0/ag7/bin/$b ${MOVES:-LRFF} >/dev/null 2>&1)
  done
  A=/tmp/claude-0/ag7/run/$g-rg${tag}simbase/out; B=/tmp/claude-0/ag7/run/$g-rg${tag}sim/out
  n=0; d=0; for f in $(ls $A); do n=$((n+1)); cmp -s $A/$f $B/$f || d=$((d+1)); done
  echo "$tag $g: $n snapshots, $d differ ($(ls $B | wc -l) new)"
}
run ega gateway SAVE=A TITLESHOTS=1
run egaf gateway SAVE=A RUNAT=89D2 FIGHT=1
run dk darkness VGA=1 SAVE=A TITLESHOTS=1
run dkf darkness VGA=1 SAVE=A CHOICES=0 RUNAT=85BB FIGHT=1
run tr treasures VGA=1 SAVE=A TITLESHOTS=1
run cu curse SAVE=A RUNAT=8AC2 FIGHT=1
run qu queen VGA=1 SAVE=A TITLESHOTS=1
run se secret SAVE=A
