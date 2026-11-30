#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# dbench.sh [extra test flags...] : deterministic melee benchmark (seeded
# battle, no input): time for battle frames 100..700 on an 8 MHz STE.
# Ends as soon as the result is in UQM.LOG (WAITMAX seconds at most).
# KEEPLOG=file keeps the run's UQM.LOG.
D=$(cd $(dirname $0); pwd)
G=/tmp/gdb$$; rm -rf $G; cp -r ${GAME:-$D/../game} $G; touch $G/MELEE.TST $G/BENCH.TST
for f in "$@"; do touch $G/$f; done
cp ${PRG:-$D/../port/dist/UQM.PRG} $G/UQM.PRG
printf 'wait 40\nff off\nkey 28 0.15\nwait 5\nkey 28 0.15\nff on\nwait %s\n' ${WAITMAX:-150} > $G.txt
(cd /tmp && exec bash $D/hplay.sh $G UQM.PRG $G.txt >/dev/null 2>&1) &
J=$!
for i in $(seq 1 $((${WAITMAX:-150}+60))); do
  sleep 1; grep -aq "BENCH: state" $G/UQM.LOG 2>/dev/null && break; kill -0 $J 2>/dev/null || break
done
pkill -9 -f "harddrive $G" 2>/dev/null; pkill -f "hplay.sh $G" 2>/dev/null; wait 2>/dev/null
grep -a "BENCH\|blitter\|self-test\|astamp" $G/UQM.LOG || { echo "no result"; tail -3 $G/UQM.LOG; }
grep -a "WARN\|FAILED\|mismatch\|no memory" $G/UQM.LOG | head -5; [ -n "$KEEPLOG" ] && cp $G/UQM.LOG $KEEPLOG; rm -rf $G $G.txt
