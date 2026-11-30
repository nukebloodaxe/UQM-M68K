#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mksigil.py - the publishing sigil ("Nuke Bloodaxe M68K Ports") for UQM.PAK

Stage 30. David's spinning sigil (assets/SIGIL_SPIN.gif, 60 frames, the same
logo as Iron Seed's port) above the line "Nuke Bloodaxe M68K Ports" in UQM's
subtitle font (base/fonts/slides.fon, the intro slideshow's FONT 1). Played
once at start-up by agfx.c atari_sigil_* (VBL hook), then freed.

build(content_zips, gif) -> {'_sigil/anim': bytes}; mkpack calls it.
Alone: python3 -I mksigil.py CONTENT.uqm OUT.png  (a preview sheet)

Format "_sigil/anim" (big-endian):
  "NBSG", u16 nframes, u16 box_x (pixels, multiple of 16), u16 box_y,
  u16 box_groups, u16 box_rows,
  u16 x 16 palette (STE words: pen 0 black, pen 1 the text - its colour is
  animated at run time, pens 2..15 the gold ramp),
  u16 text_y, u16 text_g0 (group), u16 text_ng, u16 text_rows,
  text planar words (rows x ng x 4),
  per frame: u16 g0, u16 ng, u16 r0, u16 nr (inside the box), then nr x ng x 4
  planar words. A frame's rectangle = its own pixels' box joined with the
  previous frame's (the copy also clears what that one left).
"""
import io
import struct
import sys
import zipfile

from PIL import Image
import numpy as np

TEXT = "Nuke Bloodaxe M68K Ports"
LOGO_W = 140            # pixels; height = W * aspect / 1.2 (ST pixels are tall)
BOX_X = 80              # 10 groups, centred on 160
BOX_G = 10
GOLD = 14               # pens 2..15


def ste_nib(v8):
    v = (v8 * 15 + 127) // 255
    return (v >> 1) | ((v & 1) << 3), v


def ste_word(r, g, b):
    return (ste_nib(r)[0] << 8) | (ste_nib(g)[0] << 4) | ste_nib(b)[0]


def q4(v8):
    return ste_nib(v8)[1] * 17


def planar(pens):
    """pens: (rows, groups*16) uint8 -> bytes, 4 words a group"""
    rows, w = pens.shape
    ng = w // 16
    out = bytearray()
    bits = (1 << np.arange(15, -1, -1)).astype(np.uint32)
    for y in range(rows):
        for gi in range(ng):
            px = pens[y, gi * 16:(gi + 1) * 16].astype(np.uint32)
            for p in range(4):
                out += struct.pack('>H', int((((px >> p) & 1) * bits).sum()))
    return bytes(out)


def logo_frames(gif):
    im = Image.open(gif)
    fr = []
    bb = None
    for i in range(im.n_frames):
        im.seek(i)
        a = im.convert('RGBA')
        fr.append(a)
        b = a.getchannel('A').getbbox()
        bb = b if bb is None else (min(bb[0], b[0]), min(bb[1], b[1]),
                                   max(bb[2], b[2]), max(bb[3], b[3]))
    w = bb[2] - bb[0]
    h = bb[3] - bb[1]
    th = int(round(LOGO_W * h / w / 1.2))
    out = []
    for a in fr:
        c = np.asarray(a.crop(bb), dtype=np.float32) / 255.0
        rgb = c[..., :3] * c[..., 3:4]          # on black
        small = Image.fromarray((rgb * 255 + 0.5).astype(np.uint8)).resize(
            (LOGO_W, th), Image.LANCZOS)
        out.append(np.asarray(small, dtype=np.float32))
    return out, th


def ramp(frames):
    """GOLD shades as a brightness ramp (1-D k-means on luminance)"""
    allp = np.concatenate([f.reshape(-1, 3) for f in frames])
    lum = allp @ np.array([0.30, 0.59, 0.11])
    allp = allp[lum > 24]
    lum = lum[lum > 24]
    cent = np.quantile(lum, np.linspace(0.03, 0.97, GOLD))
    for _ in range(20):
        k = np.abs(lum[:, None] - cent[None, :]).argmin(1)
        cent = np.array([lum[k == i].mean() if (k == i).any() else cent[i]
                         for i in range(GOLD)])
    k = np.abs(lum[:, None] - cent[None, :]).argmin(1)
    cols = []
    for i in range(GOLD):
        m = allp[k == i].mean(0) if (k == i).any() else np.array([cent[i]] * 3)
        cols.append(tuple(int(q4(int(round(v)))) for v in m))
    order = np.argsort(cent)
    cols = [cols[i] for i in order]
    lums = [0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2] for c in cols]
    return cols, np.array(lums)


def to_pens(f, lums, cols):
    lum = f @ np.array([0.30, 0.59, 0.11])
    # hue-weighted nearest: luminance first, colour a little
    d = (lum[..., None] - lums[None, None, :]) ** 2
    ca = np.array(cols, dtype=np.float32)
    d += 0.15 * ((f[..., None, :] - ca[None, None, :, :]) ** 2).sum(-1)
    pen = d.argmin(-1) + 2
    pen[lum < lums[0] * 0.5] = 0
    return pen.astype(np.uint8)


def font_glyphs(zips):
    g = {}
    for z in zips:
        with zipfile.ZipFile(z) as zf:
            for n in zf.namelist():
                ln = n.lower()
                if '/fonts/slides.fon/' in ln and ln.endswith('.png'):
                    code = int(ln.rsplit('/', 1)[1].split('.')[0], 16)
                    im = Image.open(io.BytesIO(zf.read(n))).convert('RGB')
                    a = np.asarray(im, dtype=np.int32)
                    cov = (2 * a[..., 0] + 4 * a[..., 1] + a[..., 2]) // 7
                    g[code] = cov >= 128
    return g


def text_mask(zips):
    g = font_glyphs(zips)
    h = max(v.shape[0] for v in g.values())
    w = sum(g[ord(c)].shape[1] for c in TEXT)
    m = np.zeros((h, w), bool)
    x = 0
    for c in TEXT:
        gl = g[ord(c)]
        m[:gl.shape[0], x:x + gl.shape[1]] |= gl
        x += gl.shape[1]
    rows = np.where(m.any(1))[0]
    return m[rows[0]:rows[-1] + 1]


def build(zips, gif):
    frames, th = logo_frames(gif)
    cols, lums = ramp(frames)
    pal = [0, ste_word(0xff, 0xff, 0xff)] + [ste_word(*c) for c in cols]
    tm = text_mask(zips)
    gap = 22
    total = th + gap + tm.shape[0]
    box_y = (240 - total) // 2
    text_y = box_y + th + gap
    lx = (BOX_G * 16 - LOGO_W) // 2
    pens = []
    for f in frames:
        p = np.zeros((th, BOX_G * 16), np.uint8)
        p[:, lx:lx + LOGO_W] = to_pens(f, lums, cols)
        pens.append(p)
    out = bytearray(b'NBSG')
    out += struct.pack('>5H', len(pens), BOX_X, box_y, BOX_G, th)
    out += struct.pack('>16H', *pal)
    tw = tm.shape[1]
    tx = 160 - tw // 2
    g0 = tx // 16
    g1 = (tx + tw + 15) // 16
    tp = np.zeros((tm.shape[0], (g1 - g0) * 16), np.uint8)
    tp[:, tx - g0 * 16:tx - g0 * 16 + tw] = tm.astype(np.uint8)  # pen 1
    out += struct.pack('>4H', text_y, g0, g1 - g0, tm.shape[0])
    out += planar(tp)

    def box(p):
        r = np.where(p.any(1))[0]
        c = np.where(p.any(0))[0]
        if not len(r):
            return None
        return (r[0], r[-1] + 1, c[0] // 16, c[-1] // 16 + 1)
    boxes = [box(p) for p in pens]
    n = len(pens)
    raw = 0
    for i, p in enumerate(pens):
        a = boxes[i]
        b = boxes[i - 1]           # (frame 0: the last one - it loops)
        if a is None:
            a = b
        if b is not None:
            a = (min(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]),
                 max(a[3], b[3]))
        r0, r1, c0, c1 = a
        out += struct.pack('>4H', c0, c1 - c0, r0, r1 - r0)
        out += planar(p[r0:r1, c0 * 16:c1 * 16])
        raw += (r1 - r0) * (c1 - c0) * 8
    print('sigil: %d frames %dx%d at (%d,%d), text %dx%d at y %d, %d KB'
          % (n, LOGO_W, th, BOX_X + lx, box_y, tw, tm.shape[0], text_y,
             len(out) // 1024))
    return {'_sigil/anim': bytes(out)}, (pens, tp, pal, cols, box_y, text_y,
                                        tx, g0)


def main():
    import os
    gif = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                       'assets', 'SIGIL_SPIN.gif')
    d, (pens, tp, pal, cols, box_y, text_y, tx, g0) = build([sys.argv[1]], gif)
    # preview: 6 frames, full screen 320x240 each, in the ramp's colours
    lut = np.zeros((16, 3), np.uint8)
    lut[1] = (255, 255, 255)
    for i, c in enumerate(cols):
        lut[2 + i] = c
    sheet = Image.new('RGB', (320 * 3, 240 * 2))
    for k in range(6):
        scr = np.zeros((240, 320), np.uint8)
        p = pens[k * 10]
        scr[box_y:box_y + p.shape[0], BOX_X:BOX_X + p.shape[1]] = p
        scr[text_y:text_y + tp.shape[0], g0 * 16:g0 * 16 + tp.shape[1]] |= tp
        img = Image.fromarray(lut[scr]).resize((320, 240))
        sheet.paste(img, ((k % 3) * 320, (k // 3) * 240))
    sheet.save(sys.argv[2])


if __name__ == '__main__':
    main()
