# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
import os,sys,glob
from PIL import Image
def cols(paths):
    s=set()
    for p in paths:
        im=Image.open(p).convert('RGBA')
        for c,(r,g,b,a) in im.getcolors(1<<20) or []:
            pass
        for cnt,px in im.getcolors(1<<20):
            if px[3]>0: s.add(px[:3])
    return s
def st12(s): return {(r>>4,g>>4,b>>4) for r,g,b in s}
for pat in sys.argv[1:]:
    ps=glob.glob(pat,recursive=True)
    s=cols(ps)
    print(f"{pat:45s} files={len(ps):4d} colours={len(s):4d} st12bit={len(st12(s))}")
