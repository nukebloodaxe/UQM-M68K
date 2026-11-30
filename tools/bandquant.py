# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
import sys
sys.path.insert(0,'/home/claude/tools')
from stequant import to_ste
from PIL import Image, ImageDraw
def banded(im,n,band):
    out=Image.new('RGB',im.size)
    for y in range(0,im.height,band):
        b=im.crop((0,y,im.width,min(im.height,y+band)))
        out.paste(to_ste(b,n,True),(0,y))
    return out
out=sys.argv[1]; rows=[]
for p in sys.argv[2:]:
    im=Image.open(p).convert('RGB')
    rows.append([im,to_ste(im,16,True),banded(im,16,27),banded(im,16,9)])
labels=['original','STE 16c dither','16c x 4 raster bands (27 lines)','16c x 12 bands (9 lines)']
s=2; W=sum(c.width+8 for c in rows[0])*s; H=len(rows)*(rows[0][0].height+14)*s
S=Image.new('RGB',(W,H),(40,40,40)); d=ImageDraw.Draw(S); y=0
for r in rows:
    x=0
    for c,l in zip(r,labels):
        S.paste(c.resize((c.width*s,c.height*s),Image.NEAREST),(x,y+14*s)); d.text((x+2,y+2),l,fill=(255,255,0)); x+=(c.width+8)*s
    y+=(r[0].height+14)*s
S.save(out)
