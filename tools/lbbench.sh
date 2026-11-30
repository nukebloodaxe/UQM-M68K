#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# lbbench.sh PRG OUT : (stage 25) the last battle benchmark - autoplay
# b_lastbat.txt (s03's save -> the Sa-Matra -> 1500 frames of "fight",
# ends with "FAIL: fight", as meant) on PRG; prints UQM.LOG's tprof line
# for DoBattle (ms a frame of pure work, 8 MHz, autoplay overhead ~10 ms
# included) and the comparison with the oracle's dumps (run it once:
# SAVES=... autoplay/oracle.sh autoplay/b_lastbat.txt /tmp/ap/b_lastbat/o).
# env SAVES (default the oracle's s03 save in /tmp/ap_o).
D=$(cd $(dirname $0); pwd)
SAVES=${SAVES:-/tmp/ap_o/s03_starbase/home/.uqm/save}
PRG=$(readlink -f $1) SAVES=$SAVES $D/autoplay/strun.sh $D/autoplay/b_lastbat.txt $2 3000 > /dev/null
echo "$(grep 'tprof: DoBattle' $2/UQM.LOG | cut -c8-) | $(python3 -I $D/autoplay/apcmp.py /tmp/ap/b_lastbat/o/dumps.txt $2/DUMPS.TXT | head -1)"
