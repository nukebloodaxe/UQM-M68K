#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# compile every candidate file; report failures
cd $(dirname $0)/src; source ../../tc/env.sh
mkdir -p ../obj; : > ../triage.err; n=0; f=0
for s in $(cat ../files.txt); do o=../obj/$(echo ${s%.c} | tr / _).o
  if $CC68 -O2 -fomit-frame-pointer -w -DHAVE_CONFIG_H -I. -Iuqm -c $s -o $o 2>>../triage.err; then n=$((n+1)); else f=$((f+1)); echo "FAIL $s" >> ../triage.err; fi; done
echo ok=$n fail=$f
