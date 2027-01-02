#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkjoy.py DIR (stage 98): what joytest.sh feeds the two ports, two bytes a
frame (hatari-slow's HATARI_JOYRAW): the mouse port's contacts, the joystick
port's (1 up, 2 down, 4 left, 8 right, $80 fire)."""
import os, random, sys


def w(name, seq):
    b = bytearray()
    for a, c, n in seq:
        b += bytes([a, c]) * n
    open(os.path.join(sys.argv[1], name + '.bin'), 'wb').write(b)


S = [2, 2, 2, 1, 1, 8, 4, 2, 1]
end = [(0, 0, 2)]
# nine pushes of a stick; the same in the mouse port
w('steps', [(0, 0, 50)] + sum([[(0, s, 8), (0, 0, 60)] for s in S], []) + end)
w('port0', [(0, 0, 50)] + sum([[(s, 0, 8), (0, 0, 60)] for s in S], []) + end)
# a mouse in its port turned a little, at rest with a contact closed
w('mouse', [(0, 0, 100)] + [(a, 0, 1) for _ in range(6) for a in (1, 3, 2, 0)]
  + [(1, 0, 2)])
w('mouse1', [(0, 0, 100), (1, 0, 2)])
# a stick shaken, then let go
random.seed(3)
w('wiggle', [(0, 0, 50)] + [(0, random.choice([0, 1, 2, 4, 8, 5, 9, 6, 10]),
                             random.choice([1, 1, 2, 3])) for _ in range(900)]
  + end)
