#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkmenumus.py IN.wav|IN.ogg OUT.PAK   (stage 54)
   env RATE=12517|6258 (default 12517), CH=1|2 (default 1)

The optional main-menu tune: a sound pack (mkmusic.py's "UQMS" layout)
holding one tune under the content path "ste/mainmenu", converted as the
3DO tracks are (sndconv.ogg_music: resampled, levelled, 8-bit, played
whole and looped from its start). Copy it as MAINMENU.PAK next to UQM.PRG
- it must be the variant of MUSIC.PAK (the same RATE and CH), else the
game ignores it (UQM.LOG says so). UQM 0.8.0 itself has no main-menu tune
("music.mainmenu" is in no package): without MAINMENU.PAK the menu is
silent, as on the PC.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sndconv
from mkmusic import fnv

PATH = 'ste/mainmenu'      # restart.c asks the sound kernel for this


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    src, out = sys.argv[1:]
    rate = int(os.environ.get('RATE', '12517'))
    ch = int(os.environ.get('CH', '1'))
    if rate not in (6258, 12517) or ch not in (1, 2):
        raise SystemExit('RATE must be 6258 or 12517, CH 1 or 2')
    with open(src, 'rb') as f:
        data = f.read()
    s, loop, once = sndconv.ogg_music(data, rate, ch == 2)
    al = 4 // ch                      # every point a multiple of 4 bytes
    total = len(s) // al * al
    s = s[:total]
    d = s.tobytes()
    off = 512                          # (16 + 20 bytes of index, padded)
    with open(out, 'wb') as f:
        f.write(b'UQMS' + struct.pack('>III', rate, 1, ch))
        f.write(struct.pack('>IIIII', fnv(PATH), off, len(d), 0, len(d)))
        f.write(b'\0' * (off - 36))
        f.write(d)
        f.write(b'\0' * (-len(d) % 512))
    print(f'{out}: {PATH}, {total / rate:.1f} s at {rate} Hz '
          f'{"stereo" if ch == 2 else "mono"}, {off + len(d)} bytes')


if __name__ == '__main__':
    main()
