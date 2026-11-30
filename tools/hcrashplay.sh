#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# hcrashplay.sh GAMEDIR PRG SCRIPT : like hplay.sh, Hatari stops at a CPU exception; afterwards dumps registers
G=$(cd $1; pwd); P=$2; S=$3
ROM=${ROM:-/home/claude/rom/tos162us.img}
F=/tmp/hcp_fifo; I=/tmp/hcp_in; rm -f $F $I; mkfifo $I
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy hatari --machine ste --memsize 4096 \
  --tos "$ROM" --harddrive "$G" --gemdos-drive c --auto "C:\\$P" \
  --fast-forward on --sound off --statusbar off --confirm-quit false \
  --debug-except bus,address,illegal,zerodiv,chk,trapv,privilege \
  --cmd-fifo $F < $I > /tmp/hcp.log 2>&1 &
H=$!
exec 3>$I
for i in $(seq 1 50); do [ -p $F ] && break; sleep 0.1; done
send() { echo "$1" > $F; }
while read -r cmd a b; do
  case "$cmd" in
    wait) sleep $a ;;
    key) send "hatari-event keydown $a"; sleep ${b:-0.3}; send "hatari-event keyup $a"; sleep 0.2 ;;
    ff) send "hatari-option --fast-forward $a" ;;
  esac
done < "$S"
printf 'r\nd pc\nm a7 128\n' >&3; sleep 2; printf 'q\n' >&3; sleep 1
kill -9 $H 2>/dev/null; exec 3>&-
grep -v "^$" /tmp/hcp.log | tail -45
