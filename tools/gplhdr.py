#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""gplhdr.py [--check] ROOT - the GPL notices of the port (stage 31).

New files of the port (port/src/atari/*, port/src/uqm/autoplay.[ch], the
tools, tc/'s scripts) get the full notice naming Nuke Bloodaxe as the
copyright holder; UQM files the port changed get one line saying so (GPL v2
section 2a: "prominent notices stating that you changed the files"), above
their own copyright lines, which stay as they are.

ROOT = the uqm-ste folder. --check lists files without a notice and changes
nothing (exit 1 if any). Run it after adding a file; it never adds a notice
twice. Generated files (alut_def.h, aplanet_tab.h, alsurf.s) get theirs from
their generators (mklut.py, mkplantab.py, mklsurf.py).
"""
import os
import subprocess
import sys

MARK = 'Copyright (C) 2026 Nuke Bloodaxe'
CHANGED = 'Atari STE port (UQM-M68K): changed 2026 by Nuke Bloodaxe'

BODY = [
    'UQM-M68K - The Ur-Quan Masters for the Atari STE',
    MARK,
    '',
    'This program is free software; you can redistribute it and/or modify',
    'it under the terms of the GNU General Public License as published by',
    'the Free Software Foundation; either version 2 of the License, or',
    '(at your option) any later version.',
    '',
    'This program is distributed in the hope that it will be useful,',
    'but WITHOUT ANY WARRANTY; without even the implied warranty of',
    'MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the',
    'GNU General Public License for more details.',
]
SHORT = [
    'UQM-M68K - The Ur-Quan Masters for the Atari STE',
    MARK,
    'This program is free software, under the GNU General Public License,',
    'version 2 or (at your option) any later version; see COPYING.',
]


def c_block(lines):
    return '/*\n' + ''.join((' * ' + l).rstrip() + '\n' for l in lines) + ' */\n'


def semi_block(lines):
    return ''.join(('; ' + l).rstrip() + '\n' for l in lines) + ';\n'


def hash_block(lines):
    return ''.join(('# ' + l).rstrip() + '\n' for l in lines)


def style(path):
    b = os.path.basename(path)
    if b.endswith(('.c', '.h', '.inc', '.ld')):
        return 'c'
    if b.endswith(('.s', '.i', '.S')):
        return 'semi'
    if b.endswith(('.py', '.sh')) or b == 'Makeinfo':
        return 'hash'
    if b.endswith(('.txt', '.ini')):
        return None     # autoplay scripts, Hatari breakpoint files: data
    return None


def add_new(path, check):
    s = open(path, encoding='latin-1').read()
    if MARK in s[:2000]:
        return False
    if check:
        return True
    st = style(path)
    if st == 'c':
        s = c_block(BODY) + s
    elif st == 'semi':
        s = semi_block(BODY) + s
    else:
        h = hash_block(SHORT)
        if s.startswith('#!'):
            nl = s.index('\n') + 1
            s = s[:nl] + h + s[nl:]
        else:
            s = h + s
    open(path, 'w', encoding='latin-1').write(s)
    return True


def add_changed(path, check):
    s = open(path, encoding='latin-1').read()
    if CHANGED in s[:2000]:
        return False
    if check:
        return True
    st = style(path)
    if st == 'c':
        s = '/* ' + CHANGED + '; see the git history. */\n' + s
    elif st == 'hash':
        s = '# ' + CHANGED + '; see the git history.\n' + s
    else:
        return False
    open(path, 'w', encoding='latin-1').write(s)
    return True


GENERATED = {'alut_def.h', 'aplanet_tab.h', 'alsurf.s'}


def main():
    a = sys.argv[1:]
    check = '--check' in a
    a = [x for x in a if x != '--check']
    root = os.path.abspath(a[0] if a else '.')
    port = os.path.join(root, 'port')
    out = []
    # files the port added and files it changed, from the port's history
    base = subprocess.check_output(['git', '-C', port, 'rev-list', '--max-parents=0',
                                    'master'], text=True).split()[0]
    st = subprocess.check_output(['git', '-C', port, 'diff', '--name-status', base,
                                  'master', '--', 'src', 'build.sh', 'triage.sh'], text=True)
    for line in st.splitlines():
        k, f = line.split('\t', 1)
        p = os.path.join(port, f)
        if not os.path.exists(p) or style(p) is None:
            continue
        if os.path.basename(f) in GENERATED or f == 'src/config_unix.h':
            continue
        if k == 'A':
            if add_new(p, check):
                out.append('new     ' + f)
        elif k == 'M':
            if add_changed(p, check):
                out.append('changed ' + f)
    # the tools and the toolchain glue (tc/cmini is libcmini: its own licence)
    for d in ('tools', 'tools/autoplay', 'tools/hostcheck', 'tools/bordertest', 'tc',
              'tc/include', 'tc/include/sys'):
        dd = os.path.join(root, d)
        for b in sorted(os.listdir(dd)):
            p = os.path.join(dd, b)
            if not os.path.isfile(p) or style(p) is None:
                continue
            if b.endswith(('_orig.inc',)):      # UQM's own code, kept for checks
                continue
            if add_new(p, check):
                out.append('new     ' + d + '/' + b)
    for l in out:
        print(('missing ' if check else 'added   ') + l)
    if check and out:
        sys.exit(1)


if __name__ == '__main__':
    main()
