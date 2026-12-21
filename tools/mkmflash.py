# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkmflash.py (stage 83) - the main menu's flash frames made offline.

The main menu pulses the selected item (restart.c: Flash_createOverlay,
merge factors -3 .. 3 / 16, a cache of 9 frames): each frame is the
picture under the item with the item's white text added at that factor
(agfx.c draw_additive, add_col, disp_nearest under the picture's bands).
Everything in it is fixed - the picture (tools/scrpal.py), its bands, the
overlays (base/ui/newgame-001..005), the factors - so mkpack stores them:
_mflash/all, read by agfx.c atari_mflash_frame, which copies a frame in
after checking that the canvas holds the picture's pens it expects (else
the frame is made at run time as before). On the STE a frame took
~130-380 ticks (1/840 s) to make, 8 after a move to an item.

Format: "NBMF" u16 n; per item: u16 x, y, w, h, ng (16-pixel groups);
then 10 planar blocks of h rows x ng groups x 4 plane words (pen = index,
the pad pixels of the last group 0): the picture's pens (the check), then
the frames for cache index 0..8. build(zips) -> {'_mflash/all': bytes}.
"""
import io
import struct
import zipfile

import numpy as np
from PIL import Image

import scrpal

PIC = 'base/ui/newgame-000.png'
ANI = 'base/ui/newgame.ani'
CACHE = 9                       # flash.h Flash_DEFAULT_CACHE_SIZE
START, END, DENOM = -3, 3, 16   # restart.c Flash_setMergeFactors
DRAW_FACTOR_1 = 0xff


def _read(zips, name):
    for z in zips:
        with zipfile.ZipFile(z) as zf:
            for info in zf.infolist():
                if info.filename.lower().endswith(name):
                    return zf.read(info)
    return None


def factor_of(index):
    """flash.c Flash_blendFraction + Flash_makeFrame's DRAW_FACTOR_1 * n / d
    (C division: towards zero), then draw_additive's doubling"""
    n = index * END + (CACHE - 1 - index) * START
    d = (CACHE - 1) * DENOM
    f = abs(DRAW_FACTOR_1 * n) // d
    f = -f if n < 0 else f
    if -128 < f < 128:
        f *= 2
    return f


def nearest(c, pal):
    """agfx.c disp_nearest: the first least 3 dr2 + 4 dg2 + 2 db2"""
    best, bd = 0, None
    for i, p in enumerate(pal):
        d = 3 * (c[0] - p[0]) ** 2 + 4 * (c[1] - p[1]) ** 2 + 2 * (c[2] - p[2]) ** 2
        if bd is None or d < bd:
            bd, best = d, i
    return best


def planar(pens, w, h):
    ng = (w + 15) // 16
    pad = np.zeros((h, ng * 16), np.uint8)
    pad[:, :w] = pens
    g = pad.reshape(h, ng, 16)
    weights = (1 << np.arange(15, -1, -1)).astype(np.uint32)
    out = np.zeros((h, ng, 4), np.uint32)
    for k in range(4):
        out[:, :, k] = (((g >> k) & 1).astype(np.uint32) * weights).sum(axis=2)
    return out.astype('>u2').tobytes()


def build(zips):
    pic = _read(zips, PIC)
    ani = _read(zips, ANI)
    if pic is None or ani is None or PIC not in scrpal.SCREEN_PICS:
        return {}
    im = Image.open(io.BytesIO(pic))
    starts, pals, idx = scrpal.screen_pic_bands(im)
    W, H = im.size
    pens = np.frombuffer(idx, np.uint8).reshape(H, W) & 15
    band = np.zeros(H, int)
    for b, y0 in enumerate(starts):
        band[y0:] = b
    oy = (240 - H) // 2              # restart.c: the picture centred
    lines = [ln.split() for ln in ani.decode('latin-1').splitlines() if ln.strip()]
    out = bytearray(b'NBMF' + struct.pack('>H', len(lines) - 1))
    memo = {}
    for ln in lines[1:]:
        ov = Image.open(io.BytesIO(_read(zips, 'base/ui/' + ln[0].lower())))
        ov = np.asarray(ov.convert('RGB')).astype(int)
        h, w, _ = ov.shape
        x, y = -int(ln[3]), -int(ln[4]) + oy
        ng = (w + 15) // 16
        under = pens[y - oy:y - oy + h, x:x + w]
        out += struct.pack('>5H', x, y, w, h, ng)
        out += planar(under, w, h)
        for k in range(CACHE):
            f = factor_of(k)
            fr = under.copy()
            for j in range(h):
                b = band[y - oy + j]
                pal = pals[b]
                for i in range(w):
                    s = ov[j, i]
                    if not (s[0] | s[1] | s[2]):
                        continue
                    tp = int(under[j, i])
                    key = (b, f, tp, tuple(s))
                    np_ = memo.get(key)
                    if np_ is None:
                        d = pal[tp]
                        c = [min(255, max(0, d[q] + ((int(s[q]) * f) >> 8)))
                             for q in range(3)]
                        np_ = memo[key] = nearest(c, pal)
                    fr[j, i] = np_
            out += planar(fr, w, h)
    return {'_mflash/all': bytes(out)}


if __name__ == '__main__':
    import sys
    d = build(sys.argv[1:])
    print({k: len(v) for k, v in d.items()})
