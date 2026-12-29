#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""sndclick.py REC.wav [every_s] (stage 95): crackle in Hatari's recording of
the DMA sound (tools/recsnd.sh). The STE's bytes are taken back out (the
recording holds each for 4 samples at 50066 Hz), then per stretch: peak,
rms, bytes at the rails (clipping), steps far above the stretch around them
(clicks) and holes (32+ equal bytes inside loud sound)."""
import sys, wave
import numpy as np
w = wave.open(sys.argv[1]); n = w.getnframes(); r = w.getframerate()
x = np.frombuffer(w.readframes(n), '<i2').reshape(-1, w.getnchannels())[:, 0].astype(np.float32)
ev = float(sys.argv[2]) if len(sys.argv) > 2 else 5
q = x[2::4]; fs = r / 4
print(f'{n / r:.1f} s, {fs:.0f} Hz, full {np.abs(x).max():.0f}')
top = np.abs(q).max()
L = int(ev * fs)
for s in range(0, len(q) - L // 2, L):
    y = q[s:s + L]; d = np.abs(np.diff(y))
    if y.std() < 1: continue
    k = 256
    m = len(d) // k * k; e = np.sqrt((d[:m].reshape(-1, k) ** 2).mean(1)) + top / 128
    pk = d[:m].reshape(-1, k).max(1)
    bg = np.minimum(np.roll(e, 1), np.roll(e, -1))
    cl = np.nonzero(pk > 8 * bg)[0]
    same = 0; run = 0
    for z in np.nonzero(np.diff(np.concatenate([[1], (d > 0).astype(np.int8), [1]])))[0].reshape(-1)[:0]: pass
    idx = np.nonzero(d > 0)[0]; gaps = np.diff(idx); same = int((gaps > 32).sum())
    rail = int((np.abs(y) >= top * .985).sum())
    print(f'{s / fs:6.0f} s peak {np.abs(y).max() / top:4.2f} rms {y.std() / top:5.3f} rails {rail:5d} clicks {len(cl):3d} holes {same:3d}',
          [round((s + c * k) / fs, 2) for c in cl[:4]])
