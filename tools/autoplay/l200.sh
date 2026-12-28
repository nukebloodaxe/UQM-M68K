#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# l200.sh PRG [NAME...] (stage 94): the vtime sessions (default: all) at 240
# lines and in the 320 x 200 layout (L200.TST), PRG against itself: the same
# game state in every dump, but for the battle's zoom (the 200-line view
# zooms out earlier: " zoom N" is left out). s08_autopilot sets its course on
# the Starmap with 25 cursor steps, a pixel each: another star in a map of 187
# lines - its difference there is expected. The shots are in R/NAME.200.
# env OLD (the 240 runs' PRG), R (/tmp/l200), J (jobs, 2), SAVES (an s03
# save; default: this run's s03_starbase), GAME, ST (a run's limit, s).
D=$(cd $(dirname $0); pwd); N=$(readlink -f $1); O=$(readlink -f ${OLD:-$1}); shift
export D N O R=${R:-/tmp/l200} ST=${ST:-600} GAME=${GAME:-$D/../../game} SAVES
mkdir -p $R
L=${@:-$(cd $D; grep -l '^vtime' s*.txt t_*.txt | sed 's/\.txt//' | grep -v 't_l200\|surfdump')}
one() {	# NAME
	n=$1; s=${SAVES:-$R/s03_starbase.240/g/SAVE}; case $n in s01*|s02*|s03*|t_menus|t_intro) s="";; esac
	[ -f $R/$n.240/DUMPS.TXT ] || PRG=$O SAVES=$s FLAGS= bash $D/strun.sh $D/$n.txt $R/$n.240 $ST > /dev/null 2>&1
	PRG=$N SAVES=$s FLAGS=L200.TST bash $D/strun.sh $D/$n.txt $R/$n.200 $ST > /dev/null 2>&1
	for k in 240 200; do sed 's/ zoom [0-9]*//' $R/$n.$k/DUMPS.TXT > $R/$n.$k/D.TXT; done
	r=$(python3 -I $D/apcmp.py $R/$n.240/D.TXT $R/$n.200/D.TXT 2>/dev/null | head -1)
	echo "$n: ${r:-no dumps to compare}; $(grep -a '^== quit' $R/$n.200/DUMPS.TXT | tail -1 | tr -d '\r'); crash lines $(grep -a -c 'crash:' $R/$n.200/UQM.LOG)"
}
export -f one
[ -z "$SAVES" ] && [ ! -d $R/s03_starbase.240/g/SAVE ] && one s03_starbase
printf '%s\n' $L | xargs -P ${J:-2} -I{} bash -c 'one {}'
