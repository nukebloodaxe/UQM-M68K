#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# run.sh MOD RATE HALF [SECS] - (stage 73) the module mixer's CPU cost in
# Hatari (8 MHz STE, TOS 1.62 from $TOS or /home/claude/rom/tos162us.img):
# prints "NAME RATE HALF: N % of the CPU (raw R %; TOS's interrupts I %)"
# and leaves /tmp/modtest/OUT.wav (the first 20 s). HATARI= another binary;
# GAIN= the song's gain (8.8, as MODULES.PAK's: tools/mkmods.py prints it).
# (stage 76) AMODDIR= another folder with amod.s and amod_tab.i (e.g. the
# last stage's, to compare OUT.wav byte for byte). (stage 77) NOPRE=1: the
# mixer without its scaled copies (am_nopre). (stage 86) PRESTEP=n: the
# copies made n bytes a mix call while the song plays, as the game does.
R=$(cd "$(dirname "$0")/../.."; pwd)
M=$1; RATE=${2:-12517}; HALF=${3:-0}; SECS=${4:-60}
TOS=${TOS:-/home/claude/rom/tos162us.img}
W=$(mktemp -d); mkdir -p $W/c
vasmm68k_mot -Ftos -m68000 -quiet -DRATE=$RATE -DHALF=$HALF -DSECS=$SECS ${GAIN:+-DGAIN=$GAIN} ${NOPRE:+-DNOPRE=1} ${PRESTEP:+-DPRESTEP=$PRESTEP} \
  -I "${AMODDIR:-$R/port/src/atari}" -o $W/c/MODTEST.PRG "$R/tools/modtest/modtest.s" || exit 1
cp "$M" $W/c/TEST.MOD
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ${HATARI:-hatari} --machine ste \
  --memsize 4096 --tos "$TOS" --harddrive $W/c --gemdos-drive c --drive-a false \
  --drive-b false --fast-forward on --sound off --statusbar off \
  --confirm-quit false --auto 'C:\MODTEST.PRG' > $W/hatari.log 2>&1 &
P=$!
for i in $(seq 1 400); do sleep 1; [ -s $W/c/RES.BIN ] && { sleep 2; break; }; done
kill -9 $P 2>/dev/null; wait $P 2>/dev/null
[ -s $W/c/RES.BIN ] || { echo "$(basename $M) $RATE $HALF: no result"; tail -3 $W/hatari.log; exit 1; }
mkdir -p /tmp/modtest
python3 -I - "$W/c" "$(basename $M .mod)" $RATE $HALF $SECS <<'EOF'
import struct, sys, wave
d, name, rate, half, secs = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4], int(sys.argv[5])
t, n, cl, ct = struct.unpack('>4L', open(d + '/RES.BIN', 'rb').read())
if t == 0xffffffff: sys.exit(name + ': the module did not load')
free = cl / (ct / 200 * 8021247 / 36)	# the calibration loop: 36 cycles
raw = t / (secs * 200)
print(f'{name} {rate} {"half" if half == "1" else "full"}: {100 * raw * free:.1f} % of the CPU'
      f' (raw {100 * raw:.1f} %; TOS\'s interrupts {100 * (1 - free):.1f} %)')
pcm = open(d + '/OUT.RAW', 'rb').read()
w = wave.open('/tmp/modtest/OUT.wav', 'wb'); w.setnchannels(1); w.setsampwidth(1)
w.setframerate(rate); w.writeframes(bytes((b + 128) & 255 for b in pcm)); w.close()
EOF
rm -rf $W
