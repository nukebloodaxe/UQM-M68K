#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# fullsuite.sh NEW.PRG [OLD.PRG] (stage 93): what a release has to pass, one
# line a test, "FAILED" and exit 1 if one does not. About an hour, two runs
# at a time.
#  1. tunes.sh: every tune ends, with each music setting;
#  2. on the real clock: rt_battle (the Ilwrath battle won by the Vindicator,
#     to the starbase) with Pack, Modules, 6 kHz, and Modules mixed live;
#  3. every vtime session s*, t_*: NEW with MODS.TST against OLD (default
#     NEW) with Pack: the same dumps, "== quit 0", no crash.
# vtime hides the sound's own timing (autoplay.c autoplay_music_playing,
# asound.c SoundPlaying): 1 and 2 are for that. env GAME, SAVES (s03's save),
# R (output, /tmp/full), J (jobs, 2), ONLY="name name", ST (a run's limit, s).
D=$(cd $(dirname $0); pwd); N=$(readlink -f $1); O=$(readlink -f ${2:-$1})
export D N O R=${R:-/tmp/full} ST=${ST:-420} GAME=${GAME:-$D/../../game} SAVES
mkdir -p $R; rm -f $R/res.txt
one() {	# KIND NAME
	n=$2; s=""; case $n in s01*|s02*|s03*|t_menus|t_intro|rt_*) ;; *) s=$SAVES;; esac
	case $1 in
	old) [ -f $R/$n.old/DUMPS.TXT ] || PRG=$O SAVES=$s FLAGS= bash $D/strun.sh $D/$n.txt $R/$n.old $ST > /dev/null 2>&1;;
	new) PRG=$N SAVES=$s FLAGS=MODS.TST bash $D/strun.sh $D/$n.txt $R/$n.new $ST > /dev/null 2>&1;;
	rt*) F=${1#rt}; PRG=$N FLAGS="${F//,/ }" bash $D/strun.sh $D/$n.txt $R/$n$F $ST > /dev/null 2>&1
		L=$R/$n$F; if grep -q '^== quit 0' $L/DUMPS.TXT 2>/dev/null && grep -aq 'played once.*over' $L/UQM.LOG \
			&& ! grep -aq 'crash:\|not over in its' $L/UQM.LOG; then echo "$n ${F:-PACK}: ok"; else echo "$n ${F:-PACK}: FAILED"; fi >> $R/res.txt;;
	esac
}
export -f one
cd $D; L=${ONLY:-$(grep -l '^vtime' s*.txt t_*.txt | sed 's/\.txt//')}
{ [ -n "$ONLY" ] || for F in "" MODS.TST MODS6.TST MODS.TST,NOTILES.TST; do echo "rt$F rt_battle"; done
for n in $L; do echo "old $n"; echo "new $n"; done; } | xargs -P ${J:-2} -L 1 bash -c 'one "$0" "$1"'
for n in $L; do
	a=$R/$n.old b=$R/$n.new
	r=$(python3 -I $D/apcmp.py $a/DUMPS.TXT $b/DUMPS.TXT 2>&1 | head -1)
	c=$(grep -a -c 'crash:' $b/UQM.LOG $b/g/UQM.LOG 2>/dev/null | awk -F: '{s+=$2}END{print s+0}')
	q=$(grep -a '^== quit' $b/DUMPS.TXT 2>/dev/null | head -1 | tr -d '\r')
	k=ok; case "$r" in IDENTICAL*) ;; *) k=FAILED;; esac
	case "$q" in "== quit 0"*) ;; *) k=FAILED;; esac; [ "$c" = 0 ] || k=FAILED
	echo "$n: $k ($r; ${q:-no end}; crash lines $c)"
done >> $R/res.txt
[ -n "$ONLY" ] || bash $D/tunes.sh $N | sed 's/, 0 bad$/, 0 bad: ok/; / 0 bad: ok$/!s/$/ FAILED/' >> $R/res.txt
cat $R/res.txt; echo "ok $(grep -c ': ok' $R/res.txt), FAILED $(grep -c FAILED $R/res.txt)"; ! grep -q FAILED $R/res.txt
