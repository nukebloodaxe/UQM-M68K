#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# allcheck.sh PRG OUTROOT : s01-s08 (+ EXTRA="s09_salvage ...") on the oracle (once, cached
# in /tmp/ap_o) and on PRG (sessions past s03 load the run's own s03 save); compare
D=$(cd $(dirname $0); pwd); PRGF=$(readlink -f $1); R=$2; mkdir -p $R /tmp/ap_o
for n in s01_luna s02_melee s03_starbase s04_hyper s05_fwiffo s06_encounter s07_gameover s08_autopilot $EXTRA; do
  sv=""; case $n in s01*|s02*|s03*) ;; *) sv=1;; esac
  if [ ! -s /tmp/ap_o/$n/dumps.txt ]; then
    SAVES=${sv:+/tmp/ap_o/s03_starbase/home/.uqm/save} $D/oracle.sh $D/$n.txt /tmp/ap_o/$n 900 > /dev/null 2>&1
  fi
  PRG=$PRGF SAVES=${sv:+$R/s03_starbase/g/SAVE} $D/strun.sh $D/$n.txt $R/$n 3000 > $R/$n.out 2>&1
  r=$(python3 -I $D/apcmp.py /tmp/ap_o/$n/dumps.txt $R/$n/DUMPS.TXT | head -1)
  echo "$n: $r | $(tail -1 $R/$n.out) | $(grep -a 'border:' $R/$n/UQM.LOG | tail -1 | cut -c1-70)"
done
