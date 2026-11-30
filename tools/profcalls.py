#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# profcalls.py HATARI.LOG FRAMES [TOP] [SYM] : Hatari "profile callers" table
# -> per function: calls a frame, inclusive and exclusive cycles a frame
# (the profile must have been taken with CALLERS=1: profap.sh / profgame.sh)
import sys, re, bisect
log, frames = sys.argv[1], float(sys.argv[2])
top = int(sys.argv[3]) if len(sys.argv) > 3 else 60
rows = []
on = False
for l in open(log, errors='replace'):
    if l.startswith('# <callee>'):
        on = True; rows = []; continue
    if not on or not l.startswith('0x'):
        continue
    m = re.match(r'^(0x[0-9a-f]+): (.*), (\S+)\s*$', l)
    if not m: continue
    name = m.group(3); calls = inc = exc = 0
    for part in m.group(2).split(', '):
        p = re.match(r'0x[0-9a-f]+ = (\d+) (\S+)(?: (\d+)/(\d+)/(\d+))?(?: (\d+)/(\d+)/(\d+))?', part)
        if not p: continue
        if 's' not in p.group(2) and 'r' not in p.group(2): continue   # subroutine calls only
        if 's' in p.group(2):
            calls += int(p.group(1))
            if p.group(5): inc += int(p.group(5))
            if p.group(8): exc += int(p.group(8))
    if calls: rows.append((inc, exc, calls, name))
rows.sort(reverse=True)
print(f'{"incl/frame":>11} {"excl/frame":>11} {"calls/fr":>9} {"incl/call":>9}  function')
for inc, exc, calls, name in rows[:top]:
    print(f'{inc/frames:11.0f} {exc/frames:11.0f} {calls/frames:9.2f} {inc/calls:9.0f}  {name}')
