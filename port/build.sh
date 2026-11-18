#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# build.sh - build UQM.PRG for the Atari STE
# usage: ./build.sh [-j N]
set -e
cd $(dirname $0)
source ../tc/env.sh
CFLAGS="${OPT:--O2} -fomit-frame-pointer -w -DNDEBUG -include assert.h -DHAVE_CONFIG_H -I. -Iuqm"
OBJ=$(pwd)/obj
mkdir -p $OBJ
cd src
LIST=$( (find uqm -name '*.c' | grep -v netplay; printf "%s\n" uqm.c options.c port.c;
  for d in callback decomp graphics heap input list log math md5 memory resource strings task time; do
    find libs/$d -name '*.c' | grep -v "/sdl/\|opengl\|_win\|pthread\|msgbox_macosx"; done;
  echo libs/uio/charhashtable.c; ls atari/*.c) | sort -u)
JOBS=${JOBS:-8}
compile() {
  s=$1; o=$OBJ/$(echo ${s%.c} | tr / _).o
  if [ ! -f $o ] || [ $s -nt $o ] || [ -n "$FORCE" ]; then
    extra=""; case $s in regex/*) extra="-Iregex -DMB_CUR_MAX=1";; esac
    $CC68 $CFLAGS $extra -c $s -o $o || { echo "FAILED: $s"; return 1; }
  fi
}
export -f compile; export CC68 CFLAGS OBJ
rm -f ../dist/UQM.PRG   # (a failed build must not leave the old one)
echo "$LIST" | xargs -P $JOBS -I{} bash -c 'compile {}'
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_hw.o atari/hw.s || exit 1
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_ablit.o atari/ablit.s || exit 1
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_astamp.o atari/astamp.s || exit 1
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_alogic.o atari/alogic.s || { echo "FAILED: alogic.s"; exit 1; }
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_asnd.o atari/asnd.s || { echo "FAILED: asnd.s"; exit 1; }
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_aplan.o atari/aplan.s || { echo "FAILED: aplan.s"; exit 1; }
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_alsurf.o atari/alsurf.s || { echo "FAILED: alsurf.s"; exit 1; }
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_amisc.o atari/amisc.s || { echo "FAILED: amisc.s"; exit 1; }
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_asurfs.o atari/asurf.s || { echo "FAILED: asurf.s"; exit 1; }
OBJS=$(for s in $LIST; do echo $OBJ/$(echo ${s%.c} | tr / _).o; done)
cd ..
mkdir -p dist
../tc/link.sh dist/UQM.PRG $OBJS $OBJ/atari_hw.o $OBJ/atari_ablit.o $OBJ/atari_astamp.o $OBJ/atari_alogic.o $OBJ/atari_asnd.o $OBJ/atari_aplan.o $OBJ/atari_alsurf.o $OBJ/atari_amisc.o $OBJ/atari_asurfs.o 2>&1 | grep -v "GNU-stack\|deprecated\|RWX" || true
