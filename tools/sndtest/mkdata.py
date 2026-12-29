#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkdata.py PACK.SPK OUT.BIN (stage 95): ~4 s of a 6258 Hz speech pack for
sndtest.s: the loudest stretch of its longest clip, from quiet to quiet."""
import struct, sys
import numpy as np
d = open(sys.argv[1], 'rb').read()
rate, n, ch = struct.unpack('>III', d[4:16])
assert rate == 6258
e = [struct.unpack('>IIIII', d[16 + 20 * i:36 + 20 * i]) for i in range(n)]
h, off, ln, _, _ = max(e, key=lambda x: x[2])
s = np.frombuffer(d, np.int8, ln, off).astype(int)
L = 25600
c = np.concatenate([[0], np.cumsum(s * s)])
i = int(np.argmax(c[L:] - c[:-L])); y = s[i:i + L].copy()
f = np.linspace(0, 1, 200); y[:200] = y[:200] * f; y[-200:] = y[-200:] * f[::-1]
open(sys.argv[2], 'wb').write(y.astype(np.int8).tobytes())
print('peak', abs(y).max(), 'rms %.1f' % y.std())
