#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# textbase.sh : where TOS loads UQM.PRG's text in this Hatari set-up ->
# /tmp/uqm.base (hex). The profiling/crash tools read it; run this once
# per environment (it depends on the Hatari version and TOS).
D=$(cd $(dirname $0); pwd)
export PATH=/opt/m68k-elf/bin:$PATH
G=/tmp/gtb$$; rm -rf $G; cp -r $D/../game $G; cp $D/../port/dist/UQM.PRG $G/
printf 'wait 25\n' > $G.txt
(cd /tmp && bash $D/hplay.sh $G UQM.PRG $G.txt >/dev/null 2>&1)
R=$(grep -ao "ref atari_startup = [0-9a-f]*" $G/UQM.LOG | head -1 | awk '{print $4}')
S=$(m68k-elf-nm $D/../port/dist/UQM.PRG.elf0 | awk '$3=="atari_startup"{print $1}')
rm -rf $G $G.txt
[ -z "$R" ] && { echo "no log line"; exit 1; }
printf '0x%x\n' $((0x$R - 0x$S)) | tee /tmp/uqm.base
