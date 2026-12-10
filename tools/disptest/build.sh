#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# build.sh [OUT.PRG] - (stage 57) DISPTEST.PRG: the game's display kernel
# (port/src/atari/hw.s) with a test pattern (disptest.c); default
# ../../game/DISPTEST.PRG
set -e
D=$(cd $(dirname $0); pwd); R=$D/../..; OUT=$(readlink -f ${1:-$R/game/DISPTEST.PRG})
source $R/tc/env.sh
T=$(mktemp -d)
$CC68 -O2 -fomit-frame-pointer -w -c $D/disptest.c -o $T/disptest.o
vasmm68k_mot -Felf -m68000 -quiet -o $T/hw.o $R/port/src/atari/hw.s 2>/dev/null
$R/tc/link.sh $T/DISPTEST.PRG $T/disptest.o $T/hw.o | grep -v "GNU-stack\|deprecated\|RWX" || true
cp $T/DISPTEST.PRG $OUT; rm -rf $T; ls -la $OUT
