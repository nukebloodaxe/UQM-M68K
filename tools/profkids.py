#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profkids.py HATARI.LOG SYMFILE FUNC [BASE] : the callees of FUNC with
# calls and inclusive cycles, from Hatari's "profile callers" table (a
# profap.sh / profgame.sh run with CALLERS=1; SYMFILE = OUT/uqm.sym).
import sys, re, bisect
log, symf, func = sys.argv[1:4]
base = int(sys.argv[4], 0) if len(sys.argv) > 4 else 0x12576
syms = sorted((int(a, 16) + base, n) for a, t, n in (l.split() for l in open(symf)))
keys = [a for a, _ in syms]
i = [n for _, n in syms].index(func)
lo, hi = syms[i][0], syms[i + 1][0]
rows = []; on = False
for l in open(log, errors='replace'):
    if l.startswith('# <callee>'):
        on = True; rows = []; continue
    if not on or not l.startswith('0x'): continue
    m = re.match(r'^(0x[0-9a-f]+): (.*), (\S+)\s*$', l)
    if not m: continue
    calls = inc = 0
    for part in m.group(2).split(', '):
        p = re.match(r'(0x[0-9a-f]+) = (\d+) (\S+)(?: (\d+)/(\d+)/(\d+))?', part)
        if not p or 's' not in p.group(3): continue
        if lo <= int(p.group(1), 16) < hi:
            calls += int(p.group(2)); inc += int(p.group(5) or 0)
    if calls: rows.append((inc, calls, m.group(3)))
rows.sort(reverse=True)
for inc, calls, name in rows[:25]:
    print(f'{inc:12d} {calls:7d}  {name}')
