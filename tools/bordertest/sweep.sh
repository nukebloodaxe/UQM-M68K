#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# sweep.sh "N H" ... : test border timings (PRE/HOLD nops)
source /home/claude/uqm-ste/tc/env.sh
for v in "$@"; do set -- $v
vasmm68k_mot -Felf -m68000 -quiet -DBORDER_NOPS=$1 -DHOLD_NOPS=$2 -DSYNC_OFS=${3:-80} -o hw.o /home/claude/uqm-ste/port/src/atari/hw.s && /home/claude/uqm-ste/tc/link.sh BT.PRG bt2.o hw.o >/dev/null 2>&1 && cp BT.PRG gd/ && timeout 40 /home/claude/uqm-ste/tools/hrun.sh gd BT.PRG 30 1700 /tmp/bt/sw.png >/dev/null 2>&1
python3 check.py /tmp/bt/sw.png "$1 $2"; : "
from PIL import Image; im=Image.open('/tmp/bt/sw.png').convert('RGB')
top=78; ref=[im.getpixel((x,top+4)) for x in range(96,736)]
good=sum(1 for y in range(top, im.height) if [im.getpixel((x,y)) for x in range(96,736)]==ref)
white=sum(1 for y in range(top, im.height) if all(im.getpixel((x,y))==(255,255,255) for x in range(96,736,16)))
print('$1 $2', 'pattern rows', good//2, 'white rows', white//2)"
done
