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
/* sphgen.c (stage 28): the orbit sphere's tables for UQM.PAK, made by
 * aplanet.c's own code (AP_HOST): OUTDIR/geom (ap_geom) and OUTDIR/tNNN
 * (NNN = tilt + 180: ap_setup's texel offsets for that tilt, coded as
 * ap_setup_fast reads them). Then checks ap_setup_fast against ap_setup
 * for random suns at every tilt. Run by tools/mksphere.py:
 *   cc -O2 -DAP_HOST -I../../port/src sphgen.c ../../port/src/atari/aplanet.c -lm
 *   ./a.out OUTDIR TW TILT... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { unsigned char r, g, b, a; } Color;
#include "atari/aplanet.h"
extern unsigned short ap_off[]; extern unsigned char ap_lq[], ap_th[], ap_x0[], ap_nx[];
#define NG (3 * (AP_R + 1) * (AP_R + 1))
static unsigned short geom[NG];
static unsigned short o_off[AP_D * AP_D];
static unsigned char o_lq[AP_D * AP_D], o_th[AP_D * AP_D], o_x0[AP_D], o_nx[AP_D];
static int o_count;
static void keep (void)
{
	memcpy (o_off, ap_off, sizeof o_off); memcpy (o_lq, ap_lq, sizeof o_lq);
	memcpy (o_th, ap_th, sizeof o_th); memcpy (o_x0, ap_x0, sizeof o_x0);
	memcpy (o_nx, ap_nx, sizeof o_nx); o_count = ap_count;
}
static int same (int light)
{
	return o_count == ap_count && !memcmp (o_off, ap_off, 2 * ap_count)
		&& (!light || !memcmp (o_lq, ap_lq, ap_count))
		&& !memcmp (o_th, ap_th, ap_count)
		&& !memcmp (o_x0, ap_x0, sizeof o_x0) && !memcmp (o_nx, ap_nx, sizeof o_nx);
}
int main (int argc, char **argv)
{
	const char *dir = argv[1];
	int tw = atoi (argv[2]), a, bad = 0, checks = 0, tot = 0;
	char path[512];
	FILE *f;
	unsigned char hdr[6];
	ap_geom (geom);
	snprintf (path, sizeof path, "%s/geom", dir);
	f = fopen (path, "wb");
	memcpy (hdr, "APSG", 4); hdr[4] = 0; hdr[5] = AP_R;
	fwrite (hdr, 1, 6, f);
	for (a = 0; a < NG; a++) { fputc (geom[a] >> 8, f); fputc (geom[a] & 255, f); }
	fclose (f);
	srand (28);
	for (a = 3; a < argc; a++)
	{
		int tilt = atoi (argv[a]), k, r, n = 0, j;
		static unsigned char buf[4 * AP_D * AP_D + 16];
		double an = tilt * (3.14159265358979323846 * 2.0 / 360.0);
		long ct = (long) floor (cos (an) * 16384 + 0.5), st = (long) floor (sin (an) * 16384 + 0.5);
		/* the texel half must not depend on the sun */
		ap_setup (1000, -700, tilt, tw, 75); keep ();
		ap_setup (-3, 9000, tilt, tw, 75);
		if (!same (0)) { printf ("tilt %d: texels depend on the sun\n", tilt); return 1; }
		memcpy (buf, "APST", 4);
		buf[4] = (ct >> 8) & 255; buf[5] = ct & 255; buf[6] = (st >> 8) & 255; buf[7] = st & 255;
		buf[8] = ap_count >> 8; buf[9] = ap_count & 255;
		n = 10; k = 0;
		for (r = 0; r < AP_D; r++)
		{
			int px = -1, py = -1;
			for (j = 0; j < ap_nx[r]; j++, k++)
			{
				int x = ap_off[k] % tw, y = ap_off[k] / tw, dx = x - px, dy = y - py;
				if (j && dx >= -8 && dx <= 7 && dy >= -8 && dy <= 7 && !(dx == -8 && dy == -8))
					buf[n++] = ((dy & 15) << 4) | (dx & 15);
				else
				{
					if (j) buf[n++] = 0x88;
					buf[n++] = x; buf[n++] = y;
				}
				px = x; py = y;
			}
		}
		snprintf (path, sizeof path, "%s/t%03d", dir, tilt + 180);
		f = fopen (path, "wb"); fwrite (buf, 1, n, f); fclose (f);
		tot += n;
		for (j = 0; j < 12; j++)
		{
			int lx = (rand () % 20000) - 10000, ly = (rand () % 20000) - 10000;
			if (j == 0) lx = ly = 0;
			ap_setup (lx, ly, tilt, tw, 75); keep ();
			memset (ap_off, 0, 2 * AP_D * AP_D); memset (ap_lq, 0, AP_D * AP_D);
			if (!ap_setup_fast (lx, ly, geom, tw, buf, n) || !same (1)) bad++;
			checks++;
		}
	}
	printf ("sphere tables: %d tilts, %d bytes; ap_setup_fast v ap_setup: %d cases, %d differ\n",
		argc - 3, tot, checks, bad);
	return bad != 0;
}
