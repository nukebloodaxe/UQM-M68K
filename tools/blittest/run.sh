#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# run.sh [N] (stage 76) - ablit.s's stage 76 aligned blit loops and
# acopy_grp against the stage 75 loops / a C copy, N random cases
# (default 120000) on an STE in Hatari. Prints RES.TXT ("0 bad" = same).
R=$(cd "$(dirname "$0")/../.."; pwd); source $R/tc/env.sh
W=$(mktemp -d); mkdir -p $W/c
vasmm68k_mot -Felf -m68000 -quiet -o $W/my.o $R/port/src/atari/ablit.s || exit 1
$CC68 -O2 -DN=${1:-120000}L -c $R/tools/blittest/blittest.c -o $W/t.o || exit 1
(cd $W && bash $R/tc/link.sh $W/c/BLITTEST.PRG $W/t.o $W/my.o) || exit 1
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ${HATARI:-hatari} --machine ste \
  --memsize 4096 --tos ${TOS:-/home/claude/rom/tos162us.img} --harddrive $W/c --gemdos-drive c \
  --drive-a false --drive-b false --fast-forward on --sound off --statusbar off \
  --confirm-quit false --auto 'C:\BLITTEST.PRG' > $W/hatari.log 2>&1 &
P=$!
for i in $(seq 1 ${T:-600}); do sleep 1; grep -q "^done" $W/c/RES.TXT 2>/dev/null && break; done
kill -9 $P 2>/dev/null; wait $P 2>/dev/null
cat $W/c/RES.TXT 2>/dev/null || { echo "no result"; tail -3 $W/hatari.log; }
rm -rf $W
