# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
import sys
from PIL import Image
im=Image.open(sys.argv[1]).convert('RGB')
ys=[y for y in range(im.height) if im.getpixel((400,y))!=(0,0,0) or im.getpixel((420,y))!=(0,0,0)]
top=min(ys); ref=[im.getpixel((x,top+2)) for x in range(96,736)]
good=[y for y in range(top, im.height) if [im.getpixel((x,y)) for x in range(96,736)]==ref]
print(sys.argv[2] if len(sys.argv)>2 else '', 'top',top,'aligned rows',len(good)//2,'last',(max(good)-top)//2)
