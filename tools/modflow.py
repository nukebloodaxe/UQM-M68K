#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""modflow.py FILE.mod... (stage 41) - how each ProTracker MOD ends.

Walks the order list as the PC's MikMod does with loop = 1 and wrap = 0
(UQM's modaud.c): pattern breaks (Dxx) and position jumps (Bxx) only.
  ('end', None)                 falls off the order list: a tune played
                                once ends there (the pack's once_end)
  ('jump', (pos, row, target))  ends with a jump back: MikMod never ends it,
                                even played once - asnd_dma.c's self_loop[]
                                must list it if the game plays it once
                                (PlayMusic (..., FALSE, ...): intro.c's
                                MUSIC opcode, tactrans.c's ditties,
                                encount.c's red alert)
Example: python3 -I tools/modflow.py $(find content -name '*.mod')"""
import sys


def flow(d):
    nord = d[950]
    orders = d[952:952 + nord]
    base, ch = 1084, 4			# "M.K.": 4 channels
    seen = set()
    pos = row = 0
    while True:
        if pos >= nord:
            return ('end', None)
        if (pos, row) in seen:
            return ('cycle', pos)
        seen.add((pos, row))
        off = base + orders[pos] * 64 * ch * 4 + row * ch * 4
        jump = brk = None
        for c in range(ch):
            b = d[off + c * 4:off + c * 4 + 4]
            eff, par = b[2] & 15, b[3]
            if eff == 0xB:
                jump = par
            if eff == 0xD:
                brk = (par >> 4) * 10 + (par & 15)
        if jump is not None:
            if jump <= pos:
                return ('jump', (pos, row, jump))
            pos, row = jump, (brk if brk is not None and brk < 64 else 0)
            continue
        if brk is not None:
            pos, row = pos + 1, (brk if brk < 64 else 0)
            continue
        row += 1
        if row == 64:
            row, pos = 0, pos + 1


if __name__ == '__main__':
    for f in sys.argv[1:]:
        d = open(f, 'rb').read()
        if d[1080:1084] != b'M.K.':
            print('(not M.K.)', f)
            continue
        print(flow(d), f)
