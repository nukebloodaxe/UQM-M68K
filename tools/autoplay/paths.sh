#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# paths.sh PRG [SCRIPT] (stage 90): PRG on the model of DharkStar's STE
# (dharkstar.sh) with each music setting - Pack, Modules, Modules 6 kHz -
# and what each one costs: late splits, colours in late, borders lost,
# starved fills, a talk's frame time. A change made for one setting had
# made another worse twice (stages 88, 89): run it for the old and the new
# PRG and compare all three. (Stage 91: the script is st_dhark - the menus
# and the whole intro too; st_cmd skips them, and stage 90's Pack trouble,
# in stages 87 and 89 too, was missed.) env GAME, IMG as dharkstar.sh; J = the drive's
# jitter (900; other values show a figure's own spread).
D=$(cd $(dirname $0); pwd); S=${2:-$D/st_dhark.txt}; O=$(mktemp -d)
for F in "" MODS.TST MODS6.TST; do
	ACSI=${ACSI:-7700,620,0,${J:-900}} bash $D/dharkstar.sh $1 $O/r $S "TPROF200.TST $F" > /dev/null 2>&1
	L=$O/r/UQM.LOG
	echo "${F:-PACK}: $(tail -1 $O/r/DUMPS.TXT)"
	grep -h '^bands: [0-9]* splits, \|on-time splits whose\|NOT opened\|starved fills\|DoTalkSegue  \|no end' $L \
		| awk '!x[$0]++' | sed 's/^/  /' | cut -c1-200
	python3 -I $D/../logseg.py $L | tr '|' '\n' | sed 's/^/  /'
	rm -rf $O/r
done
rm -rf $O
