#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# joytest.sh PRG (stage 98): the starbase's menu (rt_sbmenu.txt) under real
# IKBD packets from hatari-slow (HATARI_JOYRAW, mkjoy.py): nine pushes are
# nine steps, from either port; a mouse left in its port moves nothing; a
# stick shaken while bytes (ACIAOVR.TST) or the ACIA's interrupt
# (ACIAEDGE.TST) are lost stops when it is let go. env GAME, J (jobs, 2).
D=$(cd $(dirname $0); pwd); P=$(readlink -f $1); O=$(mktemp -d); export D P O
python3 -I $D/mkjoy.py $O
one() {	# PATTERN FLAG FROM TO: the steps wanted; the last before LAST s
	n=$1$2; F=$O/$n.joy; mkdir -p $O/$n
	(for i in $(seq 3000); do grep -aq "real controls" $O/$n/g/DUMPS.TXT 2>/dev/null && { cp $O/$1.bin $F.t; mv $F.t $F; break; }; sleep .1; done) &
	HATARI=hatari-slow HATARI_JOYRAW=$F HARGS="--joy0 real --joy1 real" PRG=$P FLAGS="L200.TST ${2#-}" bash $D/strun.sh $D/rt_sbmenu.txt $O/$n 400 > /dev/null 2>&1
	c=$(grep -ac '^## starbase:' $O/$n/DUMPS.TXT); k=ok
	[ $c -ge $3 ] && [ $c -le $4 ] && grep -aq '^== quit 0' $O/$n/DUMPS.TXT || k=FAILED
	echo "joytest $1 ${2%.TST}: $k ($c steps, $3-$4 wanted)"
}
export -f one
printf '%s\n' "steps - 9 9" "port0 - 8 8" "mouse - 0 0" "mouse1 - 0 0" "wiggle ACIAOVR.TST 100 330" "wiggle ACIAEDGE.TST 100 330" \
	| xargs -P ${J:-2} -I{} bash -c 'one {}' | tee $O/res
! grep -q FAILED $O/res; r=$?; rm -rf $O; exit $r
