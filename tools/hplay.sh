#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# hplay.sh GAMEDIR PRG SCRIPT [hatari args]
# Script lines:  wait <sec>  |  key <scancode> [hold_sec]  |  down <sc>  |  up <sc>
#                shot <file.png>  |  # comment
# Runs Hatari headless (fast-forward) with GAMEDIR as C:, autostarts PRG.
G=$(cd $1; pwd); P=$2; S=$3; shift 3
ROM=${ROM:-/home/claude/rom/tos162us.img}
F=/tmp/hplay_fifo_$$
rm -f $F
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy hatari --machine ste --memsize 4096 \
  --tos "$ROM" --harddrive "$G" --gemdos-drive c --auto "C:\\$P" \
  --fast-forward ${FF:-on} --sound off --statusbar off --confirm-quit false \
  --cmd-fifo $F "$@" > hplay.log 2>&1 < <(sleep 100000) &
H=$!
for i in $(seq 1 50); do [ -p $F ] && break; sleep 0.1; done
send() { echo "$1" > $F; }
while read -r cmd a b; do
  [ "$cmd" = send ] && { send "$a $b"; continue; }
  case "$cmd" in
    wait) sleep $a ;;
    # (stage 20) Hatari takes a one-character argument as a character:
    # "1" was the key 1, not Esc - scancodes below 10 go as two digits
    key) [ ${#a} = 1 ] && a=0$a
         send "hatari-event keydown $a"; sleep ${b:-0.3}; send "hatari-event keyup $a"; sleep 0.2 ;;
    down) send "hatari-event keydown $a" ;;
    up) send "hatari-event keyup $a" ;;
    shot) send "hatari-option --fast-forward off"; sleep 0.6
          send "hatari-debug screenshot $(realpath -m $a)"; sleep 0.4
          send "hatari-option --fast-forward ${FF:-on}"; echo "shot $a" ;;
    send) send "$a $b" ;;
    ff) FF=$a; send "hatari-option --fast-forward $a" ;;
    ""|\#*) ;;
  esac
done < "$S"
kill -9 $H 2>/dev/null; rm -f $F
