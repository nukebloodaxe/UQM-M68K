#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""tprofcmp.py DIR [SUFA SUFB] (stage 96): l200.sh's sessions, how long each
screen took (UQM.LOG "tprof:" lines): DIR/NAME.240 against NAME.200. The dumps
compare the game's state only; a screen five times slower passes them (the
shipyard did, stages 94-95). Lists those over 15 % and 0.4 s slower."""
import glob, os, re, sys
R = sys.argv[1]; A, B = sys.argv[2:4] if len(sys.argv) > 3 else ('240', '200')
def rd(f):
    d = {}
    for l in open(f, 'rb').read().decode('latin-1').splitlines():
        m = re.match(r'tprof: (\w+)\s+(\d+) frames\s+(\d+) ms: .*?(\d+) long ones', l)
        if m: d[m[1]] = tuple(map(int, m.groups()[1:]))
    return d
tot = {}; n = 0
for f in sorted(glob.glob(f'{R}/*.{B}/UQM.LOG')):
    g = f[:-len(B + '/UQM.LOG')] + A + '/UQM.LOG'
    if not os.path.exists(g): continue
    a, b = rd(g), rd(f); n += 1; s = f.split('/')[-2][:-len(B) - 1]
    for k in b:
        if k not in a or a[k][0] != b[k][0]: continue
        t = tot.setdefault(k, [0, 0]); t[0] += a[k][1]; t[1] += b[k][1]
        if b[k][1] > a[k][1] * 1.15 and b[k][1] - a[k][1] > 400:
            print(f'{s:18s} {k:20s} {b[k][0]:6d} frames {a[k][1]:7d} -> {b[k][1]:7d} ms, long ones {a[k][2]} -> {b[k][2]}')
print(n, 'sessions; all of each screen, over 5 % slower:')
for k, (x, y) in sorted(tot.items(), key=lambda t: t[1][0] - t[1][1]):
    if y > x * 1.05 and y - x > 200: print(f'  {k:20s} {x:8d} -> {y:8d} ms')
