#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""sndcheck.py SNDCAP.RAW MUSIC.PAK content/path.mod [out.wav]

Checks a kernel capture (tools/sndcap.sh) against the tune it should
contain: finds where the tune starts, subtracts it and reports what is
left (the effects), gaps and clipping. Optionally writes the capture as a
WAV to listen to."""
import struct, sys, wave
import numpy as np
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from mkmusic import fnv
from mkpack import fnv as djb2  # (packs made by mkmusic in stages 9-19)

cap = np.frombuffer(open(sys.argv[1], 'rb').read(), np.int8).astype(np.int16)
pak = open(sys.argv[2], 'rb').read()
rate, n, ch = struct.unpack('>III', pak[4:16])
ch = 2 if ch == 2 else 1
bps = rate * ch                       # bytes a second (stereo: L R)
tune = None
for i in range(n):
    h, off, total, loop, once = struct.unpack('>IIIII', pak[16 + 20 * i:36 + 20 * i])
    if h in (fnv(sys.argv[3].lower()), djb2(sys.argv[3].lower())):
        tune = np.frombuffer(pak[off:off + total], np.int8).astype(np.int16)
        break
if tune is None:
    raise SystemExit('tune not in the pack')
print(f'capture {len(cap)} bytes = {len(cap) / bps:.1f} s at {rate} Hz {"stereo" if ch == 2 else "mono"}, tune {total} bytes, loop {loop}')
# the tune's start: first place where 64 consecutive bytes equal tune[k:k+64]
key = tune[256:320]
start = None
for p in range(0, len(cap) - 320):
    if cap[p + 256] == key[0] and np.array_equal(cap[p + 256:p + 320], key):
        start = p
        break
if start is None:
    # effects may cover the start: try further in
    for k in range(2000, min(len(tune), 200000), 997):
        key = tune[k:k + 64]
        idx = np.nonzero(cap[:-64] == key[0])[0]
        for p in idx:
            if np.array_equal(cap[p:p + 64], key):
                start = p - k
                break
        if start is not None:
            break
if start is None:
    raise SystemExit('tune not found in the capture')
m = min(len(cap) - start, len(tune))
res = cap[start:start + m] - tune[:m]
nz = np.nonzero(res)[0]
if ch == 2 and start & 1:
    print('STEREO PHASE WRONG: the tune starts at an odd byte (L and R swapped)')
print(f'tune starts at byte {start} ({start / bps:.2f} s); before it: '
      f'{np.count_nonzero(cap[:max(start, 0)])} non-zero bytes')
print(f'compared {m} bytes ({m / bps:.1f} s): {len(nz)} differ ({100 * len(nz) / m:.1f} %: the effects), '
      f'residual peak {int(np.abs(res).max())}')
# stretches of residual: effects are bursts; a slipped stream would differ everywhere after
if len(nz):
    last = nz[-1]
    tail = res[last + 1:]
    print(f'last difference at {last / bps:.2f} s into the tune; clean after it: {len(tail)} bytes')
    seg = np.split(nz, np.nonzero(np.diff(nz) > bps // 10)[0] + 1)
    print(f'{len(seg)} effect bursts, longest {max(s[-1] - s[0] for s in seg) / bps:.2f} s')
sat = np.count_nonzero((cap >= 127) | (cap <= -128))
print(f'bytes at full scale: {sat}; capture peak {int(np.abs(cap).max())}')
if len(sys.argv) > 4:
    w = wave.open(sys.argv[4], 'wb'); w.setnchannels(ch); w.setsampwidth(1); w.setframerate(rate)
    w.writeframes(((cap + 128) & 255).astype(np.uint8).tobytes()); w.close()
