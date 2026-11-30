#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkspeech.py OUTDIR uqm-0.8.0-voice.uqm [--only race,race] [--wav DIR]

The 3DO speech (stage 16): one pack per race, OUTDIR/<RACE>.SPK (the race
folder's first 8 letters, upper case: COMMANDE.SPK, SLYLANDR.SPK ...).
Copy the ones you want into SPEECH\\ next to UQM.PRG.

env RATE = 12517 (default) or 6258: speech is always mono. A pack plays
with any sound pack whose rate is the same or twice its own (a 6258 Hz
speech pack under 12517 Hz music: each byte twice), mono or stereo.

Format (big-endian), as MUSIC.PAK: "UQMS", rate, count, 1; count x {FNV
hash of the clip's content path (addons/3dovoice/race/clip.ogg), offset,
bytes, 0xfffffffe, 0} sorted by hash; clips at 512-byte offsets, signed
8-bit, |s| <= SPEECH_PEAK, lengths multiples of 4.
One gain per race (its clips keep their relative levels), soft limiter,
TPDF dither.
"""
import io, os, struct, sys, wave, zipfile
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sndconv

SPEECH_PEAK = 96        # music at half volume is <= 29: no clipping
SPK = 0xfffffffe


def fnv(s):
    h = 0x811c9dc5
    for c in s.encode():
        h = ((h ^ c) * 0x01000193) & 0xffffffff
    return h


def limit(y):
    k = 0.7
    a = np.abs(y)
    over = a > k
    y = y.copy()
    y[over] = np.sign(y[over]) * (k + (1 - k) * np.tanh((a[over] - k) / (1 - k)))
    return y


def race_pack(zf, race, names, rate, out, wavdir):
    import soundfile
    clips = []
    for n in names:
        x, fr = soundfile.read(io.BytesIO(zf.read(n)), dtype='float32', always_2d=True)
        x = x.mean(axis=1)
        clips.append((n, sndconv.resample(x, fr, rate)))
    # one gain for the race: its 99.95th percentile of |x| at the knee
    allx = np.abs(np.concatenate([c for _, c in clips])) if clips else np.zeros(1)
    ref = float(np.quantile(allx, 0.9995))
    g = 0.7 / max(ref, 1e-4)
    ents = {}
    for n, x in clips:
        y = limit(x.astype(np.float64) * g)
        s = sndconv.to_s8(y, SPEECH_PEAK, seed=len(x))
        s = s[:len(s) // 4 * 4]
        if len(s) == 0:
            s = np.zeros(4, np.int8)
        ents['addons/' + n.lower()] = s.tobytes()
        if wavdir:
            w = wave.open(os.path.join(wavdir, os.path.basename(n)[:-4] + '.wav'), 'wb')
            w.setnchannels(1); w.setsampwidth(1); w.setframerate(rate)
            w.writeframes((s.astype(np.int16) + 128).astype(np.uint8).tobytes())
            w.close()
    order = sorted(ents, key=fnv)
    hs = [fnv(n) for n in order]
    if len(set(hs)) != len(hs):
        raise SystemExit('hash collision in ' + race)
    off = (16 + 20 * len(order) + 511) & ~511
    blob = bytearray()
    table = []
    for n in order:
        table.append((fnv(n), off + len(blob), len(ents[n]), SPK, 0))
        blob += ents[n]
        blob += b'\0' * (-len(blob) % 512)
    with open(out, 'wb') as f:
        f.write(b'UQMS' + struct.pack('>III', rate, len(order), 1))
        for e in table:
            f.write(struct.pack('>IIIII', *e))
        f.write(b'\0' * (off - 16 - 20 * len(order)))
        f.write(blob)
    secs = sum(len(v) for v in ents.values()) / rate
    print(f'{os.path.basename(out)}: {len(order)} clips, {secs / 60:.1f} min, '
          f'{(off + len(blob)) / 1e6:.1f} MB (gain {20 * np.log10(g):+.1f} dB)', flush=True)
    return off + len(blob)


def main():
    args = sys.argv[1:]
    only = wavdir = None
    if '--only' in args:
        i = args.index('--only'); only = args[i + 1].split(','); del args[i:i + 2]
    if '--wav' in args:
        i = args.index('--wav'); wavdir = args[i + 1]; del args[i:i + 2]
        os.makedirs(wavdir, exist_ok=True)
    rate = int(os.environ.get('RATE', '12517'))
    if rate not in (6258, 12517):
        raise SystemExit('RATE must be 6258 or 12517')
    outdir, z = args[0], args[1]
    os.makedirs(outdir, exist_ok=True)
    total = 0
    with zipfile.ZipFile(z) as zf:
        races = {}
        for i in zf.infolist():
            p = i.filename.split('/')
            if len(p) == 3 and p[0].lower() == '3dovoice' and p[2].lower().endswith('.ogg'):
                races.setdefault(p[1], []).append(i.filename)
        for race in sorted(races):
            if only and race.lower() not in only:
                continue
            out = os.path.join(outdir, race.upper()[:8] + '.SPK')
            total += race_pack(zf, race, sorted(races[race]), rate, out, wavdir)
    print(f'total {total / 1e6:.1f} MB at {rate} Hz')


if __name__ == '__main__':
    main()
