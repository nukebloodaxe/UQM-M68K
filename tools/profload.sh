#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profload.sh [OFFFUNC [N]] : profile from atari_startup to the Nth call of
# OFFFUNC (default: atari_heap_log 3 = the melee menu) with MELEE.TST;
# per-function cycles (FLAGS="X.TST" extra flags, WAIT=secs).
D=$(cd $(dirname $0); pwd); OFF=${1:-atari_heap_log}; N=${2:-3}
export PATH=/opt/m68k-elf/bin:$PATH; TB=$(cat /tmp/uqm.base 2>/dev/null || echo 0x12576)
m68k-elf-nm -n $D/../port/dist/UQM.PRG.elf0 | grep -i ' [tT] ' > /tmp/uqm.sym
rm -rf /tmp/gp; cp -r ${GAME:-$D/../game} /tmp/gp; touch /tmp/gp/MELEE.TST; for f in $FLAGS; do touch /tmp/gp/$f; done
cp ${PRG:-$D/../port/dist/UQM.PRG} /tmp/gp/UQM.PRG
echo "profile on" > /tmp/pon.ini
printf "profile cycles 8000\n${CALLERS:+profile callers 60\n}" > /tmp/poff.ini
cat > /tmp/pstart.ini <<E2
symbols /tmp/uqm.sym $TB $TB $TB
b pc = ${START:-atari_startup} ${STARTN:+:$STARTN} :once :trace :file /tmp/pon.ini
b pc = $OFF :$N :once :file /tmp/poff.ini
E2
printf 'wait %s\n' ${WAIT:-200} > /tmp/pl.txt
cd /tmp; bash $D/hplay.sh /tmp/gp UQM.PRG ${SCRIPT:-/tmp/pl.txt} --parse /tmp/pstart.ini
grep -a "^0x" /tmp/hplay.log > /tmp/prof.txt
python3 -I $D/profsum.py /tmp/prof.txt | head -${TOP:-50}
grep -a "heap" /tmp/gp/UQM.LOG
