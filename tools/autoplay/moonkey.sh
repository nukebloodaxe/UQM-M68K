#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# moonkey.sh OUT KEYPLAN (stage 34): rt_moonkey.txt (Luna's moonbase on the
# real clock) until autoplay releases the controls at the report, then the
# plan's real key presses through Hatari's fifo at real speed. Plan lines:
# key SCANCODE [hold_s] | wait S | shot NAME | reg (registers -> hatari.log).
# env GAME, PRG, T (strun timeout)
D=$(cd $(dirname $0); pwd)
O=$(mkdir -p $1 && readlink -f $1); P=$(readlink -f $2); F=/tmp/mk_fifo_$$; cd $D/../..
FIFO=$F PRG=${PRG:-port/dist/UQM.PRG} tools/autoplay/strun.sh tools/autoplay/rt_moonkey.txt $O ${T:-400} > $O/strun.out 2>&1 &
S=$!
for i in $(seq 1 600); do grep -q 'controls released' $O/g/DUMPS.TXT 2>/dev/null && break; sleep 1; done
echo "released after $i s"
send() { echo "$1" > $F; }
send "hatari-option --fast-forward off"; sleep 0.5
n=0
while read -r cmd a b; do
  case $cmd in
    key) send "hatari-event keydown $a"; sleep ${b:-0.15}; send "hatari-event keyup $a" ;;
    wait) sleep $a ;;
    shot) n=$((n+1)); send "hatari-debug screenshot $O/k$(printf %02d $n)_$a.png"; sleep 0.3 ;;
    reg) send "hatari-debug r" ;;
  esac
done < $P
sleep 1; kill $S 2>/dev/null; pkill -9 -f mk_fifo_$$; wait 2>/dev/null
tail -5 $O/g/UQM.LOG
