#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# dharkstar.sh PRG OUT SCRIPT ["FLAGS"] - (stage 85) strun.sh on a model of
# DharkStar's 1040STE: hatari-slow with the CPU at ~52 % while an ACSI
# transfer moves bytes, each read answered after 7.7-8.6 ms - one that goes
# straight on from the last (within 50 ms) after 1.2-3.8 ms - then 0.62 us a
# byte (~5 lines a sector). (Stage 90: from stage 89's own measurements on
# his STE, UQM.LOG "the drive".) (Stage 89, from his stage 83-88 logs: his CPU's
# waits with the DMA counter standing / moving, his reads' times. Stages 85
# - 88 had 1.5 ms + 1.9 us a byte and a CPU at 76 %: stage 88 looked clean
# there and was a "graphical disaster" on his STE. Check a new model against
# a log of a build he has run before believing it.)
#   GAME=folder  the packs (with SPEECH/ for the talks)
#   IMG=file     an ACSI disk image whose first partition holds the same
#                packs in its root (tools/mkacsi.py); one a running
#                emulator - two on one image and the second never starts
#   ACSI=7700,620,0,900  answer us, ns a byte, every nth read never ends
#                (0: none), + 0..us at random
#   HATARI_ACSI_SWALLOW=1 with a third figure of ACSI over 0: after a read
#                that never ends the drive takes the next command for
#                nothing ("ACSI: a command swallowed" in hatari.log)
#   HATARI_ACSI_BUSY=8,1500000 (stage 91) after every 8th disk write the
#                drive saves for 1.5 s (his: up to 3.4): a read then gets
#                its bytes and no end signal, and a command before that end
#                loses the write - "a write lost" in hatari.log, which must
#                never show; HATARI_ACSI_WRLOG=1 lists the writes
#   MIX=40,20    (stage 91) of the reads that go straight on 40 % so quick,
#                20 % after 5.1-6.4 ms, the others as any
#   HATARI_ACSI_ODD=90 (stage 92, set here) of the reads that go on from one
#                of the last four within 200 ms, 90 % are quick too. 90: as
#                many reads without room as in his Pack log (~500), but too
#                many quick streams (his: none); 60: the drive's answers
#                right, only ~270 without room
#   HATARI_ACSI_GLITCH=15 every 15th read's end signal comes in the middle
#                and is none ("status 255" in his stage 91 logs);
#                =60,15000: for 15 ms, the read is then lost
# FLAGS "MODS.TST" = Music and Modules, "MODS6.TST" = Modules 6 kHz.
# st_cmd in it, late splits in two talks: stage 87 14, stage 88 2532 (his
# logs: 41, 551); borders lost 93, 78 (79, 90).
[ -n "$3" ] || { echo "usage: IMG=disk.img GAME=folder dharkstar.sh PRG OUT SCRIPT [FLAGS]"; exit 1; }
D=$(cd $(dirname $0); pwd)
export HATARI_ACSI_ODD=${HATARI_ACSI_ODD-90}
export SPEECH=1 HATARI=hatari-slow HATARI_CPU_BURST=83,79 HATARI_ACSI=${ACSI:-7700,620,0,900} HATARI_ACSI_SEQ=${SEQ-1200,2600} HATARI_ACSI_MIX=${MIX-40,20}
export HARGS="--acsi 0=${IMG:?an ACSI image}"
PRG=$1 FLAGS="ACSITEST.TST $4" bash $D/strun.sh $3 $2 ${T:-900}
