#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# talkchk.sh OUTDIR [CRC] (stage 94b) - every subtitle page of the game's 27
# scripts drawn as the game draws it, at 240 and at 200 lines, and compared
# (talkcmp.py: the same pixels, none at the cache's edges). A test build
# (-DSTE_TALKCHK: comm.c ste_talkchk, ste_wincrc, ste_listchk; the release
# has none of it) is made in OUTDIR/build and run by sessions which meet
# each race; no session meets the Yehat rebels or the Spathi's Safe Ones:
# REBEL.TST, SAFEONE.TST put them in the Yehat's / Spathi's place.
# CRC: after that the sessions again with WINCRC.TST: the alien's window's
# checksum every 4th frame of each real talk, and each list of answers gone
# down and up (LISTCHK.TXT). ~25 + 40 minutes on 2 cores.
# env: GAME (packs), SAVES (s03's save), ONLY="names", JOBS (2)
D=$(cd $(dirname $0); pwd); O=$(mkdir -p $1 && readlink -f $1); P=$(readlink -f $D/../../port)
export D O SAVES GAME=$(readlink -f ${GAME:-$D/../../game})
N=${ONLY:-s03_starbase s05_fwiffo s10_quasi s14_trade s08_autopilot t_chmmr t_races t_races2 t_genocide t_shofixti t_hw_slylandro t_hw_spathi t_pet t_hw_zoqfot s16_lastbattle t_hw_yehat t_hw_yehat+REBEL t_hw_spathi+SAFEONE}
M="t_hw_ilwrath t_hw_druuge t_hw_mycon t_hw_orz t_hw_pkunk t_hw_thradd t_hw_vux s11_samatra"
if [ ! -f $O/UQM.PRG ]; then
	mkdir -p $O/build && cp -r $P/. $O/build/ && rm -rf $O/build/obj $O/build/dist
	sed -i "s#\.\./tc/#$(readlink -f $P/../tc)/#g; s#-Iuqm\"#-Iuqm -DSTE_TALKCHK\"#" $O/build/build.sh
	grep -q STE_TALKCHK $O/build/build.sh || { echo "build.sh's CFLAGS changed"; exit 1; }
	(cd $O/build && ./build.sh > ../build.log 2>&1); cp $O/build/dist/UQM.PRG $O/ || exit 1
fi
one () {	# FLAG:NAME[+HOOK]:LINES
	IFS=: read F n k <<< "$1"; s=${n%+*}; fl="$F.TST"
	[ $s != $n ] && fl="$fl ${n#*+}.TST"; [ $k = 200 ] && fl="$fl L200.TST"
	case $s in s01*|s02*|s03*) unset SAVES;; esac
	PRG=$O/UQM.PRG FLAGS="$fl" bash $D/strun.sh $D/$s.txt $O/$F/$n.$k 1500 > /dev/null 2>&1
}
export -f one
run () { F=$1; shift; for n in "$@"; do echo $F:$n:240; echo $F:$n:200; done | xargs -P ${JOBS:-2} -I{} bash -c 'one {}'; }
run TALKCHK $N
python3 -I $D/talkcmp.py $O/TALKCHK | tee $O/talk.txt
[ "$2" = CRC ] || exit 0
run WINCRC $N $M
for d in $O/WINCRC/*.200; do
	n=$(basename $d .200); a=$O/WINCRC/$n.240/g; b=$d/g
	cmp -s $a/WINCRC.TXT $b/WINCRC.TXT && r=same || r=DIFFER
	echo "$n $(wc -l < $b/WINCRC.TXT) frames $r, $(grep -c 'L list' $b/LISTCHK.TXT) lists, $(grep -c 'L bad' $b/LISTCHK.TXT) answers not whole"
done | tee $O/win.txt
