#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# sndcap.sh OUTDIR [test flags...] : seeded battle with SNDCAP.TST; the first
# ~32 s of what the kernel put into the DMA ring end up in OUTDIR/SNDCAP.RAW
# (8-bit signed mono at the pack's rate), with UQM.LOG. FFWD=off = real time.
# Check with tools/sndcheck.py.
D=$(cd $(dirname $0); pwd); O=$1; shift
G=/tmp/gsc$$; rm -rf $G; cp -r ${GAME:-$D/../game} $G; touch $G/MELEE.TST $G/BENCH.TST $G/SNDCAP.TST
for f in "$@"; do touch $G/$f; done
cp ${PRG:-$D/../port/dist/UQM.PRG} $G/UQM.PRG
printf 'wait 40\nff off\nkey 28 0.15\nwait 5\nkey 28 0.15\nff %s\nwait %s\n' ${FFWD:-on} ${WAITMAX:-200} > $G.txt
(cd /tmp && exec bash $D/hplay.sh $G UQM.PRG $G.txt >/dev/null 2>&1) &
J=$!
for i in $(seq 1 $((${WAITMAX:-200}+60))); do
  sleep 1; grep -aq "capture written" $G/UQM.LOG 2>/dev/null && break; kill -0 $J 2>/dev/null || break
done
sleep 1
pkill -9 -f "harddrive $G" 2>/dev/null; pkill -f "hplay.sh $G" 2>/dev/null; wait 2>/dev/null
mkdir -p $O; cp $G/SNDCAP.RAW $G/UQM.LOG $O/ 2>/dev/null
grep -a "sound\|BENCH: 600" $G/UQM.LOG; rm -rf $G $G.txt
