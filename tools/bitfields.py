#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""bitfields.py OBJ... : list structs that contain bit-fields (file:line)"""
import sys
from elftools.elf.elffile import ELFFile
seen = set()
for fn in sys.argv[1:]:
    with open(fn,'rb') as f:
        elf = ELFFile(f)
        if not elf.has_dwarf_info(): continue
        dw = elf.get_dwarf_info(relocate_dwarf_sections=False)
        for cu in dw.iter_CUs():
            lp = dw.line_program_for_CU(cu)
            for die in cu.iter_DIEs():
                if die.tag in ('DW_TAG_structure_type','DW_TAG_union_type'):
                    if any(ch.tag=='DW_TAG_member' and 'DW_AT_bit_size' in ch.attributes for ch in die.iter_children()):
                        fidx = die.attributes.get('DW_AT_decl_file'); line = die.attributes.get('DW_AT_decl_line')
                        fname='?'
                        try:
                            fe = lp['file_entry'][fidx.value - (0 if lp.header.version>=5 else 1)]
                            fname = fe.name.decode()
                        except Exception: pass
                        seen.add((fname, line.value if line else 0, fn.split('/')[-1]))
for s in sorted(seen): print(*s)
