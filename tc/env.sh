# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# source me
# Compiler: m68k-elf-gcc (gcc 13.3 built for m68k-elf, 68000 default, strict
# alignment) installed in /opt/m68k-elf - see tc/build-gcc.sh. Binutils are
# the distro's m68k-linux-gnu ones (symlinked as m68k-elf-*).
TC=$(cd $(dirname ${BASH_SOURCE[0]}); pwd)
export PATH=/opt/m68k-elf/bin:$PATH
GI=$(m68k-elf-gcc -print-file-name=include)
export CC68="m68k-elf-gcc -m68000 -fno-pic -ffunction-sections -fdata-sections -nostdinc -isystem $TC/include -isystem $TC/cmini/include -isystem $GI -D__MINT__ -D__ATARI__ -include atari_cfg.h"
export LIBGCC68=$(m68k-elf-gcc -m68000 -print-libgcc-file-name)
