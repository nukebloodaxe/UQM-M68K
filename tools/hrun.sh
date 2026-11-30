#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# hrun.sh GAMEDIR PRG SECS [VBL SHOT.png] [extra hatari args]
# Boots STE (TOS 1.62, 4 MB) with GAMEDIR as C:, autostarts C:\PRG, runs SECS
# wall seconds (fast-forward), optional screenshot at VBL n. Console -> hrun.log
G=$(cd $1; pwd); P=$2; S=$3; shift 3
D=$(cd $(dirname $0); pwd); ROM=${ROM:-/home/claude/rom/tos162us.img}
EXTRA=()
if [ -n "$1" ] && [ -n "$2" ] && [[ "$2" == *.png ]]; then
  V=$1; OUT=$(realpath -m $2); shift 2; rm -f "$OUT"
  printf 'b VBL = %s :quiet :file /tmp/hit_%s.ini\n' "$V" $$ > /tmp/start_$$.ini
  printf 'screenshot %s\n' "$OUT" > /tmp/hit_$$.ini
  EXTRA=(--parse /tmp/start_$$.ini)
fi
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL $S hatari --machine ste --memsize 4096 \
  --tos "$ROM" --harddrive "$G" --gemdos-drive c --auto "C:\\$P" \
  --fast-forward on --sound off --statusbar off --confirm-quit false --conout 2 \
  "${EXTRA[@]}" "$@" > hrun.log 2>&1 < <(sleep $((S+5)))
rm -f /tmp/start_$$.ini /tmp/hit_$$.ini
[ -n "$OUT" ] && { [ -s "$OUT" ] && echo "shot $OUT" || echo "no shot"; }
true
