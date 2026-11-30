#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# otry.sh NAME... - (stage 31) each session on the oracle only (s03's save),
# rerun up to 3 times when the oracle dies part-way (no "== quit" and no
# FAIL), one line each: its end, or the FAIL and what was running.
D=$(cd $(dirname $0); pwd)
SV=/tmp/ap/s03_starbase/o/home/.uqm/save
for n in "$@"; do
  n=${n%.txt}; O=/tmp/ap/$n/o
  for i in 1 2 3; do
    SAVES=$SV $D/oracle.sh $D/$n.txt $O 900 > /dev/null 2>&1
    grep -q -E '^== quit|FAIL' $O/dumps.txt && break
  done
  echo "$n: $(grep -E 'FAIL|^== quit' $O/dumps.txt | head -2 | tr '\n' ' ')"
done
