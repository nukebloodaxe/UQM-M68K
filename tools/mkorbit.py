# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkorbit.py (stage 49): UQM.PAK's _orbt/all - every world's orbit palette
(ap_orbit_palette) and the shade table's pen-pair searches (ap_shade's
memo), made by aplanet.c's own code compiled for the host
(tools/hostcheck/orbgen.c, -DAP_HOST) from the colours the orbit map of
each world has (the oracle's orbdump: tools/autoplay/orbdump.txt, kept as
tools/orbraw.gz). plangen.c takes a record only where its inputs are the
map's own (else it works them out as before): ~0.9 s off an orbit entry.
mkpack.py calls build() (NOORBT=1: without; ORBRAW=file: another dump).
Alone: `python3 -I tools/mkorbit.py [ORB.RAW] OUT` writes the file."""
import gzip, os, subprocess, sys, tempfile

def build(raw=None):
    here = os.path.dirname(os.path.abspath(__file__))
    src = os.path.join(here, '..', 'port', 'src')
    tmp = tempfile.mkdtemp(prefix='mkorbit')
    exe = os.path.join(tmp, 'orbgen')
    subprocess.check_call(['cc', '-O2', '-DAP_HOST', '-DBYTE=unsigned char',
                           '-I' + src, os.path.join(here, 'hostcheck', 'orbgen.c'),
                           os.path.join(src, 'atari', 'aplanet.c'), '-lm', '-o', exe],
                          stderr=subprocess.DEVNULL)
    raw = raw or os.environ.get('ORBRAW')
    rp = os.path.join(tmp, 'ORB.RAW')
    if raw:
        data = open(raw, 'rb').read()
    else:
        data = gzip.open(os.path.join(here, 'orbraw.gz'), 'rb').read()
    open(rp, 'wb').write(data)
    out = os.path.join(tmp, 'all')
    r = subprocess.run([exe, rp, out], capture_output=True, text=True)
    print(r.stderr.strip())
    if r.returncode:
        raise SystemExit('mkorbit: orbgen failed')
    return {'_orbt/all': open(out, 'rb').read()}

if __name__ == '__main__':
    a = sys.argv[1:]
    f = build(a[0] if len(a) > 1 else None)
    open(a[-1], 'wb').write(f['_orbt/all'])
