#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# rtshot.sh PRG OUT.png [flags...] : real-time melee, screenshot after ~20 s of battle
D=$(cd $(dirname $0); pwd)
PRG=$(realpath $1); OUT=$(realpath -m $2); shift 2
G=/tmp/rt_$$; rm -rf $G; cp -r ${GAME:-$D/../game} $G; touch $G/MELEE.TST; for f in "$@"; do touch $G/$f; done
cp $PRG $G/UQM.PRG
printf 'wait 40\nff off\nkey 28 0.15\nwait 5\nkey 28 0.15\nwait 20\nshot %s\n' $OUT > $G/s.txt
(cd $G && bash $D/hplay.sh $G UQM.PRG $G/s.txt >/dev/null 2>&1)
cp $G/UQM.LOG ${OUT%.png}.log; rm -rf $G
