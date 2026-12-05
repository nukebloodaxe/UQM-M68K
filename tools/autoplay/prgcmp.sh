#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# prgcmp.sh OLD.PRG NEW.PRG NAME... (stage 40) - each session on the STE
# side only, no oracle: OLD and NEW at 50 Hz (run side by side - autoplay's
# clock is virtual), then NEW again with ALT flags (default 60HZ.TST).
# One line each: the game-state dumps of NEW and of NEW+ALT against OLD's
# (apcmp.py), whether NEW's shots are pixel-identical to OLD's, the border
# lines. Output in /tmp/prgcmp/NAME/{a,b,c}. Sessions after s03 get the
# save of this run's s03_starbase (run it first). (Stage 42) ALT=- : no
# third run (ALT's columns then say "-"); SAVES=dir: that s03 save instead.
# (Stage 43) R=dir: the output folder (default /tmp/prgcmp).
# (Stage 50) GAMEOLD=dir: OLD's game folder (its UQM.PAK) - NEW runs in GAME.
A=$(cd $(dirname $0); pwd); OLD=$(readlink -f $1); NEW=$(readlink -f $2); shift 2
ALT=${ALT:-60HZ.TST}; R=${R:-/tmp/prgcmp}
for n in "$@"; do
  n=${n%.txt}; O=$R/$n; rm -rf $O; mkdir -p $O; s=""
  case $n in s01*|s02*|s03*|t_menus|t_intro|b_*) ;; *) s=${SAVES:-$R/s03_starbase/a/g/SAVE};; esac
  GAME=${GAMEOLD:-$GAME} PRG=$OLD SAVES=$s $A/strun.sh $A/$n.txt $O/a ${ST:-3000} > $O/a.out 2>&1 &
  PRG=$NEW SAVES=$s $A/strun.sh $A/$n.txt $O/b ${ST:-3000} > $O/b.out 2>&1 &
  wait
  [ "$ALT" != "-" ] && PRG=$NEW SAVES=$s FLAGS="$ALT" $A/strun.sh $A/$n.txt $O/c ${ST:-3000} > $O/c.out 2>&1
  r1=$(python3 -I $A/apcmp.py $O/a/DUMPS.TXT $O/b/DUMPS.TXT | head -1)
  r2=-; [ "$ALT" != "-" ] && r2=$(python3 -I $A/apcmp.py $O/a/DUMPS.TXT $O/c/DUMPS.TXT | head -1)
  px=$(python3 -I - $O/a $O/b <<'EOF'
import sys, glob, os
from PIL import Image
a, b = sys.argv[1], sys.argv[2]; same = diff = 0; bad = []
for f in sorted(glob.glob(a + '/*.png')):
    g = os.path.join(b, os.path.basename(f))
    if not os.path.exists(g):
        continue
    if Image.open(f).convert('RGB').tobytes() == Image.open(g).convert('RGB').tobytes():
        same += 1
    else:
        diff += 1; bad.append(os.path.basename(f))
print('%d same, %d differ %s' % (same, diff, ' '.join(bad)))
EOF
)
  echo "$n: NEW $r1 | ALT $r2 | shots $px | NEW $(grep -a 'border:' $O/b/UQM.LOG | tail -1 | cut -c8-52) | ALT $(grep -a 'border:' $O/c/UQM.LOG 2>/dev/null | tail -1 | cut -c8-52) | oom $(grep -a -c 'out of memory' $O/b/UQM.LOG 2>/dev/null) / $(grep -a -c 'out of memory' $O/c/UQM.LOG 2>/dev/null)"
done
