# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""apcmp.py ORACLE_DUMPS ST_DUMPS [-a] - compare two autoplay outputs.
Prints the first difference (log lines and dumps, in order) with context,
then per dump: same / differs (the differing keys). -a: all differences.
Lines before the first 'vtime' frame reset (frames of the menus' loading)
are skipped: '## reached DoRestart' only."""
import sys

def load(p):
    out = []
    for l in open(p, errors='replace'):
        l = l.rstrip('\r\n')
        if l.startswith('## reached DoRestart'):
            continue
        out.append(l)
    return out

def dumps(lines):
    d, cur = {}, None
    for l in lines:
        if l.startswith('== dump '):
            cur = l[8:]; d[cur] = []
        elif l == '== end':
            cur = None
        elif cur is not None:
            d[cur].append(l)
    return d

a, b = load(sys.argv[1]), load(sys.argv[2])
allf = '-a' in sys.argv
first = None
for i in range(min(len(a), len(b))):
    if a[i] != b[i]:
        first = i; break
if first is None and len(a) != len(b):
    first = min(len(a), len(b))
if first is None:
    print('IDENTICAL (%d lines)' % len(a))
else:
    print('first difference at line %d:' % (first + 1))
    for k in range(max(0, first - 3), first):
        print('   ', a[k])
    print('  oracle:', a[first] if first < len(a) else '<end>')
    print('  st:    ', b[first] if first < len(b) else '<end>')
da, db = dumps(a), dumps(b)
for k in da:
    if k not in db:
        print('dump %s: missing on the ST' % k); continue
    x, y = da[k], db[k]
    diff = [(p, q) for p, q in zip(x, y) if p != q]
    if not diff and len(x) == len(y):
        print('dump %s: same' % k)
    else:
        keys = sorted(set(p.split(' ')[0].rstrip(':') for p, q in diff))
        print('dump %s: differs in %s' % (k, ' '.join(keys)))
        if allf:
            for p, q in diff:
                print('   o:', p); print('   s:', q)
