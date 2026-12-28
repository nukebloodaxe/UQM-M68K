#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""talkcmp.py R (stage 94b): talkchk.sh's TALKCHK.TXT files, 240 lines v 200:
every subtitle page of every script the same pixels, none touching the
cache's edges (cut), and the longest answers against the answers' area."""
import glob, sys
R = sys.argv[1]; XO, W, H = 7, 242, 107
def load(k):
    d = {}; race = None
    for f in sorted(glob.glob(f'{R}/*.{k}/g/TALKCHK.TXT')):
        for l in open(f, 'rb').read().decode('latin-1').split('\r\n'):
            if l.startswith('R '):
                race = l.split()[1]; new = race not in d; d.setdefault(race, {})
                d[race]['R'] = l
            elif l[:2] in ('A ', 'P ') and race:
                w = l.split(); d[race][w[0] + w[1]] = l
    return d
a, b = load('240'), load('200')
tot = bad = 0
for r in sorted(set(a) | set(b)):
    x, y = a.get(r, {}), b.get(r, {})
    df = [k for k in sorted(set(x) | set(y)) if x.get(k) != y.get(k)]
    cut = []; lo = 0; long = []
    for k, l in y.items():
        w = l.split()
        if k[0] == 'A':
            tot += 1; bx = list(map(int, w[5:9])); lo = max(lo, bx[3])
            if bx[3] >= H - 1 or bx[0] <= 0 or bx[2] >= XO + W - 1: cut.append((k, bx))
        if k[0] == 'P' and l.split(' clip ')[1][0] == '0' and int(w[4]) > 4: long.append(f'{w[1]}:{w[4]}')
    bad += len(df)
    print(f"{r[5:-9]:18s} {sum(k[0]=='A' for k in y):5d} pages, lowest row {lo:3d}, differ {len(df)}"
          f"{' ' + str(df[:4]) if df else ''}, at an edge {cut[:6] if cut else 0}, answers over 4 lines {long or 0}")
print(f'{len(b)} scripts, {tot} pages, {bad} differ')
