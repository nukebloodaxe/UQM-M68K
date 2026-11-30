#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""elf2prg.py out.prg a.elf b.elf DELTA
a.elf linked at base 0, b.elf at base DELTA (same objects). Relocations are
found by diffing the two images (longs that differ by exactly DELTA)."""
import sys,struct,subprocess
def secs(elf):
    out=subprocess.check_output(['m68k-linux-gnu-objdump','-h',elf],text=True)
    d={}
    for l in out.splitlines():
        p=l.split()
        if len(p)>=6 and p[1] in('.text','.data','.bss'):
            d[p[1]]=(int(p[2],16),int(p[3],16))
    return d
def image(elf,tmp):
    subprocess.check_call(['m68k-linux-gnu-objcopy','-O','binary','-j','.text','-j','.data',elf,tmp])
    return open(tmp,'rb').read()
out,a,b,delta=sys.argv[1],sys.argv[2],sys.argv[3],int(sys.argv[4],0)
sa=secs(a); ia=image(a,out+'.a'); ib=image(b,out+'.b')
tsize=sa['.text'][0]; dsize=sa.get('.data',(0,0))[0]; bsize=sa.get('.bss',(0,0))[0]
assert sa.get('.data',(0,tsize))[1]==tsize, 'data must follow text'
img=ia[:tsize+dsize].ljust(tsize+dsize,b'\0'); ibb=ib[:tsize+dsize].ljust(tsize+dsize,b'\0')
rel=[]; i=0
while i+4<=len(img):
    x,=struct.unpack('>I',img[i:i+4]); y,=struct.unpack('>I',ibb[i:i+4])
    if x!=y and (y-x)&0xffffffff==delta:
        rel.append(i); i+=4
    else: i+=2
covered=set()
for o in rel: covered.update(range(o,o+4))
bad=[k for k in range(len(img)) if img[k]!=ibb[k] and k not in covered]
assert not bad, f'unexplained diffs at {[hex(k) for k in bad[:8]]}'
r=b''
if rel:
    r=struct.pack('>I',rel[0]); last=rel[0]
    for o in rel[1:]:
        d=o-last
        while d>254: r+=b'\x01'; d-=254
        r+=bytes([d]); last=o
    r+=b'\0'
else: r=struct.pack('>I',0)
hdr=struct.pack('>HIIIIIIH',0x601a,tsize,dsize,bsize,0,0,0,0)
open(out,'wb').write(hdr+img+r)
import os; os.remove(out+'.a'); os.remove(out+'.b')
print(f'{out}: text {tsize} data {dsize} bss {bsize} relocs {len(rel)}')
