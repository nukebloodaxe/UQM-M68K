#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# build-libs.sh - build libcmini (and crt0) into tc/lib with m68k-elf-gcc
set -e
TC=$(cd $(dirname $0); pwd)
source $TC/env.sh
mkdir -p $TC/lib $TC/build/cmini
F="-m68000 -Os -fomit-frame-pointer -fno-pic -nostdinc -I$TC/cmini/include -I$GI -D__MINT__"
for f in $TC/cmini/sources/*.c $TC/cmini/sources/*.S; do
  o=$TC/build/cmini/$(basename ${f%.*}).o
  m68k-elf-gcc $F -c $f -o $o 2>/dev/null || echo "skip $(basename $f)"
done
rm -f $TC/lib/libcmini.a
m68k-elf-ar rcs $TC/lib/libcmini.a $(ls $TC/build/cmini/*.o | grep -v "crt0\|minicrt0")
cp $TC/build/cmini/crt0.o $TC/lib/
echo "libs built in $TC/lib (libgcc: $LIBGCC68)"
