#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# addr2sym.sh PC [BASE] : map a Hatari PC to a symbol in UQM.PRG.elf0
# BASE = text start (basepage + 256); default from the usual load address
PC=$1; BASE=${2:-$(cat /tmp/uqm.base 2>/dev/null || echo 0x12576)}
D=$(cd $(dirname $0)/../port/dist; pwd)
A=$((PC-BASE))
m68k-elf-nm -n $D/UQM.PRG.elf0 | awk -v a=$A '{ v=0; h=$1; for(i=1;i<=length(h);i++){v=v*16+index("0123456789abcdef",substr(h,i,1))-1}; if (v<=a) { s=$3; sv=v } } END { printf "%s+0x%x\n", s, a-sv }'
m68k-elf-objdump -d $D/UQM.PRG.elf0 --start-address=$((A-16)) --stop-address=$((A+8)) | tail -6
