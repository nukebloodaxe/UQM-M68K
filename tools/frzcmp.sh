#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# frzcmp.sh REF.PRG NEW.PRG [test flags...] : run the seeded battle with both
# programs, freeze at frame 250, compare the screenshots pixel for pixel
# (arena = screen x < 256). Prints the differing box or "identical".
# REFFLAGS="X.TST ..." = extra flags for the REF run only (old path vs new).
# REFGAME=dir = game folder for the REF run (e.g. with the old UQM.PAK).
D=$(cd $(dirname $0); pwd); R=$1; N=$2; shift 2
for v in ref new; do
  G=/tmp/fz_$v; rm -rf $G; if [ $v = ref ] && [ -n "$REFGAME" ]; then cp -r $REFGAME $G; else cp -r ${GAME:-$D/../game} $G; fi
  touch $G/MELEE.TST $G/BENCH.TST; [ -z "$FRZ" ] && touch $G/FREEZE.TST; for f in "$@"; do touch $G/$f; done
  [ $v = ref ] && for f in $REFFLAGS; do touch $G/$f; done
  [ $v = ref ] && cp $R $G/UQM.PRG || cp $N $G/UQM.PRG
  printf 'wait 40\nff off\nkey 28 0.15\nwait 5\nkey 28 0.15\nff on\nwait %s\nff off\nshot /tmp/fz_%s.png\n' ${FW:-25} $v > /tmp/fz_$v.txt
  (cd /tmp && bash $D/hplay.sh $G UQM.PRG /tmp/fz_$v.txt >/dev/null 2>&1) &
  sleep 2
done; wait
python3 -I -c "
from PIL import Image, ImageChops
a=Image.open('/tmp/fz_ref.png').convert('RGB'); b=Image.open('/tmp/fz_new.png').convert('RGB')
# screenshot: 832x552 with borders, 320x240 lores doubled; arena x<256 -> 0..512+left border
bb=ImageChops.difference(a.crop((0,0,48+512,552)),b.crop((0,0,48+512,552))).getbbox()
print('arena diff', bb if bb else 'identical')
fb=ImageChops.difference(a,b).getbbox()
print('whole screen diff', fb if fb else 'identical')
o=Image.new('RGB',(a.size[0]*2,a.size[1])); o.paste(a,(0,0)); o.paste(b,(a.size[0],0)); o.save('/tmp/fz_both.png')"
