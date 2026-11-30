# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
import sys
from PIL import Image, ImageDraw
def to_ste(im, n, dither=True):
    rgb=im.convert('RGB')
    q=rgb.quantize(colors=n, method=Image.Quantize.MEDIANCUT if n>0 else 0, dither=Image.Dither.NONE)
    pal=q.getpalette()[:n*3]
    # snap to STE 12-bit (4 bits/channel)
    pal=[(round(v/17))*17 for v in pal]
    pim=Image.new('P',(1,1)); pim.putpalette(pal+[0]*(768-len(pal)))
    out=rgb.quantize(palette=pim, dither=Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE)
    return out.convert('RGB')
def sheet(paths, ns, out, scale=2):
    rows=[]
    for p in paths:
        im=Image.open(p).convert('RGBA'); bg=Image.new('RGBA',im.size,(0,0,0,255)); bg.alpha_composite(im); im=bg.convert('RGB')
        cells=[im]+[to_ste(im,n,d) for n,d in ns]
        rows.append(cells)
    w=max(sum(c.width for c in r)+8*len(r) for r in rows)*scale; h=sum(max(c.height for c in r)+14 for r in rows)*scale
    S=Image.new('RGB',(w,h),(40,40,40)); y=0; d=ImageDraw.Draw(S)
    labels=['original']+[f"STE {n}c{' dith' if dd else ''}" for n,dd in ns]
    for r in rows:
        x=0
        for c,l in zip(r,labels):
            S.paste(c.resize((c.width*scale,c.height*scale),Image.NEAREST),(x,y+14*scale)); d.text((x+2,y+2),l,fill=(255,255,0)); x+=(c.width+8)*scale
        y+=(max(c.height for c in r)+14)*scale
    S.save(out)
if __name__=='__main__':
    out=sys.argv[1]; ns=[(16,False),(16,True),(12,True)]
    sheet(sys.argv[2:], ns, out)
