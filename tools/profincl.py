#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""profincl.py DIR [N] [CALLERS] (stage 36) - inclusive cycles per function
from a profx.sh run (DIR/hatari.log's "profile callers" lines, DIR/uqm.sym,
the text base in /tmp/uqm.base): the N largest; with CALLERS (comma-
separated names) also every call edge out of those functions, largest
first: (cycles, caller, callee, calls); (stage 43) with a 4th argument
(any word, e.g. "in") the edges into those functions instead."""
import bisect
import re
import sys


def main():
    d = sys.argv[1]
    n = int(sys.argv[2]) if len(sys.argv) > 2 else 50
    try:
        tb = int(open('/tmp/uqm.base').read(), 16)
    except OSError:
        tb = 0x12576
    syms = sorted((int(l.split()[0], 16) + tb, l.split()[2])
                  for l in open(d + '/uqm.sym'))
    keys = [a for a, _ in syms]

    def fn(a):
        return syms[bisect.bisect_right(keys, a) - 1][1]
    inc, edges = {}, []
    for l in open(d + '/hatari.log', errors='ignore'):
        m = re.match(r'^0x([0-9a-f]+): (.*), (\S+)$', l.strip())
        if not m:
            continue
        tot = 0
        for c in re.findall(r'0x([0-9a-f]+) = (\d+) s ([\d/]+) ([\d/]+)',
                            m.group(2)):
            v = int(c[2].split('/')[2])
            tot += v
            edges.append((v, fn(int(c[0], 16)), m.group(3), int(c[1])))
        inc[m.group(3)] = tot
    tot = sum(int(m.group(1)) for m in (
        re.match(r'^0x[0-9a-f]+\s+[\d.]+%\s+(\d+)', l)
        for l in open(d + '/prof.txt')) if m)
    print('total', tot)
    for k, v in sorted(inc.items(), key=lambda x: -x[1])[:n]:
        print(v, k)
    if len(sys.argv) > 3:
        want = set(sys.argv[3].split(","))
        to = len(sys.argv) > 4
        for e in sorted(edges, reverse=True):
            if (e[2] if to else e[1]) in want:
                print(e)


if __name__ == '__main__':
    main()
