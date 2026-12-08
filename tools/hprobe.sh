#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# hprobe.sh NAME SECS VBL [hatari args] - (stage 55) one start-up probe:
# a fresh folder /tmp/pr/NAME from game/ (UQM.PAK, MUSIC.PAK, SAVE, TEAMS)
# with port/dist/UQM.PRG (PRG=other), env FILES="A.TST B.TST" (test hooks
# touched), PREP="shell" (run in the folder first: rm, truncate...), then
# hrun.sh's screenshot at VBL n -> /tmp/pr/NAME.png and UQM.LOG's start
# lines. Examples (stage 55's checks):
#   hprobe.sh mem2 80 2400 --memsize 2048        (refused: needs 4 MB)
#   PREP="rm UQM.PAK" hprobe.sh nopak 80 2400     (UQM.PAK not found)
#   PREP="truncate -s 20000000 UQM.PAK" hprobe.sh trpak 80 2400
#   PREP="truncate -s 2000000 MUSIC.PAK" hprobe.sh trmus 80 2600
#   PREP="rm -r SAVE TEAMS" hprobe.sh nosave 90 2600 (both made again)
#   FILES=MEDRES.TST hprobe.sh medres 90 2600     (a medium-res desktop)
#   FILES=CRASHT.TST hprobe.sh crash 100 3500     (the crash handler)
#   hprobe.sh prot 90 2600 --protect-hd on        (a write-protected disk)
# The title is at about VBL 2400; a refusal waits for a key from ~VBL 1600.
D=$(cd $(dirname $0); pwd)
N=$1; S=$2; V=$3; shift 3
R=/tmp/pr/$N; rm -rf $R; mkdir -p $R
for f in UQM.PAK MUSIC.PAK SAVE TEAMS; do
  [ -e $D/../game/$f ] && cp -r $D/../game/$f $R/; done
cp ${PRG:-$D/../port/dist/UQM.PRG} $R/UQM.PRG
for f in $FILES; do touch $R/$f; done
(cd $R && eval "$PREP")
(cd $R && $D/hrun.sh $R UQM.PRG $S $V /tmp/pr/$N.png "$@" >/dev/null 2>&1)
echo "== $N: /tmp/pr/$N.png"
grep -aE "machine:|start:|Fatal|incomplete|damaged|crash:|sound: (MUSIC|no )" \
  $R/UQM.LOG 2>/dev/null | head -12
true
