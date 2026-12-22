#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# dharkstar.sh PRG OUT SCRIPT ["FLAGS"] - (stage 85) strun.sh on a model of
# DharkStar's 1040STE: hatari-slow with the CPU at half speed for 40 of
# every 83 cycles, only while an ACSI transfer moves bytes, each read
# taking 1.5 ms + 1.9 us a byte before its INT (his logs' figures).
#   GAME=folder  the packs (with SPEECH/ for the talks)
#   IMG=file     an ACSI disk image whose first partition holds the same
#                packs in its root (tools/mkacsi.py); one a running
#                emulator - two on one image and the second never starts
#   ACSI=1500,1900[,130]  latency us, ns a byte[, every nth read never ends]
# FLAGS "MODS.TST" = Music and Modules, "MODS6.TST" = Modules 6 kHz.
# Stage 83 in it: 4004 frames chained, 104,202 splits; his log: 4082, 98,714.
[ -n "$3" ] || { echo "usage: IMG=disk.img GAME=folder dharkstar.sh PRG OUT SCRIPT [FLAGS]"; exit 1; }
D=$(cd $(dirname $0); pwd)
export SPEECH=1 HATARI=hatari-slow HATARI_CPU_BURST=83,40 HATARI_ACSI=${ACSI:-1500,1900}
export HARGS="--acsi 0=${IMG:?an ACSI image}"
PRG=$1 FLAGS="ACSITEST.TST $4" bash $D/strun.sh $3 $2 ${T:-900}
