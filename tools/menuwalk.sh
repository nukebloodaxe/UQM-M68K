#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# menuwalk.sh [PRG] OUT : (stage 82) open Setup (SETUP.TST), walk the
# main page down 5 and up 5 three times, then a sub page the same; print
# the redraw times (MENUTIME.TST, 840 ticks = 1 s), shots OUT/m1..m4.png,
# the log in OUT/UQM.LOG. env FLAGS: more test hooks.
D=$(cd $(dirname $0); pwd)
P=$(readlink -f ${1:-$D/../port/dist/UQM.PRG}); O=$(mkdir -p ${2:-/tmp/mw} && readlink -f ${2:-/tmp/mw})
G=/tmp/gm$$; rm -rf $G; cp -r $D/../game $G; touch $G/SETUP.TST $G/MENUTIME.TST
for f in $FLAGS; do touch $G/$f; done
cp $P $G/UQM.PRG
{
echo "wait 40"; echo "ff off"; echo "wait 4"
for r in 1 2 3; do
  for i in 1 2 3 4 5; do echo "key 80 0.15"; echo "wait 2"; done
  [ $r = 1 ] && echo "shot $O/m1.png"
  for i in 1 2 3 4 5; do echo "key 72 0.15"; echo "wait 2"; done
done
echo "shot $O/m2.png"
echo "key 80 0.15"; echo "wait 2"; echo "key 28 0.15"; echo "wait 3"
for r in 1 2 3; do
  for i in 1 2 3 4; do echo "key 80 0.15"; echo "wait 2"; done
  [ $r = 1 ] && echo "shot $O/m3.png"
  for i in 1 2 3 4; do echo "key 72 0.15"; echo "wait 2"; done
done
echo "shot $O/m4.png"
for i in 1 2 3 4; do echo "key 1 0.15"; echo "wait 8"; done
} > $G/s.txt
(cd /tmp && bash $D/hplay.sh $G UQM.PRG $G/s.txt >/dev/null 2>&1)
cp $G/UQM.LOG $O/UQM.LOG; rm -rf $G
grep -a "setup menu redraw" $O/UQM.LOG | awk '{print $4}' | tr '\n' ' '; echo
