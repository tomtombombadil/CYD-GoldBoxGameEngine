#!/bin/bash
# live.sh <out.png> [key ...]: an interactive DOSBox on DISPLAY :5 (Xvfb) - each key sent (xdotool names;
# "w<ms>" waits; "t<text>" types), then the DOSBox window's picture to out.png (scratch only).
export DISPLAY=${DISPLAY:-:5}
W=$(xdotool search --name DOSBox | head -1)
[ -z "$W" ] && { echo "no DOSBox window"; exit 1; }
xdotool windowactivate --sync $W 2>/dev/null || xdotool windowfocus $W
out=$1; shift
for k in "$@"; do
  case $k in
    w[0-9]*) sleep $(awk "BEGIN{print ${k#w}/1000}") ;;
    t*) xdotool type --delay 150 "${k#t}" ;;
    *) xdotool keydown $k; sleep 0.08; xdotool keyup $k; sleep ${KEYGAP:-0.4} ;;
  esac
done
sleep ${SETTLE:-0.8}
xwd -id $W -silent | convert xwd:- "$out"
