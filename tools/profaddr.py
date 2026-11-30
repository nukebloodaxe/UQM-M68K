# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profaddr.py PROF FUNC : per-instruction cycles of one function (from prof.sh output)
try: TB=int(open("/tmp/uqm.base").read(),16)
except Exception: TB=0x12576
import sys,re,bisect
syms=[]
for l in open('/tmp/uqm.sym'):
    a,t,n=l.split(); syms.append((int(a,16)+TB,n))
syms.sort(); keys=[a for a,_ in syms]
rows=[]
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'^0x([0-9a-f]+)\s+([\d.]+)%\s+(\d+)\s+\S+\s+\S+(?:\s\S+)*?\s{2,}(.*)$',l)
    if not m: continue
    a=int(m.group(1),16); i=bisect.bisect_right(keys,a)-1
    if i>=0 and syms[i][1]==sys.argv[2]: rows.append((a,int(m.group(3)),l[30:].strip()[:110]))
for a,c,t in sorted(rows): print(f'{a-syms[bisect.bisect_right(keys,a)-1][0]:5x} {c:8d} {t}')
