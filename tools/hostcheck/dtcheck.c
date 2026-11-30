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
/* dtcheck.c: ap_delta_topo (aplanet.c) against gentopo.c's DeltaTopography
 * cc -O2 -DAP_HOST -I../../port/src dtcheck.c ../../port/src/atari/aplanet.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { unsigned char r, g, b, a; } Color;
typedef signed char SBYTE; typedef short SIZE, COORD; typedef unsigned short COUNT; typedef unsigned int DWORD;
typedef struct { struct { COORD x, y; } corner; struct { SIZE width, height; } extent; } RECT;
#define LOWORD(x) ((COUNT)(x))
#define HIWORD(x) ((COUNT)((x) >> 16))
#define LOBYTE(x) ((unsigned char)(x))
#define HIBYTE(x) ((unsigned char)((x) >> 8))
static unsigned long seed;
static unsigned long rnd (void) { seed = seed * 1103515245UL + 12345; seed &= 0xffffffffUL; return (seed >> 1) ^ (seed << 15); }
#define RandomContext_Random(c) rnd ()
#define SysGenRNG 0
#include "atari/aplanet.h"
#include "dt_orig.inc"
int main (void)
{
	static SBYTE a[242 * 75], b[242 * 75];
	int t, bad = 0, sizes[][2] = {{242,75},{242,75},{100,40},{37,9}};
	for (t = 0; t < 2000; t++) {
		int w = sizes[t & 3][0], h = sizes[t & 3][1], n = 1 + (t * 7919) % 500, d = 1 + (t % 9 == 0 ? (t % 120) : t % 6), i;
		unsigned long s0 = t * 2654435761UL + 1;
		RECT r; r.corner.x = r.corner.y = 0; r.extent.width = w; r.extent.height = h;
		for (i = 0; i < w * h; i++) a[i] = (t & 16) ? (SBYTE)(i * 37) : 0;
		memcpy (b, a, w * h);
		seed = s0; DeltaTopography (n, a, &r, d);
		{ static short scr[(242 + 1) * 75 + 2 * 75]; seed = s0; ap_delta_topo (n, b, w, h, d, rnd, scr); }
		if (memcmp (a, b, w * h)) { bad++; if (bad < 5) printf ("t%d %dx%d n%d d%d differ\n", t, w, h, n, d); }
	}
	printf ("faults: 2000 maps, %d differ\n", bad);
	return 0;
}
