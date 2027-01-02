#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""tilesum.py MODULES.PAK UQM.LOG... (stage 98): the sums UQM.LOG gives for the
tile sets it read ("tune 64: 141 KB of tiles at 6258 Hz, sum ..."), against the
pack: a set that a real disk's own reads brought damaged would crackle each
time its tiles come round."""
import re, struct, sys
import numpy as np
p = open(sys.argv[1], 'rb').read()
n = struct.unpack_from('>I', p, 8)[0]
bad = 0
for f in sys.argv[2:]:
    for m in re.finditer(r'tune (\d+): \d+ KB of tiles at \d+ Hz, sum ([0-9a-f]{8})',
                         open(f, errors='replace').read()):
        _, o, s, _, _ = struct.unpack_from('>5I', p, 16 + 20 * int(m[1]))
        v = int(np.frombuffer(p, '>u4', (s & ~15) // 4, o).astype(np.uint64).sum()) & 0xffffffff
        ok = v == int(m[2], 16)
        bad += not ok
        print(f'{f}: tune {m[1]}: {m[2]}', 'right' if ok else f'WRONG (the pack: {v:08x})')
sys.exit(bad > 0)
