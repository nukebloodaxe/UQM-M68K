#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# soak.sh SECONDS [flags...] : unattended melees (BENCH + CPU2, fast forward)
# for SECONDS of host time; prints the last heap / sound lines and any
# warnings. The game folder is kept in /tmp/gsoak.
D=$(cd $(dirname $0); pwd); T=$1; shift
G=/tmp/gsoak; rm -rf $G; cp -r ${GAME:-$D/../game} $G; touch $G/MELEE.TST $G/BENCH.TST $G/CPU2.TST
for f in "$@"; do touch $G/$f; done
cp ${PRG:-$D/../port/dist/UQM.PRG} $G/UQM.PRG
printf 'wait 40\nff off\nkey 28 0.15\nwait 5\nkey 28 0.15\nff on\nwait %s\n' $T > $G.txt
(cd /tmp && bash $D/hplay.sh $G UQM.PRG $G.txt >/dev/null 2>&1)
grep -a "heap at frame" $G/UQM.LOG | tail -2; grep -a "sound:" $G/UQM.LOG | tail -2
grep -ai "warn\|out of memory\|border miss\|last miss" $G/UQM.LOG | sort | uniq -c | head
grep -a "BENCH" $G/UQM.LOG | tail -3
