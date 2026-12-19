#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
"""mkmods.py OUT.PAK CONTENT.zip... - (stage 73) MODULES.PAK: every .mod of
the content as it is, for the STE's own module replay (port/src/atari/amod.s,
the setup menu's "Music: Modules"), in place of the pre-rendered MUSIC.PAK.

Layout (big-endian):
  "UQMM" u32 0 u32 count u32 0
  count x {u32 hash, u32 offset, u32 size, u32 once, u32 gain} sorted by hash
  data (each module at a 16-byte offset)
hash: the content path's (lower case) as MUSIC.PAK's (tools/mkmusic.py fnv:
FNV-1a 32). once: the samples of the song's first pass at 12517 Hz
(until a row it played comes again; 0: not found in 600 s). gain: 8.8, for
amod.s's volume table floor (s * v * 7 * gain / 2^20) - the song's peak mono
sum of s * v (tools/modref.py, Iron Seed's reference replay, at 6258 Hz)
brought to 54 (the music's headroom is 58), at most 4.0.
--only a,b: only the paths that hold one of these."""
import os, struct, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import modref
from mkmusic import fnv
from mkpack import content_names


class Peak(modref.Player):
    """the replay with a mono mixer that keeps the peak of sum (s * v)"""
    peak = 0

    def mix(self, n):
        acc = [0] * n
        for c in self.ch:
            if not c.on or c.out_period == 0:
                continue
            st = self.step[min(c.out_period, 1023)]
            s = c.smp; d = s['data']; v = c.vol
            pos, frac = c.pos, c.frac
            ln, ls, ll = s['len'], s['ls'], s['ll']
            for i in range(n):
                if pos >= ln and not ll:
                    c.on = False
                    break
                b = d[pos] if pos < len(d) else 0
                acc[i] += (b - 256 if b > 127 else b) * v
                frac += st & 0xffff
                pos += (st >> 16) + (frac >> 16)
                frac &= 0xffff
                if ll:
                    while pos >= ls + ll:
                        pos -= ll
            c.pos, c.frac = pos, frac
        if acc:
            self.peak = max(self.peak, max(acc), -min(acc))
        return b''


def measure(data):
    """(first pass in samples at 12517 Hz, gain 8.8)"""
    p = Peak(modref.Mod(data), 6258)
    seen, n6 = set(), 0
    while n6 < 600 * 6258:
        if p.tickleft == 0:
            if p.tick == 0:
                if (p.pos, p.row) in seen:
                    break
                seen.add((p.pos, p.row))
            p.next_tick()
            p.log.clear()
            continue
        k = p.tickleft
        p.mix(k)
        n6 += k
        p.tickleft = 0
    once = n6 * 2 if n6 < 600 * 6258 else 0
    gain = min(1024, 54 * 4096 * 256 // (7 * p.peak)) if p.peak else 256
    return once, gain, p.peak


def main():
    a = sys.argv[1:]
    only = None
    if '--only' in a:
        i = a.index('--only'); only = a[i + 1].split(','); del a[i:i + 2]
    out, zips = a[0], a[1:]
    ents = {}
    for z in zips:
        with zipfile.ZipFile(z) as zf:
            for info, low in content_names(zf):
                if not low.endswith('.mod') or (only and not any(o in low for o in only)):
                    continue
                d = zf.read(info)
                if d[1080:1084] not in (b'M.K.', b'M!K!', b'FLT4', b'6CHN', b'8CHN'):
                    print(f'{low}: not a 4/6/8-channel MOD - left out', flush=True)
                    continue
                once, gain, peak = measure(d)
                ents[low] = (d, once, gain)
                print(f'{low}: {len(d)} bytes, first pass {once / 12517:.1f} s,'
                      f' peak {peak}, gain {gain / 256:.2f}', flush=True)
    names = sorted(ents, key=fnv)
    off = (16 + 20 * len(names) + 15) & ~15
    table, blob = [], bytearray()
    for n in names:
        d, once, gain = ents[n]
        table.append((fnv(n), off + len(blob), len(d), once, gain))
        blob += d + b'\0' * (-len(d) % 16)
    with open(out, 'wb') as f:
        f.write(b'UQMM' + struct.pack('>III', 0, len(names), 0))
        for e in table:
            f.write(struct.pack('>IIIII', *e))
        f.write(b'\0' * (off - 16 - 20 * len(names)))
        f.write(blob)
    print(f'{out}: {len(names)} modules, {off + len(blob)} bytes')


if __name__ == '__main__':
    main()
