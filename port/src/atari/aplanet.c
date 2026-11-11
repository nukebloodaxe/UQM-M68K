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
void
ap_setup (int locx, int locy, int tilt, int tw, int maph)
{
	long lx, ly, lz, ct, st;
	int x, y, k = 0;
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
	for (y = -AP_R; y <= AP_R; y++)
	{
		int row = y + AP_R, first = -1, n = 0;
		for (x = -AP_R; x <= AP_R; x++)
		{
			long rad_2 = (long) x * x + (long) y * y;
			long diff, dx, dy, nx, ny;
			unsigned long rad8 = 0;
			if (rad_2 >= (AP_R + 1) * (AP_R + 1))
				continue;
			if (rad_2 > AP_R * AP_R)
				rad8 = ap_isqrt ((unsigned long) rad_2 << 16);
			{	/* diffuse light (2.14) */
				long x8 = (long) x << 8, y8 = (long) y << 8, z8, len8, dot;
				z8 = (long) (ap_isqrt ((unsigned long) (AP_R * AP_R
						- x * x) << 16) * ap_isqrt ((unsigned long) (AP_R
						* AP_R - y * y) << 16)) / (AP_R << 8);
				len8 = ap_isqrt ((unsigned long) (x8 * x8 + y8 * y8
						+ z8 * z8));
				dot = x8 * lx + y8 * ly + z8 * lz;	/* x.22 */
				diff = len8 ? dot / len8 : 0;
				if (diff < 0)
					diff = 0;
				if (diff < 1638)	/* ambient 0.1 */
					diff = 1638;
				if (rad8)
				{	/* the rim, antialiased */
					long f = 256 - ((long) rad8 - (AP_R << 8));
					if (f < 0)
						f = 0;
					diff = diff * f >> 8;
				}
			}
			if (diff <= 0)
				continue;	/* transparent */
			/* the texel: tilt, then the sphere -> map projection */
			dx = (long) x * ct - (long) y * st;	/* 2.14 px */
			dy = (long) x * st + (long) y * ct;
			if (rad_2 >= AP_R * AP_R)
			{	/* (antialiasing goes beyond the radius) */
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
			/* ya = acos (-dy / R) near 0 or pi: the centre line */
			if (dy * 100000L <= -99875L * AP_R * 16
					|| dy * 100000L >= 99914L * AP_R * 16)
				nx = AP_SPAN * 32;
			else
			{	/* / sin (ya) */
				long s = (long) ap_isqrt ((unsigned long) ((long) AP_R * 16
						* AP_R * 16 - dy * dy));
				nx = AP_SPAN * 32 + (nx - AP_SPAN * 32) * (AP_R * 16) / s;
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
			ap_off[k] = (unsigned short) (ny * tw + nx);
			ap_lq[k] = (unsigned char) ((diff * 16 + 8192) >> 14);
			ap_th[k] = ap_bayer[row & 3][(x + AP_R) & 3];
			k++;
			n++;
		}
		ap_x0[row] = first < 0 ? 0 : first;
		ap_nx[row] = n;
	}
	ap_count = k;
}

/* tex[] entry of a texel: palette index i, elevation light variance lvf
 * (plangen.c's light map, -128..127) */
unsigned short
ap_texel (int i, int lvf)
{
	return (unsigned short) (i * AP_Q + AP_QBIAS + (lvf >> 3));
}

/* shade[] for palette pal[0..n-1] (entries not in used[] when used is
 * given are skipped); pens through pen_of with the hardware palette hw */
void
ap_shade (unsigned short *shade, const Color *pal, int n,
		const unsigned char *used, int shielded,
		int (*pen_of) (int r, int g, int b), const Color *hw)
{
	int i, q;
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
			int r, g, b, ur, ug, ub, p1, p2, ratio = 0;
			if (f < 0)
				f = 0;
			r = r0 * f >> 4;
			g = g0 * f >> 4;
			b = b0 * f >> 4;
			if (shielded)	/* reflect + glow (at the light) */
				r += (100 * (f > 16 ? 16 : f) >> 4) + 120;
			if (r > 255) r = 255;
			if (g > 255) g = 255;
			if (b > 255) b = 255;
			p1 = pen_of (r, g, b);
			ur = 2 * r - hw[p1].r;
			ug = 2 * g - hw[p1].g;
			ub = 2 * b - hw[p1].b;
			ur = ur < 0 ? 0 : ur > 255 ? 255 : ur;
			ug = ug < 0 ? 0 : ug > 255 ? 255 : ug;
			ub = ub < 0 ? 0 : ub > 255 ? 255 : ub;
			p2 = pen_of (ur, ug, ub);
			if (p2 != p1)
			{	/* where the target lies between the two (3/4/2) */
				long ar = hw[p2].r - hw[p1].r, ag = hw[p2].g - hw[p1].g,
						ab = hw[p2].b - hw[p1].b;
				long num = 3 * (r - hw[p1].r) * ar + 4 * (g - hw[p1].g) * ag
						+ 2 * (b - hw[p1].b) * ab;
				long den = 3 * ar * ar + 4 * ag * ag + 2 * ab * ab;
				if (num > 0 && den > 0)
				{
					ratio = (int) ((num * 16 + den / 2) / den);
					if (ratio > 16)
						ratio = 16;
				}
			}
			e[q] = (unsigned short) (p1 | (p2 << 4) | (ratio << 8));
		}
	}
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
