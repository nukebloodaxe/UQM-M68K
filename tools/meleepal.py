# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
import glob,sys
from PIL import Image, ImageDraw
src=sorted(glob.glob('ships/*/*-big-000.png'))+sorted(glob.glob('ships/*/*-big-004.png'))+glob.glob('battle/*-big-*.png')
# build global training image
ims=[Image.open(p).convert('RGBA') for p in src]
W=sum(i.width for i in ims); H=max(i.height for i in ims)
T=Image.new('RGB',(W,H)); x=0
for i in ims:
    bg=Image.new('RGBA',i.size,(0,0,0,255)); bg.alpha_composite(i); T.paste(bg.convert('RGB'),(x,0)); x+=i.width
def mkpal(img,n):
    q=img.quantize(colors=n,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
    pal=[round(v/17)*17 for v in q.getpalette()[:n*3]]
    p=Image.new('P',(1,1)); p.putpalette(pal+[0]*(768-len(pal))); return p
P15=mkpal(T,15)
show=sorted(glob.glob('ships/*/*-big-002.png'))
cells=[]
for p in show:
    i=Image.open(p).convert('RGBA'); bg=Image.new('RGBA',i.size,(0,0,0,255)); bg.alpha_composite(i); o=bg.convert('RGB')
    cells.append((o,o.quantize(palette=P15,dither=Image.Dither.FLOYDSTEINBERG).convert('RGB'),o.quantize(palette=P15,dither=Image.Dither.NONE).convert('RGB')))
s=2; cw=max(c[0].width for c in cells)+6; ch=max(c[0].height for c in cells)+6
cols=9; rows=(len(cells)+cols-1)//cols
S=Image.new('RGB',(cols*cw*3*s, rows*ch*s+20),(40,40,40)); d=ImageDraw.Draw(S)
d.text((4,4),"each triple: original | ONE shared 15-colour STE palette, dithered | same, no dither",fill=(255,255,0))
for k,(a,b,c) in enumerate(cells):
    X=(k%cols)*cw*3*s; Y=(k//cols)*ch*s+20
    for j,im in enumerate((a,b,c)): S.paste(im.resize((im.width*s,im.height*s),Image.NEAREST),(X+j*cw*s,Y))
S.save(sys.argv[1]); print(len(show))
