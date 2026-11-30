#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# check.sh SCRIPT... - each autoplay script on the oracle and on the STE build
# (Hatari), outputs compared (apcmp.py). Results in /tmp/ap/<name>/{o,s}.
# env as oracle.sh / strun.sh (GAME, PRG, ...); ONLY=o or ONLY=s: one side.
D=$(cd $(dirname $0); pwd); rc=0
for s in "$@"; do
  n=$(basename ${s%.txt}); O=/tmp/ap/$n
  [ "$ONLY" != s ] && $D/oracle.sh $s $O/o ${OT:-600} > /dev/null
  [ "$ONLY" != o ] && $D/strun.sh $s $O/s ${ST:-1800} > /dev/null
  r=$(python3 -I $D/apcmp.py $O/o/dumps.txt $O/s/DUMPS.TXT)
  echo "== $n: $(echo "$r" | head -1)"; echo "$r" | tail -n +2 | sed 's/^/   /'
  echo "$r" | head -1 | grep -q IDENTICAL || rc=1
done
exit $rc
