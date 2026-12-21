# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""scrpal.py - full-screen pictures with their own STE palette (stage 8).

A picture listed in SCREEN_PICS gets 16 colours fitted to it (black and
white kept for the text and overlays drawn on top), snapped to the STE's
4 bits a gun, and Floyd-Steinberg dithering (serpentine, the runtime's
green-heavy distance). mkpack stores it as an AIMG with trans = -2: the
runtime switches the hardware palette to it when the picture is drawn
(agfx.c pic_palette) and back to the default palette for any other
full-screen picture.

python3 -I scrpal.py IN.png OUT.png : preview (original | STE)
"""
import numpy as np
from PIL import Image

SCREEN_PICS = set() if __import__('os').environ.get('NOSCRPAL') else {
    'base/ui/title.png',        # splash / title (36035 colours)
    'base/ui/newgame-000.png',  # main menu backdrop (7361)
    # the intro slideshow (New Game; cutscene/intro/intro.txt): its
    # subtitles fade through other colours - agfx.c atari_text_begin maps
    # text to the nearest colour of the picture's palette
    'base/cutscene/intro/title-001.png',
    'base/cutscene/intro/title-002.png',
    'base/cutscene/intro/intro-001.png',
    'base/cutscene/intro/intro-002.png',
    'base/cutscene/intro/intro-003.png',
    'base/cutscene/intro/intro-004.png',
    'base/cutscene/intro/intro-005.png',
    # (stage 23) the ending's final slides (cutscene/ending/final.txt)
    'base/cutscene/ending/ending-001.png',
    'base/cutscene/ending/ending-002.png',
    'base/cutscene/ending/ending-003.png',
    'base/cutscene/ending/ending-004.png',
    'base/cutscene/ending/ending-005.png',
}
FIXED = [[0, 0, 0], [255, 255, 255]]
W = np.array([3, 4, 2], float) ** 0.5      # agfx.c nearest(): 3 r2 + 4 g2 + 2 b2


def snap(p):
    return np.clip(np.round(np.asarray(p, float) / 17) * 17, 0, 255)


def fit(rgb, n=16, fixed=FIXED, iters=20, rare=0.5):
    """k-means on 12-bit colour bins weighted count ** rare (rare colours -
    logo highlights, thrusters - get a say), near-black left to the fixed
    black; duplicates after snapping are refilled with the worst-served
    colour"""
    X = rgb.reshape(-1, 3).astype(int)
    key = (X[:, 0] // 16) * 256 + (X[:, 1] // 16) * 16 + X[:, 2] // 16
    u, inv, cnt = np.unique(key, return_inverse=True, return_counts=True)
    inv = inv.reshape(-1)
    sums = np.zeros((len(u), 3))
    np.add.at(sums, inv, X)
    U = sums / cnt[:, None]
    wt = cnt.astype(float) ** rare
    keep = U @ [0.3, 0.59, 0.11] > 20
    U, wt = U[keep], wt[keep]
    F = np.array(fixed, float)
    k = n - len(F)
    Xk = X[(X @ [0.3, 0.59, 0.11]) > 20]
    side = int(np.ceil(np.sqrt(len(Xk))))
    pad = np.zeros((side * side, 3), np.uint8)
    pad[:len(Xk)] = Xk
    pad[len(Xk):] = Xk[0]
    qi = Image.fromarray(pad.reshape(side, side, 3)).quantize(
        k, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    C = np.array(qi.getpalette()[:k * 3], float).reshape(-1, 3)
    for _ in range(iters):
        P = np.vstack([F, C])
        a = (((U[:, None, :] - P[None, :, :]) * W) ** 2).sum(-1).argmin(1)
        for j in range(k):
            m = a == j + len(F)
            if m.any():
                C[j] = (U[m] * wt[m, None]).sum(0) / wt[m].sum()
    out = []
    for c in snap(np.vstack([F, C])).tolist():
        if c not in out:
            out.append(c)
    while len(out) < n:
        Pa = np.array(out, float)
        d = (((U[:, None, :] - Pa[None, :, :]) * W) ** 2).sum(-1).min(1) * wt
        c = snap(U[d.argmax()]).tolist()
        if c in out:
            break
        out.append(c)
    while len(out) < n:
        out.append([0, 0, 0])
    return np.array(out, float)


def dither(rgb, P):
    """Floyd-Steinberg, serpentine; returns indices into P"""
    h, w, _ = rgb.shape
    img = rgb.astype(float).copy()
    idx = np.zeros((h, w), np.uint8)
    for y in range(h):
        fwd = y % 2 == 0
        dx = 1 if fwd else -1
        for x in (range(w) if fwd else range(w - 1, -1, -1)):
            c = img[y, x]
            k = int((((P - c) * W) ** 2).sum(1).argmin())
            idx[y, x] = k
            e = c - P[k]
            if 0 <= x + dx < w:
                img[y, x + dx] += e * (7 / 16)
            if y + 1 < h:
                if 0 <= x - dx < w:
                    img[y + 1, x - dx] += e * (3 / 16)
                img[y + 1, x] += e * (5 / 16)
                if 0 <= x + dx < w:
                    img[y + 1, x + dx] += e * (1 / 16)
    return idx


def band_starts(h, H):
    """band start lines (in the picture): every H screen lines, none where
    Timer B serves the bottom border (hw.s: screen lines 196-202). A
    picture lower than the screen is shown centred (intro slides: 200
    lines from line 20), so the screen lines count."""
    oy = (240 - h) // 2 if h < 240 else 0
    out = [0]
    for sy in range(oy + 1, oy + h):
        if sy % H == 0 and not 196 <= sy <= 202:
            out.append(sy - oy)
    return out


def dither_bands(rgb, pals, starts):
    """Floyd-Steinberg, serpentine, each row with its band's palette.
    (stage 83) The error of a band's last row is not carried down into the
    next band: that band's 16 colours are fitted to its own rows, and the
    previous band's error pushed its first row onto whatever pen absorbed
    it - one-row streaks at band starts (the main menu's green line across
    the box at line 104 and the blue one beside "Super Melee!", the
    title's lines 87-90 and 120). Blurred error -10 %, streak rows
    4 -> 0 (menu), 8 -> 1 (title). env OLDDITHER=1: as before."""
    import os
    keep = bool(os.environ.get('OLDDITHER'))
    h, w, _ = rgb.shape
    img = rgb.astype(float).copy()
    idx = np.zeros((h, w), np.uint8)
    nxt = set(starts[1:])
    b = 0
    for y in range(h):
        while b + 1 < len(starts) and starts[b + 1] <= y:
            b += 1
        P = pals[b]
        fwd = y % 2 == 0
        dx = 1 if fwd else -1
        down = y + 1 < h and (keep or (y + 1) not in nxt)
        for x in (range(w) if fwd else range(w - 1, -1, -1)):
            c = img[y, x]
            k = int((((P - c) * W) ** 2).sum(1).argmin())
            idx[y, x] = k
            e = c - P[k]
            if 0 <= x + dx < w:
                img[y, x + dx] += e * (7 / 16)
            if down:
                if 0 <= x - dx < w:
                    img[y + 1, x - dx] += e * (3 / 16)
                img[y + 1, x] += e * (5 / 16)
                if 0 <= x + dx < w:
                    img[y + 1, x + dx] += e * (1 / 16)
    return idx


def screen_pic_bands(im, H=None):
    """stage 12: 16 colours per band of H lines (black, white kept in
    every band) -> (starts, palettes [nb][16][3], index bytes)"""
    import os
    H = H or int(os.environ.get('PICBAND', '8'))
    rgb = np.asarray(im.convert('RGB'))
    h = rgb.shape[0]
    starts = band_starts(h, H)
    pals = []
    for b, y0 in enumerate(starts):
        y1 = starts[b + 1] if b + 1 < len(starts) else h
        # a row of context either side: neighbouring bands share some
        # colours, so the dither's carried error lands on near colours
        sub = rgb[max(0, y0 - 1):min(h, y1 + 1)]
        if (sub.reshape(-1, 3) @ [0.3, 0.59, 0.11] > 20).sum() < 16:
            pals.append(np.array(FIXED + [[0, 0, 0]] * 14, float))
            continue
        pals.append(fit(sub))
    idx = dither_bands(rgb, pals, starts)
    return starts, [p.astype(int).tolist() for p in pals], idx.tobytes()


def screen_pic(im):
    """PIL image -> (palette as 16 [r,g,b] ints, index bytes)"""
    rgb = np.asarray(im.convert('RGB'))
    P = fit(rgb)
    return P.astype(int).tolist(), dither(rgb, P).tobytes()


def show_bands(starts, pals, idx, w, h):
    a = np.frombuffer(idx, np.uint8).reshape(h, w)
    out = np.zeros((h, w, 3), np.uint8)
    for b, y0 in enumerate(starts):
        y1 = starts[b + 1] if b + 1 < len(starts) else h
        out[y0:y1] = np.array(pals[b], np.uint8)[a[y0:y1]]
    return Image.fromarray(out)


if __name__ == '__main__':
    import sys
    im = Image.open(sys.argv[1])
    if len(sys.argv) > 3:       # band height: the stage-12 banded fit
        st, pals, idx = screen_pic_bands(im, int(sys.argv[3]))
        ste = show_bands(st, pals, idx, im.size[0], im.size[1])
        pal = len(st)
    else:
        pal, idx = screen_pic(im)
        P = np.array(pal, np.uint8)
        ste = Image.fromarray(P[np.frombuffer(idx, np.uint8)].reshape(im.size[1], im.size[0], 3))
    o = Image.new('RGB', (im.size[0] * 2 + 8, im.size[1]))
    o.paste(im.convert('RGB'), (0, 0))
    o.paste(ste, (im.size[0] + 8, 0))
    o.save(sys.argv[2])
    print(pal)
