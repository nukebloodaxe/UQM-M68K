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
/* aplanet.c - the rotating planet in orbit, for the STE.
 *
 * UQM (plangen.c) renders each rotation frame from an RGB texture: per
 * sphere pixel a 4-point anti-aliased blend and a light model, with
 * 32-bit multiplies (~1.5 s a frame on a 68000), and sets the sphere up
 * with double-precision atan2/cos/sin/acos/sqrt for every pixel (minutes
 * of soft-float). Here:
 *  - set-up in fixed point (ap_setup): per visible sphere pixel the texel
 *    it shows (nearest, not blended), its light level and its 4x4 ordered
 *    dither threshold; the projection's acos comes from a table made on
 *    the host (tools/mkplantab.py -> aplanet_tab.h).
 *  - the texture is palette indices (TW = MAP_WIDTH + SPAN wide, so a
 *    rotation offset never wraps): tex[] = index * AP_Q + AP_QBIAS + the
 *    texel's light variance (lvf / 8), so a pixel is
 *        e = shade[tex[offset + off] + level]
 *    and shade[] (ap_shade) holds, per palette colour and light level,
 *    the two hardware pens and the mix of the ordered dither.
 * The original's look is kept: diffuse light from the sun's direction
 * with ambient 0.1, the antialiased rim, the elevation light variance,
 * the shield's red. Not kept: the blend of 4 texels (16 colours and a
 * dither do not show it), the 3DO shield's throb.
 *
 * Compiles on the host too (-DAP_HOST) for tools/aplancheck.c. */
#ifdef AP_HOST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { unsigned char r, g, b, a; } Color;
static unsigned long
ap_isqrt (unsigned long v)
{
	unsigned long r = (unsigned long) sqrt ((double) v);
	while (r * r > v)
		r--;
	while ((r + 1) * (r + 1) <= v)
		r++;
	return r;
}
#else
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "libs/gfxlib.h"
#include "libs/mathlib.h"	/* square_root: ablit.s */
#define ap_isqrt(v) square_root (v)
#endif
#include "atari/aplanet.h"
#include "atari/aplanet_tab.h"

unsigned short ap_off[AP_D * AP_D];	/* texel offset (y * TW + x) */
unsigned char ap_lq[AP_D * AP_D];	/* light level 0..16 */
unsigned char ap_th[AP_D * AP_D];	/* dither threshold 0..15 */
unsigned char ap_x0[AP_D], ap_nx[AP_D];	/* per row: first column, count */
int ap_count;

/* light: the sun's direction as plangen.c's GenerateSphereMask; tilt in
 * degrees as CreateSphereTiltMap; tw = texture width (MAP_WIDTH + SPAN),
 * maph = MAP_HEIGHT */
#ifdef AP_HOST
#define MULS(a, b) ((long) (short) (a) * (short) (b))
#define MULU(a, b) ((unsigned long) (unsigned short) (a) * (unsigned short) (b))
#define DIVS(a, b) ((int) ((long) (a) / (short) (b)))
#define DIVU(a, b) ((unsigned) ((unsigned long) (a) / (unsigned short) (b)))
#else
#define MULS(a, b) ({ long r_ = (short) (a); \
		__asm__ ("muls.w %1,%0" : "+d" (r_) : "d" ((short) (b))); r_; })
#define MULU(a, b) ({ unsigned long r_ = (unsigned short) (a); \
		__asm__ ("mulu.w %1,%0" : "+d" (r_) : "d" ((unsigned short) (b))); r_; })
#define DIVS(a, b) ({ long r_ = (a); \
		__asm__ ("divs.w %1,%0" : "+d" (r_) : "d" ((short) (b))); \
		(int) (short) r_; })
#define DIVU(a, b) ({ unsigned long r_ = (a); \
		__asm__ ("divu.w %1,%0" : "+d" (r_) : "d" ((unsigned short) (b))); \
		(unsigned) (unsigned short) r_; })
#endif
/* (stage 28) a % b for 0 <= a < 65536 * b, 0 < b < 65536 (divu.w: the
 * remainder; libgcc's __modsi3 was ~1100 cycles) */
#ifdef AP_HOST
#define UMODW(a, b) ((int) ((unsigned long) (a) % (unsigned short) (b)))
#else
#define UMODW(a, b) ({ unsigned long r_ = (a); \
		__asm__ ("divu.w %1,%0\n\tswap %0" : "+d" (r_) \
				: "d" ((unsigned short) (b))); \
		(int) (unsigned short) r_; })
#endif

void
ap_setup (int locx, int locy, int tilt, int tw, int maph)
{
	long lx, ly, lz, ct, st;
	int x, y, k = 0;
	unsigned short sq[AP_R + 1];	/* sqrt (R^2 - x^2) in 8.8 */
	/* sqrt ((16 R)^2 - dy^2) by dy (1/16 px), made as met */
	unsigned short *stab = malloc ((AP_R * 32 + 1) * sizeof (short));
	if (stab)
		memset (stab, 0xff, (AP_R * 32 + 1) * sizeof (short));
	{	/* once per planet: a few doubles */
		double lrad = sqrt ((double) locx * locx + (double) locy * locy);
		double vx = -(double) locx, vy = -(double) locy, vz = 1.2 * lrad;
		double len = sqrt (vx * vx + vy * vy + vz * vz);
		double a = tilt * (3.14159265358979323846 * 2.0 / 360.0);
		if (len == 0)
			vz = len = 1;
		lx = (long) floor (vx / len * 16384 + 0.5);
		ly = (long) floor (vy / len * 16384 + 0.5);
		lz = (long) floor (vz / len * 16384 + 0.5);
		ct = (long) floor (cos (a) * 16384 + 0.5);
		st = (long) floor (sin (a) * 16384 + 0.5);
	}
	for (x = 0; x <= AP_R; x++)
		sq[x] = (unsigned short) ap_isqrt ((unsigned long) (AP_R * AP_R
				- x * x) << 16);
	/* (stage 25) the parts of a pixel's light that depend on |x| and |y|
	 * only (z, the normal's length, the rim's radius: two square roots
	 * and a divide) once per quadrant pixel, not four times; the x terms
	 * by adds along the row. The same numbers as before. */
	unsigned short *qg = malloc (3 * (AP_R + 1) * (AP_R + 1) * sizeof (short));
	if (qg)
		memset (qg, 0xff, 3 * (AP_R + 1) * (AP_R + 1) * sizeof (short));
	for (y = -AP_R; y <= AP_R; y++)
	{
		int row = y + AP_R, first = -1, n = 0;
		int ay = y < 0 ? -y : y;
		unsigned short sqy = sq[ay];
		long y8ly = MULS (y, ly) << 8;
		long yy = MULS (y, y), yst = MULS (y, st), yct = MULS (y, ct);
		long xl8 = MULS (-AP_R, lx) << 8, lx8 = lx << 8;
		long xct = MULS (-AP_R, ct), xst = MULS (-AP_R, st);
		long rad_2 = MULS (-AP_R, -AP_R) + yy;
		unsigned short *qrow = qg ? qg + 3 * MULU (ay, AP_R + 1) : NULL;
		for (x = -AP_R; x <= AP_R; x++, xl8 += lx8, xct += ct, xst += st,
				rad_2 += 2 * x - 1)
		{
			long diff, dx, dy, nx, ny;
			unsigned long rad8 = 0;
			int ax = x < 0 ? -x : x;
			if (rad_2 >= (AP_R + 1) * (AP_R + 1))
				continue;
			{	/* diffuse light (2.14) */
				long z8, len8, dot;
				unsigned short *q = qrow ? qrow + 3 * ax : NULL;
				if (q && q[1] != 0xffff)
				{
					z8 = q[0];
					len8 = q[1];
					rad8 = q[2];
				}
				else
				{
					if (rad_2 > AP_R * AP_R)
						rad8 = ap_isqrt ((unsigned long) rad_2 << 16);
					/* z = sqrt (R^2 - x^2) sqrt (R^2 - y^2) / R */
					z8 = (long) DIVU (MULU (sq[ax], sqy), AP_R << 8);
					len8 = ap_isqrt (((unsigned long) rad_2 << 16)
							+ MULU (z8, z8));
					if (q)
					{
						q[0] = (unsigned short) z8;
						q[1] = (unsigned short) len8;
						q[2] = (unsigned short) rad8;
					}
				}
				dot = xl8 + y8ly + MULS (z8, lz); /* x.22 */
				diff = len8 ? (dot <= 0 ? 0 : DIVS (dot, len8)) : 0;
				if (diff < 1638)	/* ambient 0.1 */
					diff = 1638;
				if (rad8)
				{	/* the rim, antialiased */
					long f = 256 - ((long) rad8 - (AP_R << 8));
					if (f < 0)
						f = 0;
					diff = MULU (diff, f) >> 8;
				}
			}
			if (diff <= 0)
				continue;	/* transparent */
			/* the texel: tilt, then the sphere -> map projection */
			dx = xct - yst;	/* 2.14 px */
			dy = xst + yct;
			if (rad_2 >= AP_R * AP_R)
			{	/* (antialiasing goes beyond the radius; few pixels) */
				unsigned long r8 = rad8 ? rad8 : (unsigned long) AP_R << 8;
				dx = dx / (long) r8 * ((AP_R << 8) - 26)
						+ dx % (long) r8 * ((AP_R << 8) - 26) / (long) r8;
				dy = dy / (long) r8 * ((AP_R << 8) - 26)
						+ dy % (long) r8 * ((AP_R << 8) - 26) / (long) r8;
			}
			dx >>= 10;	/* 1/16 px */
			dy >>= 10;
			if (dx < -AP_R * 16) dx = -AP_R * 16;
			if (dx > AP_R * 16) dx = AP_R * 16;
			if (dy < -AP_R * 16) dy = -AP_R * 16;
			if (dy > AP_R * 16) dy = AP_R * 16;
			nx = ap_acos[dx + AP_R * 16];	/* 1/64 texel */
			ny = ap_acos[dy + AP_R * 16];
			/* ya = acos (-dy / R) within 0.05 of 0 or pi: the centre line
			 * (dy <= -0.99875 R or >= 0.99914 R: for whole 1/16 px, |dy|
			 * = 16 R) */
			if (dy <= -AP_R * 16 || dy >= AP_R * 16)
				nx = AP_SPAN * 32;
			else
			{	/* / sin (ya); beyond the map's edges it is clamped */
				long s;
				if (stab && stab[dy + AP_R * 16] != 0xffff)
					s = stab[dy + AP_R * 16];
				else
				{	/* (memo per dy: stage 13) */
					s = (long) ap_isqrt ((unsigned long) (MULS (AP_R * 16,
							AP_R * 16) - MULS (dy, dy)));
					if (stab)
						stab[dy + AP_R * 16] = (unsigned short) s;
				}
				long q = MULS (nx - AP_SPAN * 32, AP_R * 16);
				long lim = MULS (s, AP_SPAN * 32 + 1);
				if (q >= lim)
					nx = AP_SPAN * 64 + 1;
				else if (q <= -lim)
					nx = -1;
				else
					nx = AP_SPAN * 32 + DIVS (q, s);
			}
			nx = (nx + 32) >> 6;
			ny = (ny + 32) >> 6;
			if (nx < 0) nx = 0;
			if (nx > AP_SPAN - 1) nx = AP_SPAN - 1;
			if (ny < 0) ny = 0;
			if (ny > maph - 1) ny = maph - 1;
			if (first < 0)
				first = x + AP_R;
			else if (first + n != x + AP_R)
			{	/* (rows are one run: never seen otherwise) */
				for (; first + n < x + AP_R; n++, k++)
				{
					ap_off[k] = ap_off[k - 1];
					ap_lq[k] = 0;
					ap_th[k] = 0;
				}
			}
			ap_off[k] = (unsigned short) (MULU (ny, tw) + nx);
			ap_lq[k] = (unsigned char) ((diff * 16 + 8192) >> 14);
			ap_th[k] = ap_bayer[row & 3][(x + AP_R) & 3];
			k++;
			n++;
		}
		ap_x0[row] = first < 0 ? 0 : first;
		ap_nx[row] = n;
	}
	ap_count = k;
	free (stab);
	free (qg);
}

/* (stage 28) the sphere set-up in two halves. ap_setup's texel half (the
 * tilt, the sphere -> map projection: ap_off) depends on the tilt alone,
 * its geometry (which pixels show, z, the normal's length, the rim) on
 * nothing: both are made on the host by this same code (tools/mksphere.py
 * -> UQM.PAK _sphere/geom, _sphere/tNNN) and only the light half runs at
 * orbit entry (ap_setup_fast). The same arrays as ap_setup (APSCHK.TST
 * compares them on the STE, mksphere.py on the host for every tilt).
 *
 * ap_geom: per quadrant pixel (ax, ay), ay major, (R + 1)^2 x 3 words:
 * z8, len8 and the rim's factor (256 inside the radius, 0 = not shown). */
void
ap_geom (unsigned short *g)
{
	unsigned short sq[AP_R + 1];
	int ax, ay;
	for (ax = 0; ax <= AP_R; ax++)
		sq[ax] = (unsigned short) ap_isqrt ((unsigned long) (AP_R * AP_R
				- ax * ax) << 16);
	for (ay = 0; ay <= AP_R; ay++)
		for (ax = 0; ax <= AP_R; ax++, g += 3)
		{
			long rad_2 = MULS (ax, ax) + MULS (ay, ay), z8, len8, f = 256;
			unsigned long rad8 = 0;
			g[0] = g[1] = g[2] = 0;
			if (rad_2 >= (AP_R + 1) * (AP_R + 1))
				continue;
			if (rad_2 > AP_R * AP_R)
				rad8 = ap_isqrt ((unsigned long) rad_2 << 16);
			z8 = (long) DIVU (MULU (sq[ax], sq[ay]), AP_R << 8);
			len8 = ap_isqrt (((unsigned long) rad_2 << 16) + MULU (z8, z8));
			if (rad8)
			{
				f = 256 - ((long) rad8 - (AP_R << 8));
				if (f < 0)
					f = 0;
			}
			g[0] = (unsigned short) z8;
			g[1] = (unsigned short) len8;
			g[2] = (unsigned short) f;
		}
}

/* the light half from the geometry, then ap_off from a tilt's table
 * (t, n bytes: "APST", ct, st, count, then per row the first texel as
 * (nx, ny) and one byte a pixel: dny << 4 | dnx (4-bit, signed), or 0x88
 * and the next texel as (nx, ny)). Returns 0 if the table does not fit
 * (the caller then runs ap_setup). */
#ifdef __ATARI__
void ap_light_row (const unsigned short *gq, const long *ext, long m,
		long xl8, long lx8, long y8ly, unsigned char *lq, unsigned char *th,
		const unsigned char *bay4);	/* aplan.s */
#endif
int ap_light_c;	/* LIGHTC.TST: ap_setup_fast's light half in C */
#ifdef __ATARI__
void ap_light_row2 (const unsigned short *e, long m, long dot0, long lx8,
		unsigned char *lq);	/* aplan.s (stage 45) */
const unsigned char *ap_tex_rows (const unsigned char *tp,
		const unsigned char *e, unsigned short *o, const unsigned char *nx,
		const short *dt, long tw);	/* aplan.s (stage 45) */
#endif
int ap_light_row1;	/* (stage 45) LIGHTROW1.TST: stage 29's ap_light_row */
int ap_tex_c;		/* (stage 45) APTEXC.TST: the texel offsets in C */

int
ap_setup_fast (int locx, int locy, const unsigned short *geom, int tw,
		const unsigned char *t, long n)
{
	long lx, ly, lz;
	int y, k = 0, cnt;
	const unsigned char *e = t + n;
	if (n < 10 || memcmp (t, "APST", 4))
		return 0;
	cnt = (t[8] << 8) | t[9];
	t += 10;
#ifdef __ATARI__
	/* (stage 45) the light's direction of the last location again (a
	 * moon's is its planet's): the doubles below are ~0.4M cycles */
	static int memo_ok, memo_x, memo_y;
	static long memo_l[3];
	if (memo_ok && memo_x == locx && memo_y == locy)
	{
		lx = memo_l[0];
		ly = memo_l[1];
		lz = memo_l[2];
	}
	else
#endif
	{	/* as ap_setup */
		double lrad = sqrt ((double) locx * locx + (double) locy * locy);
		double vx = -(double) locx, vy = -(double) locy, vz = 1.2 * lrad;
		double len = sqrt (vx * vx + vy * vy + vz * vz);
		if (len == 0)
			vz = len = 1;
		lx = (long) floor (vx / len * 16384 + 0.5);
		ly = (long) floor (vy / len * 16384 + 0.5);
		lz = (long) floor (vz / len * 16384 + 0.5);
#ifdef __ATARI__
		memo_ok = 1;
		memo_x = locx;
		memo_y = locy;
		memo_l[0] = lx;
		memo_l[1] = ly;
		memo_l[2] = lz;
#endif
	}
#ifdef __ATARI__
	if (!ap_light_c && !ap_light_row1)
	{	/* (stage 45) the entries as ap_light_row2 reads them: z8 lz,
		 * 1638 len8 (longs), len8, rim (words); the pixel loop without a
		 * call (ap_light_row 1.6M cycles an orbit entry, ~360 a pixel) */
		unsigned short *x12 = malloc (12L * (AP_R + 1) * (AP_R + 1));
		if (x12)
		{
			int e;
			unsigned short *q = x12;
			const unsigned short *g = geom;
			for (e = 0; e < (AP_R + 1) * (AP_R + 1); e++, q += 6, g += 3)
			{
				*(long *) q = MULS (g[0], lz);
				*(long *) (q + 2) = g[1] ? (long) MULU (g[1], 1638)
						: 0x7fffffffL;
				q[4] = g[1];
				q[5] = g[2];
			}
			for (y = -AP_R; y <= AP_R; y++)
			{
				int row = y + AP_R, ay = y < 0 ? -y : y, m, c;
				const unsigned short *gq = geom + 3 * MULU (ay, AP_R + 1);
				const unsigned char *bay = ap_bayer[row & 3];
				unsigned char *th, b0, b1, b2, b3;
				for (m = AP_R; m >= 0 && gq[3 * m + 2] == 0; m--)
					;
				if (m < 0)
				{
					ap_x0[row] = 0;
					ap_nx[row] = 0;
					continue;
				}
				ap_x0[row] = (unsigned char) (AP_R - m);
				ap_nx[row] = (unsigned char) (2 * m + 1);
				if (k + 2 * m + 1 > AP_D * AP_D)
					break;
				ap_light_row2 (x12 + 6 * MULU (ay, AP_R + 1), m,
						(MULS (-m, lx) << 8) + (MULS (y, ly) << 8), lx << 8,
						ap_lq + k);
				/* the Bayer bytes: bay[(x + AP_R) & 3], x = -m .. m */
				c = (AP_R - m) & 3;
				b0 = bay[c];
				b1 = bay[(c + 1) & 3];
				b2 = bay[(c + 2) & 3];
				b3 = bay[(c + 3) & 3];
				th = ap_th + k;
				for (c = 2 * m + 1; c >= 4; c -= 4)
				{
					*th++ = b0;
					*th++ = b1;
					*th++ = b2;
					*th++ = b3;
				}
				if (c > 0)
					*th++ = b0;
				if (c > 1)
					*th++ = b1;
				if (c > 2)
					*th = b2;
				k += 2 * m + 1;
			}
			free (x12);
			goto light_done;
		}
	}
	{	/* (stage 29) per geometry entry z8 lz and 1638 len8: aplan.s */
		long *ext = ap_light_c ? NULL : malloc (8L * (AP_R + 1) * (AP_R + 1));
		if (ext)
		{
			int e;
			for (e = 0; e < (AP_R + 1) * (AP_R + 1); e++)
			{
				ext[2 * e] = MULS (geom[3 * e], lz);
				ext[2 * e + 1] = geom[3 * e + 1] ? (long) MULU (geom[3 * e + 1],
						1638) : 0x7fffffffL;
			}
			for (y = -AP_R; y <= AP_R; y++)
			{
				int row = y + AP_R, ay = y < 0 ? -y : y, m;
				const unsigned short *gq = geom + 3 * MULU (ay, AP_R + 1);
				for (m = AP_R; m >= 0 && gq[3 * m + 2] == 0; m--)
					;
				if (m < 0)
				{
					ap_x0[row] = 0;
					ap_nx[row] = 0;
					continue;
				}
				ap_x0[row] = (unsigned char) (AP_R - m);
				ap_nx[row] = (unsigned char) (2 * m + 1);
				if (k + 2 * m + 1 > AP_D * AP_D)
					break;
				ap_light_row (gq, ext + 2 * MULU (ay, AP_R + 1), m,
						MULS (-m, lx) << 8, lx << 8, MULS (y, ly) << 8,
						ap_lq + k, ap_th + k, ap_bayer[row & 3]);
				k += 2 * m + 1;
			}
			free (ext);
			goto light_done;
		}
	}
#endif
	for (y = -AP_R; y <= AP_R; y++)
	{
		int row = y + AP_R, ay = y < 0 ? -y : y, m, x;
		const unsigned short *gq = geom + 3 * MULU (ay, AP_R + 1);
		long y8ly = MULS (y, ly) << 8, xl8, lx8 = lx << 8;
		const unsigned char *bay = ap_bayer[row & 3];
		for (m = AP_R; m >= 0 && gq[3 * m + 2] == 0; m--)
			;
		if (m < 0)
		{
			ap_x0[row] = 0;
			ap_nx[row] = 0;
			continue;
		}
		ap_x0[row] = (unsigned char) (AP_R - m);
		ap_nx[row] = (unsigned char) (2 * m + 1);
		xl8 = MULS (-m, lx) << 8;
		for (x = -m; x <= m; x++, xl8 += lx8)
		{
			const unsigned short *q = gq + 3 * (x < 0 ? -x : x);
			long dot = xl8 + y8ly + MULS (q[0], lz), diff;
			unsigned len8 = q[1];
			diff = len8 ? (dot <= 0 ? 0 : DIVS (dot, len8)) : 0;
			if (diff < 1638)
				diff = 1638;
			diff = MULU (diff, q[2]) >> 8;
			ap_lq[k] = (unsigned char) ((diff * 16 + 8192) >> 14);
			ap_th[k] = bay[(x + AP_R) & 3];
			k++;
		}
	}
#ifdef __ATARI__
light_done:
#endif
	if (k != cnt)
		return 0;
	ap_count = k;
	{	/* the texel offsets */
		short dt[256];
		int c, r;
		unsigned off = 0;
		for (c = 0; c < 256; c++)
			dt[c] = (short) (MULS (((c >> 4) ^ 8) - 8, tw)
					+ ((c & 15) ^ 8) - 8);
#ifdef __ATARI__
		if (!ap_tex_c)
		{	/* (stage 45) the same loop in aplan.s (~120 -> ~60 cycles
			 * a pixel: gcc rebuilt dt's address at every step) */
			const unsigned char *tp = ap_tex_rows (t, e, ap_off, ap_nx, dt,
					tw);
			if (!tp)
				return 0;
			t = tp;
		}
		else
#endif
		{	/* (stage 44) pointers, a bounds check a row (was one a
			 * pixel: ~0.08 s of an orbit entry); an escape may read 2
			 * bytes past the table before its row's check */
			const unsigned char *tp = t;
			unsigned short *o = ap_off;
			for (r = 0; r < AP_D; r++)
			{
				int j = ap_nx[r];
				if (!j)
					continue;
				if (tp + 1 + j > e)
					return 0;
				off = (unsigned) MULU (tp[1], tw) + tp[0];
				tp += 2;
				*o++ = (unsigned short) off;
				while (--j > 0)
				{
					c = *tp++;
					if (c == 0x88)
					{
						off = (unsigned) MULU (tp[1], tw) + tp[0];
						tp += 2;
					}
					else
						off += dt[c];
					*o++ = (unsigned short) off;
				}
				if (tp > e)
					return 0;
			}
			t = tp;
		}
	}
	return t == e;
}

/* tex[] entry of a texel: palette index i, elevation light variance lvf
 * (plangen.c's light map, -128..127) */
unsigned short
ap_texel (int i, int lvf)
{
	return (unsigned short) (MULU (i, AP_Q) + AP_QBIAS + (lvf >> 3));
}

/* the two pens and their mix (0..16 sixteenths of p2) that show colour
 * (r, g, b) best under an ordered dither: p1 the nearest pen; p2 the one
 * whose best mix with p1 has the least error plus dither noise
 * (mix(1-mix) |p2 - p1|^2 at half weight: a pale cream is not white with
 * yellow specks). Distances weighted 3/4/2 as the LUT. */
#define D2(dr, dg, db) (3 * MULS (dr, dr) + 4 * MULS (dg, dg) + 2 * MULS (db, db))
int
ap_pair (int r, int g, int b, int (*pen_of) (int r, int g, int b),
		const Color *hw, int *pp1, int *pp2)
{
	int p1 = pen_of (r, g, b), p2, best2 = p1, bestk = 0;
	int r1 = hw[p1].r, g1 = hw[p1].g, b1 = hw[p1].b;
	int er = r - r1, eg = g - g1, eb = b - b1;
	long besterr = D2 (er, eg, eb);
	for (p2 = 0; p2 < 16 && besterr > 0; p2++)
	{
		int ar = hw[p2].r - r1, ag = hw[p2].g - g1, ab = hw[p2].b - b1, k;
		long num, den, err;
		if (p2 == p1)
			continue;
		num = 3 * MULS (er, ar) + 4 * MULS (eg, ag) + 2 * MULS (eb, ab);
		if (num <= 0)
			continue;
		den = D2 (ar, ag, ab);
		if (num >= den)
			k = 16;
		else
		{	/* (divs.w: a 16-bit divisor) */
			long n2 = num, d2 = den;
			while (d2 > 32767)
			{
				n2 >>= 1;
				d2 >>= 1;
			}
			k = DIVS ((n2 << 4) + (d2 >> 1), d2);
		}
		if (k == 0)
			continue;
		{
			int mr = er - (MULS (ar, k) >> 4), mg = eg - (MULS (ag, k) >> 4),
					mb = eb - (MULS (ab, k) >> 4);
			/* noise at half weight: den k (16 - k) / 512 */
			err = D2 (mr, mg, mb) + (long) (MULU (den >> 6, MULU (k, 16 - k))
					>> 3);
		}
		if (err < besterr)
		{
			besterr = err;
			best2 = p2;
			bestk = k;
		}
	}
	*pp1 = p1;
	*pp2 = best2;
	return bestk;
}

/* (stage 28) ap_pair with the pen pairs' differences, D2 and divisor
 * shift made once per palette (ap_shade: 16 x 16 pairs; ~200 colours an
 * orbit): the same results */
typedef struct
{
	short ar, ag, ab, sh;	/* hw[p2] - hw[p1], the divisor's shift */
	long den;		/* D2 (ar, ag, ab) */
	unsigned short d2, dn6;	/* den >> sh, den >> 6 */
} ApPairT;

static void
ap_pair_tab (ApPairT *t, const Color *hw)
{
	int p1, p2;
	for (p1 = 0; p1 < 16; p1++)
		for (p2 = 0; p2 < 16; p2++, t++)
		{
			long d2;
			t->ar = hw[p2].r - hw[p1].r;
			t->ag = hw[p2].g - hw[p1].g;
			t->ab = hw[p2].b - hw[p1].b;
			t->den = D2 (t->ar, t->ag, t->ab);
			for (d2 = t->den, t->sh = 0; d2 > 32767; d2 >>= 1)
				t->sh++;
			t->d2 = (unsigned short) d2;
			t->dn6 = (unsigned short) (t->den >> 6);
		}
}

static int
ap_pair_t (int r, int g, int b, int (*pen_of) (int r, int g, int b),
		const Color *hw, const ApPairT *tab, int *pp1, int *pp2)
{
	int p1 = pen_of (r, g, b), p2, best2 = p1, bestk = 0;
	int er = r - hw[p1].r, eg = g - hw[p1].g, eb = b - hw[p1].b;
	long besterr = D2 (er, eg, eb);
	const ApPairT *t = tab + p1 * 16;
	for (p2 = 0; p2 < 16 && besterr > 0; p2++, t++)
	{
		int ar = t->ar, ag = t->ag, ab = t->ab, k;
		long num, den, err;
		if (p2 == p1)
			continue;
		num = 3 * MULS (er, ar) + 4 * MULS (eg, ag) + 2 * MULS (eb, ab);
		if (num <= 0)
			continue;
		den = t->den;
		if (num >= den)
			k = 16;
		else
		{
			long n2 = num >> t->sh;
			k = DIVS ((n2 << 4) + (t->d2 >> 1), t->d2);
		}
		if (k == 0)
			continue;
		{
			int mr = er - (MULS (ar, k) >> 4), mg = eg - (MULS (ag, k) >> 4),
					mb = eb - (MULS (ab, k) >> 4);
			err = D2 (mr, mg, mb) + (long) (MULU (t->dn6, MULU (k, 16 - k))
					>> 3);
		}
		if (err < besterr)
		{
			besterr = err;
			best2 = p2;
			bestk = k;
		}
	}
	*pp1 = p1;
	*pp2 = best2;
	return bestk;
}

#ifdef __ATARI__
typedef struct
{
	short r0, g0, b0, pad;
	const unsigned char *flift;
	const short *radd;
	unsigned short *memo;
	const unsigned char *lut;
	const Color *hw;
	const ApPairT *ptab;
} ApShadeArg;
void ap_shade_row (unsigned short *e, const ApShadeArg *a);	/* aplan.s */
extern int atari_pen_of (int r, int g, int b);
extern const unsigned char *atari_lut_ptr (void);
void ap_pair_na (const Color *col, long n, const ApShadeArg *a,
		unsigned char *k, unsigned char *p1, unsigned char *p2);	/* aplan.s */
int ap_pair_c;	/* (stage 44) PAIRC.TST: ap_pair_n in C */
int ap_shade_c;	/* SHADEC.TST: the C loop */
int ap_shade_chk;	/* SHADECHK.TST: both, compared (plangen.c) */
#endif

/* (stage 33) ap_pair for n colours with one pair table (agfx.c's
 * dithered planet maps: 128 colours; ~19k cycles each through ap_pair) */
void
ap_pair_n (const Color *col, int n, int (*pen_of) (int r, int g, int b),
		const Color *hw, unsigned char *k, unsigned char *p1,
		unsigned char *p2)
{
	ApPairT *ptab = malloc (256 * sizeof (ApPairT));
	int i, a, b;
	if (ptab)
		ap_pair_tab (ptab, hw);
#ifdef __ATARI__
	if (ptab && pen_of == atari_pen_of && !ap_pair_c)
	{	/* (stage 44) aplan.s: the same searches (~5k cycles a colour,
		 * was ~15k: 128 colours at each orbit entry's map) */
		ApShadeArg sa;
		sa.lut = atari_lut_ptr ();
		sa.hw = hw;
		sa.ptab = ptab;
		ap_pair_na (col, n, &sa, k, p1, p2);
		free (ptab);
		return;
	}
#endif
	for (i = 0; i < n; i++)
	{
		k[i] = (unsigned char) (ptab ? ap_pair_t (col[i].r, col[i].g, col[i].b,
				pen_of, hw, ptab, &a, &b) : ap_pair (col[i].r, col[i].g,
				col[i].b, pen_of, hw, &a, &b));
		p1[i] = (unsigned char) a;
		p2[i] = (unsigned char) b;
	}
	free (ptab);
}


/* (stage 27) the dark side lifted a little (f in 16ths: 0 -> 3, 8 -> 8):
 * 16 pens and an ordered dither lose the PC's dim shades there (its
 * 4-texel blend shows them), so a dark-coloured moon's night half came out
 * black. NODARKLIFT.TST: as before. */
int ap_nolift;
static int
ap_lift (int f)
{
	if (f >= 8 || ap_nolift)
		return f;
	return 3 + ((f * 5) >> 3);
}

/* shade[] for palette pal[0..n-1] (entries not in used[] when used is
 * given are skipped); pens through pen_of with the hardware palette hw */
/* (stage 49) the searches' memo (key: the 12-bit colour; value + 1, 0 =
 * not searched yet). ap_shade_prefilled: it already holds every search
 * this call makes (plangen.c: UQM.PAK's _orbt/all, made by mkorbit.py's
 * run of this code on the host) - not cleared, nothing searched. */
unsigned short ap_shade_memo[4096];
int ap_shade_prefilled;
void
ap_shade (unsigned short *shade, const Color *pal, int n,
		const unsigned char *used, int shielded,
		int (*pen_of) (int r, int g, int b), const Color *hw)
{
	unsigned short *memo = ap_shade_memo;
	ApPairT *ptab;
	int i, q;
	if (!ap_shade_prefilled)
		memset (memo, 0, sizeof ap_shade_memo);
	ptab = malloc (256 * sizeof (ApPairT));	/* (4 KB) */
	if (ptab && !ap_shade_prefilled)	/* (prefilled: never searched) */
		ap_pair_tab (ptab, hw);
#ifdef __ATARI__
	if (ptab && pen_of == atari_pen_of && !ap_shade_c)
	{	/* (stage 29) aplan.s: the same table */
		ApShadeArg a;
		unsigned char fl[AP_Q];
		short ra[AP_Q];
		for (q = 0; q < AP_Q; q++)
		{
			int f = q - AP_QBIAS;
			if (f < 0)
				f = 0;
			f = ap_lift (f);
			fl[q] = (unsigned char) f;
			ra[q] = shielded ? (short) ((MULU (100, f > 16 ? 16 : f) >> 4)
					+ 120) : 0;
		}
		a.flift = fl;
		a.radd = ra;
		a.memo = memo;
		a.lut = atari_lut_ptr ();
		a.hw = hw;
		a.ptab = ptab;
		for (i = 0; i < n; i++)
		{
			if (used && !used[i])
				continue;
			a.r0 = pal[i].r;
			a.g0 = pal[i].g;
			a.b0 = pal[i].b;
			if (shielded)
			{
				a.g0 = (a.g0 >> 1) + (a.g0 >> 2);
				a.b0 = (a.b0 >> 1) + (a.b0 >> 2);
			}
			ap_shade_row (shade + (long) i * AP_Q, &a);
		}
		free (ptab);
		return;
	}
#endif
	for (i = 0; i < n; i++)
	{
		unsigned short *e = shade + (long) i * AP_Q;
		int r0 = pal[i].r, g0 = pal[i].g, b0 = pal[i].b;
		if (used && !used[i])
			continue;
		if (shielded)
		{	/* lite red filter */
			g0 = (g0 >> 1) + (g0 >> 2);
			b0 = (b0 >> 1) + (b0 >> 2);
		}
		for (q = 0; q < AP_Q; q++)
		{
			int f = q - AP_QBIAS;	/* light, 16 = 1.0 */
			int r, g, b, p1, p2, ratio;
			if (f < 0)
				f = 0;
			f = ap_lift (f);
			/* (stage 28: mulu.w - these were three __mulsi3 an entry) */
			r = (int) (MULU (r0, f) >> 4);
			g = (int) (MULU (g0, f) >> 4);
			b = (int) (MULU (b0, f) >> 4);
			if (shielded)	/* reflect + glow (at the light) */
				r += (int) (MULU (100, f > 16 ? 16 : f) >> 4) + 120;
			if (r > 255) r = 255;
			if (g > 255) g = 255;
			if (b > 255) b = 255;
			{	/* (one search per 12-bit colour: many entries share it) */
				int key = ((r & 0xf0) << 4) | (g & 0xf0) | (b >> 4);
				unsigned short mv = memo[key];
				if (mv)
				{
					mv--;
					p1 = mv & 15;
					p2 = (mv >> 4) & 15;
					ratio = mv >> 8;
				}
				else
				{
					ratio = ptab ? ap_pair_t (r, g, b, pen_of, hw, ptab, &p1,
							&p2) : ap_pair (r, g, b, pen_of, hw, &p1, &p2);
					memo[key] = (unsigned short) ((p1 | (p2 << 4)
							| (ratio << 8)) + 1);
				}
			}
			e[q] = (unsigned short) (p1 | (p2 << 4) | (ratio << 8));
		}
	}
	free (ptab);
}

/* one rotation frame: out = AP_D x AP_D indices (pens), transparent
 * pixels left as they are (fill them once) */
void
ap_render (unsigned char *out, const unsigned short *tex, int offset,
		const unsigned short *shade)
{
	const unsigned short *off = ap_off;
	const unsigned char *lq = ap_lq, *th = ap_th;
	const unsigned short *t = tex + offset;
	int row;
	for (row = 0; row < AP_D; row++)
	{
		unsigned char *o = out + row * AP_D + ap_x0[row];
		int n = ap_nx[row];
		while (--n >= 0)
		{
			unsigned e = shade[t[*off++] + *lq++];
			*o++ = (*th++ < (e >> 8)) ? (e >> 4) & 15 : e & 15;
		}
	}
}

/* ------------------------------------------------------------ light map
 * plangen.c's GenerateLightMap, the same results (tools/hostcheck/
 * aplancheck.c compares them), without its ~60 libgcc multiplies and
 * divides a map point: weights from tables, the products and quotients
 * in muls.w / divs.w (every one fits: |elevation| <= 128, weights <= 255,
 * quotients are elevations). The map is changed in place in the same
 * order as the original (blocks read rows already done). */
#define LM_DIST 8		/* LMAP_MAX_DIST for MAP_HEIGHT 75 */
#define LM_THRES 5		/* LMAP_WEIGHT_THRES */
#define LM_BLOCKS (2 * LM_DIST + 1)

/* GenerateLightMap's weights are 255 for a distance below 5, else
 * 255 * (9 - d) / 5: all 51 * k (k = 5, 4, 3, 2, 1). A weighted sum
 * divided by the sum of its weights is then the same with k: no
 * multiplies, and the full sums (16 rows: 64; 17 blocks: 65) are known. */
static const unsigned char lm_k[LM_DIST + 1] = {5, 5, 5, 5, 5, 4, 3, 2, 1};

typedef struct { short min, max, avg; } lm_block;
void lm_col16 (const signed char *e, long w, short *out);	/* aplan.s */
#ifndef AP_HOST
typedef struct
{	/* (aplan.s lm_pass reads this layout) */
	signed char *elev;	/* 0 */
	lm_block *B;		/* 4: the block of column -8 */
	short *S5p;		/* 8: &S5[x0 - 7] */
	short *dqmax, *dqmin;	/* 12, 16 */
	short qh0, qh1, ql0, ql1;	/* 20..26: byte offsets */
	short T, x0, x1;	/* 28, 30, 32 */
} LmPass;
_Static_assert (sizeof (LmPass) == 34, "LmPass layout (aplan.s)");
void lm_cols (const signed char *e, long w, long ncols, const short *rows,
		short *out);
void lm_pass (LmPass *p);
#endif

static void
lm_block_avg (lm_block *b, const signed char *topo, int x, int y, int w,
		int h)
{
	int y0 = y - LM_DIST, y1 = y + LM_DIST, mn = 127, mx = -127, v;
	const signed char *e;
	long S;
	x = x < 0 ? x + w : x >= w ? x - w : x;
	if (y0 >= 0 && y1 <= h)
	{	/* rows y-8 .. y+7: k 1 2 3 4 5x9 4 3 2, sum 64 */
#ifndef AP_HOST
		lm_col16 (topo + MULS (y0, w) + x, w, &b->min);
		return;
#else
		int m, s1, s2, s3, s4;
#define LMV(acc) v = *e; e += w; if (v > mx) mx = v; if (v < mn) mn = v; acc;
		e = topo + MULS (y0, w) + x;
		LMV (s1 = v)
		LMV (s2 = v)
		LMV (s3 = v)
		LMV (s4 = v)
		LMV (m = v)
		LMV (m += v) LMV (m += v) LMV (m += v) LMV (m += v)
		LMV (m += v) LMV (m += v) LMV (m += v) LMV (m += v)
		LMV (s4 += v)
		LMV (s3 += v)
		LMV (s2 += v)
#undef LMV
		/* 5m + 4 s4 + 3 s3 + 2 s2 + s1 */
		S = (long) ((m << 2) + m + (s4 << 2) + (s3 << 1) + s3 + (s2 << 1)
				+ s1);
		S /= 64;
		b->avg = (short) (S / 16);
#endif
	}
	else
	{
		int i, K = 0;
		if (y0 < 0)
			y0 = 0;
		if (y1 > h)
			y1 = h;
		S = 0;
		e = topo + MULS (y0, w) + x;
		for (i = y0; i < y1; ++i, e += w)
		{
			int d = i - y, k = lm_k[d < 0 ? -d : d];
			v = *e;
			if (v > mx)
				mx = v;
			if (v < mn)
				mn = v;
			S += MULS (v, k);
			K += k;
		}
		b->avg = DIVS (DIVS (S, K), y1 - y0);
	}
	b->min = mn;
	b->max = mx;
}


/* (stage 21) The blocks of a whole row from per-column state that slides
 * down the map, instead of 16 rows read for every block (lm_cols: ~1460
 * cycles a block, ~18000 blocks a planet: ~3.4 s). A block of column x at
 * row y covers rows y-8 .. y+7 (those inside the map): rows above y are
 * already changed by the light map, rows from y on are the original.
 * - The weights 1 2 3 4 5 5 5 5 5 5 5 5 5 4 3 2 are the sum of five
 *   nested windows [-8,7] [-7,7] [-6,6] [-5,5] [-4,4]: from row y to
 *   y+1 the sum loses rows y-8..y-4, gains y+5, y+6, y+7 and y+8 twice,
 *   and row y, changed meanwhile, counts 5 times its change (rows outside
 *   the map are 0). avg = trunc (trunc (S / K) / n) as before.
 * - Max / min: the changed part (rows y-8 .. y-1) and the original part
 *   (rows y .. y+7) each from blocks of 8 rows (van Herk): the suffix of
 *   the first block and the prefix of the second. The original's max
 *   starts at -127 (a -128 is never a max): clamped the same way.
 * Same blocks as lm_block_avg / lm_cols (LMCHK.TST on the STE,
 * tools/hostcheck/lmcheck.c on the host). */
typedef struct
{	/* 64 bytes a column */
	short S;			/* 0: the weighted sum for row y */
	short A;			/* 2: rows y-8 .. y-4 (changed) */
	short Bs;			/* 4: rows y+5 .. y+7 (original) */
	signed char pfx, pfn;		/* 6, 7: changed rows of the block of 8
					 * in progress */
	signed char sfx[8], sfn[8];	/* 8, 16: changed rows: suffixes of the
					 * last complete block of 8 */
	signed char sox[8], son[8];	/* 24, 32: original rows: suffixes of
					 * the block holding y ... */
	signed char pox[8], pon[8];	/* 40, 48: ... prefixes of the next */
	signed char pad[8];
} lm_colst;
_Static_assert (sizeof (lm_colst) == 64, "lm_colst: 64 bytes");
#ifndef AP_HOST
typedef struct
{	/* (aplan.s lms_blk) */
	lm_colst *st;		/* 0 */
	lm_block *out;		/* 4 */
	short w, jf, j, K, n;	/* 8 .. 16 */
} LmsBlk;
typedef struct
{	/* (aplan.s lms_nxt) */
	lm_colst *st;		/* 0 */
	const signed char *ry, *orig, *m8, *m3, *p5, *p8;	/* 4 .. 24 */
	short w;		/* 28 */
} LmsNxt;
_Static_assert (sizeof (LmsBlk) == 18 && sizeof (LmsNxt) == 30,
		"lms layouts (aplan.s)");
void lms_blk (LmsBlk *p);
void lms_nxt (LmsNxt *p);
void lms_suf (lm_colst *st, long w, const signed char *row7, long off);
void lms_pre (lm_colst *st, long w, const signed char *row0, long off);
#endif

#define LMS_HI (-128)	/* "no value" for a max */
#define LMS_LO 127	/* ... for a min */

static const signed char *lms_zero;	/* a row of 0 (outside the map) */

static inline const signed char *
lms_row (const signed char *topo, int w, int h, int r)
{
	return (r < 0 || r >= h) ? lms_zero : topo + MULS (r, w);
}

/* the original part's blocks for rows y .. y+15 (y a multiple of 8) */
static void
lms_orig_blocks (lm_colst *st, const signed char *topo, int w, int h, int y)
{
	int i, x;
#ifndef AP_HOST
	if (y + 15 < h)
	{	/* (rows past the map: the C below) */
		lms_suf (st, w, topo + MULS (y + 7, w), 24);
		lms_pre (st, w, topo + MULS (y + 8, w), 40);
		return;
	}
#endif
	for (x = 0; x < w; x++)
	{
		st[x].pox[7] = st[x].sox[7] = LMS_HI;	/* (rows past the map) */
		st[x].pon[7] = st[x].son[7] = LMS_LO;
	}
	for (i = 7; i >= 0; i--)
	{
		const signed char *r = topo + MULS (y + i, w);
		lm_colst *c = st;
		if (y + i >= h)
		{	/* nothing below: as the row after it */
			if (i < 7)
				for (x = 0; x < w; x++, c++)
				{
					c->sox[i] = c->sox[i + 1];
					c->son[i] = c->son[i + 1];
				}
			continue;
		}
		for (x = 0; x < w; x++, c++)
		{
			int v = *r++, mx = i < 7 ? c->sox[i + 1] : LMS_HI,
					mn = i < 7 ? c->son[i + 1] : LMS_LO;
			c->sox[i] = (signed char) (v > mx ? v : mx);
			c->son[i] = (signed char) (v < mn ? v : mn);
		}
	}
	for (i = 0; i < 8; i++)
	{
		const signed char *r = topo + MULS (y + 8 + i, w);
		lm_colst *c = st;
		if (y + 8 + i >= h)
		{
			for (x = 0; x < w; x++, c++)
			{
				c->pox[i] = i ? c->pox[i - 1] : LMS_HI;
				c->pon[i] = i ? c->pon[i - 1] : LMS_LO;
			}
			continue;
		}
		for (x = 0; x < w; x++, c++)
		{
			int v = *r++, mx = i ? c->pox[i - 1] : LMS_HI,
					mn = i ? c->pon[i - 1] : LMS_LO;
			c->pox[i] = (signed char) (v > mx ? v : mx);
			c->pon[i] = (signed char) (v < mn ? v : mn);
		}
	}
}

/* state for row 0 */
static void
lms_init (lm_colst *st, const signed char *topo, int w, int h)
{
	int x, i;
	for (x = 0; x < w; x++)
	{
		lm_colst *c = st + x;
		int S = 0, B = 0;
		for (i = 0; i < 8; i++)
		{
			c->sfx[i] = LMS_HI;
			c->sfn[i] = LMS_LO;
		}
		c->pfx = LMS_HI;
		c->pfn = LMS_LO;
		c->pad[0] = LMS_HI;	/* (lms_blk: pox / pon at j = 0) */
		c->pad[1] = LMS_LO;
		for (i = 0; i < LM_DIST; i++)	/* rows 0..7: offsets 0..7 */
			S += lm_k[i] * lms_row (topo, w, h, i)[x];
		for (i = 5; i < 8; i++)
			B += lms_row (topo, w, h, i)[x];
		c->S = (short) S;
		c->A = 0;
		c->Bs = (short) B;
	}
	lms_orig_blocks (st, topo, w, h, 0);
}

/* the blocks of columns 0 .. w-1 for row y (K and n: the row's weight sum
 * and row count) */
static void
lms_blocks (const lm_colst *st, int w, int y, int K, int n, lm_block *out)
{
	int x, j = y & 7, jf = (y - 8) & 7, inner = K == 64 && n == 16;
	const lm_colst *c = st;
#ifndef AP_HOST
	{
		LmsBlk P;
		P.st = (lm_colst *) st;
		P.out = out;
		P.w = (short) w;
		P.jf = (short) jf;
		P.j = (short) j;
		P.K = (short) K;
		P.n = (short) n;
		lms_blk (&P);
		return;
	}
#endif
	for (x = 0; x < w; x++, out++, c++)
	{
		int mx = c->sfx[jf], mn = c->sfn[jf], S = c->S;
		if (c->pfx > mx) mx = c->pfx;
		if (c->pfn < mn) mn = c->pfn;
		if (c->sox[j] > mx) mx = c->sox[j];
		if (c->son[j] < mn) mn = c->son[j];
		if (j)
		{
			if (c->pox[j - 1] > mx) mx = c->pox[j - 1];
			if (c->pon[j - 1] < mn) mn = c->pon[j - 1];
		}
		if (mx < -127)
			mx = -127;
		out->max = (short) mx;
		out->min = (short) mn;
		if (inner)
		{	/* S / 64 then / 16, toward zero (as lm_cols) */
			if (S < 0)
				S += 63;
			S >>= 6;
			if (S < 0)
				S += 15;
			out->avg = (short) (S >> 4);
		}
		else
			out->avg = (short) DIVS (DIVS (S, K), n);
	}
}

/* row y is done (changed); orig: its values before; on to row y+1:
 * S += B + 2 c[y+8] - A + 5 (changed - original of row y), then
 * A loses row y-8 and gains y-3, B loses y+5 and gains y+8 */
static void
lms_next (lm_colst *st, const signed char *topo, const signed char *orig,
		int w, int h, int y)
{
	int x;
	const signed char *ry = topo + MULS (y, w);
	const signed char *m8 = lms_row (topo, w, h, y - 8);
	const signed char *m3 = lms_row (topo, w, h, y - 3);
	const signed char *p5 = lms_row (topo, w, h, y + 5);
	const signed char *p8 = lms_row (topo, w, h, y + 8);
	lm_colst *c = st;
#ifndef AP_HOST
	{
		LmsNxt P;
		P.st = st;
		P.ry = ry;
		P.orig = orig;
		P.m8 = m8;
		P.m3 = m3;
		P.p5 = p5;
		P.p8 = p8;
		P.w = (short) w;
		lms_nxt (&P);
	}
	if ((y & 7) == 7)
	{
		lms_suf (st, w, ry, 8);
		for (x = 0; x < w; x++, c++)
		{
			c->pfx = LMS_HI;
			c->pfn = LMS_LO;
		}
		lms_orig_blocks (st, topo, w, h, y + 1);
	}
	return;
#endif
	for (x = 0; x < w; x++, c++)
	{
		int v = *ry++, q8 = *p8++, A = c->A, B = c->Bs;
		c->S += (short) (B + q8 + q8 - A + 5 * (v - *orig++));
		c->A = (short) (A - *m8++ + *m3++);
		c->Bs = (short) (B - *p5++ + q8);
		if (v > c->pfx)
			c->pfx = (signed char) v;
		if (v < c->pfn)
			c->pfn = (signed char) v;
	}
	if ((y & 7) == 7)
	{	/* a block of changed rows complete: its suffixes */
		int i;
		c = st;
		for (x = 0; x < w; x++, c++)
		{
			c->sfx[7] = LMS_HI;
			c->sfn[7] = LMS_LO;
		}
		for (i = 7; i >= 0; i--)
		{
			const signed char *r = topo + MULS (y - 7 + i, w);
			c = st;
			for (x = 0; x < w; x++, c++)
			{
				int u = *r++, mx = i < 7 ? c->sfx[i + 1] : LMS_HI,
						mn = i < 7 ? c->sfn[i + 1] : LMS_LO;
				c->sfx[i] = (signed char) (u > mx ? u : mx);
				c->sfn[i] = (signed char) (u < mn ? u : mn);
			}
		}
		c = st;
		for (x = 0; x < w; x++, c++)
		{
			c->pfx = LMS_HI;
			c->pfn = LMS_LO;
		}
		lms_orig_blocks (st, topo, w, h, y + 1);
	}
}

#define LM_MAXW 256		/* map width supported (242) */
int lm_noslide;		/* NOLMS.TST: blocks by lm_cols as stage 20 */

void
ap_light_map (signed char *topo, int w, int h)
{
	/* blocks of a row by column, -8 .. w+7 */
	static lm_block B[LM_MAXW + 2 * LM_DIST];
	static short S5[LM_MAXW + 2 * LM_DIST];	/* box-5 sums of avg */
	static short dqmax[LM_MAXW + 2 * LM_DIST], dqmin[LM_MAXW + 2 * LM_DIST];
	signed char *elev;
	int x, y, mn = 127, mx = -128, med, spread, sfact;
	long k, n = (long) w * h;
	lm_colst *lst = NULL;
	signed char *lorig = NULL;

	if (w > LM_MAXW)
		return;
	for (k = 0; k < n; k++)
	{
		int v = topo[k];
		if (v > mx)
			mx = v;
		if (v < mn)
			mn = v;
	}
	med = (mn + mx) / 2;
	spread = mx - med;
	if (spread == 0)
	{
		if (mx != 0)
			memset (topo, 0, n);
		return;
	}
	sfact = spread < 10 ? 30 : spread < 30 ? 60 : 100;
	{	/* (stage 21) the result depends only on the value: 256 divides
		 * instead of one a point (~0.5 s) */
		signed char nt[256];
		for (k = -128; k < 128; k++)
			nt[k & 255] = (signed char) DIVS (MULS ((int) k - med, sfact),
					spread);
		for (k = 0; k < n; k++)
			topo[k] = nt[(unsigned char) topo[k]];
	}
	lst = lm_noslide ? NULL : malloc (w * sizeof (lm_colst) + 2 * LM_MAXW);
	if (lst)
	{
		lorig = (signed char *) (lst + w);
		memset (lorig + LM_MAXW, 0, LM_MAXW);
		lms_zero = lorig + LM_MAXW;
		lms_init (lst, topo, w, h);
	}

	/* The original keeps a ring of 17 blocks: those of columns -8..7 at
	 * the row's start, then column x+8's block when it gets to x. Up to
	 * column w-1 that block reads nothing changed yet in this row, so
	 * they are made up front; columns w..w+7 (0..7 again, already
	 * changed) when x reaches them, as the original. With k = box5 *
	 * box13, the 17-block weighted sum T slides: T(x+1) = T(x)
	 * + S5(x+7) - S5(x-6), S5(j) = avg[j-2..j+2]. */
#define BL(i) B[(i) + LM_DIST]
#define S5A(i) S5[(i) + LM_DIST]
#ifndef AP_HOST
	/* (stage 13) a row's blocks in two lm_cols calls, its points in two
	 * lm_pass calls (aplan.s) around the 8 late blocks; the same steps
	 * as the C below (LMCHK.TST compares with GenerateLightMap) */
	for (y = 0, elev = topo; y < h; ++y)
	{
		static short rd[4 + 16];
		LmPass P;
		int i, T = 0, y0 = y - LM_DIST, y1 = y + LM_DIST, K = 0;
		const signed char *row0;
		if (y0 < 0)
			y0 = 0;
		if (y1 > h)
			y1 = h;
		rd[0] = rd[2] = (short) (y1 - y0);
		rd[3] = (y - LM_DIST >= 0 && y + LM_DIST <= h);
		for (i = y0; i < y1; i++)
		{
			int d = i - y;
			rd[4 + i - y0] = lm_k[d < 0 ? -d : d];
			K += rd[4 + i - y0];
		}
		rd[1] = (short) K;
		row0 = topo + MULS (y0, w);
		if (lst)
		{	/* (stage 21) from the sliding column state */
			memcpy (lorig, elev, w);
			lms_blocks (lst, w, y, K, rd[2], &BL (0));
			memcpy (&BL (-LM_DIST), &BL (w - LM_DIST),
					LM_DIST * sizeof (lm_block));
		}
		else
		{
			lm_cols (row0 + w - LM_DIST, w, LM_DIST, rd, &BL (-LM_DIST).min);
			lm_cols (row0, w, w, rd, &BL (0).min);
		}
		{	/* (stage 21) sliding: one add and one subtract a column */
			int t5 = BL (-LM_DIST).avg + BL (-LM_DIST + 1).avg
					+ BL (-LM_DIST + 2).avg + BL (-LM_DIST + 3).avg
					+ BL (-LM_DIST + 4).avg;
			S5A (-LM_DIST + 2) = (short) t5;
			for (i = -LM_DIST + 3; i <= w - 3; ++i)
			{
				t5 += BL (i + 2).avg - BL (i - 3).avg;
				S5A (i) = (short) t5;
			}
		}
		for (i = -6; i <= 6; i++)
			T += S5A (i);
		P.qh0 = P.qh1 = P.ql0 = P.ql1 = 0;
		for (i = -LM_DIST; i < LM_DIST; i++)
		{	/* (deque entries: block byte offsets) */
			short o = (short) ((i + LM_DIST) * 6);
			while (P.qh1 > P.qh0 && BL (dqmax[(P.qh1 >> 1) - 1] / 6
					- LM_DIST).max <= BL (i).max)
				P.qh1 -= 2;
			dqmax[P.qh1 >> 1] = o;
			P.qh1 += 2;
			while (P.ql1 > P.ql0 && BL (dqmin[(P.ql1 >> 1) - 1] / 6
					- LM_DIST).min >= BL (i).min)
				P.ql1 -= 2;
			dqmin[P.ql1 >> 1] = o;
			P.ql1 += 2;
		}
		P.elev = elev;
		P.B = B;
		P.S5p = &S5A (-7);
		P.dqmax = dqmax;
		P.dqmin = dqmin;
		P.T = (short) T;
		P.x0 = 0;
		P.x1 = (short) (w - LM_DIST);
		lm_pass (&P);
		/* columns 0..7 again (this row's already changed), as the
		 * original makes them when x reaches w - 8 */
		lm_cols (row0, w, LM_DIST, rd, &BL (w).min);
		for (i = w - 2; i <= w + 5; i++)
			S5A (i) = BL (i - 2).avg + BL (i - 1).avg + BL (i).avg
					+ BL (i + 1).avg + BL (i + 2).avg;
		P.x1 = (short) w;
		lm_pass (&P);
		elev = P.elev;
		if (lst)
			lms_next (lst, topo, lorig, w, h, y);
	}
#else
	for (y = 0, elev = topo; y < h; ++y)
	{
		int i, T = 0, qh0 = 0, qh1 = 0, ql0 = 0, ql1 = 0, next;
		if (lst)
		{
			int K = 0, n = 0;
			for (i = y - LM_DIST; i < y + LM_DIST; i++)
				if (i >= 0 && i < h)
				{
					K += lm_k[i < y ? y - i : i - y];
					n++;
				}
			memcpy (lorig, elev, w);
			lms_blocks (lst, w, y, K, n, &BL (0));
			memcpy (&BL (-LM_DIST), &BL (w - LM_DIST),
					LM_DIST * sizeof (lm_block));
		}
		else
			for (i = -LM_DIST; i < w; ++i)
				lm_block_avg (&BL (i), topo, i, y, w, h);
		for (i = -LM_DIST + 2; i <= w - 3; ++i)
			S5A (i) = BL (i - 2).avg + BL (i - 1).avg + BL (i).avg
					+ BL (i + 1).avg + BL (i + 2).avg;
		for (i = -6; i <= 6; i++)
			T += S5A (i);
		/* windows' max/min: indices into B, monotonic deques */
		for (next = -LM_DIST; next < LM_DIST; next++)
		{
			while (qh1 > qh0 && BL (dqmax[qh1 - 1]).max <= BL (next).max)
				qh1--;
			dqmax[qh1++] = next;
			while (ql1 > ql0 && BL (dqmin[ql1 - 1]).min >= BL (next).min)
				ql1--;
			dqmin[ql1++] = next;
		}
		for (x = 0; x < w; ++x, ++elev)
		{
			int j = x + LM_DIST;
			if (j >= w)
			{	/* (a wrapped column, after the row's first x changed) */
				lm_block_avg (&BL (j), topo, j, y, w, h);
				/* sums through j: S5 of j-2 .. needed below */
			}
			if (x > 0)
			{	/* T(x) = T(x-1) + S5(x+6) - S5(x-7) */
				int jj = x + 6;
				if (jj + 2 >= w)	/* (a late block in it) */
					S5A (jj) = BL (jj - 2).avg + BL (jj - 1).avg
							+ BL (jj).avg + BL (jj + 1).avg + BL (jj + 2).avg;
				T += S5A (jj) - S5A (x - 7);
			}
			while (qh1 > qh0 && BL (dqmax[qh1 - 1]).max <= BL (j).max)
				qh1--;
			dqmax[qh1++] = j;
			while (ql1 > ql0 && BL (dqmin[ql1 - 1]).min >= BL (j).min)
				ql1--;
			dqmin[ql1++] = j;
			while (dqmax[qh0] < x - LM_DIST)
				qh0++;
			while (dqmin[ql0] < x - LM_DIST)
				ql0++;
			mx = BL (dqmax[qh0]).max;
			mn = BL (dqmin[ql0]).min;
			med = (mn + mx) / 2;
			med = (med + DIVS (T, 65)) / 2;
			*elev = (signed char) (*elev - med);
		}
		if (lst)
			lms_next (lst, topo, lorig, w, h, y);
	}
#endif
	free (lst);
#undef BL
#undef S5A
}

/* ------------------------------------------------------------ faults
 * gentopo.c's DeltaTopography, the same results (tools/hostcheck/
 * dtcheck.c). Each fault adds d to one part of every row and -d to the
 * rest, a point left alone when the sum would leave -128..127 - the only
 * thing that makes the order matter. Here a row's changes go into a
 * difference array; hi/lo bound the row's values (exact after a row is
 * brought up to date, + |d| per fault after that), and while the bound
 * stays inside the byte range nothing can be left alone, so the pending
 * sums are exact. When it does not, the row is brought up to date and,
 * if still needed, that fault is done point by point as the original.
 * ~84 cycles a point and fault before (Luna: 44 s), now about one
 * update per row and fault. The line walking is the original's. */
typedef struct { short x_top, x_bot, x_incr, delta_x, error_term; } ap_dda;
#ifndef AP_HOST
typedef struct
{	/* (aplan.s dt_rows reads this layout) */
	signed char *rowbase;	/* 0 */
	short *rdiff;		/* 4 */
	short *hi, *lo;		/* 8, 12 */
	short width, h, d, ad, delta_y, col;	/* 16 .. 26 */
	ap_dda L0, L1;		/* 28, 38 */
	short direct;		/* 48 */
	short d2x, w2, w2p2;	/* 50, 52, 54: 2 * d, 2 * width, 2 * width + 2
				 * (dt_rows fills them in) */
} DtFault;
_Static_assert (sizeof (DtFault) == 56, "DtFault layout (aplan.s)");
void dt_rows (DtFault *f);
#endif

#ifndef AP_HOST
void dt_flush_a (signed char *row, short *diff, long width, short *hi,
		short *lo);	/* aplan.s */
#define dt_flush(r, d, w, h, l) dt_flush_a (r, d, w, h, l)
#else
static void
dt_flush (signed char *row, short *diff, int width, short *hi, short *lo)
{
	int x, run = 0, mx = -128, mn = 127;
	for (x = 0; x < width; x++)
	{
		int v;
		run += diff[x];
		diff[x] = 0;
		v = row[x] + run;
		row[x] = (signed char) v;
		if (v > mx)
			mx = v;
		if (v < mn)
			mn = v;
	}
	diff[width] = 0;
	*hi = mx;
	*lo = mn;
}
#endif

/* one segment of a row point by point (a value would leave the byte
 * range: the original leaves such points alone) */
void __attribute__ ((noinline))
dt_seg_direct (signed char *row, int col, int n, int d);
void __attribute__ ((noinline))
dt_seg_direct (signed char *row, int col, int n, int d)
{
	row += col;
	while (n--)
	{
		int v = *row + d;
		if (v >= -128 && v <= 127)
			*row = (signed char) v;
		++row;
	}
}

/* one segment of a row: lazily (diff) or point by point */
static inline __attribute__ ((always_inline)) void
dt_seg (signed char *row, short *diff, short col, unsigned short n, short d,
		int direct)
{
	if (n == 0)
		return;
	if (!direct)
	{
		diff[col] += d;
		diff[(short) (col + n)] -= d;
		return;
	}
	dt_seg_direct (row, col, n, d);
}

/* scratch: (width + 1) * height + 2 * height shorts (ap_delta_topo_bytes) */
long
ap_delta_topo_bytes (int width, int height)
{
	return ((long) (width + 1) * height + 2 * height) * sizeof (short);
}

int
ap_delta_topo (unsigned num_iterations, signed char *DepthArray, int width,
		int height, short depth_delta, unsigned long (*rnd) (void),
		short *scratch)
{
	short delta_y;
	ap_dda L0, L1;
	short *diff, *hi, *lo;
	int y;

	diff = scratch;
	if (!diff)
		return 0;	/* (the caller falls back to the original) */
	memset (diff, 0, ap_delta_topo_bytes (width, height));
	hi = diff + (long) (width + 1) * height;
	lo = hi + height;
	for (y = 0; y < height; y++)
	{	/* exact bounds to start with */
		signed char *r = DepthArray + (long) y * width;
		int x, mx = -128, mn = 127;
		for (x = 0; x < width; x++)
		{
			if (r[x] > mx) mx = r[x];
			if (r[x] < mn) mn = r[x];
		}
		hi[y] = mx;
		lo[y] = mn;
	}

	delta_y = (height - 1) << 1;
	do
	{
		unsigned short h, w1, w2;
		unsigned long rand_val;
		int col, ad;
		signed char *rowbase;
		short *rdiff;

		if ((rnd () & 1) == 0)
			depth_delta = -depth_delta;
		ad = depth_delta < 0 ? -depth_delta : depth_delta;

		rand_val = rnd ();
		w1 = (unsigned short) rand_val;
		w2 = (unsigned short) (rand_val >> 16);

		L0.x_top = UMODW (w1 & 0xff, width);
		L0.x_bot = UMODW (w1 >> 8, width);
		L0.delta_x = (L0.x_bot - L0.x_top) << 1;
		if (L0.delta_x >= 0)
			L0.x_incr = 1;
		else
		{
			L0.x_incr = -1;
			L0.delta_x = -L0.delta_x;
		}
		if (L0.delta_x > delta_y)
			L0.error_term = -(L0.delta_x >> 1);
		else
			L0.error_term = -(delta_y >> 1);

		L1.x_top = UMODW (w2 & 0xff, width - 1) + L0.x_top + 1;
		L1.x_bot = UMODW (w2 >> 8, width - 1) + L0.x_bot + 1;
		L1.delta_x = (L1.x_bot - L1.x_top) << 1;
		if (L1.delta_x >= 0)
			L1.x_incr = 1;
		else
		{
			L1.x_incr = -1;
			L1.delta_x = -L1.delta_x;
		}
		if (L1.delta_x > delta_y)
			L1.error_term = -(L1.delta_x >> 1);
		else
			L1.error_term = -(delta_y >> 1);

		/* lpDst = rowbase + col */
		rowbase = DepthArray;
		rdiff = diff;
		col = L0.x_top;
		y = 0;
		h = height;
#ifndef AP_HOST
		{	/* (stage 13) the rows in assembler, the same steps */
			DtFault F;
			F.rowbase = rowbase;
			F.rdiff = rdiff;
			F.hi = hi;
			F.lo = lo;
			F.width = (short) width;
			F.h = (short) h;
			F.d = depth_delta;
			F.ad = (short) ad;
			F.delta_y = delta_y;
			F.col = (short) col;
			F.L0 = L0;
			F.L1 = L1;
			dt_rows (&F);
			continue;
		}
#endif
		do
		{
			unsigned short w;
			int direct = 0;

			if (hi[y] + ad > 127 || lo[y] - ad < -128)
			{	/* a point might be left alone: be exact */
				dt_flush (rowbase, rdiff, width, &hi[y], &lo[y]);
				if (hi[y] + ad > 127 || lo[y] - ad < -128)
					direct = 1;
			}
			hi[y] += ad;
			lo[y] -= ad;
			if (hi[y] > 127)
				hi[y] = 127;
			if (lo[y] < -128)
				lo[y] = -128;

			w1 = L1.x_top - L0.x_top;
			w2 = width - w1;

			if ((int) (L0.x_top + w1) > (int) width)
				w = width - L0.x_top;
			else
			{
				w = w1;
				L0.x_top += w1;
			}
			w1 -= w;
			dt_seg (rowbase, rdiff, col, w, depth_delta, direct);
			col += w;
			if (w1 == 0)
			{
				if (L0.x_top == width)
				{
					L0.x_top = 0;
					col -= width;
				}
			}
			else
			{
				L0.x_top = w1;
				col -= width;
				dt_seg (rowbase, rdiff, col, w1, depth_delta, direct);
				col += w1;
			}

			if ((int) (L0.x_top + w2) > (int) width)
				w = width - L0.x_top;
			else
			{
				w = w2;
				L0.x_top += w2;
			}
			w2 -= w;
			dt_seg (rowbase, rdiff, col, w, -depth_delta, direct);
			col += w;
			if (w2 == 0)
			{
				if (L0.x_top == width)
				{
					L0.x_top = 0;
					col -= width;
				}
			}
			else
			{
				L0.x_top = w2;
				col -= width;
				dt_seg (rowbase, rdiff, col, w2, -depth_delta, direct);
				col += w2;
			}

			/* lpDst += width: the next row, same column */
			rowbase += width;
			rdiff += width + 1;
			y++;

			if (delta_y >= L0.delta_x)
			{
				if ((L0.error_term += L0.delta_x) >= 0)
				{
					col += L0.x_incr;
					L0.x_top += L0.x_incr;
					L0.error_term -= delta_y;
				}
			}
			else
			{
				do
				{
					col += L0.x_incr;
					L0.x_top += L0.x_incr;
				} while ((L0.error_term += delta_y) < 0);
				L0.error_term -= L0.delta_x;
			}

			if (delta_y >= L1.delta_x)
			{
				if ((L1.error_term += L1.delta_x) >= 0)
				{
					L1.x_top += L1.x_incr;
					L1.error_term -= delta_y;
				}
			}
			else
			{
				do
				{
					L1.x_top += L1.x_incr;
				} while ((L1.error_term += delta_y) < 0);
				L1.error_term -= L1.delta_x;
			}
		} while (--h);
	} while (--num_iterations);

	for (y = 0; y < height; y++)
		dt_flush (DepthArray + (long) y * width, diff + (long) y * (width + 1),
				width, &hi[y], &lo[y]);
	return 1;
}

/* ------------------------------------------------------------ planar
 * The sphere frame as a planar image written directly (aplan.s): the rows'
 * pixels are expanded to whole 8-pixel bytes; per pixel a word offset of
 * its texel and a word (light level * 4 + 2x2 dither phase); the shade
 * table is 4 interleaved bytes per (colour, level) - the pen (x 4) for
 * each dither phase - and a pen's 4 plane bits are or-ed into a long
 * that a movep.l writes as the four plane bytes. The first and last byte
 * of each row are and-ed with the (static) mask afterwards. */
short *ap_pw;			/* per pixel: biased texel byte offset */
short *ap_lw;			/* per pixel: level * 4 + phase */
unsigned char ap_rows[AP_D * 4];	/* per row: first byte, bytes, masks */
static const unsigned char ap_bayer2[2][2] = { {0, 2}, {3, 1} };
/* ap_spread8[p][pen]: ap_spread[pen] << (7 - p), pixel p of a byte */
unsigned long ap_spread8[8][16];

/* after ap_setup: the expanded arrays (in buf: ap_planar_bytes) and the
 * planar mask (wpl words a row); returns 0 without a buffer */
/* bytes ap_setup_planar needs (after ap_setup) */
long
ap_planar_bytes (void)
{
	int row;
	long n = 0;
	for (row = 0; row < AP_D; row++)
		if (ap_nx[row])
			n += ((ap_x0[row] + ap_nx[row] + 7) >> 3) - (ap_x0[row] >> 3);
	return n * 8 * 2 * sizeof (short) + 4;
}

int
ap_setup_planar (unsigned short *mask, int wpl, short *buf)
{
	int row, k = 0, n = 0;
	for (row = 0; row < 8; row++)
		for (k = 0; k < 16; k++)
			ap_spread8[row][k] = ap_spread[k] << (7 - row);
	k = 0;
	for (row = 0; row < AP_D; row++)
		if (ap_nx[row])
			n += ((ap_x0[row] + ap_nx[row] + 7) >> 3) - (ap_x0[row] >> 3);
	ap_pw = buf;
	if (!ap_pw)
		return 0;
	ap_lw = ap_pw + n * 8;
	n = 0;
	memset (mask, 0, (size_t) AP_D * wpl * 2);
	for (row = 0; row < AP_D; row++)
	{
		int x0 = ap_x0[row], nx = ap_nx[row], x, b0, b1;
		unsigned char *ri = ap_rows + row * 4;
		if (!nx)
		{
			ri[0] = ri[1] = 0;
			continue;
		}
		b0 = x0 >> 3;
		b1 = (x0 + nx - 1) >> 3;
		ri[0] = (unsigned char) b0;
		ri[1] = (unsigned char) (b1 - b0 + 1);
		ri[2] = (unsigned char) (0xff >> (x0 & 7));
		ri[3] = (unsigned char) (0xff << (7 - ((x0 + nx - 1) & 7)));
		if (b0 == b1)
		{
			ri[2] &= ri[3];
			ri[3] = 0xff;
		}
		{	/* (stage 28) the same entries, by runs: the bytes' padding
			 * left and right of the row (texel of the row's first pixel,
			 * no light), the row itself; the mask by words */
			short *pw = ap_pw + n, *lw = ap_lw + n;
			short pk = (short) (ap_off[k] * 2 - 32768);
			const unsigned short *o = ap_off + k;
			const unsigned char *l = ap_lq + k, *b2 = ap_bayer2[row & 1];
			unsigned short *mr = mask + row * wpl;
			int pad0 = x0 - b0 * 8, padn = (b1 + 1) * 8 - (x0 + nx), w0, w1;
			for (x = 0; x < pad0; x++)
			{
				*pw++ = pk;
				*lw++ = 0;
			}
			for (x = x0; x < x0 + nx; x++)
			{
				*pw++ = (short) (*o++ * 2 - 32768);
				*lw++ = (short) (*l++ * 4 + b2[x & 1]);
			}
			for (x = 0; x < padn; x++)
			{
				*pw++ = pk;
				*lw++ = 0;
			}
			n += (b1 - b0 + 1) * 8;
			w0 = x0 >> 4;
			w1 = (x0 + nx - 1) >> 4;
			if (w0 == w1)
				mr[w0] |= (unsigned short) ((0xffffu >> (x0 & 15))
						& (0xffffu << (15 - ((x0 + nx - 1) & 15))));
			else
			{
				mr[w0] |= (unsigned short) (0xffffu >> (x0 & 15));
				for (x = w0 + 1; x < w1; x++)
					mr[x] = 0xffff;
				mr[w1] |= (unsigned short) (0xffffu
						<< (15 - ((x0 + nx - 1) & 15)));
			}
		}
		k += nx;
	}
	return 1;
}

/* the texel word for the planar renderer */
unsigned short
ap_texel4 (int i, int lvf)
{
	return (unsigned short) ((MULU (i, AP_Q) + AP_QBIAS + (lvf >> 3)) * 4
			- 32768);
}

/* shade4[(i * AP_Q + q) * 4 + phase] = pen * 4, from ap_shade's table */
void
ap_shade4 (unsigned char *shade4, const unsigned short *shade, int n,
		const unsigned char *used)
{
	int i, q, t;
#ifdef __ATARI__
	/* (stage 44) a long a level: the pens repeated, the mix as a byte
	 * mask (was ~440 cycles an entry: 0.26 s of an orbit entry) */
	static const unsigned long msk[5] = { 0, 0xff000000UL, 0xffff0000UL,
			0xffffff00UL, 0xffffffffUL };
	unsigned long rep[16];
	for (t = 0; t < 16; t++)
	{
		unsigned long b = (unsigned long) (t << 2);
		b |= b << 8;
		rep[t] = b | (b << 16);
	}
	for (i = 0; i < n; i++)
	{
		const unsigned short *e = shade + MULU (i, AP_Q);
		unsigned long *o = (unsigned long *) (shade4 + MULU (i, AP_Q) * 4);
		if (used && !used[i])
			continue;
		for (q = 0; q < AP_Q; q++)
		{
			unsigned v = e[q];
			unsigned long m = msk[((v >> 8) + 2) >> 2];
			*o++ = (rep[v & 15] & ~m) | (rep[(v >> 4) & 15] & m);
		}
	}
	return;
#endif
	for (i = 0; i < n; i++)
	{
		const unsigned short *e = shade + MULU (i, AP_Q);
		unsigned char *o = shade4 + MULU (i, AP_Q) * 4;
		if (used && !used[i])
			continue;
		for (q = 0; q < AP_Q; q++, o += 4)
		{
			unsigned v = e[q];
			int r4 = ((v >> 8) * 4 + 8) >> 4;	/* mix in quarters */
			for (t = 0; t < 4; t++)
				o[t] = (unsigned char) (((t < r4) ? (v >> 4) & 15 : v & 15)
						<< 2);
		}
	}
}

const unsigned long ap_spread[16] = {	/* a pen's plane bits, bit 0 of
					 * each byte */
	0x00000000UL, 0x01000000UL, 0x00010000UL, 0x01010000UL,
	0x00000100UL, 0x01000100UL, 0x00010100UL, 0x01010100UL,
	0x00000001UL, 0x01000001UL, 0x00010001UL, 0x01010001UL,
	0x00000101UL, 0x01000101UL, 0x00010101UL, 0x01010101UL };

/* the same as aplan.s's ap_rend, in C (the reference; NOAPREND.TST) */
void
ap_rend_c (unsigned char *planes, int wpl, const unsigned short *tex,
		int offset, const unsigned char *shade4)
{
	const short *pw = ap_pw, *lw = ap_lw;
	const unsigned char *tb = (const unsigned char *) tex + 32768L
			+ offset * 2;
	const unsigned char *sb = shade4 + 32768L;
	int row;
	for (row = 0; row < AP_D; row++)
	{
		const unsigned char *ri = ap_rows + row * 4;
		unsigned char *d = planes + row * wpl * 8, *first = NULL, *last = NULL;
		int b, nb = ri[1];
		for (b = ri[0]; nb > 0; b++, nb--)
		{
			unsigned long acc = 0;
			int p;
			unsigned char *o = d + (b >> 1) * 8 + (b & 1);
			for (p = 0; p < 8; p++)
			{
				short t = *(const short *) (tb + *pw++);
				acc = (acc << 1) | ap_spread[sb[(short) (t + *lw++)] >> 2];
			}
			o[0] = (unsigned char) (acc >> 24);
			o[2] = (unsigned char) (acc >> 16);
			o[4] = (unsigned char) (acc >> 8);
			o[6] = (unsigned char) acc;
			if (!first)
				first = o;
			last = o;
		}
		if (first)
		{
			int i;
			for (i = 0; i < 8; i += 2)
			{
				first[i] &= ri[2];
				last[i] &= ri[3];
			}
		}
	}
}

/* (stage 27) the orbit view's palette: some of the default pens moved to
 * the planet's colours (its map colours under the sphere's light levels,
 * weighted by how much of the map has each). The other pens stay (black,
 * white, the greys, red, orange, yellow, the bar's blue and magenta): the
 * UI keeps its colours, the free pens (green, dark green, light blue,
 * cyan, brown, dark red) and whatever uses them take on the planet's light.
 * A constrained k-means: samples go to their nearest pen (weights 3/4/2,
 * as the LUT), a free pen moves to the mean of its samples plus its own
 * default colour at a small weight (a pen nothing needs stays put).
 * Returns 1 if out differs from def. */
static const unsigned char ap_free_pens[] = { 7, 8, 10, 11, 13, 15 };
#define AP_NFREE (sizeof ap_free_pens)
#define ap_is_free(p) ((1u << (p)) & ((1u << 7) | (1u << 8) | (1u << 10) \
		| (1u << 11) | (1u << 13) | (1u << 15)))
int
ap_orbit_palette (const Color *pal, const long *cnt, int n, int shielded,
		const Color *def, Color *out)
{
	/* samples: 12-bit colours with weights (deduplicated) */
	enum { MAXS = 768 };
	/* (stage 49) the work arrays in one block for the call (they were
	 * 17 KB of BSS: heap now - freed before anything else is made) */
	struct ApOpW
	{
		long sw[MAXS];
		unsigned short skey[MAXS], sfd[MAXS], sdist[MAXS];
		short hidx[4096];
		/* per pen its weighted squares by 4-bit level (r, g, b) */
		unsigned short tt[10 * 48];
		unsigned char sfp[MAXS];
	} *wk = malloc (sizeof (struct ApOpW));
	unsigned short *skey, *sfd, *sdist, *tt;
	unsigned char *sfp;
	long *sw;
	short *hidx;
	int ns = 0, i, f, it, p;
	long tot = 0;
	int pr[16], pg[16], pb[16];
	if (!wk)
	{
		for (p = 0; p < 16; p++)
			out[p] = def[p];
		return 0;
	}
	skey = wk->skey; sfd = wk->sfd; sdist = wk->sdist; tt = wk->tt;
	sfp = wk->sfp; sw = wk->sw; hidx = wk->hidx;
	memset (hidx, 0xff, sizeof wk->hidx);	/* -1: no sample */
	for (i = 0; i < n; i++)
	{
		int r0 = pal[i].r, g0 = pal[i].g, b0 = pal[i].b;
		long w = cnt[i];
		if (w <= 0)
			continue;
		if (shielded)
		{
			g0 = (g0 >> 1) + (g0 >> 2);
			b0 = (b0 >> 1) + (b0 >> 2);
		}
		/* the sphere's light levels (16 = 1.0) with rough shares: the
		 * dark half is ambient 0.1 + the light map's variance (f 1..10),
		 * the lit half up to 2.0; the map's own colour (f = 16, also the
		 * scan map) more */
		static const unsigned char lv[] = { 2, 4, 6, 8, 11, 16, 20, 24 };
		static const unsigned char lw[] = { 3, 4, 4, 4, 3, 5, 2, 2 };
		int k;
		for (k = 0; k < (int) sizeof lv; k++)
		{
			int r, g, b, key;
			long ww = w < 65536L ? (long) MULU (w, lw[k]) : w * lw[k];
			f = ap_lift (lv[k]);
			r = (int) (MULU (r0, f) >> 4);
			g = (int) (MULU (g0, f) >> 4);
			b = (int) (MULU (b0, f) >> 4);
			if (shielded)
				r += (int) (MULU (100, f > 16 ? 16 : f) >> 4) + 120;
			if (r > 255) r = 255;
			if (g > 255) g = 255;
			if (b > 255) b = 255;
			key = ((r & 0xf0) << 4) | (g & 0xf0) | (b >> 4);
			if (hidx[key] < 0)
			{
				if (ns >= MAXS)
					continue;
				hidx[key] = ns;
				skey[ns] = key;
				sw[ns++] = 0;
			}
			sw[hidx[key]] += ww;
			tot += ww;
		}
	}
	for (p = 0; p < 16; p++)
	{
		out[p] = def[p];
		pr[p] = def[p].r >> 4;
		pg[p] = def[p].g >> 4;
		pb[p] = def[p].b >> 4;
	}
	if (ns == 0 || tot == 0)
	{
		free (wk);
		return 0;
	}
	{	/* weights in 1/1024 of the total, so the sums fit in a long */
		long sc = tot / 1024 + 1;
		for (i = 0; i < ns; i++)
#ifdef __ATARI__
			/* (stage 44) divu.w where it fits (sw / sc <= ~1024; it was
			 * a __divsi3 a sample) */
			sw[i] = (sc < 65536L && sw[i] / 65536L < sc)
					? (long) DIVU (sw[i], sc) + (sw[i] ? 1 : 0)
					: sw[i] / sc + (sw[i] ? 1 : 0);
#else
			sw[i] = sw[i] / sc + (sw[i] ? 1 : 0);
#endif
		tot = tot / sc + ns;
	}
	{	/* sample weights fit in a word from here on */
		for (i = 0; i < ns; i++)
			if (sw[i] > 30000)
				sw[i] = 30000;
	}
	{	/* each sample's nearest fixed pen (they do not move) */
		/* (stage 44) the weighted squares from tables, a row of 48 a pen
		 * (r, g, b): they were three __mulsi3 a pen and sample */
		static const unsigned char fixp[10] = { 0, 1, 2, 3, 4, 5, 6, 9, 12,
				14 };
		unsigned short *t = tt;
		int v, k;
		for (k = 0; k < 10; k++, t += 48)
			for (p = fixp[k], v = 0; v < 16; v++)
			{
				int dr = v - pr[p], dg = v - pg[p], db = v - pb[p];
				t[v] = (unsigned short) MULS (dr * 3, dr);
				t[16 + v] = (unsigned short) MULS (dg * 4, dg);
				t[32 + v] = (unsigned short) MULS (db * 2, db);
			}
		for (i = 0; i < ns; i++)
		{
			int r = skey[i] >> 8, g = ((skey[i] >> 4) & 15) + 16,
					b = (skey[i] & 15) + 32;
			unsigned short bd = 0xffff, d;
			int best = 0;
			t = tt;
			for (k = 0; k < 10; k++, t += 48)
				if ((d = t[r] + t[g] + t[b]) < bd)
				{
					bd = d;
					best = fixp[k];
				}
			sfd[i] = bd;
			sfp[i] = best;
		}
	}
	for (it = 0; it < 6; it++)
	{
		long sr[16], sg[16], sb[16], sn[16];
		int moved = 0, v, k;
		unsigned short *t = tt;
		for (k = 0; k < (int) AP_NFREE; k++, t += 48)
			for (p = ap_free_pens[k], v = 0; v < 16; v++)
			{
				int dr = v - pr[p], dg = v - pg[p], db = v - pb[p];
				t[v] = (unsigned short) MULS (dr * 3, dr);
				t[16 + v] = (unsigned short) MULS (dg * 4, dg);
				t[32 + v] = (unsigned short) MULS (db * 2, db);
			}
		memset (sr, 0, sizeof sr);
		memset (sg, 0, sizeof sg);
		memset (sb, 0, sizeof sb);
		memset (sn, 0, sizeof sn);
		for (i = 0; i < ns; i++)
		{
			int r = skey[i] >> 8, g = ((skey[i] >> 4) & 15) + 16,
					b = (skey[i] & 15) + 32;
			int best = sfp[i];
			unsigned short bd = sfd[i], d;
			unsigned w = (unsigned) sw[i];
			const unsigned short *a1 = tt + r, *a2 = tt + g, *a3 = tt + b;
			/* the free pens in order (7, 8, 10, 11, 13, 15): ties to the
			 * lower pen */
#define AP_FP(k, q) if ((d = a1[(k) * 48] + a2[(k) * 48] \
		+ a3[(k) * 48]) < bd || (d == bd && (q) < best)) \
	{ bd = d; best = (q); }
			AP_FP (0, 7) AP_FP (1, 8) AP_FP (2, 10) AP_FP (3, 11)
			AP_FP (4, 13) AP_FP (5, 15)
#undef AP_FP
			sdist[i] = bd;
			sr[best] += MULU (r, w);
			sg[best] += MULU (g - 16, w);
			sb[best] += MULU (b - 32, w);
			sn[best] += w;
		}
		{	/* a free pen no sample chose goes to the sample worst
			 * served (weight x distance), if any is far from its pen */
			for (i = 0; i < (int) AP_NFREE; i++)
			{
				int q = ap_free_pens[i], j, bj = -1;
				long be = 0;
				if (sn[q] || it >= 3)
					continue;
				for (j = 0; j < ns; j++)
				{
					unsigned short bd = sdist[j];
					long e;
					if (bd <= 24)	/* ~2 levels a gun: served */
						continue;
					e = MULU (bd, (unsigned) sw[j]);
					if (e > be)
					{
						be = e;
						bj = j;
					}
				}
				if (bj >= 0)
				{
					pr[q] = skey[bj] >> 8;
					pg[q] = (skey[bj] >> 4) & 15;
					pb[q] = skey[bj] & 15;
					sr[q] = MULU (pr[q], (unsigned) sw[bj]);
					sg[q] = MULU (pg[q], (unsigned) sw[bj]);
					sb[q] = MULU (pb[q], (unsigned) sw[bj]);
					sn[q] = sw[bj];
					sdist[bj] = 0;	/* served now */
					/* (the table rows of q are stale for the next free
					 * pen's search: a little worse, never wrong) */
					moved = 1;
				}
			}
		}
		for (i = 0; i < (int) AP_NFREE; i++)
		{
			int q = ap_free_pens[i], nr, ng, nb;
			/* the default colour's pull: 2% of all the weight */
			long a = tot / 50 + 1, nn = sn[q] + a;
			nr = (int) ((sr[q] + (long) (def[q].r >> 4) * a + nn / 2) / nn);
			ng = (int) ((sg[q] + (long) (def[q].g >> 4) * a + nn / 2) / nn);
			nb = (int) ((sb[q] + (long) (def[q].b >> 4) * a + nn / 2) / nn);
			if (nr != pr[q] || ng != pg[q] || nb != pb[q])
				moved = 1;
			pr[q] = nr;
			pg[q] = ng;
			pb[q] = nb;
		}
		if (!moved)
			break;
	}
	for (i = 0, p = 0; i < (int) AP_NFREE; i++)
	{
		int q = ap_free_pens[i];
		out[q].r = (BYTE) (pr[q] * 0x11);
		out[q].g = (BYTE) (pg[q] * 0x11);
		out[q].b = (BYTE) (pb[q] * 0x11);
		if (out[q].r != def[q].r || out[q].g != def[q].g
				|| out[q].b != def[q].b)
			p = 1;
	}
	free (wk);
	return p;
}
