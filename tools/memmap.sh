#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# memmap.sh UQM.LOG : map the "heap map" lines (MEMMAP.TST) to functions
D=$(cd $(dirname $0); pwd)
export PATH=/opt/m68k-elf/bin:$PATH
m68k-elf-nm -n $D/../port/dist/UQM.PRG.elf0 | grep -i ' [tT] ' > /tmp/uqm.sym
python3 -I - "$1" <<'P'
import sys,re,bisect
syms=[(int(a,16),n) for a,t,n in (l.split() for l in open('/tmp/uqm.sym'))]
syms.sort(); keys=[a for a,_ in syms]
ref=dict((n,a) for a,n in syms)['atari_startup']; base=0
for l in open(sys.argv[1],errors='replace'):
    m=re.search(r'heap map at (.*): (\d+) KB.*= ([0-9a-f]+)\)',l)
    if m: base=int(m.group(3),16)-ref; print(l.strip()); continue
    m=re.search(r'  map ([0-9a-f]+) (\d+) bytes in (\d+)',l)
    if m:
        a=int(m.group(1),16)-base; i=bisect.bisect_right(keys,a)-1
        print(f'{int(m.group(2))/1024:8.1f} KB {int(m.group(3)):5d} blocks  {syms[i][1] if i>=0 else "?"}+{a-syms[i][0]:x}')
P
