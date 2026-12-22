#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# steemtwice.sh OUT [SECS2] - (stage 84) UQM run twice in one Steem session
# (two ZRUN.PRGs in AUTO): run 1 an autoplay script (S1) that quits, run 2
# as a player starts it (S2: a script), SECS2 long; the window filmed at 50
# fps (OUT/film.mkv: tools/steem/lost.py counts the frames without their
# bottom 40 lines). OUT/UQMOLD.LOG = run 1, UQM.LOG = run 2. 50 Hz by a
# UQM.CFG (CFG: another). env PRG, GAME, FLAGS, TOS (David's 1.62 runs here
# now), STEEM, DISP. Needs what steemrun.sh needs, and ffmpeg.
D=$(cd $(dirname $0); pwd)
O=$(mkdir -p $1 && readlink -f $1); T2=${2:-60}
STEEM=$(readlink -f ${STEEM:-/home/claude/ctools/steem/Steem.SSE.4.2.1.Linux64}); GAME=$(readlink -f ${GAME:-$D/../game}); DISP=${DISP:-:99}
G=$O/g; rm -rf $O/g $O/steem $O/*.png; mkdir -p $G/SAVE $G/TEAMS $G/AUTO
cp ${PRG:-$GAME/UQM.PRG} $G/UQM.PRG
for p in UQM MUSIC MUSIC3DO MAINMENU SURF MODULES; do [ -f $GAME/$p.PAK ] && ln -s $GAME/$p.PAK $G/$p.PAK; done
cp $D/icdrun/ZRUN.PRG $G/AUTO/ZRUN.PRG; cp $D/icdrun/ZRUN.PRG $G/AUTO/ZRUN2.PRG
for f in $FLAGS; do touch $G/$f; done
sed 's/\r//;s/$/\r/' ${S1:-$D/autoplay/rt_menu300.txt} > $G/AUTOPLAY.TXT
printf "config.atari_hz60 = BOOLEAN:false\nconfig.atari_lines200 = BOOLEAN:false\n" > $G/UQM.CFG; [ -n "$CFG" ] && cp $CFG $G/UQM.CFG
E=$O/steem; mkdir -p $E; for f in $STEEM/*; do ln -s "$f" $E/; done; rm -f $E/steem.ini
sed "s#@STEEM@#$STEEM#g; s#@GAME@#$G#g; s#@TOS@#${TOS:-$STEEM/tos.img}#g" $D/steem/steem.ini > $E/steem.ini
export DISPLAY=$DISP
xdotool getmouselocation >/dev/null 2>&1 || { (setsid Xvfb $DISP -screen 0 1280x900x24 >/dev/null 2>&1 &); sleep 2; }
(cd $E && exec ./xsteem64 > $O/steem.log 2>&1) & SP=$!
sleep 4; xdotool mousemove 209 209 click 1; t0=$(date +%s)
ffmpeg -loglevel error -y -f x11grab -framerate 50 -video_size 842x570 -i $DISP+200,220 -c:v libx264 -preset ultrafast -qp 0 $O/film.mkv & FP=$!
while ! grep -q "^== quit" $G/DUMPS.TXT 2>/dev/null; do sleep 0.3; [ $(( $(date +%s)-t0 )) -gt 400 ] && { echo TIMEOUT1; break; }; done
echo "run 1 quit at $(( $(date +%s)-t0 ))"; mv $G/AUTOPLAY.TXT $G/A1.TXT; mv $G/DUMPS.TXT $O/DUMPS1.TXT
[ -n "$S2" ] && sed 's/\r//;s/$/\r/' $S2 > $G/AUTOPLAY.TXT
sleep $T2
import -window root -crop 842x570+200+220 $O/last.png
kill -INT $FP; wait $FP; kill -9 $SP; cp $G/*.LOG $O/
