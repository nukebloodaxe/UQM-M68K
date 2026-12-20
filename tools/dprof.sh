#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# dprof.sh [N [SKIP]] (stage 78): Hatari profile of N frames (default 300,
# after SKIP = 100) of dbench's seeded battle - unpaced, so no idle time
# in it (prof.sh's paced melee spends ~15 % waiting in polls) ->
# /tmp/prof.txt, per-function shares on stdout. env FLAGS as prof.sh.
D=$(cd $(dirname $0); pwd)
N=${1:-300}; export SKIP=${2:-100}
printf 'wait 40\nff off\nkey 28 0.15\nwait 5\nkey 28 0.15\nff on\nwait %s\n' ${WAITMAX:-120} > /tmp/dprof.txt
SCRIPT=/tmp/dprof.txt FLAGS="BENCH.TST $FLAGS" bash $D/prof.sh $N
