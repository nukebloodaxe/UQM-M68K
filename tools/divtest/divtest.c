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
/* divtest.c (stage 76) - port/src/atari/alibgcc.s (its symbols renamed
 * my_*) against libgcc's own __mulsi3 / __udivsi3 / __umodsi3 / __divsi3
 * / __modsi3 (the C operators below), on the STE: every pair of a list of
 * edge values and N random pairs of several shapes. Writes RES.TXT;
 * tools/divtest/run.sh builds and runs it in Hatari. */
#include <stdio.h>

extern unsigned long my_mulsi3 (unsigned long, unsigned long);
extern unsigned long my_udivsi3 (unsigned long, unsigned long);
extern unsigned long my_umodsi3 (unsigned long, unsigned long);
extern long my_divsi3 (long, long);
extern long my_modsi3 (long, long);

static unsigned long seed = 2463534242UL;
static unsigned long
rnd (void)
{
	seed ^= seed << 13;
	seed ^= seed >> 17;
	seed ^= seed << 5;
	return seed;
}

static FILE *out;
static long bad, done;

static void
one (unsigned long a, unsigned long b)
{
	volatile unsigned long va = a, vb = b;
	unsigned long r, m;
	volatile long sa = (long) a, sb = (long) b;
	done++;
	r = va * vb; m = my_mulsi3 (a, b);
	if (r != m && bad++ < 40) fprintf (out, "mul %08lx %08lx: %08lx %08lx\n", a, b, r, m);
	if (!b)
		return;
	r = va / vb; m = my_udivsi3 (a, b);
	if (r != m && bad++ < 40) fprintf (out, "udiv %08lx %08lx: %08lx %08lx\n", a, b, r, m);
	r = va % vb; m = my_umodsi3 (a, b);
	if (r != m && bad++ < 40) fprintf (out, "umod %08lx %08lx: %08lx %08lx\n", a, b, r, m);
	if ((long) b == -1 && a == 0x80000000UL)
		return;	/* (overflow: undefined in C) */
	r = (unsigned long) (sa / sb); m = (unsigned long) my_divsi3 ((long) a, (long) b);
	if (r != m && bad++ < 40) fprintf (out, "div %08lx %08lx: %08lx %08lx\n", a, b, r, m);
	r = (unsigned long) (sa % sb); m = (unsigned long) my_modsi3 ((long) a, (long) b);
	if (r != m && bad++ < 40) fprintf (out, "mod %08lx %08lx: %08lx %08lx\n", a, b, r, m);
}

static const unsigned long edge[] = {
	0, 1, 2, 3, 5, 7, 10, 255, 256, 257, 0x7fff, 0x8000, 0x8001, 0xfffe,
	0xffff, 0x10000, 0x10001, 0x1ffff, 0x20000, 0x12345, 0xffffff,
	0x1000000, 0x7ffffffe, 0x7fffffff, 0x80000000, 0x80000001, 0xfffffffe,
	0xffffffff, 0xffff0000, 0xfffe0001, 0xdeadbeef, 0x3b9aca00, 840, 1000,
	0x00010000 - 3, 0x0001fffe, 0x00ffff00, 0x7fff8000, 0xff00ff00,
	(unsigned long) -840, (unsigned long) -1000, (unsigned long) -65536,
	(unsigned long) -65537, (unsigned long) -2
};

int
main (void)
{
	int i, j, ne = sizeof edge / sizeof edge[0];
	long n;
	out = fopen ("RES.TXT", "w");
	if (!out)
		return 1;
	for (i = 0; i < ne; i++)
		for (j = 0; j < ne; j++)
			one (edge[i], edge[j]);
	for (n = 0; n < N; n++)
	{
		unsigned long a = rnd (), b = rnd (), s = rnd ();
		switch (n & 7)
		{
		case 0: break;
		case 1: b &= 0xffff; break;
		case 2: a &= 0xffff; b &= 0xffff; break;
		case 3: b >>= (s & 31); break;
		case 4: a >>= (s & 31); b >>= ((s >> 5) & 31); break;
		case 5: b = (b & 0x1ffff) | 0x10000; break;
		case 6: b = 0x10000UL << (s & 15); b += (s >> 8) & 3; b -= (s >> 10) & 1; break;
		case 7: a = (unsigned long) (long) (short) a; b = (unsigned long) (long) (short) b; break;
		}
		one (a, b);
	}
	fprintf (out, "done %ld cases, %ld bad\n", done, bad);
	fclose (out);
	return 0;
}
