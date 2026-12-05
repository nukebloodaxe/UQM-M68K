# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""cbplan.py - the aliens' frames converted through the comm bands (stage 48).

agfx.c cb_planar converts each alien frame (an indexed AIMG) at its first
draw in a conversation: every row through the pens of its raster band
(_comm/<race>, tools/commfit.py). The pens depend on the fit and on the
pens the run time keeps out of the window (the frame and the status panel
on the band's lines, the subtitle pens) - the same in every conversation
the sessions reach. This file makes those conversions here, for that
expected set of kept pens: _cbpl/<race>. The STE checks every pen it would
have used against the file's (the same lookups, cb_nearest included, so
its pen table ends as it would have) and reads the planes straight into
the frame's planar version; anything else is converted as before.

File _cbpl/<race> (big-endian):
  "ACBP" u16 version 1, u16 wx, u16 wy, u16 H, u16 nbands, u16 ncm,
  u16 ncel, u16 0, then ncel x ncm u32 record offsets (cel k, colormap
  10 + m at [k * ncm + m]; 0 = none)
  record: u16 hlen (header bytes, even), u16 xs, ys, w, h, xo, wpl,
    u16 flags (1 opaque: mask not stored, all ones; 2 the xo margin
    pixels take index 0's pen, filled in by the STE), u16 nseg,
    per segment: u8 band, u8 n, u16 r0, u16 r1 (image rows),
      n x (u8 index, u8 pen | 0x80 the image has this index in those rows),
    padded to even; then the planes (h x wpl x 4 words), then the mask
    (h x wpl words) unless opaque
Env: CBPL_RESV (27 hex words, the kept pens of each band), CBPL_TPENS,
CBPL_WX, CBPL_WY; NOCBPL=1 in mkpack: no file.
"""
import os
import struct

import numpy as np

# what the sessions show (CBCONV.TST: "cbconv window" in UQM.LOG)
RESV = ('120d 120d 001d 002d 10cd 801d 001d 001d 001d 008d 058d 061d 000d '
        '0c0f 080f 058f 20af 801d 801d 010d 018d 358d 001d 801d 801d 010d 008d')
TPENS = 0x0003
WX, WY = 7, 10


def parse_fit(q):
    """_comm/<race> -> H, nb, S, bands [(mem, init, reps)], ncm"""
    assert q[:4] == b'ACBF'
    _v, H, nb, _ih = struct.unpack('>HHHH', q[4:12])
    nS = q[12]
    S = list(q[13:13 + nS])
    p = 13 + nS
    p += p & 1
    bands = []
    ncm = 1
    for _b in range(nb):
        M = struct.unpack('>H', q[p:p + 2])[0]
        mem = list(struct.unpack('>%dH' % M, q[p + 2:p + 2 + 2 * M]))
        if any(m & 0x100 for m in mem):
            ncm = 2
        init = list(q[p + 2 + 2 * M:p + 2 + 3 * M])
        p += 2 + 3 * M + (M & 1)
        nrep = struct.unpack('>H', q[p:p + 2])[0]
        p += 2
        reps = []
        for _i in range(nrep):
            slot, nm = struct.unpack('>HH', q[p:p + 4])
            reps.append((slot, list(struct.unpack('>%dH' % nm, q[p + 4:p + 4 + 2 * nm]))))
            p += 4 + 2 * nm
        bands.append((mem, init, reps))
    return H, nb, S, bands, ncm


def pens(fit, resv, tpens):
    """agfx.c cb_pens: pm[cm][band][index] (0xff: not a member)"""
    H, nb, S, bands, ncm = fit
    pm = np.full((ncm, nb, 256), 0xff, np.int32)
    for b, (mem, init, reps) in enumerate(bands):
        taken = resv[b] | tpens
        for s in S:
            taken |= 1 << s
        fp = [i for i in range(16) if not taken & (1 << i)]
        M = min(len(mem), 512)
        pen = list(init[:M])
        for k, (slot, moved) in enumerate(reps):
            if k >= len(fp):
                break
            for m in moved:
                if m < M:
                    pen[m] = fp[k]
        for i in range(M):
            v = mem[i]
            if not v & 0x100:
                pm[0, b, v & 255] = pen[i]
            elif ncm > 1:
                pm[1, b, v & 255] = pen[i]
    return pm


def planes(pix, groups):
    """pens (rows x groups*16) -> words (rows x groups x 4)"""
    r = pix.reshape(pix.shape[0], groups, 16)
    wt = (1 << np.arange(15, -1, -1)).astype(np.int64)
    out = np.zeros((pix.shape[0], groups, 4), np.int64)
    for k in range(4):
        out[:, :, k] = (((r >> k) & 1) * wt).sum(-1)
    return out


def record(img, xs, ys, cmi, pm, H, nb, wy):
    w, h, t, idx = img
    xo = xs & 15
    pw = w + xo
    wpl = (pw + 15) >> 4
    full, rem = pw >> 4, pw & 15
    if t > 255:
        return None
    opaque = t < 0 or not (idx == t).any()
    forced = t if t >= 0 else 0
    segs = []
    penrow = np.zeros(h, np.int32)  # band of each row
    y = 0
    lastb = -1
    while y < h:
        if ys + y < wy:
            b = 0
        else:
            b = (ys + y - wy) // H
        b = min(b, nb - 1)
        r0 = y
        r1 = wy + (b + 1) * H - ys
        if b == nb - 1 or r1 > h:
            r1 = h
        present = set(np.unique(idx[r0:r1]).tolist())
        used = sorted(present | {forced})
        ent = []
        for i in used:
            if t >= 0 and i == t:
                continue        # (pen 0, no lookup)
            pn = int(pm[cmi, b, i])
            if pn == 0xff:
                if i in present:
                    return None     # (cb_nearest on the STE: its colours)
                ent.append((i, 0))
                continue
            ent.append((i, pn | (0x80 if i in present else 0)))
        segs.append((b, r0, r1, ent))
        penrow[r0:r1] = b
        lastb = b
        y = r1
    # the rows' pens
    tab = np.zeros((nb, 256), np.int32)
    for b, r0, r1, ent in segs:
        for i, pn in ent:
            tab[b, i] = pn & 15
    margin = forced if t >= 0 else 0
    pix = np.zeros((h, wpl * 16), np.int32)
    msk = np.zeros((h, wpl * 16), np.int32)
    for y in range(h):
        b = penrow[y]
        row = np.concatenate([np.full(xo, margin, np.int32), idx[y]])
        pr = tab[b][row]
        if t >= 0:
            pr[row == t] = 0
        if t < 0:
            pr[:xo] = 0     # (index 0's pen: the STE's)
        pix[y, :pw] = pr
        msk[y, :pw] = (row != t) if t >= 0 else 1
    pl = planes(pix, wpl)
    flags = (1 if opaque else 0) | (2 if (t < 0 and xo) else 0)
    hd = bytearray(struct.pack('>HHHHHHHHH', 0, xs, ys, w, h, xo, wpl, flags, len(segs)))
    for b, r0, r1, ent in segs:
        hd += struct.pack('>BBHH', b, len(ent), r0, r1)
        for i, pn in ent:
            hd += bytes([i, pn])
    if len(hd) & 1:
        hd += b'\0'
    struct.pack_into('>H', hd, 0, len(hd))
    body = pl.astype('>u2').tobytes()
    if not opaque:
        mk = planes(msk, wpl)[:, :, 0]
        body += mk.astype('>u2').tobytes()
    return bytes(hd) + body


def aimg_parse(g):
    w, h, t, n = struct.unpack('>HHhH', g[4:12])
    idx = np.frombuffer(g[12 + 3 * n:12 + 3 * n + w * h], np.uint8).reshape(h, w).astype(np.int32)
    return w, h, t, idx


# (stage 53) the kept pens once a sale's cargo display has been drawn in
# the status panel (agfx.c atari_comm_panel_pens: "the panel's pens (grew),
# resv ..." with CBCONV.TST; t_sell for the commander, s14_trade for the
# Melnorme): _cbps/<race>, the frames the STE draws again for them
SALE = {
    'commander': ('120d 120d 0e1d 0e2d 12cd 861d 0e1d 0e1d 0e1d 0e8d 078d '
                  '0e1d 0e0d 4e0f 0e0f 078f 22af 861d 861d 0f0d 078d 358d '
                  '20bd 861d 861d 0f0d 0e8d'),
}
SALE['melnorme'] = SALE['commander']


def build(files, resv_s=None, prefix='_cbpl/', only=None):
    """mkpack: {'_cbpl/<race>': data} for each race with a _comm fit
    (stage 53: resv_s / prefix / only - another set of kept pens for some
    races, e.g. build_sale)"""
    resv = [int(x, 16) for x in (resv_s or os.environ.get('CBPL_RESV', RESV)).split()]
    tpens = int(os.environ.get('CBPL_TPENS', str(TPENS)), 0)
    wx = int(os.environ.get('CBPL_WX', WX))
    wy = int(os.environ.get('CBPL_WY', WY))
    out = {}
    nrec = nskip = 0
    for n in sorted(files):
        if not n.startswith('_comm/'):
            continue
        race = n[6:]
        if only is not None and race not in only:
            continue
        ani = files.get('base/comm/%s/%s.ani' % (race, race))
        if ani is None:
            continue
        fit = parse_fit(files[n])
        H, nb, S, bands, ncm = fit
        if len(resv) < nb:
            continue
        pm = pens(fit, resv, tpens)
        lines = [l for l in ani.decode('latin-1').split('\n')]
        if lines and lines[-1] == '':
            lines.pop()
        ncel = len(lines)
        recs = []
        for ln in lines:
            tok = ln.split()
            g = files.get('base/comm/%s/%s' % (race, tok[0].lower())) if tok else None
            if g is None or g[:4] != b'AIMG' or len(tok) < 5:
                recs.append([None] * ncm)
                continue
            img = aimg_parse(g)
            xs, ys = wx - int(tok[3]), wy - int(tok[4])
            r = []
            for m in range(ncm):
                rec = record(img, xs, ys, m, pm, H, nb, wy)
                if rec is None:
                    nskip += 1
                else:
                    nrec += 1
                r.append(rec)
            recs.append(r)
        hd = bytearray(b'ACBP' + struct.pack('>HHHHHHHH', 1, wx, wy, H, nb, ncm, ncel, 0))
        body = bytearray()
        offs = []
        base = len(hd) + 4 * ncel * ncm
        for r in recs:
            for rec in r:
                if rec is None:
                    offs.append(0)
                else:
                    offs.append(base + len(body))
                    body += rec
                    if len(body) & 1:
                        body += b'\0'
        out[prefix + race] = bytes(hd) + struct.pack('>%dI' % len(offs), *offs) + bytes(body)
    print('comm band planes (%s):' % prefix[:-1], len(out), sum(len(v) for v in out.values()),
          'bytes,', nrec, 'records,', nskip, 'left to the STE')
    return out


def build_sale(files):
    """(stage 53) _cbps/<race>: the frames for a sale's kept pens"""
    out = {}
    for race, r in sorted(SALE.items()):
        out.update(build(files, r, '_cbps/', [race]))
    return out
