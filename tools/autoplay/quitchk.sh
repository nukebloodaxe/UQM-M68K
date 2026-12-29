#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# quitchk.sh PRG [GAME] (stage 95) - the main menu's Quit, as a player does
# it, back to the desktop: the game must end with Pterm(0) and no bus error
# after its last Super call. Stages 91-94 bombed there and no session saw it
# (they stop at "== quit", before the program has ended). env ROM, OUT
P=$(readlink -f ${1:?PRG}); D=$(cd $(dirname $0); pwd); GAME=$(readlink -f ${2:-$D/../../game})
O=${OUT:-/tmp/quitchk}; rm -rf $O; mkdir -p $O/g/SAVE $O/g/TEAMS; G=$O/g
for f in $GAME/*.PAK; do ln -s $f $G/; done; cp $P $G/UQM.PRG
printf 'until DoRestart\r\nwait 100\r\npress up\r\nwait 30\r\npress select\r\nwait 100000\r\n' > $G/AUTOPLAY.TXT
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy hatari --machine ste --memsize 4096 \
  --tos ${ROM:-/home/claude/rom/tos162us.img} --harddrive $G --gemdos-drive c --auto 'C:\UQM.PRG' \
  --fast-forward on --sound off --confirm-quit false --trace gemdos > $O/hatari.log 2>&1 < /dev/null &
H=$!
for i in $(seq 1 ${T:-120}); do sleep 1; grep -aq "0x4C Pterm\|0x00 Pterm0" $O/hatari.log && break; done
sleep 1; kill -9 $H 2>/dev/null; wait $H 2>/dev/null
E=$(grep -a "0x4C Pterm\|0x00 Pterm0" $O/hatari.log | tail -1); B=$(grep -a "Bus error\|Address error" $O/hatari.log | tail -1)
echo "end: ${E:-none}"
case "$E" in *"Pterm(0)"*|*Pterm0*) echo "quit OK";; *) echo "quit FAILED: $B"; exit 1;; esac
