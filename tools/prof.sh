#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# prof.sh [frames] : profile N battle frames (default 30) of game/UQM.PRG
# (cyborg vs whatever teams are set), prints per-function cycle shares.
# Needs port/dist/UQM.PRG.elf0 (symbols) and a game folder copy in /tmp/gp.
D=$(cd $(dirname $0); pwd); N=${1:-30}
export PATH=/opt/m68k-elf/bin:$PATH; TB=$(cat /tmp/uqm.base 2>/dev/null || echo 0x12576)
m68k-elf-nm -n $D/../port/dist/UQM.PRG.elf0 | grep -i ' [tT] ' > /tmp/uqm.sym
rm -rf /tmp/gp; cp -r ${GAME:-$D/../game} /tmp/gp; [ -z "$NOMELEE" ] && touch /tmp/gp/MELEE.TST; for f in $FLAGS; do touch /tmp/gp/$f; done
cp $D/../port/dist/UQM.PRG /tmp/gp/
[ -n "$CALLERS" ] && PO=/tmp/poff2.ini
echo "profile on" > /tmp/pon.ini
printf "profile cycles 6000\n" > /tmp/poff.ini
if [ -n "$BPOFF" ]; then OFFLINE="b pc = $BPOFF :$N :once :file ${PO:-/tmp/poff.ini}"
else OFFLINE="b pc = ${BP:-DoBattle} :$((${SKIP:-60}+N)) :once :file ${PO:-/tmp/poff.ini}"; fi
cat > /tmp/pstart.ini <<E2
symbols /tmp/uqm.sym $TB $TB $TB
b pc = ${BP:-DoBattle} :${SKIP:-60} :once :trace :file /tmp/pon.ini
$OFFLINE
E2
cd /tmp; bash $D/hplay.sh /tmp/gp UQM.PRG ${SCRIPT:-$D/profile/s11.txt} --parse /tmp/pstart.ini
grep -a "^0x" /tmp/hplay.log > /tmp/prof.txt
python3 -I $D/profsum.py /tmp/prof.txt
grep -a "fps\|per frame" /tmp/gp/UQM.LOG | tail -4
