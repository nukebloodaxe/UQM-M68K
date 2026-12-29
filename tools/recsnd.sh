#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# recsnd.sh SCRIPT OUTDIR ["FLAGS"] (stage 95) - an autoplay session with
# Hatari's own recording of what the DMA sound chip plays: OUTDIR/h/hatari.wav
# (50066 Hz; tools/sndclick.py reads it). env GAME (packs, SPEECH/), PRG, ROM,
# HATARI, HARGS, T (300 s)
D=$(cd $(dirname $0); pwd)

O=$(readlink -m $2); S=$(readlink -f $1);  rm -rf $O; mkdir -p $O/g/SAVE $O/g/TEAMS; G=$O/g; GD=${GAME:-$D/../game}
for f in $GD/*.PAK $GD/SPEECH; do ln -s $(readlink -f $f) $G/; done; cp ${PRG:-$GD/UQM.PRG} $G/UQM.PRG; [ -n "$CFG" ] && cp $CFG $G/UQM.CFG
for f in $3; do touch $G/$f; done; sed 's/$/\r/' $S > $G/AUTOPLAY.TXT
F=$O/fifo; mkdir -p $O/h; cd $O/h
HOME=$O/h SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ${HATARI:-hatari} --machine ste --memsize 4096 --tos ${ROM:-/home/claude/rom/tos162us.img} --harddrive $G --gemdos-drive c --auto 'C:\UQM.PRG' --fast-forward on --sound 50066 --confirm-quit false --cmd-fifo $F $HARGS > $O/hatari.log 2>&1 < /dev/null &
H=$!; for i in $(seq 50); do [ -p $F ] && break; sleep .1; done; sleep 1; echo "hatari-shortcut recsound" > $F
t=0; while kill -0 $H 2>/dev/null; do sleep 2; t=$((t+2)); grep -aq "^== quit" $G/DUMPS.TXT 2>/dev/null && break; [ $t -ge ${T:-300} ] && { echo TIMEOUT; break; }; done
echo "hatari-shortcut recsound" > $F; sleep 1; kill -9 $H; find $O/h -name "*.wav" -o -name "*.ym" | xargs ls -la; tail -2 $G/DUMPS.TXT
