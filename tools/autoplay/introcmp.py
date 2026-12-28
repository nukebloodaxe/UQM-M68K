#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""introcmp.py DIR240 DIR200 (stage 94b): full-screen shots (BANDS=1) of the
two layouts: each row of the 200 lines against the 240's 20 below it. Rows
that differ, by picture (text sits elsewhere, a slide's rows must not)."""
import glob, os, sys
from PIL import Image
n = 0
for f in sorted(glob.glob(sys.argv[2] + '/*.png')):
    g = os.path.join(sys.argv[1], os.path.basename(f))
    if not os.path.exists(g): continue
    a = Image.open(g).convert('RGB'); b = Image.open(f).convert('RGB'); n += 1
    d = [y for y in range(200) if a.crop((0, y + 20, 320, y + 21)).tobytes()
         != b.crop((0, y, 320, y + 1)).tobytes()]
    if d: print(os.path.basename(f), len(d), 'rows', d[:6], '..', d[-6:])
print(n, 'pictures')
