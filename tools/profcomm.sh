#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profcomm.sh OUT [SKIP [N]] (stage 76): profile N conversation frames
# (DoTalkSegue calls, default 600) after SKIP (default 200) of an autoplay
# script (SCRIPT, default st_cmd: the probe's talk, then the Commander's)
# in Hatari; per-function cycle shares into OUT/prof.sum (and the raw
# address list OUT/prof.txt). env PRG (default port/dist/UQM.PRG, its .elf0
# for the symbols), FLAGS, GAME as strun.sh; BP (default DoTalkSegue).
# A span between two other points: BPON (its SKIP-th call) to BPOFF (its
# NOFF-th call), e.g. a conversation's start: BPON=InitCommunication
# BPOFF=DoTalkSegue.
# Needs /tmp/uqm.base (tools/textbase.sh).
D=$(cd $(dirname $0); pwd); O=$(mkdir -p $1 && readlink -f $1); K=${2:-200}; N=${3:-600}
export PATH=/opt/m68k-elf/bin:$PATH; TB=$(cat /tmp/uqm.base)
P=$(readlink -f ${PRG:-$D/../port/dist/UQM.PRG})
m68k-elf-nm -n $P.elf0 | grep -i ' [tT] ' > /tmp/uqm.sym
echo "profile on" > $O/pon.ini
# (a span: the end's breakpoint made at the start, its count from there)
[ -n "$BPOFF" ] && echo "b pc = $BPOFF $([ ${NOFF:-1} -gt 1 ] && echo ":$NOFF") :once :trace :file $O/poff.ini" >> $O/pon.ini
printf "profile cycles 9000\n${CALLERS:+profile callers 80\n}" > $O/poff.ini
cat > $O/pstart.ini <<E2
symbols /tmp/uqm.sym $TB $TB $TB
b pc = ${BPON:-${BP:-DoTalkSegue}} $([ "$K" -gt 1 ] && echo ":$K") :once :trace :file $O/pon.ini
E2
[ -z "$BPOFF" ] && echo "b pc = ${BP:-DoTalkSegue} :$((K+N)) :once :trace :file $O/poff.ini" >> $O/pstart.ini
PRG=$P HPARSE=$O/pstart.ini bash $D/autoplay/strun.sh ${SCRIPT:-$D/autoplay/st_cmd.txt} $O/run ${T:-1800} | tail -2
grep -a "^0x" $O/run/hatari.log > $O/prof.txt
python3 -I $D/profsum.py $O/prof.txt ${TOP:-60} | tee $O/prof.sum | head -${TOP:-60}
