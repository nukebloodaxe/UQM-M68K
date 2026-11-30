#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# pf.sh [flags...] : profile 100 frames of the seeded battle, per-function
# cycles per frame, calls per frame, cycles per call (top N=45)
D=$(cd $(dirname $0); pwd)
NF=${NF:-100}; export NF; FLAGS="BENCH.TST $*" SKIP=${SKIP:-200} SCRIPT=$D/profile/bench2.txt $D/prof.sh $NF > /dev/null 2>&1
python3 -I - <<'P'
try: TB=int(open("/tmp/uqm.base").read(),16)
except Exception: TB=0x12576
import re,bisect,os
NF=int(os.environ["NF"])
syms=[]
for l in open('/tmp/uqm.sym'):
    a,t,n=l.split(); syms.append((int(a,16)+TB,n))
syms.sort(); keys=[a for a,_ in syms]
tot={};ent={};T=0
for l in open('/tmp/prof.txt',errors='replace'):
    m=re.match(r'^0x([0-9a-f]+)\s+([\d.]+)%\s+(\d+).*\((\d+), (\d+)',l)
    if not m: continue
    a=int(m.group(1),16); c=int(m.group(3)); n=int(m.group(4)); T+=c
    i=bisect.bisect_right(keys,a)-1
    nm='TOS' if a>=0xe00000 else (syms[i][1] if i>=0 else '?')
    tot[nm]=tot.get(nm,0)+c
    if i>=0 and a==syms[i][0]: ent[nm]=n
print(f'total {T/NF:.0f} cycles/frame (listed instructions)')
for nm,c in sorted(tot.items(),key=lambda x:-x[1])[:int(os.environ.get('N','45'))]:
    e=ent.get(nm,0)
    print(f'{c/NF:7.0f} {100*c/T:4.1f}%  x{e/NF:5.1f}  {c/e if e else 0:7.0f}  {nm}')
P
