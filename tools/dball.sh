#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# dball.sh : the seeded benchmark on every scenario, one line each
# (fps, slowest second, state hashes). PRG=other.prg for another build.
D=$(cd $(dirname $0); pwd)
for sc in "" "SEED2.TST CYB2.TST" "SEED3.TST CYB2.TST" "HEAVY2.TST CYB2.TST" "HEAVY3.TST CYB2.TST" ${EXTRA:+"$EXTRA"}; do
  $D/dbench.sh $sc > /tmp/dball.$$ 2>&1
  f=$(grep -ao "= [0-9.]* fps (border misses [0-9]*" /tmp/dball.$$ | sed 's/= //;s/ (border misses / miss /')
  s=$(grep -ao "slowest second [0-9.]* fps (frames [0-9-]*), most elements [0-9]*" /tmp/dball.$$ | sed 's/slowest second/slow/;s/most elements/el/')
  h=$(grep -ao "state at.*" /tmp/dball.$$ | sed 's/state at 300.500.700: //')
  w=$(grep -ao "waited [0-9]*, bad [0-9]*" /tmp/dball.$$)
  printf "%-22s %s | %s | %s | %s\n" "${sc:-base}" "$f" "$s" "$w" "$h"
  grep -a "WARN\|FAILED\|no memory\|bad [1-9]" /tmp/dball.$$ | head -3
done; rm -f /tmp/dball.$$
