#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# frzshot.sh PRG N OUT.png [flags...] : seeded battle (BENCH), hold frame N
# (N <= 60: FRZnnn.TST; 250/450/500/650 use their own flags), screenshot.
D=$(cd $(dirname $0); pwd); P=$1; N=$2; O=$3; shift 3
G=/tmp/fs$$; rm -rf $G; cp -r ${GAME:-$D/../game} $G; cp $P $G/UQM.PRG
touch $G/MELEE.TST $G/BENCH.TST; for f in "$@"; do touch $G/$f; done
case $N in 250) touch $G/FREEZE.TST;; 450|500|650) touch $G/FRZ$N.TST;; *) touch $G/$(printf 'FRZ%03d.TST' $N);; esac
printf 'wait 40\nff off\nkey 28 0.15\nwait 5\nkey 28 0.15\nff on\nwait %s\nff off\nshot %s\n' ${FW:-14} $(realpath -m $O) > $G.txt
(cd /tmp && bash $D/hplay.sh $G UQM.PRG $G.txt >/dev/null 2>&1)
rm -rf $G $G.txt; [ -s $O ] && echo "shot $O" || echo "no shot"
