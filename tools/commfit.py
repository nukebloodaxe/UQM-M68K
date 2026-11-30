# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""commfit.py - raster-band colour fits for the comm screens (stage 12).

The alien window (243x107, 63-197 colours) is shown with Timer B splits:
every H lines the free pens of the 16-colour palette get new colours.
Pens the frame/status panel use on a band's lines (found at run time) and
the subtitle pens stay as they are; the static pens S (black, the frame's
two greys: present on every line) can be used by the alien too.

A band's free pens stand for *rep* palette entries (medoids): the colour a
free pen shows is its rep's colour in the current colormap (comm colour
animations switch/blend whole colormaps, cmap 10, Ur-Quan/Kohr-Ah 10+11),
so a colormap change only rewrites the band palettes - nothing is redrawn.
Members are fitted on their colours in *every* table of the race's .ct,
so a member follows its rep through the animations.

How many pens are free depends on the band (run time), so the fit is a
greedy medoid order: rep 0 is the best single addition to S, rep 1 the
best next one, ... and for each step the members that move to it. The
runtime applies the first n steps for n free pens.

File _comm/<race> (big-endian):
  "ACBF" u16 version 1, u16 H, u16 nbands, u16 image height,
  u8 nS, S pens (padded to even)
  per band: u16 M, M x u16 member ((cmap - 10) << 8 | index),
            M x u8 initial pen (one of S), padded to even,
            u16 nrep, per rep: u16 member slot, u16 nmoves, nmoves x u16 slot
Usage (preview): python3 -I commfit.py CONTENT.zip RACE OUT.png [H]
"""
import io
import os
import struct
import sys
import zipfile

import numpy as np
from PIL import Image

# the default palette's static pens (apal.c): black, grey 0x88, grey 0x44
DEF_PAL = [(0x00, 0x00, 0x00), (0xff, 0xff, 0xff), (0x88, 0x88, 0x88),
           (0x44, 0x44, 0x44), (0xcc, 0x00, 0x00), (0xff, 0x88, 0x00),
           (0xff, 0xff, 0x00), (0x00, 0xcc, 0x00), (0x00, 0x66, 0x00),
           (0x00, 0x00, 0xcc), (0x44, 0x88, 0xff), (0x00, 0xcc, 0xcc),
           (0xcc, 0x00, 0xcc), (0x88, 0x44, 0x00), (0xcc, 0xcc, 0xcc),
           (0x66, 0x00, 0x00)]
STATIC = [0, 3, 2]
MAXREP = 15
W3 = np.array([3.0, 4.0, 2.0])
ANIM_W = 0.25          # an animation frame's pixel against the background's


def ste(c):
    """what the STE shows for an 8-bit gun (4 bits, nibble repeated)"""
    return (np.asarray(c) >> 4) * 17


def read_ct(data):
    """-> {cmap: [table 0 colours (256x3), table 1, ...]}"""
    n = struct.unpack('>I', data[4:8])[0]
    sizes = struct.unpack('>%dI' % n, data[12:12 + 4 * n])
    off = 12 + 4 * n
    maps = {}
    for s in sizes:
        e = data[off:off + s]
        a, b = e[0], e[1]
        for k in range(a, b + 1):
            p = np.frombuffer(e[2 + (k - a) * 768:2 + (k - a + 1) * 768],
                              np.uint8).reshape(256, 3).astype(np.int32)
            maps.setdefault(k, []).append(p)
        off += s
    return maps


def load_race(zf, race):
    """frames placed in the window: list of (cmap, x, y, idx array,
    opaque mask, weight); the .ct tables"""
    base = 'base/comm/%s/%s' % (race, race)
    names = {i.filename.lower(): i for i in zf.infolist()}
    ani = zf.read(names[base + '.ani']).decode('latin-1').split('\n')
    maps = read_ct(zf.read(names[base + '.ct']))
    frames = []
    for k, ln in enumerate(l for l in ani if l.strip()):
        t = ln.split()
        f, trans, cm, hx, hy = t[0], int(t[1]), int(t[2]), int(t[3]), int(t[4])
        im = Image.open(io.BytesIO(zf.read(names['base/comm/%s/%s' % (race, f.lower())])))
        if im.mode != 'P':
            continue
        a = np.array(im, dtype=np.int32)
        tr = trans if trans >= 0 else im.info.get('transparency')
        if isinstance(tr, (bytes, bytearray)):
            # per-index alpha: transparent = alpha < 128
            al = np.frombuffer(bytes(tr) + b'\xff' * (256 - len(tr)), np.uint8)
            op = al[a] >= 128
        elif tr is None:
            op = np.ones(a.shape, bool)
        else:
            op = a != tr
        frames.append((cm, -hx, -hy, a, op, 1.0 if k == 0 else ANIM_W))
    return frames, maps


def features(maps, cm, idx):
    """weighted colour of (cm, idx) in every table, concatenated"""
    ts = maps.get(cm) or maps[min(maps)]
    v = np.concatenate([ste(t[idx]) * np.sqrt(W3) for t in ts])
    return v / np.sqrt(len(ts))


def fit_band(members, wts, maps):
    """greedy medoids. members: list of (cm, idx). Returns initial static
    pen per member, reps [(slot, [moved slots])], and the error per step"""
    M = len(members)
    F = np.array([features(maps, cm, i) for cm, i in members], np.float64)
    ntab = F.shape[1] // 3
    w = np.asarray(wts, np.float64)
    # static pens: constant over the tables
    SF = np.array([np.tile(np.array(DEF_PAL[p], float) * np.sqrt(W3), ntab)
                   / np.sqrt(ntab) for p in STATIC])
    dS = ((F[:, None, :] - SF[None, :, :]) ** 2).sum(-1)      # M x nS
    init = np.argmin(dS, 1)
    cur = dS[np.arange(M), init]
    D = ((F[:, None, :] - F[None, :, :]) ** 2).sum(-1)        # M x M
    reps, errs = [], [float((w * cur).sum())]
    chosen = np.zeros(M, bool)
    for n in range(min(MAXREP, M)):
        gain = (w[:, None] * np.maximum(cur[:, None] - D, 0)).sum(0)
        gain[chosen] = -1
        c = int(np.argmax(gain))
        if gain[c] <= 0:
            break
        moved = np.nonzero(D[:, c] < cur)[0]
        cur[moved] = D[moved, c]
        chosen[c] = True
        reps.append((c, [int(m) for m in moved]))
        errs.append(float((w * cur).sum()))
    return [STATIC[i] for i in init], reps, errs


def fit_race(zf, race, H):
    frames, maps = load_race(zf, race)
    ih = frames[0][3].shape[0]
    nb = (ih + H - 1) // H
    out = bytearray(b'ACBF' + struct.pack('>HHHH', 1, H, nb, ih))
    out += bytes([len(STATIC)] + STATIC)
    if len(out) & 1:
        out += b'\0'
    fits = []
    for b in range(nb):
        y0, y1 = b * H, min(ih, b * H + H)
        hist = {}
        for cm, fx, fy, a, op, wt in frames:
            r0, r1 = max(y0, fy), min(y1, fy + a.shape[0])
            if r0 >= r1:
                continue
            sub = a[r0 - fy:r1 - fy]
            o = op[r0 - fy:r1 - fy]
            # (columns past the window's 242 still count: cheap)
            v, cnt = np.unique(sub[o], return_counts=True)
            for i, c in zip(v, cnt):
                hist[(cm, int(i))] = hist.get((cm, int(i)), 0) + c * wt
        members = sorted(hist)
        init, reps, errs = fit_band(members, [hist[m] for m in members], maps)
        fits.append((members, init, reps))
        out += struct.pack('>H', len(members))
        for cm, i in members:
            out += struct.pack('>H', ((cm - 10) & 0xff) << 8 | i)
        out += bytes(init)
        if len(out) & 1:
            out += b'\0'
        out += struct.pack('>H', len(reps))
        for c, moved in reps:
            out += struct.pack('>HH', c, len(moved))
            out += struct.pack('>%dH' % len(moved), *moved)
    return bytes(out), fits, frames, maps


def races(zf):
    n = set(i.filename.lower() for i in zf.infolist())
    out = []
    for f in sorted(n):
        p = f.split('/')
        if len(p) == 4 and p[:2] == ['base', 'comm'] and f.endswith('.ani') \
                and p[3] == p[2] + '.ani' and ('base/comm/%s/%s.ct' % (p[2], p[2])) in n:
            out.append(p[2])
    return out


def build(zip_paths, H=None):
    """mkpack: {'_comm/<race>': data} for every race with a .ct"""
    H = H or int(os.environ.get('COMMBAND', '4'))
    res = {}
    for z in zip_paths:
        with zipfile.ZipFile(z) as zf:
            for r in races(zf):
                try:
                    res['_comm/' + r] = fit_race(zf, r, H)[0]
                except Exception as e:      # (a race without a fit keeps
                    print('commfit: skip', r, e)   # the plain 16 colours)
    return res


def render(fits, frames, maps, H, nfree, table=0, frame_set=(0,)):
    """preview: what the STE shows with nfree free pens per band"""
    ih, iw = frames[0][3].shape
    img = np.zeros((ih, iw, 3), np.int32)
    for k in frame_set:
        cm, fx, fy, a, op, wt = frames[k]
        for y in range(a.shape[0]):
            for x in range(a.shape[1]):
                Y, X = y + fy, x + fx
                if not op[y, x] or not (0 <= Y < ih and 0 <= X < iw):
                    continue
                b = Y // H
                members, init, reps = fits[b]
                try:
                    m = members.index((cm, int(a[y, x])))
                except ValueError:
                    continue
                pen = ('s', init[m])
                for r, (c, moved) in enumerate(reps[:nfree]):
                    if m in moved:
                        pen = ('r', c)
                if pen[0] == 's':
                    img[Y, X] = DEF_PAL[pen[1]]
                else:
                    rc, ri = members[pen[1]]
                    img[Y, X] = ste(maps[rc][min(table, len(maps[rc]) - 1)][ri])
    return img


if __name__ == '__main__':
    z, race, out = sys.argv[1:4]
    H = int(sys.argv[4]) if len(sys.argv) > 4 else 4
    with zipfile.ZipFile(z) as zf:
        data, fits, frames, maps = fit_race(zf, race, H)
    print(race, len(data), 'bytes', 'bands', len(fits),
          'members max', max(len(f[0]) for f in fits))
    ih, iw = frames[0][3].shape
    orig = np.zeros((ih, iw, 3), np.int32)
    cm, fx, fy, a, op, _ = frames[0]
    orig[:] = maps[cm][0][a]
    rows = [orig]
    for nf in (6, 9, 11):
        rows.append(render(fits, frames, maps, H, nf))
    S = np.concatenate([np.pad(r, ((0, 4), (0, 0), (0, 0))) for r in rows], 0)
    Image.fromarray(S.astype(np.uint8)).resize((iw * 2, S.shape[0] * 2),
                                              Image.NEAREST).save(out)
