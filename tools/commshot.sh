#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# commshot.sh NN OUTPREFIX [flags...]: New Game -> conversation NN (COMMnn.TST,
# commglue.h order) -> screenshots OUTPREFIX-1/2/3.png (~30/36/44 s host)
# + OUTPREFIX.log (the comm lines of UQM.LOG). GAME= the folder to copy.
cd $(dirname $0)/..
N=$1; O=$2; shift 2
G=/tmp/cshot_g; rm -rf $G; cp -r ${GAME:-game} $G
touch $G/NEWGAME.TST $G/NOINTRO.TST $G/COMM$N.TST $G/CBLOG.TST
for f in "$@"; do touch $G/$f; done
printf "wait ${W0:-24}\nkey 28\nwait ${W1:-8}\nshot $O-1.png\nwait 6\nshot $O-2.png\nwait 8\nshot $O-3.png\n" > /tmp/cshot_s.txt
timeout 300 tools/hplay.sh $G UQM.PRG /tmp/cshot_s.txt > /dev/null
grep -i "comm\|warn\|out of mem" $G/UQM.LOG > $O.log
