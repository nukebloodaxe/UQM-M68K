#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# spkcap.sh OUTDIR SPKDIR [test flags...] (stage 16): New Game straight to
# Commander Hayes (NEWGAME NOINTRO IPP2 IPBASE) with the speech packs of
# SPKDIR in SPEECH\ and SNDCAP.TST: OUTDIR gets SNDCAP.RAW (what went to
# the DMA ring from the first speech on) + UQM.LOG. Check it with
# tools/spkcheck.py OUTDIR/SNDCAP.RAW SPKDIR/COMMANDE.SPK
# env GAME, PRG, WAITMAX (host seconds), COMM=nn (COMMnn.TST instead of
# IPBASE: another race; ship races need the Return that commshot.sh sends)
D=$(cd $(dirname $0); pwd); O=$1; S=$2; shift 2
G=/tmp/gsp$$; rm -rf $G; cp -r ${GAME:-$D/../game} $G; mkdir -p $G/SPEECH; cp $S/*.SPK $G/SPEECH/
touch $G/NEWGAME.TST $G/NOINTRO.TST $G/SNDCAP.TST
if [ -n "$COMM" ]; then touch $G/COMM$COMM.TST; else touch $G/IPP2.TST $G/IPBASE.TST; fi
for f in "$@"; do touch $G/$f; done
cp ${PRG:-$D/../port/dist/UQM.PRG} $G/UQM.PRG
printf 'wait %s\n' ${WAITMAX:-200} > $G.txt
(cd /tmp && exec bash $D/hplay.sh $G UQM.PRG $G.txt $HARGS >/dev/null 2>&1) &
# (stage 61) HARGS: more Hatari options (--acsi 0=disk.img with ACSITEST.TST)
J=$!
for i in $(seq 1 $((${WAITMAX:-200}+30))); do
  sleep 1; grep -aq "capture written" $G/UQM.LOG 2>/dev/null && break; kill -0 $J 2>/dev/null || break
done
sleep 1
pkill -9 -f "harddrive $G" 2>/dev/null; pkill -f "hplay.sh $G" 2>/dev/null; wait 2>/dev/null
mkdir -p $O; cp $G/SNDCAP.RAW $G/UQM.LOG $O/ 2>/dev/null
grep -a "speech\|sound:\|capture" $G/UQM.LOG; rm -rf $G $G.txt
