#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkmusic.py OUT.PAK content.uqm [more.uqm ...]
   env RATE=12517|6258 (default 12517), CH=1|2 (mono / stereo, default 1),
       SEP=0..200 (stereo separation of the MODs in percent, default 80)

Builds a sound pack the game streams from (next to UQM.PRG):
  MUSIC.PAK     base content: every .mod rendered + every .wav effect
  MUSIC3DO.PAK  the 3DO music addon (uqm-0.8.0-3domusic.uqm): every .ogg,
                --nosfx (effects come from MUSIC.PAK)
All packs of one game folder must have the same RATE and CH: the player
picks one variant (12517 Hz mono is the default; stereo costs more CPU,
6258 Hz less disk and CPU). Without MUSIC.PAK the game has effects (from
UQM.PAK, 12517 Hz mono) but no music.

Layout (big-endian):
  "UQMS" u32 rate u32 count u32 channels (0 or 1 = mono, 2 = stereo)
  count x {u32 hash, u32 offset, u32 total, u32 loop_start, u32 once_end}
          sorted by hash (FNV-1a of the lower-case content path, as UQM.PAK;
          files of an addon zip are under addons/, e.g.
          addons/3domusic/battle.ogg)
  data, each entry at a 512-byte offset
A tune plays [0,total), then [loop_start,total) again and again; played
once (a victory ditty) it stops at once_end. All in bytes: stereo is
interleaved L R, and every point is a multiple of 4 bytes.
An effect has loop_start = 0xffffffff: `total` bytes of mono s + 34 at
the pack's rate (sndconv.sfx), whatever the pack's channels.
  --wav DIR   also write each tune as a WAV (to listen on the host)
  --only a,b  only tunes whose paths contain one of these strings (all
              effects are kept)
  --nosfx     no effects
"""
import os, struct, sys, wave, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sndconv
from mkpack import content_names


def fnv(s):
    """the sound packs' hash: FNV-1a of the lower-case content path
    (asnd_dma.c pack_find). Not mkpack's fnv(): that one became UQM.PAK's
    djb2 in stage 9, and packs built with it from stage 9 to 19 had no
    tune the kernel could find (stage 20: the kernel takes those too)."""
    h = 0x811c9dc5
    for c in s.lower().encode('latin-1'):
        h = ((h ^ c) * 0x01000193) & 0xffffffff
    return h

FX = 0xffffffff


def main():
    args = sys.argv[1:]
    wavdir = only = None
    if '--wav' in args:
        i = args.index('--wav'); wavdir = args[i + 1]; del args[i:i + 2]
        os.makedirs(wavdir, exist_ok=True)
    if '--only' in args:
        i = args.index('--only'); only = args[i + 1].split(','); del args[i:i + 2]
    nosfx = '--nosfx' in args
    if nosfx:
        args.remove('--nosfx')
    rate = int(os.environ.get('RATE', '12517'))
    ch = int(os.environ.get('CH', '1'))
    sep = int(os.environ.get('SEP', '80'))
    if rate not in (6258, 12517) or ch not in (1, 2):
        raise SystemExit('RATE must be 6258 or 12517, CH 1 or 2')
    st = ch == 2
    out = args[0]
    ents = {}
    for z in args[1:]:
        with zipfile.ZipFile(z) as zf:
            for info, low in content_names(zf):
                if low.endswith('.wav'):
                    if nosfx:
                        continue
                    d = sndconv.sfx(zf.read(info), rate).tobytes()
                    ents[low] = (d, FX, 0)
                    continue
                if only and not any(o in low for o in only):
                    continue
                if low.endswith('.mod'):
                    s, loop, once = sndconv.music(zf.read(info), rate, st, sep)
                elif low.endswith('.ogg') and '/3domusic/' in '/' + low:
                    s, loop, once = sndconv.ogg_music(zf.read(info), rate, st)
                else:
                    continue
                # frames -> bytes; every point a multiple of 4 bytes
                fb = ch
                al = 4 // fb
                total = len(s) // al * al
                loop = loop // al * al
                once = min(total, once // al * al)
                s = s[:total]
                ents[low] = (s.tobytes(), loop * fb, once * fb)
                print(f'{low}: {total / rate:.1f} s, loop from {loop / rate:.2f} s, '
                      f'once {once / rate:.2f} s', flush=True)
                if wavdir:
                    w = wave.open(os.path.join(wavdir, os.path.basename(low)[:-4] + '.wav'), 'wb')
                    w.setnchannels(ch); w.setsampwidth(1); w.setframerate(rate)
                    w.writeframes(bytes((b + 128) & 255 for b in s.tobytes()))
                    w.close()
    names = sorted(ents, key=fnv)
    seen = {}
    for n in names:
        h = fnv(n)
        if h in seen:
            raise SystemExit(f'hash collision: {n} {seen[h]}')
        seen[h] = n
    off = (16 + 20 * len(names) + 511) & ~511
    entries, blob = [], bytearray()
    for n in names:
        d, loop, once = ents[n]
        if loop == FX:
            entries.append((fnv(n), off + len(blob), len(d), FX, 0))
        else:
            entries.append((fnv(n), off + len(blob), len(d), loop, once))
        blob += d
        blob += b'\0' * (-len(blob) % 512)
    with open(out, 'wb') as f:
        f.write(b'UQMS' + struct.pack('>III', rate, len(names), ch))
        for e in entries:
            f.write(struct.pack('>IIIII', *e))
        f.write(b'\0' * (off - 16 - 20 * len(names)))
        f.write(blob)
    nt = sum(1 for n in names if ents[n][1] != FX)
    print(f'{out}: {nt} tunes, {len(names) - nt} effects, {off + len(blob)} bytes'
          f' at {rate} Hz {"stereo" if st else "mono"}')


if __name__ == '__main__':
    main()
