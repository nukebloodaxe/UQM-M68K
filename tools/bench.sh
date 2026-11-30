#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# bench.sh : ~75 s of Super Melee (Hatari, real time); prints the fps log
D=$(cd $(dirname $0); pwd)
rm -rf /tmp/gb; cp -r ${GAME:-$D/../game} /tmp/gb; touch /tmp/gb/MELEE.TST /tmp/gb/FPSLOG.TST; for f in "$@"; do touch /tmp/gb/$f; done
cp $D/../port/dist/UQM.PRG /tmp/gb/
(cd /tmp && bash $D/hplay.sh /tmp/gb UQM.PRG $D/profile/bench.txt >/dev/null)
grep -a "fps" /tmp/gb/UQM.LOG | awk '{print $0} {split($0,a,"= "); split(a[2],b," "); s+=b[1]; n++} END {if(n) printf "mean %.1f fps over %d samples\n", s/n, n}'
