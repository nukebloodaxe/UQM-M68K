#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# loadtime.sh [PRG] [flags...] : start with MELEE.TST, print the heap lines
# (t = seconds since launch: kernel loaded = title, melee menu) and the
# self-test lines; screenshot of the melee menu -> /tmp/lt_menu.png
D=$(cd $(dirname $0); pwd); P=${1:-$D/../port/dist/UQM.PRG}; shift
G=/tmp/lt$$; rm -rf $G; cp -r ${GAME:-$D/../game} $G; cp $P $G/UQM.PRG; touch $G/MELEE.TST
for f in "$@"; do touch $G/$f; done
printf 'wait %s\nff off\nshot /tmp/lt_menu.png\n' ${WAIT:-35} > $G.txt
(cd /tmp && bash $D/hplay.sh $G UQM.PRG $G.txt >/dev/null 2>&1)
grep -a "heap at\|self-test\|blitter:" $G/UQM.LOG; rm -rf $G $G.txt
