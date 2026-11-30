#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# shotcmp.py DIR_A DIR_B : the screenshots (*.png) of two strun.sh runs of the
# same session, pixel by pixel (stage 19). Prints the differing ones' boxes.
import sys, glob, os
from PIL import Image, ImageChops
a, b = sys.argv[1], sys.argv[2]
n = bad = 0
for fa in sorted(glob.glob(a + '/*.png')):
    fb = os.path.join(b, os.path.basename(fa))
    if not os.path.exists(fb):
        print('missing', fb); bad += 1; continue
    box = ImageChops.difference(Image.open(fa).convert('RGB'),
                                Image.open(fb).convert('RGB')).getbbox()
    n += 1
    if box:
        print(os.path.basename(fa), 'differs in', box); bad += 1
print('%d shots, %d differ' % (n, bad))
sys.exit(1 if bad else 0)
