# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profloops.py PROF NFRAMES [SYMS] (stage 78): the C functions of a profile
# (prof.sh / dprof.sh / profx.sh's prof.txt) by cycles a frame, with the
# part spent in instructions run at least 4 times as often as the function
# is entered (its loops) - where asm can gain most. SYMS: the nm list the
# profile was taken with (default /tmp/uqm.sym; profx.sh leaves OUT/uqm.sym).
import sys,re,bisect,collections
try: TB=int(open('/tmp/uqm.base').read(),16)
except Exception: TB=0x12576
syms=[]
for l in open(sys.argv[3] if len(sys.argv)>3 else '/tmp/uqm.sym'):
    a,t,n=l.split(); syms.append((int(a,16)+TB,n))
syms.sort(); keys=[a for a,_ in syms]
asm0=min(a for a,n in syms if n=='hw_init')-0x2000
ent={}; rows=collections.defaultdict(list)
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'^0x([0-9a-f]+)\s+([\d.]+)%\s+(\d+)\s.*\((\d+), (\d+),',l)
    if not m: continue
    a=int(m.group(1),16); c=int(m.group(3)); cnt=int(m.group(4))
    if a>=asm0: continue
    i=bisect.bisect_right(keys,a)-1; f=syms[i][1]
    rows[f].append((a-syms[i][0],c,cnt))
N=float(sys.argv[2]); tot=0
out=[]
for f,r in rows.items():
    e=[cnt for o,c,cnt in r if o==0]
    e=e[0] if e else min(cnt for o,c,cnt in r)
    lc=sum(c for o,c,cnt in r if cnt>=4*e)
    allc=sum(c for o,c,cnt in r)
    out.append((allc,lc,f,e))
for allc,lc,f,e in sorted(out,reverse=True)[:40]:
    print('%-32s all %7.0f/fr  loops %7.0f/fr  entries %6.1f/fr'%(f,allc/N,lc/N,e/N))
