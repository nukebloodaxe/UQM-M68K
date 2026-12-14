#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# icdrun.sh IMG OUTDIR [TIMEOUT] - (stage 62) the game under a real hard
# disk driver: Hatari boots a floppy whose AUTO folder holds ICD's
# ICDBOOT.PRG (env ICDBOOT, default /tmp/icd/icdp655a/AUTO/ICDBOOT.PRG),
# the driver finds IMG on ACSI target 0 as C:, and the game runs from C:\
# (its own GEMDOS drive is an empty folder after the ACSI
# partitions: --gemdos-drive skip) - started by tools/icdrun/ZRUN.PRG, in
# the floppy's AUTO folder after the driver (Hatari's --auto does not fire
# on a floppy boot). IMG is made by tools/mkacsi.py --atari
# with the game folder in its root (AUTOPLAY.TXT and the test hooks too).
# The run ends when C:\DUMPS.TXT says "== quit" (read from the image with
# mtools) or after TIMEOUT wall seconds; OUTDIR gets DUMPS.TXT, UQM.LOG
# (and UQMOLD.LOG), screenshots of Hatari's window at the end (ROM, env
# HARGS: more Hatari options; START=sector: the partition, default 2048).
D=$(cd $(dirname $0); pwd)
IMG=$(readlink -f $1); O=$(mkdir -p $2 && readlink -f $2); T=${3:-600}
ROM=${ROM:-/home/claude/rom/tos162us.img}
ICDBOOT=${ICDBOOT:-/tmp/icd/icdp655a/AUTO/ICDBOOT.PRG}
OFF=$(( ${START:-2048} * 512 ))
export MTOOLS_SKIP_CHECK=1
A=$O/boot.st; rm -f $A
[ -f $D/icdrun/ZRUN.PRG ] || $D/icdrun/build.sh >/dev/null
mformat -i $A -C -f 720 :: && mmd -i $A ::/AUTO && mcopy -i $A "$ICDBOOT" ::/AUTO/ \
  && mcopy -i $A $D/icdrun/ZRUN.PRG ::/AUTO/ || exit 1
E=$O/gd; rm -rf $E; mkdir -p $E
mdel -i "$IMG@@$OFF" ::/DUMPS.TXT 2>/dev/null
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy hatari --machine ste --memsize 4096 \
  --tos "$ROM" --disk-a $A --acsi 0="$IMG" --harddrive $E --gemdos-drive skip \
  --fast-forward on --sound off --statusbar off \
  --confirm-quit false --conout 2 $HARGS > $O/hatari.log 2>&1 &
H=$!; t0=$(date +%s)
while kill -0 $H 2>/dev/null; do
  sleep 3
  mtype -i "$IMG@@$OFF" ::/DUMPS.TXT 2>/dev/null | grep -q "^== quit" && { sleep 2; break; }
  [ $(( $(date +%s) - t0 )) -ge $T ] && { echo "TIMEOUT"; break; }
done
kill -9 $H 2>/dev/null; wait $H 2>/dev/null
for f in DUMPS.TXT UQM.LOG UQMOLD.LOG; do mcopy -o -i "$IMG@@$OFF" ::/$f $O/$f 2>/dev/null; done
for s in $(mdir -b -i "$IMG@@$OFF" :: 2>/dev/null | grep -i '\.SHT$'); do
  b=$(basename $s); mcopy -o -i "$IMG@@$OFF" "$s" $O/$b && python3 -I $D/autoplay/shot2png.py $O/$b $O/${b%.SHT}.png; done
echo "icd run: $(( $(date +%s) - t0 )) s"; tail -2 $O/DUMPS.TXT 2>/dev/null
