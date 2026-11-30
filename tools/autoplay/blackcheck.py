#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""blackcheck.py ROOT [MIN] [OUTDIR] (stage 35) - things the STE leaves out.

For each session folder ROOT/NAME with the oracle's shots in o/*.bmp and the
STE's in s/*.png (8.3 names: the first 8 characters), counts the 8x8 cells
with at least 12 pixels where the PC shows something (a gun >= 100) and the
STE solid black (the pixel and its 8 neighbours: a dither's black dots do not
count). The PC's dark navy / dark red details fall on the
STE's black pen by design (the status panel's navy grid, 0,0,93, is left
out); what is listed is
a missing *thing* - the stage-34 lander picture at a first landing was 30+
cells. Sessions whose shots come at different moments (animations, the
real-clock rt_ ones) give noise: look at the pairs (OUTDIR/NAME-SHOT.png:
PC left, STE right, the missing cells marked).
"""
import os
import sys
from PIL import Image, ImageDraw


def lum(p):
    return max(p)


def solid(pb, x, y):
    """black with all 8 neighbours black (a dither's black dots are not)"""
    for v in range(max(0, y - 1), min(240, y + 2)):
        for u in range(max(0, x - 1), min(320, x + 2)):
            if pb[u, v] != (0, 0, 0):
                return False
    return True


def check(o, s):
    a = o.convert('RGB').resize((320, 240))
    b = s.convert('RGB')
    if b.size != (320, 240):
        b = b.resize((320, 240))
    pa, pb = a.load(), b.load()
    cells = []
    for cy in range(0, 240, 8):
        for cx in range(0, 320, 8):
            n = 0
            for y in range(cy, cy + 8):
                for x in range(cx, cx + 8):
                    if lum(pa[x, y]) >= 100 and solid(pb, x, y):
                        n += 1
            if n >= 12:
                cells.append((cx, cy))
    return a, b, cells


def main():
    root = sys.argv[1]
    mn = int(sys.argv[2]) if len(sys.argv) > 2 else 4
    out = sys.argv[3] if len(sys.argv) > 3 else None
    if out:
        os.makedirs(out, exist_ok=True)
    for name in sorted(os.listdir(root)):
        od, sd = os.path.join(root, name, 'o'), os.path.join(root, name, 's')
        if not (os.path.isdir(od) and os.path.isdir(sd)):
            continue
        for f in sorted(os.listdir(od)):
            if not f.endswith('.bmp'):
                continue
            shot = f[:-4]
            sp = os.path.join(sd, shot[:8] + '.png')
            if not os.path.exists(sp):
                continue
            # an 8.3 name shared by several shots: only the last one is kept
            same = [g for g in os.listdir(od) if g.endswith('.bmp')
                    and g[:-4][:8] == shot[:8]]
            if len(same) > 1 and sorted(same)[-1] != f:
                continue
            a, b, cells = check(Image.open(os.path.join(od, f)), Image.open(sp))
            if len(cells) >= mn:
                print('%-16s %-12s %4d cells  e.g. %s' % (name, shot, len(cells),
                      ' '.join('%d,%d' % c for c in cells[:6])))
                if out:
                    w = Image.new('RGB', (650, 240))
                    w.paste(a, (0, 0))
                    w.paste(b, (330, 0))
                    d = ImageDraw.Draw(w)
                    for (x, y) in cells:
                        d.rectangle((330 + x, y, 330 + x + 7, y + 7),
                                    outline=(255, 0, 255))
                    w.resize((1300, 480), Image.NEAREST).save(
                        os.path.join(out, '%s-%s.png' % (name, shot)))


main()
