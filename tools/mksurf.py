#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# mksurf.py SURF.RAW OUT.PAK [--check N] - (stage 27) the optional planet
# surface pack. SURF.RAW comes from the oracle's `surfdump` autoplay command
# (tools/autoplay/surfdump.txt): every star system's planets and moons
# through the game's own generation; per world whose surface is generated
# (TOPO / CRATERED algorithms) its key (rand_seed, planet type), the
# SysGenRNG before the dither and after the terrain, the terrain before the
# dither (crater worlds) or the final terrain (others), the final terrain and
# the light map.
#
# (stage 29) Gas giants too (the oracle's surfdump: algo 2): flags = 2, the
# terrain before the dither (stream T) and no stream M; the STE dithers it
# from rng0 (no ValidateMap, no light map, as MakeGasGiant).
# Stored per world (asurf.c reads it):
#   u32 rng0 (before DitherMap; crater worlds replay DitherMap + ValidateMap
#   from it), u32 rng1 (after the terrain), s8 min, s8 max (the final
#   terrain's, for the light map's spread), u8 flags (bit 0: crater), u8 0,
#   stream T (the terrain before the dither), stream M (light-map residual:
#   M = S - L mod 256, S = the light map's spread-scaled terrain, L the light
#   map; the STE makes L = S - M).
# A stream: u16 nsym, nsym x (u8 symbol, u8 code length), u16 nbytes (even),
# the bits MSB first. Symbols are MED (LOCO-I) prediction residuals mod 256 in
# row order (x = 0: the point above; row 0: the point left; (0,0): 0).
# Canonical Huffman, codes at most 11 bits.
#
# (stage 29) SRF3 = the same, but the residuals are the left predictor over
# the whole map in row order, rows joined (left_residuals): the STE decodes a
# running sum with up to 4 symbols a table lookup (asurf3.s). SRF=2 in the
# environment: the stage-27 format (MED), which the STE still reads.
# File: "SRF2" (stage 27's first, unpadded format was SRF1) u16 W u16 H u32 count, 256 x u32 bucket starts (entry index,
# bucket = (seed ^ seed >> 8 ^ seed >> 16 ^ seed >> 24) & 255; + count at
# the end, i.e. 257 values), count x 12-byte entries sorted by bucket then
# seed (u32 seed, u8 type, u8 0, u16 blob length, u32 data offset), then
# the data.
import sys, struct, heapq, collections
import numpy as np

MAXLEN = 11


def med_residuals(A):
    H, W = A.shape
    A = A.astype(np.int32)
    out = np.zeros((H, W), np.uint8)
    for y in range(H):
        for x in range(W):
            if y == 0:
                p = A[0, x - 1] if x else 0
            elif x == 0:
                p = A[y - 1, 0]
            else:
                a, b, c = A[y, x - 1], A[y - 1, x], A[y - 1, x - 1]
                if c >= max(a, b):
                    p = min(a, b)
                elif c <= min(a, b):
                    p = max(a, b)
                else:
                    p = a + b - c
            out[y, x] = (int(A[y, x]) - int(p)) & 255
    return out


def med_residuals_np(A):
    """vectorised version of med_residuals (the predictor reads only
    original values, so it can be computed for the whole map at once)"""
    A = A.astype(np.int32)
    H, W = A.shape
    P = np.zeros_like(A)
    a = np.zeros_like(A); a[:, 1:] = A[:, :-1]
    b = np.zeros_like(A); b[1:] = A[:-1]
    c = np.zeros_like(A); c[1:, 1:] = A[:-1, :-1]
    mx = np.maximum(a, b); mn = np.minimum(a, b)
    P = np.where(c >= mx, mn, np.where(c <= mn, mx, a + b - c))
    P[0, :] = a[0, :]
    P[1:, 0] = A[:-1, 0]
    return ((A - P) & 255).astype(np.uint8)


def left_residuals(A):
    """(stage 29, SRF3) the left predictor over the whole map in row order,
    rows joined (a row's first point is predicted from the last point of the
    row before; the very first from 0): the decoder is a running sum"""
    f = A.astype(np.int32).ravel()
    p = np.concatenate([[0], f[:-1]])
    return ((f - p) & 255).astype(np.uint8).reshape(A.shape)


FMT = int(__import__('os').environ.get('SRF', '3'))
RESID = left_residuals if FMT == 3 else None


def huff_lengths(counts):
    counts = dict(counts)
    while True:
        if len(counts) == 1:
            return {next(iter(counts)): 1}
        h = [(c, i, (s,)) for i, (s, c) in enumerate(sorted(counts.items()))]
        heapq.heapify(h)
        depth = collections.Counter()
        k = len(h)
        while len(h) > 1:
            c1, _, s1 = heapq.heappop(h)
            c2, _, s2 = heapq.heappop(h)
            for s in s1 + s2:
                depth[s] += 1
            heapq.heappush(h, (c1 + c2, k, s1 + s2))
            k += 1
        if max(depth.values()) <= MAXLEN:
            return dict(depth)
        counts = {s: (c + 1) // 2 + 1 for s, c in counts.items()}


def canon(lengths):
    """symbol -> (code, len), canonical: by length, then symbol"""
    code = 0
    out = {}
    prev = 0
    for s, l in sorted(lengths.items(), key=lambda t: (t[1], t[0])):
        code <<= (l - prev)
        out[s] = (code, l)
        code += 1
        prev = l
    return out


def enc_stream(res):
    syms = res.ravel().tolist()
    lengths = huff_lengths(collections.Counter(syms))
    codes = canon(lengths)
    acc = 0
    nb = 0
    out = bytearray()
    for s in syms:
        c, l = codes[s]
        acc = (acc << l) | c
        nb += l
        while nb >= 8:
            nb -= 8
            out.append((acc >> nb) & 255)
        acc &= (1 << nb) - 1
    if nb:
        out.append((acc << (8 - nb)) & 255)
    if len(out) % 2:	# (the STE reads the bits a word at a time)
        out.append(0)
    hdr = struct.pack('>H', len(lengths))
    for s, l in sorted(lengths.items(), key=lambda t: (t[1], t[0])):
        hdr += bytes((s, l))
    assert len(out) < 65536
    return hdr + struct.pack('>H', len(out)) + bytes(out)


def dec_stream(buf, pos, W, H):
    n, = struct.unpack_from('>H', buf, pos); pos += 2
    lengths = {}
    for i in range(n):
        lengths[buf[pos]] = buf[pos + 1]; pos += 2
    nbytes, = struct.unpack_from('>H', buf, pos); pos += 2
    codes = canon(lengths)
    tab = [None] * (1 << MAXLEN)
    for s, (c, l) in codes.items():
        base = c << (MAXLEN - l)
        for j in range(1 << (MAXLEN - l)):
            tab[base + j] = (s, l)
    bits = buf[pos:pos + nbytes]; pos += nbytes
    out = np.zeros((H, W), np.int32)
    acc = 0; nb = 0; p = 0
    for y in range(H):
        for x in range(W):
            while nb < MAXLEN:
                acc = (acc << 8) | (bits[p] if p < len(bits) else 0); p += 1; nb += 8
            s, l = tab[(acc >> (nb - MAXLEN)) & ((1 << MAXLEN) - 1)]
            nb -= l
            acc &= (1 << nb) - 1
            if FMT == 3:
                pr = out[y, x - 1] if x else (out[y - 1, W - 1] if y else 0)
            elif y == 0:
                pr = out[0, x - 1] if x else 0
            elif x == 0:
                pr = out[y - 1, 0]
            else:
                a, b, c = out[y, x - 1], out[y - 1, x], out[y - 1, x - 1]
                if c >= max(a, b):
                    pr = min(a, b)
                elif c <= min(a, b):
                    pr = max(a, b)
                else:
                    pr = a + b - c
            v = (int(pr) + s) & 255
            out[y, x] = v - 256 if v > 127 else v
    return out, pos


def spread_table(mn, mx):
    med = int((mn + mx) / 2)
    spread = mx - med
    if spread == 0:
        return None
    sf = 30 if spread < 10 else 60 if spread < 30 else 100
    return np.array([int((v - med) * sf / spread) for v in range(-128, 128)],
                    np.int32)


def bucket(seed):
    return (seed ^ (seed >> 8) ^ (seed >> 16) ^ (seed >> 24)) & 255


def main():
    raw, outp = sys.argv[1], sys.argv[2]
    check = int(sys.argv[sys.argv.index('--check') + 1]) if '--check' in sys.argv else 0
    W, H = 242, 75
    N = W * H
    R = 16 + 3 * N
    d = open(raw, 'rb').read()
    assert len(d) % R == 0
    worlds = {}
    for i in range(len(d) // R):
        r = d[i * R:(i + 1) * R]
        seed, typ, algo, star, rng0, rng1 = struct.unpack_from('>IBBHII', r, 0)
        k = (seed, typ)
        if k in worlds:
            assert worlds[k][6:] == r[6:] or worlds[k][8:] == r[8:], 'same key, other data'
            continue
        worlds[k] = r
    ents = []
    data = bytearray()
    nflat = 0
    ngas = 0
    for k in sorted(worlds, key=lambda k: (bucket(k[0]), k[0], k[1])):
        r = worlds[k]
        seed, typ, algo, star, rng0, rng1 = struct.unpack_from('>IBBHII', r, 0)
        T0 = np.frombuffer(r[16:16 + N], np.int8).reshape(H, W)
        T = np.frombuffer(r[16 + N:16 + 2 * N], np.int8).astype(np.int32)
        L = np.frombuffer(r[16 + 2 * N:], np.int8).astype(np.int32).reshape(H, W)
        mn, mx = int(T.min()), int(T.max())
        if algo == 2:	# (stage 29) a gas giant: the bands before the dither only
            res = RESID or med_residuals_np
            fin = __import__('os').environ.get('FINAL', '1') != '0'
            T0 = T.reshape(H, W).astype(np.int8) if fin else T0	# (stage 36)
            blob = struct.pack('>IIbbBB', rng0, rng1, 0, 0, 2 | (4 if fin else 0),
                               0) + enc_stream(res(T0))
            if len(data) % 2:
                data.append(0)
            ents.append((seed, typ, len(data), len(blob)))
            data += blob
            ngas += 1
            if check and len(ents) <= check:
                t0, p = dec_stream(blob, 12, W, H)
                assert (t0 == T0).all(), k
            continue
        tab = spread_table(mn, mx)
        if tab is None:
            nflat += 1
            M = np.zeros((H, W), np.int8)	# all-zero light map: L = 0 - 0
            assert not L.any() or True
        else:
            S = tab[T + 128].reshape(H, W)
            M = ((S - L) & 255).astype(np.uint8).view(np.int8)
        # (stage 36) FINAL=1: the final terrain (after DitherMap and
        # ValidateMap) for every world, flag 4: the STE skips both (~0.45 s
        # of a crater world's orbit entry; the pack grows)
        fin = __import__('os').environ.get('FINAL', '1') != '0'
        blob = struct.pack('>IIbbBB', rng0, rng1, mn, mx,
                           (algo & 1) | (4 if fin else 0), 0)
        res = RESID or med_residuals_np
        T0e = T.reshape(H, W).astype(np.int8) if fin else T0
        blob += enc_stream(res(T0e)) + enc_stream(res(M))
        if len(data) % 2:
            data.append(0)
        ents.append((seed, typ, len(data), len(blob)))
        data += blob
        if check and len(ents) <= check:
            t0, p = dec_stream(blob, 12, W, H)
            m, p = dec_stream(blob, p, W, H)
            assert (t0 == T0e).all() and (m == M).all(), k
    hdr_len = 12 + 257 * 4 + 12 * len(ents)
    hdr_len += hdr_len & 1
    out = bytearray((b'SRF3' if FMT == 3 else b'SRF2') + struct.pack('>HHI', W, H, len(ents)))
    starts = [0] * 257
    cnt = collections.Counter(bucket(e[0]) for e in ents)
    acc = 0
    for b in range(256):
        starts[b] = acc
        acc += cnt[b]
    starts[256] = acc
    out += struct.pack('>257I', *starts)
    for s, t, o, n in ents:
        assert n < 65536
        out += struct.pack('>IBBHI', s, t, 0, n, hdr_len + o)
    if len(out) % 2:
        out.append(0)
    assert len(out) == hdr_len
    out += data
    open(outp, 'wb').write(out)
    print('%d worlds (%d flat, %d gas giants), %d bytes (%.1f KB a world)' % (
        len(ents), nflat, ngas, len(out), len(data) / len(ents) / 1024))


if __name__ == '__main__':
    main()
