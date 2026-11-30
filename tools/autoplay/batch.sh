#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# batch.sh PRG NAME... (stage 31) - sessions on PRG against the oracle, one
# line each; the oracle side is run once and kept in /tmp/ap/NAME/o (rm it to
# rerun). Sessions after s03 get s03's oracle save (s01/s02/s03/t_menus/
# t_intro start from nothing).
D=$(cd $(dirname $0); pwd); P=$(readlink -f $1); shift
SV=/tmp/ap/s03_starbase/o/home/.uqm/save
for n in "$@"; do
  n=${n%.txt}; O=/tmp/ap/$n; s=""
  case $n in s01*|s02*|s03*|t_menus|t_intro|b_*) ;; *) s=$SV;; esac
  if [ ! -s $O/o/dumps.txt ] || ! grep -q '^== quit' $O/o/dumps.txt; then
    SAVES=$s $D/oracle.sh $D/$n.txt $O/o ${OT:-900} > /dev/null 2>&1; fi
  PRG=$P SAVES=$s $D/strun.sh $D/$n.txt $O/s ${ST:-3000} > $O/s.out 2>&1
  r=$(python3 -I $D/apcmp.py $O/o/dumps.txt $O/s/DUMPS.TXT | head -1)
  echo "$n: $r | $(grep -a 'border:' $O/s/UQM.LOG | tail -1 | cut -c1-60) | oom $(grep -a -c 'out of memory' $O/s/UQM.LOG)"
done
