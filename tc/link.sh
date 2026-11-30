#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# link.sh OUT.PRG objs... : link with libcmini + 68000 libgcc and convert to TOS PRG
set -e
D=$(cd $(dirname $0); pwd); OUT=$1; shift
source $D/env.sh; LD="m68k-elf-ld -T $D/tos.ld -nostdlib --gc-sections --no-warn-rwx-segments -z noexecstack"
$LD --defsym BASE=0 -Map $OUT.map $D/lib/crt0.o "$@" $D/lib/libcmini.a $LIBGCC68 $D/lib/libcmini.a -o $OUT.elf0
$LD --defsym BASE=0x1000000 $D/lib/crt0.o "$@" $D/lib/libcmini.a $LIBGCC68 $D/lib/libcmini.a -o $OUT.elf1
python3 -I $D/../tools/elf2prg.py $OUT $OUT.elf0 $OUT.elf1 0x1000000
rm -f $OUT.elf1
