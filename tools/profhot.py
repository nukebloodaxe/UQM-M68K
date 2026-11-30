# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profhot.py PROF FUNC [minpct] : hot instructions of one function, with
# cycles/frame-ish totals (cycles, count), gaps shown as "..."
try: TB=int(open("/tmp/uqm.base").read(),16)
except Exception: TB=0x12576
import sys,re,bisect
syms=[]
for l in open('/tmp/uqm.sym'):
    a,t,n=l.split(); syms.append((int(a,16)+TB,n))
syms.sort(); keys=[a for a,_ in syms]
rows=[]
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'^0x([0-9a-f]+)\s+([\d.]+)%\s+(\d+)\s+\S+\s+(.*?)\s+[\d.]+% \((\d+), ',l)
    if not m: continue
    a=int(m.group(1),16); i=bisect.bisect_right(keys,a)-1
    if i>=0 and syms[i][1]==sys.argv[2]: rows.append((a-syms[i][0],int(m.group(3)),int(m.group(5)),m.group(4)))
rows.sort(); tot=sum(r[1] for r in rows)
thr=float(sys.argv[3]) if len(sys.argv)>3 else 1.0
print('total',tot); last=None
for o,c,n,t in rows:
    if 100.0*c/tot<thr: last=None; continue
    if last is None: print('   ...')
    last=o
    t=re.sub(r'^\S+ ((?:[0-9a-f]{4} )+)\s*','',t)
    print(f'{o:5x} {c:8d} {n:6d} {100.0*c/tot:5.1f}%  {t}')
