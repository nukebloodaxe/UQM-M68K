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
/* amath.h - 68000 divides where the quotient is known to fit (stage 18).
 * gcc's long / and % are libgcc calls (__divsi3 ~600 cycles, __modsi3
 * ~1050); divs.w / divu.w are ~150. C's truncation toward zero is what
 * divs does. Only for operands the caller has bounded: an overflowing
 * divide leaves the register as it was. */
#ifndef ATARI_AMATH_H
#define ATARI_AMATH_H

/* n / d, |n / d| < 32768, d != 0 */
static inline short
atari_divs16 (long n, short d)
{
	__asm__ ("divs.w %1,%0" : "+d" (n) : "dmi" (d) : "cc");
	return (short) n;
}

/* n % d, n / d < 65536, d != 0 */
static inline unsigned short
atari_umod16 (unsigned long n, unsigned short d)
{
	__asm__ ("divu.w %1,%0" : "+d" (n) : "dmi" (d) : "cc");
	return (unsigned short) (n >> 16);
}

/* a * b, both unsigned 16 bit (mulu.w: ~40-70 cycles; __mulsi3 ~300) */
static inline unsigned long
atari_mulu16 (unsigned short a, unsigned short b)
{
	unsigned long r = a;
	__asm__ ("mulu.w %1,%0" : "+d" (r) : "dmi" (b) : "cc");
	return r;
}

/* a * b, both signed 16 bit (muls.w; gcc sometimes calls __mulsi3 for
 * (long) (short) a * (short) b) */
static inline long
atari_muls16 (short a, short b)
{
	long r = a;
	__asm__ ("muls.w %1,%0" : "+d" (r) : "dmi" (b) : "cc");
	return r;
}

#endif
