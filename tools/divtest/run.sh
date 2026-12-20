#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# run.sh [N] (stage 76) - port/src/atari/alibgcc.s against libgcc's own
# helpers on an 8 MHz STE in Hatari (divtest.c: edge pairs + N random
# pairs, default 120000). Prints RES.TXT ("done ... 0 bad" = the same).
R=$(cd "$(dirname "$0")/../.."; pwd); source $R/tc/env.sh
W=$(mktemp -d); mkdir -p $W/c
vasmm68k_mot -Felf -m68000 -quiet -o $W/a.o $R/port/src/atari/alibgcc.s || exit 1
m68k-elf-objcopy --redefine-sym __mulsi3=my_mulsi3 --redefine-sym __udivsi3=my_udivsi3 \
  --redefine-sym __umodsi3=my_umodsi3 --redefine-sym __divsi3=my_divsi3 \
  --redefine-sym __modsi3=my_modsi3 --redefine-sym __mulsi3_internal=my_mi \
  --redefine-sym __udivsi3_internal=my_ui --redefine-sym __divsi3_internal=my_di $W/a.o $W/my.o
$CC68 -O2 -DN=${1:-120000}L -c $R/tools/divtest/divtest.c -o $W/t.o || exit 1
(cd $W && bash $R/tc/link.sh $W/c/DIVTEST.PRG $W/t.o $W/my.o) || exit 1
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ${HATARI:-hatari} --machine ste \
  --memsize 4096 --tos ${TOS:-/home/claude/rom/tos162us.img} --harddrive $W/c --gemdos-drive c \
  --drive-a false --drive-b false --fast-forward on --sound off --statusbar off \
  --confirm-quit false --auto 'C:\DIVTEST.PRG' > $W/hatari.log 2>&1 &
P=$!
for i in $(seq 1 ${T:-600}); do sleep 1; grep -q "^done" $W/c/RES.TXT 2>/dev/null && break; done
kill -9 $P 2>/dev/null; wait $P 2>/dev/null
cat $W/c/RES.TXT 2>/dev/null || { echo "no result"; tail -3 $W/hatari.log; }
rm -rf $W
