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
    # (stage 53) cold code - the conversations' scripts, menus, save / load,
    # for size: -Os (~110 KB less text, the heap at start
    # that much bigger); NOOS=1: everything -O2 as before
    cf="$CFLAGS"
    if [ -z "$NOOS" ]; then case $s in uqm/comm/*|uqm/setupmenu.c|uqm/gameopt.c|uqm/load.c|uqm/save.c|uqm/intro.c|uqm/credits.c|uqm/restart.c|uqm/fmv.c|uqm/starbase.c|uqm/shipyard.c|uqm/outfit.c|uqm/supermelee/loadmele.c|uqm/supermelee/meleesetup.c|uqm/supermelee/pickmele.c|uqm/supermelee/melee.c|uqm/planets/report.c|uqm/planets/devices.c|uqm/planets/roster.c|uqm/planets/cargo.c|uqm/cons_res.c|uqm/gameev.c|uqm/encount.c|uqm/uqmdebug.c|uqm/demo.c|uqm/build.c|uqm/planets/generate/*|uqm/globdata.c|uqm/setup.c|uqm/init.c|uqm/starcon.c|uqm/commglue.c|atari/adiag.c|atari/adisk.c)
      cf="$(echo "$CFLAGS" | sed 's/-O2/-Os/')";; esac; fi
    $CC68 $cf $extra -c $s -o $o || { echo "FAILED: $s"; return 1; }
  fi
}
export -f compile; export CC68 CFLAGS OBJ NOOS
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
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_adisks.o atari/adisk.s || { echo "FAILED: adisk.s"; exit 1; }
# (stage 73) the module replay (Iron Seed's, a mono mixer)
vasmm68k_mot -Felf -m68000 -quiet -Iatari -o $OBJ/atari_amod.o atari/amod.s || { echo "FAILED: amod.s"; exit 1; }
vasmm68k_mot -Felf -m68000 -quiet -Iatari -o $OBJ/atari_atile.o atari/atile.s || { echo "FAILED: atile.s"; exit 1; }
# (stage 76) gcc's multiply / divide helpers, ahead of libgcc's
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_alibgcc.o atari/alibgcc.s || { echo "FAILED: alibgcc.s"; exit 1; }
# (stage 78) game logic loops by hand
vasmm68k_mot -Felf -m68000 -quiet -o $OBJ/atari_agame.o atari/agame.s || { echo "FAILED: agame.s"; exit 1; }
OBJS=$(for s in $LIST; do echo $OBJ/$(echo ${s%.c} | tr / _).o; done)
cd ..
mkdir -p dist
../tc/link.sh dist/UQM.PRG $OBJS $OBJ/atari_hw.o $OBJ/atari_ablit.o $OBJ/atari_astamp.o $OBJ/atari_alogic.o $OBJ/atari_asnd.o $OBJ/atari_aplan.o $OBJ/atari_alsurf.o $OBJ/atari_amisc.o $OBJ/atari_asurfs.o $OBJ/atari_adisks.o $OBJ/atari_amod.o $OBJ/atari_atile.o $OBJ/atari_alibgcc.o $OBJ/atari_agame.o 2>&1 | grep -v "GNU-stack\|deprecated\|RWX" || true
