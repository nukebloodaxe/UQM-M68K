#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# allships.sh PRG OUTDIR [SHIP...] (stage 97) - each of the 25 ship types (0-24,
# alphabetical) flown by keys (turns, thrust, weapon, special; shots of each)
# against its own type flown by the computer, to the end: OUTDIR/NN.o (the
# PC original, build-oracle.sh; none: skipped), NN.240, NN.200. Says whether the
# dumps are the same; sheet: allships.py OUTDIR. env GAME, SEED, OPP=n: against
# the type n further on instead of its own. ~12 min
D=$(cd $(dirname $0); pwd); export PRG=$(readlink -f $1); O=$(mkdir -p $2 && readlink -f $2); shift 2
export D O
one () {
  n=$1; k=$2; w=$O/$n.$k; mkdir -p $w
  cat > $w.txt <<S
until DoRestart
seed $((${SEED:-4000} + 10#$n))
vtime
press down
press down
press select
until DoMelee
wait 10
shot menu
press select
until DoGetMelee
wait 10
shot pick
fly 2 weapon
until DoBattle
wait 60
shot s0
every 100
fly 6 right
shot s1
fly 20 up
shot s2
fly 3 weapon
shot w1
fly 9 weapon
shot w2
fly 12 left
fly 30 weapon left
shot w3
fly 3 special
shot x1
fly 12 special
shot x2
fly 30 special weapon up
shot x3
fight 120 soft
shot f0
fight 120 soft
shot f1
fight 120 soft
shot f2
fight 120 soft
shot f3
fight 120 soft
shot f4
fight 120 soft
shot f5
fight 120 soft
shot f6
fight 120 soft
shot f7
fight 120 soft
shot f8
fight 6000 soft
every 0
wait 60
shot end
dump end
quit
S
  python3 -I - $n $w.cfg <<'P'
import os, sys
n=int(sys.argv[1]); m=(n+int(os.environ.get('OPP') or 0))%25
t=lambda n: (bytes([n]+[255]*13)+b'Ship %02d'%n).ljust(14+55,b'\0')
open(sys.argv[2],'wb').write(bytes([0x11])+t(n)+bytes([0x42])+t(m))
P
  if [ $k = o ]; then
    H=$w/home MELEECFG=$w.cfg bash $D/oracle.sh $w.txt $w 200
  else
    f=; [ $k = 200 ] && f=L200.TST
    FLAGS=$f MELEECFG=$w.cfg bash $D/strun.sh $w.txt $w 400
  fi > $w.out 2>&1
}
export -f one
S=${*:-$(seq -w 0 24)}
[ -x ${ORACLE:-/home/claude/oracle/tree/uqm} ] && for n in $S; do echo $n o; done | xargs -P2 -L1 bash -c 'one $0 $1'
for n in $S; do echo $n 240; echo $n 200; done | xargs -P2 -L1 bash -c 'one $0 $1'
for n in $S; do for k in 240 200; do
  r=$O/$n.o/dumps.txt; [ -f $r ] || r=$O/$n.240/DUMPS.TXT
  if [ -s $O/$n.$k/DUMPS.TXT ] && cmp -s <(tr -d '\r' < $r | grep -v 'reached DoRestart' | sed 's/ zoom [0-9]*//') <(tr -d '\r' < $O/$n.$k/DUMPS.TXT | grep -v 'reached DoRestart' | sed 's/ zoom [0-9]*//'); then x=same; else x=DIFFER; fi
  echo "$n $k $x $(tail -1 $O/$n.$k/DUMPS.TXT) $(grep -a -i 'crash:\|out of memory\|unable to' $O/$n.$k/UQM.LOG | head -2)"
done; done
