# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# sym.py ADDR... : Hatari addresses -> function+offset (text base /tmp/uqm.base)
import sys,bisect
try: TB=int(open("/tmp/uqm.base").read(),16)
except Exception: TB=0x12576
syms=[]
for l in open('/tmp/uqm.sym'):
    a,t,n=l.split(); syms.append((int(a,16)+TB,n))
syms.sort(); keys=[a for a,_ in syms]
for s in sys.argv[1:]:
    a=int(s,16); i=bisect.bisect_right(keys,a)-1; print(s, syms[i][1]+'+'+hex(a-syms[i][0]))
