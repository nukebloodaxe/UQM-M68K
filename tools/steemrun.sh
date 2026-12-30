#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# steemrun.sh SCRIPT OUTDIR [TIMEOUT] - (stage 63) run an autoplay script on
# the STE build in Steem SSE 4.2.1 (Linux build, headless on Xvfb): the
# emulator David plays in, whose MFP / CPU timing is not Hatari's. OUTDIR
# gets a game folder (C:, Steem's GEMDOS drive: UQM.PRG copied, packs
# linked, AUTO\ZRUN.PRG - tools/icdrun - which runs C:\UQM.PRG at boot),
# Steem's own folder copy with its steem.ini, and after "== quit":
# DUMPS.TXT, UQM.LOG. Real time (Steem runs the STE at its own speed).
# env STEEM (the unpacked Steem.SSE.4.2.1.Linux64 folder), GAME (folder
# with UQM.PRG / UQM.PAK / packs), PRG, TOS (default Steem's own tos.img -
# TOS 2.06; David's 1.62 image halts at reset in this build here), FLAGS
# ("X.TST Y.TST"), SPEECH=1 (link GAME's SPEECH folder), DISP (X display,
# default :99 - started if not running).
# Needs: Xvfb, xfonts-base xfonts-75dpi xfonts-100dpi (without X fonts
# Steem crashes in its first alert), xdotool, python3-xlib (WM close),
# libcapsimage.so.5 (Steem's own, linked into /usr/local/lib).
D=$(cd $(dirname $0); pwd)
S=$(readlink -f $1); O=$(mkdir -p $2 && readlink -f $2); T=${3:-900}
STEEM=$(readlink -f ${STEEM:-/home/claude/ctools/steem/Steem.SSE.4.2.1.Linux64})
GAME=$(readlink -f ${GAME:-$D/../game}); DISP=${DISP:-:99}
G=$O/g; rm -rf $G; mkdir -p $G/SAVE $G/TEAMS $G/AUTO
[ -n "$SAVES" ] && cp -r $SAVES/. $G/SAVE/	# (stage 96) as strun.sh
cp ${PRG:-$GAME/UQM.PRG} $G/UQM.PRG
for p in UQM.PAK MUSIC.PAK MUSIC3DO.PAK MAINMENU.PAK SURF.PAK MODULES.PAK; do [ -f $GAME/$p ] && ln -s $(readlink -f $GAME/$p) $G/$p; done
cp $GAME/TEAMS/* $G/TEAMS/ 2>/dev/null
[ -n "$SPEECH" ] && [ -d $GAME/SPEECH ] && ln -s $(readlink -f $GAME/SPEECH) $G/SPEECH
cp $D/icdrun/ZRUN.PRG $G/AUTO/
for f in $FLAGS; do touch $G/$f; done
tr -d '\r' < $S | sed 's/$/\r/' > $G/AUTOPLAY.TXT
# Steem: a copy of its folder (it writes steem.ini, TRACE.txt there)
E=$O/steem; rm -rf $E; mkdir -p $E
for f in $STEEM/*; do ln -s $f $E/; done; rm -f $E/steem.ini $E/TRACE.txt
cp $D/steem/steem.ini $E/steem.ini
sed -i "s#@STEEM@#$STEEM#g; s#@GAME@#$G#g; s#@TOS@#${TOS:-$STEEM/tos.img}#g" $E/steem.ini
export DISPLAY=$DISP
if ! xdotool getmouselocation >/dev/null 2>&1; then
  (Xvfb $DISP -screen 0 1280x900x24 >/dev/null 2>&1 &); sleep 2; fi
(cd $E && exec ./xsteem64 > $O/steem.log 2>&1) &
t0=$(date +%s); sleep 4
# the Run button (the window at 200,200: steem.ini Left / Top)
xdotool mousemove 209 209 click 1
while :; do
  sleep 3
  grep -q "^== quit" $G/DUMPS.TXT 2>/dev/null && { sleep 2; break; }
  [ $(( $(date +%s) - t0 )) -ge $T ] && { echo "TIMEOUT"; break; }
  pgrep -x xsteem64 >/dev/null || { echo "STEEM GONE"; break; }
done
import -window root -crop 842x570+200+220 $O/last.png 2>/dev/null
python3 $D/steem/xclose.py "Steem SSE" >/dev/null 2>&1; sleep 2
pkill -9 -f xsteem64 2>/dev/null
cp $G/DUMPS.TXT $O/DUMPS.TXT 2>/dev/null; cp $G/UQM.LOG $O/UQM.LOG 2>/dev/null
cp $E/TRACE.txt $O/TRACE.txt 2>/dev/null
echo "steem run: $(( $(date +%s) - t0 )) s"; tail -1 $O/DUMPS.TXT 2>/dev/null
