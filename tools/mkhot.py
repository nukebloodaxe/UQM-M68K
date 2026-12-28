#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkhot.py IN.PAK LIST OUT.PAK (stage 92): the pack's files of LIST (paths,
one a line, as mkpack.py names them; # = comment) copied to the pack's end
in the list's order, side by side, and the index pointed at the copies.

hot_title.txt is what the game reads while the title picture is up: 176
files, most of them the 25 ships' icons and names, 6 bytes to 8 KB each, from
all over 32 MB. They took ~150 reads of 8 KB, a seek and up to 65 ms each, 10
s, and near all the late colours of DharkStar's stage 91 logs were theirs.
Now auio.c auio_pack_hot reads the stretch in one go before the picture comes.
The last 12 bytes of the pack say where it is: "UQHT", offset, size (big-
endian). Games before stage 92 read such a pack as any other. The old copies
stay where they are (nothing else moves)."""
import struct
import sys
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from mkpack import fnv


def main():
    src, lst, out = sys.argv[1:4]
    d = bytearray(open(src, 'rb').read())
    if d[:4] != b'UQP2':
        raise SystemExit('not a UQP2 pack')
    if d[-12:-8] == b'UQHT':
        raise SystemExit('this pack has a hot stretch already')
    n = struct.unpack_from('>I', d, 4)[0]
    at = {struct.unpack_from('>I', d, 16 + 12 * i)[0]: 16 + 12 * i
          for i in range(n)}
    names = [x.split('#')[0].strip() for x in open(lst)]
    d += b'\0' * (-len(d) % 512)
    start = len(d)
    k = 0
    for name in names:
        if not name:
            continue
        p = at.get(fnv(name))
        if p is None:
            print('not in the pack:', name)
            continue
        off, size = struct.unpack_from('>II', d, p + 4)
        if size >> 31 or off >= start:
            raise SystemExit(f'{name}: a folder, or twice in the list')
        struct.pack_into('>I', d, p + 4, len(d))
        d += d[off:off + size]
        d += b'\0' * (len(d) & 1)
        k += 1
    size = len(d) - start
    d += b'\0' * (-(len(d) + 12) % 512) + b'UQHT' + struct.pack('>II', start,
                                                                size)
    open(out, 'wb').write(d)
    print(f'{out}: {k} files, {size} bytes at {start}; {len(d)} bytes')


if __name__ == '__main__':
    main()
