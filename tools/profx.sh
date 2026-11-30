#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profx.sh PRG OUT SCRIPT START STARTN OFF (stage 26): Hatari profile of an
# autoplay session from the STARTN-th call of START (>= 2) to the next call
# of OFF, per function (OUT/prof.txt, OUT/hatari.log with callers). A plain
# run first gives the text base (it depends on the run folder path).
# env SAVES, TOP, T as profap.sh. PRG.elf0 must be next to PRG.
D=$(cd $(dirname $0); pwd); O=$2; mkdir -p $O; export PRG=$1
export PATH=/opt/m68k-elf/bin:$PATH
# the text base depends on the run folder's path: a plain run first
START_T=600 $D/autoplay/strun.sh $3 $O 900 >/dev/null 2>&1
R=$(grep -ao "ref atari_startup = [0-9a-f]*" $O/g/UQM.LOG | head -1 | awk '{print $4}')
S=$(m68k-elf-nm $PRG.elf0 | awk '$3=="atari_startup"{print $1}')
TB=$(printf '0x%x' $((0x$R - 0x$S))); echo $TB > /tmp/uqm.base; echo "base $TB"
m68k-elf-nm -n $PRG.elf0 | grep -i ' [tT] ' > $O/uqm.sym
cat > $O/pon.ini <<E
profile on
b pc = $6 :once :trace :file $O/poff.ini
E
printf "profile cycles 8000\nprofile callers 120\n" > $O/poff.ini
cat > $O/pstart.ini <<E
symbols $O/uqm.sym $TB $TB $TB
b pc = $4 ${5:+:$5} :once :trace :file $O/pon.ini
E
HPARSE=$O/pstart.ini START_T=600 $D/autoplay/strun.sh $3 $O ${T:-900} | tail -1
grep -a "^0x" $O/hatari.log > $O/prof.txt
cp $O/uqm.sym /tmp/uqm.sym
grep -a -A2 'used cycles' $O/hatari.log | head -3
python3 -I $D/profsum.py $O/prof.txt ${TOP:-40}
