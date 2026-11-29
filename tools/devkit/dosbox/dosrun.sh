#!/bin/bash
# dosrun.sh <game folder copy> <exe or bat> <script file> <shots dir> [cycles]
# The ORIGINAL in dosbox-auto (the Project's build_dosbox.sh + autodos patch, built in scratch - never in
# this repo): the folder mounted as C:, the program started, the script's lines run (wait ms / quiet ms max /
# key name / shot name / quit), screenshots as PPM in the shots dir. Scratch only: game screens stay there.
G=$1; EXE=$2; S=$3; O=$4; CY=${5:-12000}
DOSBOX=${DOSBOX_AUTO:-/tmp/claude-0/differ/bin/dosbox-auto}
mkdir -p "$O"
C=$(mktemp /tmp/claude-0/dosrun.XXXX.conf)
cat > $C <<CONF
[sdl]
fullscreen=false
output=surface
usescancodes=false
waitonerror=false
[dosbox]
machine=svga_s3
memsize=16
[render]
frameskip=0
aspect=false
scaler=none
[cpu]
core=normal
cputype=auto
cycles=fixed $CY
[mixer]
nosound=true
[speaker]
pcspeaker=false
tandy=off
[sblaster]
sbtype=none
[midi]
mpu401=none
[joystick]
joysticktype=none
[autoexec]
mount c "$G"
c:
$EXE
exit
CONF
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy AUTODOS_SCRIPT="$S" AUTODOS_OUT="$O" timeout ${TL:-900} "$DOSBOX" -conf $C > "$O/dosbox.log" 2>&1
rm -f $C
ls "$O"/*.ppm 2>/dev/null | wc -l
