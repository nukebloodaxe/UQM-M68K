#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""allships.py OUTDIR OUT.png KIND SHOT... - KIND NNs "00,01": a row a ship and a
machine (PC original, STE 240, STE 200), a column a shot (allships.sh)."""
import os, sys
from PIL import Image, ImageDraw
D, out, ns = sys.argv[1:4]; shots = sys.argv[4:]
rows = [(n, k) for n in ns.split(',') for k in ('o', '240', '200')]
o = Image.new('RGB', (len(shots) * 324, len(rows) * 244), (60, 0, 60)); d = ImageDraw.Draw(o)
for j, (n, k) in enumerate(rows):
    for i, s in enumerate(shots):
        f = f'{D}/{n}.{k}/{s}.' + ('bmp' if k == 'o' else 'png')
        if os.path.exists(f):
            a = Image.open(f).convert('RGB')
            if a.size[0] != 320: a = a.resize((320, a.size[1] * 320 // a.size[0]), 0)
            if k == '200': a = a.crop((0, 0, 320, 200))
            o.paste(a, (i * 324, j * 244))
        d.text((i * 324 + 2, j * 244 + 228), f'{n}.{k} {s}', fill=(255, 255, 0))
o.save(out)
