#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# build.sh [OUT.PRG] - (stage 62) ZRUN.PRG for tools/icdrun.sh
set -e
D=$(cd $(dirname $0); pwd); R=$D/../..; OUT=$(readlink -f ${1:-$D/ZRUN.PRG})
source $R/tc/env.sh
T=$(mktemp -d)
$CC68 -O2 -w -c $D/zrun.c -o $T/zrun.o
$R/tc/link.sh $T/ZRUN.PRG $T/zrun.o | grep -v "GNU-stack\|deprecated\|RWX" || true
cp $T/ZRUN.PRG $OUT; rm -rf $T; ls -la $OUT
