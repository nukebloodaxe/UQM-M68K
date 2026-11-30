# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mksphere.py (stage 28): the orbit sphere's set-up tables for UQM.PAK -
_sphere/geom (which sphere pixels show, z, the normal's length, the rim)
and _sphere/tNNN (NNN = axial tilt + 180: the texel each pixel shows),
made by aplanet.c's own fixed-point code compiled for the host
(tools/hostcheck/sphgen.c, -DAP_HOST), which also checks the STE's fast
set-up (ap_setup_fast) against ap_setup for every tilt. mkpack.py calls
build(); `python3 -I tools/mksphere.py` alone just runs the check.
Tilts: CalcTilt's -90..90 and the fixed ones of gensol.c (98, 119, 177);
another tilt falls back to ap_setup at run time."""
import os, subprocess, sys, tempfile

TILTS = list(range(-90, 91)) + [98, 119, 177]
TEX_W = 242 + 75        # plangen.c TEX_W (MAP_WIDTH + AP_SPAN)

def build():
    here = os.path.dirname(os.path.abspath(__file__))
    src = os.path.join(here, '..', 'port', 'src')
    tmp = tempfile.mkdtemp(prefix='mksphere')
    exe = os.path.join(tmp, 'sphgen')
    subprocess.check_call(['cc', '-O2', '-DAP_HOST', '-DBYTE=unsigned char',
                           '-I' + src, os.path.join(here, 'hostcheck', 'sphgen.c'),
                           os.path.join(src, 'atari', 'aplanet.c'), '-lm', '-o', exe],
                          stderr=subprocess.DEVNULL)
    out = os.path.join(tmp, 'out')
    os.mkdir(out)
    r = subprocess.run([exe, out, str(TEX_W)] + [str(t) for t in TILTS],
                       capture_output=True, text=True)
    print(r.stdout.strip())
    if r.returncode:
        raise SystemExit('mksphere: the fast set-up does not match ap_setup')
    files = {}
    for n in sorted(os.listdir(out)):
        files['_sphere/' + n] = open(os.path.join(out, n), 'rb').read()
    return files

if __name__ == '__main__':
    f = build()
    print(len(f), 'files', sum(len(v) for v in f.values()), 'bytes')
