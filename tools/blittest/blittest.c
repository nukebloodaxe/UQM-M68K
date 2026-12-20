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
/* blittest.c (stage 76) - ablit.s's ablit_mask through its stage 76
 * aligned loops against the stage 75 ones (ablit_noal set), and
 * acopy_grp against a C copy, ablit_maskx and afill_cvm against C
 * references (afill_cvm: agfx.c blit_core's loop), on
 * random rows, masks and edges. RES.TXT;
 * tools/blittest/run.sh. */
#include <stdio.h>
#include <string.h>

extern void ablit_mask (unsigned short *d, const unsigned short *s,
		const unsigned short *m, long h, long ng, long sh, long dstride,
		long sstride, long mstride, long lmask, long rmask);
extern void acopy_grp (void *dst, const void *src, long rows, long ng,
		long dstride, long sstride);
extern short ablit_noal;
extern void afill_cvm (unsigned short *pl, unsigned short *mask, long h,
		long wpl, long last, long c01, long c23);
extern void ablit_maskx (unsigned short *d, const unsigned short *s,
		const unsigned short *m, const unsigned short *t, long h, long ng,
		long dstride, long sstride, long mstride, long tstride, long lmask,
		long rmask);

static unsigned long seed = 88172645UL;
static unsigned long rnd (void)
{
	seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
	return seed;
}

#define W 24	/* groups a row (both buffers) */
#define H 12
static unsigned short tmk[W * H];
static unsigned short src[W * 4 * H], msk[W * H], d0[W * 4 * H + 64],
		d1[W * 4 * H + 64], base[W * 4 * H + 64];

int
main (void)
{
	FILE *out = fopen ("RES.TXT", "w");
	long n, bad = 0, i;
	for (n = 0; n < N; n++)
	{
		int ng = 1 + rnd () % 22, h = 1 + rnd () % H, g0 = rnd () % 2;
		int kind = rnd () % 4, masked = rnd () & 1;
		unsigned short lm = 0xffff >> (rnd () & 15);
		unsigned short rm = 0xffff << (rnd () & 15);
		if (g0 + ng > W)
			ng = W - g0;
		for (i = 0; i < W * 4 * H; i++)
			src[i] = rnd ();
		for (i = 0; i < W * H; i++)
		{
			unsigned long r = rnd () & 7;
			msk[i] = kind == 0 ? rnd () : r < 3 ? 0 : r < 5 ? 0xffff
					: (unsigned short) rnd ();
			if (kind == 3 && (i & 7) < 5)
				msk[i] = 0;
		}
		for (i = 0; i < W * 4 * H + 64; i++)
			base[i] = rnd ();
		memcpy (d0, base, sizeof d0);
		memcpy (d1, base, sizeof d1);
		ablit_noal = 0;
		ablit_mask (d0 + 32 + g0 * 4, src + g0 * 4, masked ? msk + g0 : 0, h,
				ng, 0, W * 8L, W * 8L, W * 2L, lm, rm);
		ablit_noal = 1;
		ablit_mask (d1 + 32 + g0 * 4, src + g0 * 4, masked ? msk + g0 : 0, h,
				ng, 0, W * 8L, W * 8L, W * 2L, lm, rm);
		if (memcmp (d0, d1, sizeof d0) && bad++ < 20)
			fprintf (out, "blit %ld: ng %d h %d masked %d kind %d lm %04x rm %04x\n",
					n, ng, h, masked, kind, lm, rm);
		/* ablit_maskx: d = (d & ~k) | (s & k), k = m & ~t & edges */
		for (i = 0; i < W * H; i++)
		{
			unsigned long r = rnd () & 3;
			tmk[i] = r == 0 ? 0 : r == 1 ? 0xffff : (unsigned short) rnd ();
		}
		memcpy (d0, base, sizeof d0);
		memcpy (d1, base, sizeof d1);
		ablit_maskx (d0 + 32 + g0 * 4, src + g0 * 4, masked ? msk + g0 : 0,
				tmk + g0, h, ng, W * 8L, W * 8L, W * 2L, W * 2L, lm, rm);
		{
			int r, g, p;
			for (r = 0; r < h; r++)
				for (g = 0; g < ng; g++)
				{
					unsigned short k = (masked ? msk[r * W + g0 + g] : 0xffff)
							& ~tmk[r * W + g0 + g];
					unsigned short *dd = d1 + 32 + (r * W + g0 + g) * 4;
					const unsigned short *ss = src + (r * W + g0 + g) * 4;
					if (g == 0) k &= lm;
					if (g == ng - 1) k &= rm;
					for (p = 0; p < 4; p++)
						dd[p] = (dd[p] & ~k) | (ss[p] & k);
				}
		}
		if (memcmp (d0, d1, sizeof d0) && bad++ < 20)
			fprintf (out, "maskx %ld: ng %d h %d masked %d lm %04x rm %04x\n",
					n, ng, h, masked, lm, rm);
		/* afill_cvm (blit_core's whole masked canvas in one pen) */
		{
			int wpl = 1 + rnd () % 21, hh = 1 + rnd () % H, col = rnd () & 15;
			int w = (wpl - 1) * 16 + 1 + rnd () % 16, y, g;
			unsigned short last = 0xffff << (15 - ((w - 1) & 15));
			unsigned short c0 = (col & 1) ? 0xffff : 0, c1 = (col & 2) ? 0xffff : 0;
			unsigned short c2 = (col & 4) ? 0xffff : 0, c3 = (col & 8) ? 0xffff : 0;
			static unsigned short m0[W * H], m1[W * H];
			unsigned short *d, *dm;
			for (i = 0; i < W * H; i++)
				m0[i] = m1[i] = rnd ();
			memcpy (d0, base, sizeof d0);
			memcpy (d1, base, sizeof d1);
			afill_cvm (d0, m0, hh, wpl, last, ((long) c0 << 16) | c1,
					((long) c2 << 16) | c3);
			d = d1; dm = m1;
			for (y = 0; y < hh; y++)
			{
				for (g = 0; g < wpl - 1; g++, d += 4)
				{
					d[0] = c0; d[1] = c1; d[2] = c2; d[3] = c3;
					*dm++ = 0xffff;
				}
				d[0] = (d[0] & ~last) | (c0 & last);
				d[1] = (d[1] & ~last) | (c1 & last);
				d[2] = (d[2] & ~last) | (c2 & last);
				d[3] = (d[3] & ~last) | (c3 & last);
				*dm++ |= last;
				d += 4;
			}
			if ((memcmp (d0, d1, sizeof d0) || memcmp (m0, m1, sizeof m0))
					&& bad++ < 20)
				fprintf (out, "fillcvm %ld: wpl %d h %d col %d w %d\n", n, wpl,
						hh, col, w);
		}
		/* acopy_grp */
		memcpy (d0, base, sizeof d0);
		memcpy (d1, base, sizeof d1);
		if (ng > 20)
			ng = 20;
		acopy_grp (d0 + 32 + g0 * 4, src + g0 * 4, h, ng, W * 8L, W * 8L);
		for (i = 0; i < h; i++)
			memcpy (d1 + 32 + g0 * 4 + i * W * 4, src + g0 * 4 + i * W * 4, ng * 8);
		if (memcmp (d0, d1, sizeof d0) && bad++ < 20)
			fprintf (out, "copy %ld: ng %d h %d\n", n, ng, h);
	}
	fprintf (out, "done %ld cases, %ld bad\n", n, bad);
	fclose (out);
	return 0;
}
