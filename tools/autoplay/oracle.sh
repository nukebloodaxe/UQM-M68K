#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# oracle.sh SCRIPT OUTDIR [TIMEOUT] - run the Linux oracle (UQM 0.8.0 + the
# autoplay commit) on an autoplay script, headless, from a fresh config dir.
# Output: OUTDIR/dumps.txt, OUTDIR/*.bmp (shot), OUTDIR/uqm.log
# env ORACLE (binary, default /home/claude/oracle/tree/uqm), CONTENT (dir with
# version + packages/*.uqm), VLEN (VLEN.TXT for ditty lengths)
S=$(readlink -f $1); O=$(mkdir -p $2 && readlink -f $2); T=${3:-300}
ORACLE=${ORACLE:-/home/claude/oracle/tree/uqm}
CONTENT=${CONTENT:-/home/claude/oracle/content}
H=$O/home; rm -rf $H; mkdir -p $H/.uqm/save
[ -n "$CFG" ] && cp $CFG $H/.uqm/uqm.cfg
[ -n "$SAVES" ] && cp $SAVES/* $H/.uqm/save/
[ -n "$MELEECFG" ] && cp $MELEECFG $H/.uqm/melee.cfg	# (stage 97)
cd $O; rm -f dumps.txt *.bmp
[ -n "$VLEN" ] && cp $VLEN $O/VLEN.TXT
HOME=$H SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy UQM_AUTOPLAY=$S \
  UQM_AUTOPLAY_OUT=$O/dumps.txt UQM_AUTOPLAY_SHOTS=$O \
  timeout $T ${SETARCH:+setarch -R} $ORACLE --contentdir=$CONTENT -l $O/uqm.log --meleezoom=step \
  --menu=pc --font=pc --shield=pc --cscan=pc --intro=pc $OPTS > $O/stdout.log 2>&1
echo "oracle exit $?"
tail -3 $O/dumps.txt
