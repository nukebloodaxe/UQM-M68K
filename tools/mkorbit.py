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
(stage 52) + tools/deforb.gz (Earth's map colours, type 254; NODEFORB=1:
without) and _orbt/defd from tools/deflmap.gz (Earth's light map with its
elevations; NODEFLM=1: without) - both from the STE's DEFDUMP.TST.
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
    # (stage 52) the defined worlds' records (Earth, type 254: the STE's
    # DEFDUMP.TST, DEFORB.RAW - the oracle's orbdump never orbits Earth)
    dp = os.path.join(here, 'deforb.gz')
    if not os.environ.get('NODEFORB') and os.path.exists(dp):
        data += gzip.open(dp, 'rb').read()
    open(rp, 'wb').write(data)
    out = os.path.join(tmp, 'all')
    r = subprocess.run([exe, rp, out], capture_output=True, text=True)
    print(r.stderr.strip())
    if r.returncode:
        raise SystemExit('mkorbit: orbgen failed')
    files = {'_orbt/all': open(out, 'rb').read()}
    # (stage 52) _orbt/defd: the defined worlds' light maps with the
    # elevations they were made from (DEFLMAP.RAW records: u32 seed, u16 w,
    # u16 h, w * h elevations, w * h light map), plangen.c ste_defd_light
    lp = os.path.join(here, 'deflmap.gz')
    if not os.environ.get('NODEFLM') and os.path.exists(lp):
        raw = gzip.open(lp, 'rb').read()
        recs, at = [], 0
        while at + 8 <= len(raw):
            w = (raw[at + 4] << 8) | raw[at + 5]
            h = (raw[at + 6] << 8) | raw[at + 7]
            n = 8 + 2 * w * h
            recs.append(raw[at:at + n])
            at += n
        seen, uniq = set(), []
        for r in recs:
            if r[:4] not in seen:
                seen.add(r[:4])
                uniq.append(r)
        files['_orbt/defd'] = (b'ODEF' + bytes([0, 1, len(uniq) >> 8, len(uniq) & 255])
                               + b''.join(uniq))
        print('mkorbit: %d defined world light map(s), %d bytes'
              % (len(uniq), len(files['_orbt/defd'])))
    return files

if __name__ == '__main__':
    a = sys.argv[1:]
    f = build(a[0] if len(a) > 1 else None)
    open(a[-1], 'wb').write(f['_orbt/all'])
