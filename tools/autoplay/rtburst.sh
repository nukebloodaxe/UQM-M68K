#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# rtburst.sh SCRIPT OUT KEY [N GAP PRE] [KEY2 N2 GAP2 PRE2] (stage 20)
# Real-time screenshots: runs an autoplay SCRIPT (no `vtime`: the real
# clock) on the STE build in Hatari, fast-forward until DUMPS.TXT shows
# KEY (a `dump KEY` line), then real speed, PRE s later N Hatari
# screenshots GAP s apart (OUT/b1/sNN.png: the whole frame, raster bands
# and the bottom border as shown), fast-forward again; optionally a second
# burst at KEY2 (OUT/b2). Shows what only happens on the real clock:
# drawing onto the screen on display while the beam passes (the comm
# subtitle under the probe's eyes, the scan map, the sphere), bottom-border
# misses. env PRG, FLAGS, GAME, SAVES as strun.sh. Never two at once.
# Examples: rt_probe.txt (key probe), rt_orbit.txt (keys inorbit, scanning).
D=$(cd $(dirname $0); pwd); S=$1; O=$(mkdir -p $2 && readlink -f $2); K=$3
F=$O/fifo
burst() { # key n gap pre dir
  mkdir -p $5; rm -f $5/*.png
  for i in $(seq 1 1200); do grep -q "$1" $O/run/g/DUMPS.TXT 2>/dev/null && break; sleep 0.5; done
  echo "hatari-option --fast-forward off" > $F; sleep $4
  for i in $(seq -w 1 $2); do echo "hatari-debug screenshot $5/s$i.png" > $F; sleep $3; done
  sleep 0.5; echo "hatari-option --fast-forward on" > $F
}
FIFO=$F $D/strun.sh $S $O/run ${T:-900} > $O/strun.log 2>&1 &
sleep 3
burst $K ${4:-40} ${5:-0.08} ${6:-3} $O/b1
[ -n "$7" ] && burst $7 ${8:-40} ${9:-0.08} ${10:-1} $O/b2
pkill -9 -f "cmd-fifo $F"; wait
echo "$(ls $O/b1 | wc -l) + $(ls $O/b2 2>/dev/null | wc -l) shots in $O/b1, $O/b2"
