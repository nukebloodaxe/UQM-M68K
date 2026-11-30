#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# hdebug.sh GAMEDIR PRG SECS : run until a CPU exception, then dump regs + disasm
G=$(cd $1; pwd); P=$2; S=$3; shift 3
ROM=${ROM:-/home/claude/rom/tos162us.img}
( sleep $S; printf 'r\nd pc\nm a7 64\nq\n'; sleep 2 ) | SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL $((S+10)) hatari --machine ste --memsize 4096 \
  --tos "$ROM" --harddrive "$G" --gemdos-drive c --auto "C:\\$P" \
  --fast-forward on --sound off --statusbar off --confirm-quit false \
  --debug-except bus,address,illegal,zerodiv,chk,trapv,privilege "$@" > hdebug.log 2>&1
grep -v "^$" hdebug.log | tail -60
