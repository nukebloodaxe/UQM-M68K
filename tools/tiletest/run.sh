#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# run.sh MODULES.PAK [name ...] (stage 92): atile.s in Hatari against
# mktiles.py's play(), byte for byte (25 s, pieces of odd sizes), and its
# CPU time; default: every tune not of a ship, both rates.
D=$(cd $(dirname $0); pwd); R=$D/../..; source $R/tc/env.sh; T=$(mktemp -d); PAK=$(readlink -f $1); shift
$CC68 -O2 -w -c $D/tiletest.c -o $T/t.o; vasmm68k_mot -quiet -Felf -m68000 -o $T/a.o $R/port/src/atari/atile.s || exit 1
$R/tc/link.sh $T/T.PRG $T/t.o $T/a.o 2>&1 | grep -v "GNU-stack\|deprecated\|RWX"; [ -f $T/T.PRG ] || exit 1
cat > $T/x.py <<'P'
import struct, sys
sys.path.insert(0, sys.argv[1])
import mktiles
from mktiles import *
f = open(sys.argv[2], 'rb').read()
E = {}
for i in range(struct.unpack_from('>I', f, 8)[0]):
    e = struct.unpack_from('>5I', f, 16 + 20 * i); E[e[0]] = e
h = fnv(sys.argv[3]) ^ HX[int(sys.argv[4])]
b = f[E[h][1]:E[h][1] + E[h][2]]
if len(sys.argv) == 6:
    open(sys.argv[5] + '/TILES.BIN', 'wb').write(b)
else:
    got = np.frombuffer(open(sys.argv[5] + '/OUT.BIN', 'rb').read(), np.int8)
    half = int(sys.argv[4]) == 6258
    w = play(b, (len(got) // (2 if half else 1) + 8000))
    if half: w = np.repeat(w, 2)
    print('same' if len(got) > 300000 and (got == w[:len(got)]).all() else 'DIFFERENT %d' % (got != w[:len(got)]).sum())
P
[ $# = 0 ] && set -- battle/battle ui/outfit ui/redalert ui/starbase ui/shipyard nav/orbit nav/hyper nav/quasispace nav/space cutscene/intro/introx comm/{syreen/syreen,pkunk/pkunk,yehat/yehat,mycon/mycon,commander/commander,kohrah/kohrah,urquan/urquan,slylandro/slylandro,spathi/spathi}
for n in "$@"; do for r in 12517 6258; do
 rm -f $T/OUT.BIN; python3 $T/x.py $R/tools $PAK base/$n.mod $r $T
 (cd $T; SDL_VIDEODRIVER=dummy timeout 60 hatari --machine ste --memsize 4 --tos /home/claude/rom/tos162us.img --fast-forward on --sound off --confirm-quit false --conout 2 T.PRG > $T/log 2>&1 & p=$!; for i in $(seq 120); do sleep .4; grep -qa '## END' $T/log && break; done; kill $p 2>/dev/null)
 echo "$n $r: $(python3 $T/x.py $R/tools $PAK base/$n.mod $r $T cmp) $(grep -a '##' $T/log | head -1)"
done; done
