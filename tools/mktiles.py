#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
"""mktiles.py OUT.PAK MODULES.PAK CONTENT.zip... - (stage 92) MODULES.PAK
with each module also "compiled": everything the replay and the mixer would
work out on the STE - notes, effects, pitch stepping, volumes, loops - is
done here, once, and what is left is the song's rows as sums of 1-4 tiles:
finished pieces of sound a row long, at the ring's rate, added four bytes at
a time (port/src/atari/atile.s).

A song repeats itself: the same note at the same pitch and level in another
bar is the same tile, and voices that always sound together are one tile.
Which voices go together in which row is searched for (optimise: the fewest
bytes in all). A looped sample's loop is made to come out even after a
number of rows (its pitch moved by TOL = 6 cents at most): a long note is
then a few tiles, not a new one each row. A row's length is rounded to 4
samples (tempo: 0.3 % at most, mostly under 0.1).

Resampling: a windowed sinc below the lower of the two Nyquist rates (the
STE's own mixer takes the nearest sample: aliasing, most at 6 kHz).

An entry more a rate: hash ^ HX[rate], the size, "once" as the module's.
Its data (big-endian):
  "UQTL"  u16 rate (0: 6258, 1: 12517)  u16 rows  u16 loop row  u16 types
  u32 samples of the first pass   u32 size
  rows x u16 type;  types x { u16 samples, u16 tile[4] }: offset / 16 in the
  data, 0xffff none (the used ones first)
  tiles: none crosses a CHUNK (32 KB: the game loads the data in blocks)
A tile's four bytes are one 32-bit number, the sum of s[i] << (24 - 8i) with
signed s: longs add without a carry spoiling a neighbour more than once (the
sum's bytes are at most 1 low). A tile only ever used alone is plain bytes.
--only a,b: only the modules whose paths hold one of these get tiles.
--wav DIR: the finished songs, as the STE will play them."""
import collections, os, random, struct, sys, zipfile
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from modref import Mod, Player
from mkmusic import fnv
from mkpack import content_names

HX = {6258: 0x5a7e0625, 12517: 0x5a7e1251}
TOL = 0.0035
CHUNK = 32768
TAPS = 16
PEAK = 54.0


def walk(data, rate, loopfix=True):
    """the song as rows: (samples, (a voice's ticks or None, ...)); a tick:
    (sample, position 16.16, step 16.16, volume, samples) or None. Also the
    loop's row and the number of rows of the first pass."""
    m = Mod(data)
    p = Player(m, rate)
    idx = {id(s): i for i, s in enumerate(m.samples)}
    rows, seen, end, loop0, t0 = [], {}, None, 0, p.trigger

    def trig(c, offset=0):
        t0(c, offset)
        c.w = 0
        c.adj = None
    p.trigger = trig
    for c in p.ch:
        c.w = 0
        c.adj = None
    while len(rows) < 12000:
        if p.tick == 0:
            k = (p.pos, p.row)
            if k in seen and end is None:
                end, loop0 = len(rows), seen[k]
            if end is not None and len(rows) >= 2 * end - loop0:
                break       # (a second pass: its first rows may differ)
            seen.setdefault(k, len(rows))
            rows.append([0, [[] for _ in p.ch]])
            acc, done = 0.0, 0
        p.next_tick()
        p.log.clear()
        p.tickleft = 0
        acc += rate * 5 / (2 * p.bpm)
        n = int(round(acc / 4)) * 4 - done
        done += n
        rows[-1][0] += n
        for i, c in enumerate(p.ch):
            if not c.on or not c.out_period:
                rows[-1][1][i].append(None)
                continue
            st, s = p.step[min(c.out_period, 1023)], c.smp
            a = (c.pos << 16) + c.frac
            if c.adj and c.adj[0] == st:    # an even loop: from its anchor
                _, use, a0, cnt, per = c.adj
                b = s['ls'] << 16
                a = b + (a0 - b + (cnt % per) * use) % (s['ll'] << 16)
                c.adj = (st, use, a0, cnt + n, per)
            else:
                use, c.adj = st, None
            rows[-1][1][i].append((idx[id(s)], a, use, c.vol, n)
                                  if c.vol else None)
            a += use * n
            if s['ll']:
                b, ll = s['ls'] << 16, s['ll'] << 16
                if a >= b + ll:
                    a = b + (a - b) % ll
                    c.w = 1
            elif a >= s['len'] << 16:
                c.on = False
            a = int(a)
            c.pos, c.frac = a >> 16, a & 0xffff
        if p.tick == 0 and loopfix:
            N = rows[-1][0]
            for c in p.ch:
                if c.on and c.w and not c.adj and c.smp['ll'] and c.period:
                    st, ll = p.step[min(c.period, 1023)], c.smp['ll'] << 16
                    for per in range(1, 33):
                        x = per * N * st / ll
                        r = round(x)
                        if r and abs(x - r) / x < TOL:
                            c.adj = (st, r * ll / (per * N),
                                     (c.pos << 16) + c.frac, 0, per * N)
                            break
    R = [(n, tuple(tuple(t) if any(t) else None for t in v)) for n, v in rows]
    K = [(n, tuple(key(t) for t in v)) for n, v in R]
    if end is None:
        return m, R, K, 0, len(R)
    j = len(K) - end
    while j > 0 and K[end + j - 1] == K[loop0 + j - 1]:
        j -= 1
    if j >= len(K) - end:
        j = 0
    return m, R[:end + j], K[:end + j], loop0 + j, end


def key(t):
    return None if t is None else tuple(None if x is None else (
        x[0], round(x[1] / 64), round(x[2], 1), x[3], x[4]) for x in t)


class Render:
    def __init__(self, m):
        self.m, self.c = m, {}
        self.d = [np.frombuffer(s['data'] + b'\0', np.int8).astype(float)
                  for s in m.samples]

    def tick(self, x):
        smp, a, st, vol, n = x
        q, d = self.m.samples[smp], self.d[smp]
        p = (a + np.arange(n) * st) / 65536.0
        fc = min(1.0, 0.94 * 65536.0 / st)
        h = int(np.ceil(TAPS / 2 / fc))
        i0 = np.floor(p).astype(np.int64)
        k = np.arange(-h + 1, h + 1)
        i = i0[:, None] + k[None, :]
        t = k[None, :] - (p - i0)[:, None]
        w = fc * np.sinc(fc * t) * np.where(
            np.abs(t) < h, 0.5 + 0.5 * np.cos(np.pi * t / h), 0)
        if q['ll']:
            i = np.where(i >= q['ls'] + q['ll'],
                         q['ls'] + (i - q['ls']) % q['ll'], i)
        ok = (i >= 0) & (i < min(len(d), q['len']))
        return (np.where(ok, d[np.clip(i, 0, len(d) - 1)], 0) * w).sum(1) * vol

    def row(self, t, k, n, lens):
        if (k, n) not in self.c:
            self.c[k, n] = np.concatenate(
                [np.zeros(l) if x is None else self.tick(x)
                 for x, l in zip(t, lens)])
        return self.c[k, n]


def ticklens(n, v):
    """the row's ticks' lengths (a tick no voice sounds in: what is left)"""
    vs = [t for t in v if t]
    if not vs:
        return [n]
    L = [next((x[4] for x in col if x), None) for col in zip(*vs)]
    miss = [i for i, l in enumerate(L) if l is None]
    left = n - sum(l for l in L if l)
    for j, i in enumerate(miss):
        L[i] = left * (j + 1) // len(miss) - left * j // len(miss)
    return L


def partitions(n):
    def rec(i, ps):
        if i == n:
            yield [tuple(x) for x in ps]
            return
        for x in ps:
            x.append(i)
            yield from rec(i + 1, ps)
            x.pop()
        ps.append([i])
        yield from rec(i + 1, ps)
        ps.pop()
    return list(rec(0, []))


def optimise(keys, nch, lam=0.03, seed=1):
    """for each different row its tiles: ((n, voices' keys), ...)"""
    U = list(collections.Counter(keys))
    rng = random.Random(seed)
    P = partitions(nch)
    opts = {}
    for n, v in U:
        o = {}
        for pt in P:
            t = [(n, tuple(sorted((v[i] for i in g if v[i]), key=str)))
                 for g in pt]
            t = tuple(sorted((x for x in t if x[1]), key=str))
            if len(t) <= 4:
                o[t] = 1
        opts[n, v] = list(o)
    best = None
    for start in range(4):
        ref, ch = collections.Counter(), {}
        for u in U:
            o = opts[u]
            ch[u] = (max(o, key=len) if start == 0 else min(o, key=len)
                     if start == 1 else rng.choice(o))
            ref.update(ch[u])
        us = list(U)
        for it in range(60):
            moved = 0
            rng.shuffle(us)
            for u in us:
                if len(opts[u]) < 2:
                    continue
                for t in ch[u]:
                    ref[t] -= 1
                b = min(opts[u], key=lambda o: (
                    sum(u[0] for t in o if ref[t] <= 0) + lam * u[0] * len(o),
                    rng.random()))
                moved += b != ch[u]
                ch[u] = b
                ref.update(b)
            if it > 6 and moved <= len(us) // 200:
                break
        size = sum(t[0] for t in ref if ref[t] > 0)
        if best is None or size < best[0]:
            best = (size, dict(ch))
    return best[1]


def packed(b, plain):
    """a tile's bytes (see above)"""
    s = b.astype(np.int64)
    if plain:
        return s.astype(np.int8).tobytes()
    s = s.reshape(-1, 4)
    v = (s[:, 0] << 24) + (s[:, 1] << 16) + (s[:, 2] << 8) + s[:, 3]
    return (v & 0xffffffff).astype('>u4').tobytes()


def compile_mod(data, rate):
    m, R, K, loop, end = walk(data, rate)
    r = Render(m)
    peak, done, sound = 1.0, set(), {}
    for (n, v), k in zip(R, K):
        if k in done:
            continue
        done.add(k)
        L = ticklens(n, v)
        y = np.zeros(n)
        for t, kt in zip(v, k[1]):
            if t:
                y += r.row(t, kt, n, L)
        peak = max(peak, float(np.abs(y).max()))
    g = min(PEAK / peak, 4 * 7 / 4096)
    # a voice too quiet for one step of the output is not there
    quiet = {kn for kn, y in r.c.items() if np.abs(y).max() * g < 0.4}
    K = [(n, tuple(None if t is None or (t, n) in quiet else t for t in v))
         for n, v in K]
    ch = optimise(K, m.ch)
    use = {}
    for u, ts in ch.items():
        for t in ts:
            use[t] = max(use.get(t, 0), len(ts))
    types = {}
    seq = []
    for k in K:
        t = (k[0], ch[k])
        seq.append(types.setdefault(t, len(types)))
    head = 20 + 2 * len(seq) + 10 * len(types)
    head = (head + 15) & ~15
    # tiles in the order they are first heard, into chunks, first fit
    order = {}
    for t in types:
        for x in t[1]:
            order.setdefault(x, len(order))
    room, at, blob = [CHUNK - head], {}, {}
    if head > CHUNK:
        raise SystemExit('tables over a chunk')
    fill = [head]
    for t in sorted(order, key=lambda x: (order[x] // 64, -x[0], order[x])):
        n = (t[0] + 15) & ~15
        for c in range(len(fill)):
            if fill[c] + n <= CHUNK:
                break
        else:
            c = len(fill)
            fill.append(0)
        at[t] = c * CHUNK + fill[c]
        fill[c] += n
        y = sum((r.c[k, t[0]] for k in t[1]), np.zeros(t[0])) * g
        blob[t] = np.clip(np.rint(y), -58, 58).astype(np.int64)
    size = (len(fill) - 1) * CHUNK + fill[-1]
    if size > 0xffff * 16:
        raise SystemExit('over 1 MB')
    out = bytearray(size)
    once = sum(n for n, _ in K[:end])
    struct.pack_into('>4sHHHHII', out, 0, b'UQTL', rate > 9000, len(seq),
                     loop, len(types), once, size)
    struct.pack_into('>%dH' % len(seq), out, 20, *seq)
    o = 20 + 2 * len(seq)
    for n, ts in types:
        a = [at[t] >> 4 for t in ts] + [0xffff] * (4 - len(ts))
        struct.pack_into('>5H', out, o, n, *a)
        o += 10
    for t, a in at.items():
        out[a:a + t[0]] = packed(blob[t], use[t] == 1)
    adds = sum(n * len(ch[n, v]) for n, v in K) / sum(n for n, _ in K)
    return bytes(out), dict(rows=len(seq), types=len(types), tiles=len(at),
                            loop=loop, once=once, adds=adds, gain=g * 4096 / 7)


def play(blob, samples=None):
    """what atile.s makes of it: signed bytes"""
    _, rate, nr, loop, nt, once, size = struct.unpack_from('>4sHHHHII', blob)
    seq = struct.unpack_from('>%dH' % nr, blob, 20)
    out, i, n = [], 0, 0
    while samples is None and i < nr or samples is not None and n < samples:
        if i == nr:
            i = loop
        ty = struct.unpack_from('>5H', blob, 20 + 2 * nr + 10 * seq[i])
        s = np.zeros(ty[0] // 4, np.uint32)
        for t in ty[1:]:
            if t != 0xffff:
                s = s + np.frombuffer(blob, '>u4', ty[0] // 4, t * 16
                                      ).astype(np.uint32)
        out.append(np.frombuffer(s.astype('>u4').tobytes(), np.int8))
        n += ty[0]
        i += 1
    return np.concatenate(out)[:samples]


def one(a):
    low, d = a
    return low, {r: compile_mod(d, r) for r in (6258, 12517)}


def main():
    from multiprocessing import Pool
    a = sys.argv[1:]
    only = wav = None
    if '--only' in a:
        i = a.index('--only'); only = a[i + 1].split(','); del a[i:i + 2]
    if '--wav' in a:
        i = a.index('--wav'); wav = a[i + 1]; del a[i:i + 2]
    out, src, zips = a[0], open(a[1], 'rb').read(), a[2:]
    n = struct.unpack_from('>I', src, 8)[0]
    ents = {}
    for i in range(n):
        h, o, s, once, gain = struct.unpack_from('>5I', src, 16 + 20 * i)
        if src[o:o + 4] != b'UQTL':
            ents[h] = (src[o:o + s], once, gain)
    mods = {}
    for z in zips:
        with zipfile.ZipFile(z) as zf:
            for info, low in content_names(zf):
                if low.endswith('.mod') and fnv(low) in ents and not (
                        only and not any(o in low for o in only)):
                    mods[low] = zf.read(info)
    tot = {6258: 0, 12517: 0}
    with Pool(os.cpu_count()) as pool:
        for low, res in pool.imap(one, sorted(mods.items())):
            for r, (b, st) in res.items():
                h = fnv(low) ^ HX[r]
                if h in ents:
                    raise SystemExit('hash collision')
                # the module's gain field: the KB of heap the game leaves free
                # beside it (asnd_dma.c tile_pick) - a talk needs less than
                # an orbit or a landing
                ents[h] = (b, st['once'], (340 if r > 9000 else 230)
                           if '/comm/' in low else 430)
                tot[r] += len(b)
                s = play(b)
                pk = int(np.abs(s.astype(int)).max())
                if pk > 58:
                    raise SystemExit(f'{low}: peak {pk}')
                if wav:
                    import wave
                    w = wave.open(os.path.join(wav, '%s_%d.wav' % (
                        low[5:-4].replace('/', '_'), r)), 'wb')
                    w.setnchannels(1); w.setsampwidth(1); w.setframerate(r)
                    w.writeframes((s.astype(int) + 128).astype(np.uint8
                                                              ).tobytes())
                    w.close()
            x, y = res[6258], res[12517]
            print(f"{low}: module {len(mods[low]) >> 10} KB; "
                  f"6 kHz {len(x[0]) >> 10} KB, 12.5 kHz {len(y[0]) >> 10} KB;"
                  f" {y[1]['rows']} rows, {y[1]['types']} different, "
                  f"{y[1]['tiles']} tiles, {y[1]['adds']:.2f} at once, loop "
                  f"{y[1]['loop']}, gain {y[1]['gain']:.2f}", flush=True)
    hs = sorted(ents)
    off = (16 + 20 * len(hs) + 511) & ~511
    table, blob = [], bytearray()
    for h in hs:
        d, once, gain = ents[h]
        table.append((h, off + len(blob), len(d), once, gain))
        blob += d + b'\0' * (-len(d) % 512)     # (a sector: read into place)
    with open(out, 'wb') as f:
        f.write(b'UQMM' + struct.pack('>III', 0, len(hs), 0))
        for e in table:
            f.write(struct.pack('>IIIII', *e))
        f.write(b'\0' * (off - 16 - 20 * len(hs)))
        f.write(blob)
    print(f'{out}: {len(hs)} entries, {off + len(blob)} bytes (tiles at 6258'
          f' Hz {tot[6258]}, at 12517 Hz {tot[12517]})')


if __name__ == '__main__':
    main()
