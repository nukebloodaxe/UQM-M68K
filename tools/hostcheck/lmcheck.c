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
/* lmcheck.c: ap_light_map (aplanet.c) against plangen.c's GenerateLightMap
 * cc -O2 -DAP_HOST -I../../port/src lmcheck.c ../../port/src/atari/aplanet.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { unsigned char r, g, b, a; } Color;
typedef signed char SBYTE;
#define MAP_WIDTH 242
#define MAP_HEIGHT 75
#include "atari/aplanet.h"
#include "lm_orig.inc"
int main (void)
{
	static SBYTE a[MAP_WIDTH * MAP_HEIGHT], b[MAP_WIDTH * MAP_HEIGHT];
	int t, bad = 0;
	srand (1);
	for (t = 0; t < 3000; t++) {
		int i, kind = t % 4, amp = 1 + rand () % 128, ofs = rand () % 64 - 32;
		for (i = 0; i < MAP_WIDTH * MAP_HEIGHT; i++) {
			int v;
			if (kind == 0) v = rand () % 256 - 128;
			else if (kind == 1) v = (rand () % (2 * amp + 1)) - amp + ofs;
			else if (kind == 2) v = (i % MAP_WIDTH) * amp / MAP_WIDTH + (i / MAP_WIDTH) - 40 + rand () % 5;
			else v = (t & 8) ? 5 : (rand () % 3);
			if (v > 127) v = 127; if (v < -128) v = -128;
			a[i] = v;
		}
		if (t % 50 == 1) memset (a, 7, sizeof a);
		memcpy (b, a, sizeof a);
		GenerateLightMap (a, MAP_WIDTH, MAP_HEIGHT);
		ap_light_map (b, MAP_WIDTH, MAP_HEIGHT);
		if (memcmp (a, b, sizeof a)) { bad++; if (bad < 4) { for (i = 0; a[i] == b[i]; i++); printf ("t%d kind %d: first diff at %d (%d,%d): %d vs %d\n", t, kind, i, i % MAP_WIDTH, i / MAP_WIDTH, a[i], b[i]); } }
	}
	printf ("light map: 3000 maps, %d differ\n", bad);
	return 0;
}
