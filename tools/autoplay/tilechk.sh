#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# tilechk.sh PRG (stage 98): with Modules and Modules 6 kHz on the model of
# DharkStar's STE - own ACSI reads, in the background - is every byte of every
# tile set the game loads the pack's (TILECHK.TST: against GEMDOS's)? From
# stage 92 to 97 32 KB of each were not, and no suite saw it: they run from
# Hatari's GEMDOS drive, where nothing is read ahead. env GAME, IMG as
# dharkstar.sh; S: the script (st_dhark). Before every release.
D=$(cd $(dirname $0); pwd); O=$(mktemp -d); rc=0
for F in MODS.TST MODS6.TST; do
	bash $D/dharkstar.sh $1 $O/r ${S:-$D/st_dhark.txt} "L200.TST TILECHK.TST $F" > /dev/null 2>&1
	n=$(grep -ac 'TILECHK: tune [0-9]*, ' $O/r/UQM.LOG); b=$(grep -a 'TILECHK: tune [0-9]*, ' $O/r/UQM.LOG | grep -vc ': 0 differ')
	q=$(grep -a '^== quit' $O/r/DUMPS.TXT | tr -d '\r')
	k=ok; [ "$n" -ge 2 ] && [ "$b" = 0 ] && [ "${q:0:9}" = "== quit 0" ] || { k=FAILED; rc=1; }
	echo "tilechk $F: $k ($n sets, $b not the pack's; ${q:-no end})"
done
rm -rf $O; exit $rc
