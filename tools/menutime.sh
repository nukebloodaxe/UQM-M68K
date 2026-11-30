#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# menutime.sh [PRG] : open Setup (SETUP.TST), walk the menus, print the
# redraw times (MENUTIME.TST, 840 ticks = 1 s) and save screenshots
# /tmp/menu1.png (main setup page), /tmp/menu2.png (a sub page)
D=$(cd $(dirname $0); pwd)
G=/tmp/gm$$; rm -rf $G; cp -r $D/../game $G; touch $G/SETUP.TST $G/MENUTIME.TST
for f in $FLAGS; do touch $G/$f; done
cp ${1:-$D/../port/dist/UQM.PRG} $G/UQM.PRG
cat > $G/s.txt <<S
wait 40
ff off
wait 4
key 80 0.15
wait 2
key 80 0.15
wait 2
shot /tmp/menu1.png
key 72 0.15
wait 2
key 72 0.15
wait 2
key 28 0.15
wait 3
key 80 0.15
wait 2
key 80 0.15
wait 2
key 77 0.15
wait 2
key 80 0.15
wait 2
shot /tmp/menu2.png
key 80 0.15
wait 2
S
(cd /tmp && bash $D/hplay.sh $G UQM.PRG $G/s.txt >/dev/null 2>&1)
grep -a "setup menu\|MENU" $G/UQM.LOG; cp $G/UQM.LOG /tmp/menu.log; rm -rf $G
