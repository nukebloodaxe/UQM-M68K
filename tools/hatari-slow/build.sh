#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# build.sh - (stage 71) Hatari 2.4.1 with a slowed CPU: /usr/local/bin/hatari-slow.
# With env HATARI_CPU_DIV=2 every CPU cycle it counts is doubled - a 68000
# at 4 MHz on an 8 MHz STE's bus, video, MFP and DMA (the FDC / ACSI DMA's
# own bus cycles and the BLiTTER's are not scaled). Without the variable it
# is Hatari as packaged. The patch (cpu-div.patch) scales M68000_AddCycles,
# M68000_AddCyclesWithPairing (no pairing while slowed) and
# M68000_AddCycles_CE; fdc.c's DMA FIFO cycles use the unscaled
# M68000_AddCycles_CE_raw. Within an instruction (CE mode's currcycle) the
# position is not scaled: a register read lands at most ~16 cycles early.
# (stage 82) HATARI_CPU_BURST=83,40: the CPU at half speed for 40 of every 83
# cycles - a DMA's 16-byte bursts taking ~half the bus (DharkStar's STE: 48 %).
# (stage 85) HATARI_ACSI=1500,1900[,130]: an ACSI read takes 1500 us + 1900 ns
# a byte before its INT (GPIP bit 5), the burst slowdown only while its bytes
# move, every 130th read never ends. tools/autoplay/dharkstar.sh sets it all.
# (stage 89) HATARI_ACSI=6800,650,0,2500: us, ns a byte, lose every nth (0:
# none), + 0..us at random; the read's INT also as an MFP interrupt, at its
# end. BURST=83,79 is a CPU at ~52 %: 83,40 was 76 % (x2 for the length, not
# stopped for it) - with the drive's answer at 1.5 ms and 15 lines a sector
# it hid what stage 88 did on DharkStar's STE.
# Use: HATARI=hatari-slow HATARI_CPU_DIV=2 tools/autoplay/strun.sh ...
# Needs deb-src (HANDOFF "Build from scratch") and apt-get build-dep hatari.
set -e
D=$(cd $(dirname $0); pwd)
W=${W:-/tmp/hslow}; rm -rf $W; mkdir -p $W; cd $W
apt-get source hatari >/dev/null
cd hatari-2.4.1+dfsg
patch -p1 < $D/cpu-div.patch
patch -p1 < $D/cpu-burst.patch	# (stage 82) env HATARI_CPU_BURST=per,len: x2 for len of every per cycles
patch -p1 < $D/acsi-model.patch	# (stage 85) env HATARI_ACSI=us,ns a byte[,n]: reads take time, the burst only while bytes move
patch -p1 < $D/acsi-model-2.patch	# (stage 89) the drive's answer spread, its INT on time
patch -p1 < $D/acsi-model-3.patch	# (stage 90) HATARI_ACSI_SEQ, _SWALLOW, the DMA counter moves
patch -p1 < $D/acsi-model-4.patch	# (stage 91) HATARI_ACSI_MIX, _BUSY, _WRLOG
patch -p1 < $D/acsi-model-5.patch	# (28 Dec) HATARI_ACSI_ODD
patch -N -r - -p1 < $D/acsi-model-6.patch || true	# (stage 92) ODD: only reads that go on from one of the last four within 200 ms; HATARI_ACSI_GLITCH=n[,us]
patch -p1 < $D/joyraw.patch	# (stage 98) HATARI_JOYRAW=file: both ports' raw lines (a mouse in port 0)
mkdir -p b; cd b
cmake .. -DCMAKE_BUILD_TYPE=Release > cmake.log
make -j$(nproc) hatari > make.log
cp src/hatari /usr/local/bin/hatari-slow
echo "hatari-slow built (HATARI_CPU_DIV=2: a 4 MHz CPU)"
