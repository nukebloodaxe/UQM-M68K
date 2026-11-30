/*
 * UQM-M68K - The Ur-Quan Masters for the Atari STE
 * Copyright (C) 2026 Nuke Bloodaxe
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */
OUTPUT_FORMAT("elf32-m68k")
ENTRY(_start)
SECTIONS {
  . = BASE;
  .text : SUBALIGN(2) { KEEP(*(.text.entry.mint)) KEEP(*(.text.entry)) *(.text .text.* .gnu.linkonce.t.*) *(.rodata .rodata.* .gnu.linkonce.r.*) . = ALIGN(4); }
  .data : SUBALIGN(4) { *(.data .data.* .gnu.linkonce.d.*) *(.sdata .sdata.*) . = ALIGN(4); }
  .bss  : SUBALIGN(4) { __bss_start = .; *(.sbss .sbss.*) *(.bss .bss.* .gnu.linkonce.b.*) *(COMMON) . = ALIGN(4); _end = .; }
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.debug*) }
}
