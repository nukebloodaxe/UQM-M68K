#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profap.sh SCRIPT START STARTN OFF OFFN [OUT] : Hatari profile of an
# autoplay session (tools/autoplay/sNN.txt) from the STARTNth call of
# START to the OFFNth call of OFF (counts >= 2), per function.
# env PRG, SAVES, FLAGS, GAME as strun.sh; TOP=lines; T=timeout (900);
# CALLERS=1 adds Hatari's caller table (OUT/hatari.log).
# The script should `quit` soon after the profiled part. Breakpoints make
# Hatari ~5x slower. Under vtime sleeps cost nothing: pure work shows.
D=$(cd $(dirname $0); pwd); S=$1; O=${6:-/tmp/profap}
PRG=${PRG:-$D/../port/dist/UQM.PRG}; export PRG
export PATH=/opt/m68k-elf/bin:$PATH; TB=$(cat /tmp/uqm.base 2>/dev/null || echo 0x12576)
mkdir -p $O
m68k-elf-nm -n $PRG.elf0 | grep -i ' [tT] ' > $O/uqm.sym
echo "profile on" > $O/pon.ini
printf "profile cycles 8000\n${CALLERS:+profile callers 80\n}" > $O/poff.ini
cat > $O/pstart.ini <<E2
symbols $O/uqm.sym $TB $TB $TB
b pc = $2 :$3 :once :trace :file $O/pon.ini
b pc = $4 :$5 :once :trace :file $O/poff.ini
E2
HPARSE=$O/pstart.ini START_T=600 $D/autoplay/strun.sh $S $O ${T:-900} | tail -2
grep -a "^0x" $O/hatari.log > $O/prof.txt
cp $O/uqm.sym /tmp/uqm.sym
python3 -I $D/profsum.py $O/prof.txt ${TOP:-45}
grep -a "Cycles\|cycles" $O/hatari.log | head -5
