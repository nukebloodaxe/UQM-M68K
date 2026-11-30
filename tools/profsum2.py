# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profsum2.py PROF [N] : per function, millions of cycles and seconds at 8 MHz
try: TB=int(open("/tmp/uqm.base").read(),16)
except Exception: TB=0x12576
import sys,re,bisect
syms=[]
for l in open('/tmp/uqm.sym'):
    a,t,n=l.split(); syms.append((int(a,16)+TB,n))
syms.sort(); keys=[a for a,_ in syms]
tot={}; total=0
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'^0x([0-9a-f]+)\s+([\d.]+)%\s+(\d+)',l)
    if not m: continue
    a=int(m.group(1),16); c=int(m.group(3))
    i=bisect.bisect_right(keys,a)-1
    n=syms[i][1] if i>=0 and a<0xe00000 else ('TOS' if a>=0xe00000 else '?')
    tot[n]=tot.get(n,0)+c; total+=c
print(f'total {total/1e6:.1f} Mcycles = {total/8.0e6:.2f} s')
for n,c in sorted(tot.items(),key=lambda x:-x[1])[:int(sys.argv[2]) if len(sys.argv)>2 else 30]: print(f'{c/8.0e6:6.2f} s {100*c/total:5.1f}% {n}')
