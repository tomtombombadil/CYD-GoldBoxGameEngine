#!/bin/bash
# live_start.sh <conf>: (re)start the interactive DOSBox on DISPLAY :5 (Xvfb started if needed)
export DISPLAY=${DISPLAY:-:5}
pgrep -x Xvfb > /dev/null || { Xvfb :5 -screen 0 800x600x24 > /dev/null 2>&1 & sleep 2; }
for p in $(pgrep -x dosbox); do kill $p; done; sleep 1
SDL_AUDIODRIVER=dummy setsid dosbox -conf "$1" > /tmp/claude-0/dosbox_live.log 2>&1 < /dev/null &
sleep 4
xdotool search --name DOSBox | head -1
