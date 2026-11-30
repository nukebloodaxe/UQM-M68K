#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# hcrash.sh GAMEDIR PRG SECS : run; on a CPU exception enter the debugger,
# dump registers + 256 bytes of stack, and map candidate return addresses.
G=$(cd $1; pwd); P=$2; S=$3
ROM=${ROM:-/home/claude/rom/tos162us.img}
D=$(cd $(dirname $0); pwd)
printf 'setopt -D\n' > /tmp/hcrash_hit.ini
printf 'b VBL = 900 :once :trace :file /tmp/hcrash_hit.ini\n' > /tmp/hcrash_start.ini
( sleep $S; printf 'r\nm a7 256\nq\n'; sleep 3 ) | SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL $((S+10)) hatari --machine ste --memsize 4096 \
  --tos "$ROM" --harddrive "$G" --gemdos-drive c --auto "C:\\$P" \
  --fast-forward on --sound off --statusbar off --confirm-quit false --parse /tmp/hcrash_start.ini \
  --debug-except address,illegal,zerodiv,chk,trapv,privilege > hcrash.log 2>&1
grep -E "^(D0|A0|D4|A4|PC|SR)|Address Error|Bus Error|Illegal" hcrash.log | head -12
BASE=$(cat /tmp/uqm.base 2>/dev/null || echo 0x12576)
for w in $(grep -E "^[0-9a-f]{8}:" hcrash.log | cut -d: -f2 | tr -s ' ' '\n' | grep -E "^[0-9a-f]{4}$" | paste -d'' - - ); do
  v=$((0x$w)); if [ $v -gt $((BASE)) ] && [ $v -lt $((BASE+0xc0000)) ]; then printf "%x " $v; $D/addr2sym.sh $v $BASE | head -1; fi
done | head -20
