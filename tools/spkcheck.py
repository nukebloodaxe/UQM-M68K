#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""spkcheck.py SNDCAP.RAW PACK.SPK [out.wav] (stage 16): which clips of the
speech pack are in the capture, and how much of each is there byte for
byte (without music and at full speech volume the kernel adds the clips to
silence: every byte must be the pack's). REP=2/4: DMA bytes a speech byte
(stereo, or a 6258 Hz pack under 12517 Hz music)."""
import os, struct, sys, wave
cap = open(sys.argv[1], 'rb').read()
rep = int(os.environ.get('REP', '1'))
if rep > 1:
    ok = all(cap[i::rep] == cap[0::rep] for i in range(1, rep))
    print('every speech byte %d times: %s' % (rep, 'yes' if ok else 'NO'))
    cap = cap[0::rep]
pk = open(sys.argv[2], 'rb').read()
rate, n, ch = struct.unpack('>III', pk[4:16])
ents = [struct.unpack('>IIIII', pk[16 + 20 * i:36 + 20 * i]) for i in range(n)]
found = []
for h, off, total, _, _ in ents:
    clip = pk[off:off + total]
    key = clip[2000:2256] if total > 4000 else clip[:64]
    at = cap.find(key)
    if at < 0:
        continue
    at -= 2000 if total > 4000 else 0
    k = 0
    while k < total and at + k < len(cap) and at + k >= 0 and cap[at + k] == clip[k]:
        k += 1
    j = max(0, -at)
    found.append((at, off, total, k))
found.sort()
covered = 0
for at, off, total, k in found:
    print(f'clip at pack {off:8d} ({total / rate:6.2f} s): capture {at / rate:6.2f} s, '
          f'{k} of {total} bytes equal{"" if k == total or at + k >= len(cap) else "  <-- DIFFERS"}')
    covered += k
print(f'{len(found)} clips found, {covered / rate:.1f} s of {len(cap) / rate:.1f} s captured are speech; '
      f'{sum(1 for b in cap if b)} nonzero bytes')
if len(sys.argv) > 3:
    w = wave.open(sys.argv[3], 'wb'); w.setnchannels(1); w.setsampwidth(1); w.setframerate(rate)
    w.writeframes(bytes((b + 128) & 255 for b in cap)); w.close()
