# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# maskcmp.py - collision masks: the PC's rules (gfxload.c process_image +
# SDL canvas Intersect) against mkpack's AIMG + the STE loader's, for every
# frame of every .ani in the content zip. Stage 14: all 294 battle/planet
# frames the same after the black-entry-0 fix.
import sys, zipfile, io, struct
sys.path.insert(0, '/home/claude/w/uqm-ste/tools')
import mkpack, scrpal
mkpack.scrpal = scrpal
from PIL import Image
z = zipfile.ZipFile('/home/claude/oracle/content/packages/uqm-0.8.0-content.uqm')
nl = set(z.namelist())
stats = {}; examples = {}
for an in [n for n in nl if n.endswith('.ani')]:
    d = '/'.join(an.split('/')[:-1])
    for line in z.read(an).decode('latin1').split('\n'):
        f = line.split()
        if len(f) < 5: continue
        p = d + '/' + f[0]
        if p not in nl: continue
        tidx = int(f[1])
        data = z.read(p); im = Image.open(io.BytesIO(data))
        mode = im.mode
        if mode == 'P':
            continue
        if mode == 'RGBA':
            al = im.getchannel('A').tobytes()
            hasa = any(a < 255 for a in al)
        else:
            hasa = False
        if hasa: pc = [a != 0 for a in al]
        elif tidx == 0: pc = [px != (0,0,0) for px in im.convert('RGB').getdata()]
        else: pc = [True] * (im.size[0]*im.size[1])
        a = mkpack.aimg(data, p)
        w, h, trans, ncol = struct.unpack('>HHhH', a[4:12])
        idx = a[12 + ncol*3: 12 + ncol*3 + w*h]
        t = tidx if tidx >= 0 else trans
        st = [i != t for i in idx] if t >= 0 else [True]*(w*h)
        k = (mode, hasa, tidx)
        nd = sum(1 for x, y in zip(pc, st) if x != y)
        s = stats.setdefault(k, [0, 0]); s[0] += 1; s[1] += (nd > 0)
        if nd and k not in examples: examples[k] = p
print(stats); print(examples)
