# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# incl.py HPLAY.LOG FUNC... : inclusive cycles of functions from Hatari's
# "profile callers" output (sum over callers of the 3rd number of the first
# triple = cycles including callees), in seconds at 8 MHz
import sys,re
TB=int(open("/tmp/uqm.base").read(),16) if __import__('os').path.exists('/tmp/uqm.base') else 0x12576
addr={}
for l in open('/tmp/uqm.sym'):
    a,t,n=l.split(); addr.setdefault(n,int(a,16)+TB)
txt=open(sys.argv[1],errors='replace').read().splitlines()
for f in sys.argv[2:]:
    if f not in addr: print(f,'?'); continue
    pre='0x%x:'%addr[f]
    for l in txt:
        if l.startswith(pre):
            tot=0; calls=0
            for m in re.finditer(r'= (\d+) \w+ (\d+)/(\d+)/(\d+)',l):
                calls+=int(m.group(1)); tot+=int(m.group(4))
            print(f'{f:32s} calls {calls:6d} incl {tot/8e6:6.2f} s')
            break
    else: print(f,'no entry')
