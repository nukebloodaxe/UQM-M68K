#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""align1.py OBJ... : list struct/union types whose alignment is 1 byte
(all members chars) and whose size is even (2, 4, 6, 8...). gcc's
m68k-linux target may copy those with word/long moves at odd addresses."""
import sys
from elftools.elf.elffile import ELFFile
found = {}
def align_of(die, cu, memo):
    off = die.offset
    if off in memo: return memo[off]
    memo[off] = 2
    t = die.tag
    a = 2
    if t == 'DW_TAG_base_type':
        a = 1 if die.attributes['DW_AT_byte_size'].value == 1 else 2
    elif t in ('DW_TAG_typedef','DW_TAG_const_type','DW_TAG_volatile_type','DW_TAG_array_type'):
        if 'DW_AT_type' in die.attributes:
            a = align_of(die.get_DIE_from_attribute('DW_AT_type'), cu, memo)
    elif t == 'DW_TAG_enumeration_type':
        a = 1 if die.attributes.get('DW_AT_byte_size') and die.attributes['DW_AT_byte_size'].value == 1 else 2
    elif t in ('DW_TAG_structure_type','DW_TAG_union_type'):
        if 'DW_AT_declaration' in die.attributes: a = 2
        else:
            a = 1
            for ch in die.iter_children():
                if ch.tag == 'DW_TAG_member' and 'DW_AT_type' in ch.attributes:
                    if align_of(ch.get_DIE_from_attribute('DW_AT_type'), cu, memo) > 1:
                        a = 2; break
    memo[off] = a
    return a
for fn in sys.argv[1:]:
    with open(fn,'rb') as f:
        elf = ELFFile(f)
        if not elf.has_dwarf_info(): continue
        dw = elf.get_dwarf_info(relocate_dwarf_sections=False)
        for cu in dw.iter_CUs():
            memo = {}
            for die in cu.iter_DIEs():
                if die.tag in ('DW_TAG_structure_type','DW_TAG_union_type') and 'DW_AT_byte_size' in die.attributes:
                    sz = die.attributes['DW_AT_byte_size'].value
                    if sz >= 2 and sz % 2 == 0 and sz <= 16 and align_of(die, cu, memo) == 1:
                        name = die.attributes.get('DW_AT_name')
                        name = name.value.decode() if name else '(anon)'
                        file = cu.get_top_DIE().get_full_path()
                        line = die.attributes.get('DW_AT_decl_line')
                        fidx = die.attributes.get('DW_AT_decl_file')
                        lp = dw.line_program_for_CU(cu)
                        fname = '?'
                        if fidx and lp:
                            try:
                                fe = lp['file_entry'][fidx.value - (0 if lp.header.version>=5 else 1)]
                                fname = fe.name.decode()
                            except Exception: pass
                        key = (fname, line.value if line else 0, name, sz)
                        found[key] = found.get(key, 0) + 1
for k in sorted(found): print(*k)
