#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# tunes.sh PRG (stage 93): every tune played once to its real end, with each
# music setting (t_tunes.txt: autoplay's "tunes", asnd_dma.c). vtime's
# sessions take a tune's length from VLEN.TXT and cannot see one that never
# ends - 15 modules did not from stage 73 to 92, and the battle they closed
# hung. Every line must say "0 bad". env GAME; GAMES="dir dir": more game
# folders (other packs).
D=$(cd $(dirname $0); pwd); O=$(mktemp -d); rc=0
for G in ${GAME:-$D/../../game} $GAMES; do
	for F in "" MODS.TST MODS6.TST "MODS.TST NOTILES.TST" "MODS6.TST NOTILES.TST"; do
		GAME=$G PRG=$1 FLAGS="$F" bash $D/strun.sh $D/t_tunes.txt $O ${ST:-900} > /dev/null 2>&1
		L=$(grep -ah '^TUNES' $O/UQM.LOG 2>/dev/null)
		echo "$(basename $G) ${F:-PACK}: ${L:-no result}"
		case "$L" in *" 0 bad") ;; *) rc=1; grep -ah 'NEVER\|not over\|starved [1-9]' $O/UQM.LOG | head -8;; esac
	done
done
rm -rf $O; exit $rc
