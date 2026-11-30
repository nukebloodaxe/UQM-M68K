#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# build-gcc.sh - build gcc 13.3 for m68k-elf (68000, C only) into /opt/m68k-elf
# The distro's m68k-linux-gnu gcc must NOT be used: its target hard-codes
# STRICT_ALIGNMENT 0, so it emits word/long accesses to odd addresses.
# Needs: deb-src enabled, gcc-m68k-linux-gnu (for binutils), libgmp/mpfr/mpc-dev
set -e
mkdir -p /opt/m68k-elf/bin
for t in as ld ar ranlib nm objcopy objdump strip readelf size; do
  ln -sf /usr/bin/m68k-linux-gnu-$t /opt/m68k-elf/bin/m68k-elf-$t; done
W=${W:-/tmp/gccsrc}; mkdir -p $W; cd $W
ls gcc-13_*.orig.tar.gz >/dev/null 2>&1 || apt-get source --download-only gcc-13   # slow mirror? fetch https://security.ubuntu.com/ubuntu/pool/main/g/gcc-13/gcc-13_13.3.0.orig.tar.gz into $W first
tar xzf gcc-13_*.orig.tar.gz; cd gcc-13-*/; tar xJf gcc-13.*.tar.xz; cd ..
mkdir -p build; cd build
export PATH=/opt/m68k-elf/bin:$PATH
../gcc-13-*/gcc-13.*/configure --prefix=/opt/m68k-elf --target=m68k-elf \
  --with-cpu=m68000 --enable-languages=c --disable-nls --disable-libssp \
  --disable-multilib --disable-shared --disable-threads --disable-libquadmath \
  --disable-libgomp --disable-libatomic --without-headers --with-newlib \
  --disable-lto --disable-plugin --disable-bootstrap \
  --with-as=/opt/m68k-elf/bin/m68k-elf-as --with-ld=/opt/m68k-elf/bin/m68k-elf-ld
make -j$(nproc) all-gcc && make install-gcc
make -j$(nproc) all-target-libgcc && make install-target-libgcc
