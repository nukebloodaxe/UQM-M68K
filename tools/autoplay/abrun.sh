#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# abrun.sh PRG SCRIPT OUT "FLAGS A" "FLAGS B" ... (stage 38) - one autoplay
# session once per set of test hooks (two at a time), then one line each:
# the border (frames, late, wrong target), band splits, the disk lines and
# the lost borders / late band splits per input function. env GAME, SAVES
# as strun.sh. Example (the read gate under a slow disk):
#   GAME=/tmp/gfull tools/autoplay/abrun.sh port/dist/UQM.PRG \
#     tools/autoplay/t_comm.txt /tmp/ab "SLOWHD.TST" "NORDGATE.TST SLOWHD.TST"
D=$(cd $(dirname $0); pwd); P=$(readlink -f $1); S=$(readlink -f $2); O=$3
shift 3; mkdir -p $O; i=0
for f in "$@"; do
	i=$((i + 1))
	(PRG=$P FLAGS="$f" $D/strun.sh $S $O/r$i ${T:-3000} > /dev/null 2>&1) &
	if [ $((i % 2)) = 0 ]; then wait; fi
done
wait; i=0
for f in "$@"; do
	i=$((i + 1)); L=$O/r$i/UQM.LOG
	echo "[$f] $(grep -a 'border: [0-9]* frames' $L | cut -c9-60)"
	echo "    $(grep -a 'bands: [0-9]* splits' $L) | $(grep -a 'disk:' $L | cut -c7- | tr '\n' ' ' | cut -c1-200)"
	echo "    lost borders: $(grep -a 'border: late at\|wrong target' $L | grep -o '(Do[A-Za-z]*' | sort | uniq -c | tr '\n' ' ')"
	echo "    late splits: $(grep -a 'bands: [0-9]* late in' $L | cut -c8- | tr '\n' ';')"
done
