# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""shot2png.py NAME.SHT OUT.png - an STE autoplay screenshot (aautoplay.c) as
PNG: 320x240, 4 planes, the top palette; (stage 52) env BANDS=1 and a
"BAND" trailer (the raster bands' table at the shot, aautoplay.c): its
palettes applied line by line (without BANDS the shots compare with older
PRGs', which have no trailer)."""
import os, sys
from PIL import Image
d = open(sys.argv[1], 'rb').read()
assert d[:4] == b'UQMS'
pal = []
for i in range(16):
    w = (d[4 + 2 * i] << 8) | d[5 + 2 * i]
    c = [((w >> s) & 7) << 1 | ((w >> (s + 3)) & 1) for s in (8, 4, 0)]
    pal.append(tuple(v * 17 for v in c))
def pal_of(ws):
    out = []
    for w in ws:
        c = [((w >> s) & 7) << 1 | ((w >> (s + 3)) & 1) for s in (8, 4, 0)]
        out.append(tuple(v * 17 for v in c))
    return out
scr = d[36:36 + 38400]
rowpal = [pal] * 240
t = d[36 + 38400:]
if t[:4] == b'BAND' and os.environ.get('BANDS'):
    n = (t[4] << 8) | t[5]
    ents = []
    for k in range(n):
        e = t[6 + 34 * k: 6 + 34 * (k + 1)]
        ln = (e[0] << 8) | e[1]
        ws = [(e[2 + 2 * i] << 8) | e[3 + 2 * i] for i in range(16)]
        ents.append((ln & 0x7fff, pal if ln & 0x8000 else pal_of(ws)))
    for y in range(240):
        for ln, p in ents:
            if ln <= y:
                rowpal[y] = p
im = Image.new('RGB', (320, 240))
px = im.load()
for y in range(240):
    for g in range(20):
        o = y * 160 + g * 8
        p = [(scr[o + 2 * k] << 8) | scr[o + 2 * k + 1] for k in range(4)]
        for b in range(16):
            m = 0x8000 >> b
            v = sum(1 << k for k in range(4) if p[k] & m)
            px[g * 16 + b, y] = rowpal[y][v]
im.save(sys.argv[2])
