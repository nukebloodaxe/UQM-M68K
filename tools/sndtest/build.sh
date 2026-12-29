#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# build.sh [URQUAN.SPK] (stage 95): SNDTEST.PRG. A 6258 Hz speech pack makes
# speech.bin (4 s of it), which is kept here for the next build.
set -e
D=$(cd $(dirname $0); pwd); cd $D
[ -n "$1" ] && python3 -I mkdata.py "$1" speech.bin
vasmm68k_mot -quiet -m68000 -no-opt -Ftos -o SNDTEST.PRG sndtest.s
ls -l SNDTEST.PRG
