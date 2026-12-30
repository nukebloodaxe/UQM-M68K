#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# strun.sh SCRIPT OUTDIR [TIMEOUT] - run an autoplay script on the STE build in
# Hatari (fast-forward, TOS 1.62, 4 MB): OUTDIR gets a game folder (UQM.PRG
# copied, packs linked, AUTOPLAY.TXT, VLEN.TXT), the run stops when
# DUMPS.TXT says "== quit" (or after TIMEOUT wall seconds). Then: DUMPS.TXT,
# UQM.LOG, NAME.SHT -> NAME.png. env GAME (folder with UQM.PRG/UQM.PAK/
# MUSIC.PAK, default ../../game), PRG, ROM, VLEN, SAVES (folder of saves),
# CFG (UQM.CFG), FLAGS ("X.TST Y.TST": test flags), FIFO (see below)
D=$(cd $(dirname $0); pwd)
S=$(readlink -f $1); O=$(mkdir -p $2 && readlink -f $2); T=${3:-600}
GAME=$(readlink -f ${GAME:-$D/../../game}); ROM=${ROM:-/home/claude/rom/tos162us.img}
G=$O/g; rm -rf $G; mkdir -p $G/SAVE $G/TEAMS
cp ${PRG:-$GAME/UQM.PRG} $G/UQM.PRG
for p in UQM.PAK MUSIC.PAK MUSIC3DO.PAK MAINMENU.PAK SURF.PAK MODULES.PAK; do [ -f $GAME/$p ] && ln -s $GAME/$p $G/$p; done
cp $GAME/TEAMS/* $G/TEAMS/ 2>/dev/null
[ -n "$SPEECH" ] && [ -d $GAME/SPEECH ] && ln -s $GAME/SPEECH $G/SPEECH
[ -n "$SAVES" ] && cp $SAVES/* $G/SAVE/
[ -n "$MELEECFG" ] && cp $MELEECFG $G/MELEE.CFG	# (stage 97) both teams
[ -n "$CFG" ] && cp $CFG $G/UQM.CFG
cp ${VLEN:-$D/VLEN.TXT} $G/VLEN.TXT 2>/dev/null
for f in $FLAGS; do touch $G/$f; done
tr -d '\r' < $S | sed 's/$/\r/' > $G/AUTOPLAY.TXT
# DEBUG="cmds": Hatari's debugger on a CPU exception runs these (";" between
# commands, e.g. DEBUG="c;r;m a2 64": the first stop is TOS probing memory at
# boot, so start with c), output in hatari.log; HPARSE=file: a
# debugger script run at start (breakpoints, watchpoints)
IN=/dev/null; EXTRA=()
if [ -n "$DEBUG" ]; then IN=$O/dbg.in; echo "$DEBUG" | tr ';' '\n' > $IN; echo q >> $IN
  EXTRA=(-D --debug-except bus,address,illegal,zerodiv,chk,trapv,privilege); fi
[ -n "$HPARSE" ] && EXTRA+=(--parse "$HPARSE")
# (stage 50) HTRACE="gemdos": Hatari's trace classes, into hatari.log
[ -n "$HTRACE" ] && EXTRA+=(--trace "$HTRACE")
# (stage 61) HARGS: more Hatari options (e.g. --acsi 0=disk.img)
[ -n "$HARGS" ] && EXTRA+=($HARGS)
# FIFO=path: Hatari's command fifo (echo "hatari-debug r" > path while it
# runs: registers into hatari.log - e.g. the PC of a hang)
[ -n "$FIFO" ] && { rm -f "$FIFO"; EXTRA+=(--cmd-fifo "$FIFO"); }
# (stage 71) HATARI=binary: another Hatari (e.g. the 4 MHz one: HATARI=hatari-slow HATARI_CPU_DIV=2)
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ${HATARI:-hatari} --machine ste --memsize 4096 \
  --tos "$ROM" --harddrive "$G" --gemdos-drive c --auto 'C:\UQM.PRG' \
  --fast-forward on --sound off --statusbar off --confirm-quit false --conout 2 \
  "${EXTRA[@]}" > $O/hatari.log 2>&1 < $IN &
H=$!; t0=$(date +%s)
while kill -0 $H 2>/dev/null; do
  sleep 2
  if grep -q "^== quit" $G/DUMPS.TXT 2>/dev/null; then sleep 1; break; fi
  [ $(( $(date +%s) - t0 )) -ge $T ] && { echo "TIMEOUT"; break; }
  [ ! -f $G/DUMPS.TXT ] && [ $(( $(date +%s) - t0 )) -ge ${START_T:-120} ] && { echo "NO SCRIPT START"; break; }
done
kill -9 $H 2>/dev/null; wait $H 2>/dev/null
cp $G/DUMPS.TXT $O/DUMPS.TXT 2>/dev/null; cp $G/UQM.LOG $O/UQM.LOG 2>/dev/null
for s in $G/*.SHT; do [ -f "$s" ] && python3 -I $D/shot2png.py "$s" $O/$(basename ${s%.SHT}).png; done
echo "st run: $(( $(date +%s) - t0 )) s"; tail -2 $O/DUMPS.TXT 2>/dev/null
