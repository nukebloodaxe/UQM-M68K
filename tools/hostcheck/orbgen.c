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
/* orbgen.c (stage 49): UQM.PAK's _orbt/all - each world's orbit palette
 * and shade searches, made by aplanet.c's own code (AP_HOST) from the
 * oracle's orbdump records (the colours the STE's orbit map has and how
 * much of the map each covers: plangen.c ste_sphere_texture's cpal / cnt).
 * Run by tools/mkorbit.py:
 *   cc -O2 -DAP_HOST "-DBYTE=unsigned char" -I../../port/src orbgen.c ../../port/src/atari/aplanet.c -lm
 *   ./a.out ORB.RAW OUT
 * OUT: "ORBT", u16 version 3, u16 records; the default palette (48 bytes:
 * r, g, b); 256 buckets by the top byte of seed * 2654435761 (u16 first, u16
 * count); the directory sorted by bucket, seed, type (seed 4, type 1,
 * pad 1, offset 4);
 * the records: u16 nc, flags (1 shielded, 2 the palette moved), pad,
 * nc x (r, g, b), nc x u16 count, [6 x (r, g, b): pens 7 8 10 11 13 15
 * if flags & 2], u16 nm, nm x (u16 key, u16 memo value + 1), nc x
 * (k, p1, p2): the map's dither pairs (ap_pair_n in that palette). All
 * big-endian. The STE takes a record only where its inputs (nc, the
 * colours, the counts, shielded, the default palette) are its own. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { unsigned char r, g, b, a; } Color;
#include "atari/aplanet.h"
#include "atari/alut_def.h"

int ap_orbit_palette (const Color *pal, const long *cnt, int n, int shielded,
		const Color *def, Color *out);
void ap_shade (unsigned short *shade, const Color *pal, int n,
		const unsigned char *used, int shielded,
		int (*pen_of) (int r, int g, int b), const Color *hw);
extern unsigned short ap_shade_memo[4096];
void ap_pair_n (const Color *col, int n, int (*pen_of) (int r, int g, int b),
		const Color *hw, unsigned char *k, unsigned char *p1,
		unsigned char *p2);

static const Color *cur_hw;
/* agfx.c's LUT (def_lut / build_lut_free / build_lut): the nearest pen,
 * 3 dr^2 + 4 dg^2 + 2 db^2 in 4-bit levels, first best on ties */
static int
host_pen_of (int r, int g, int b)
{
	int R = r >> 4, G = g >> 4, B = b >> 4, i, best = 0;
	long bd = -1;
	for (i = 0; i < 16; i++)
	{
		int dr = R - (cur_hw[i].r >> 4), dg = G - (cur_hw[i].g >> 4),
				db = B - (cur_hw[i].b >> 4);
		long d = 3L * dr * dr + 4L * dg * dg + 2L * db * db;
		if (bd < 0 || d < bd)
		{
			bd = d;
			best = i;
		}
	}
	return best;
}

typedef struct
{
	unsigned long seed;
	int type;
	unsigned char *rec;
	long len;
} Rec;

/* the bucket: the top byte of seed * 2654435761 (32 bits; the seed's top
 * byte alone left 848 worlds in one) */
static int
bucket (unsigned long s)
{
	return (int) (((s * 2654435761UL) & 0xffffffffUL) >> 24);
}

static int
cmp (const void *a, const void *b)
{
	const Rec *x = a, *y = b;
	if (bucket (x->seed) != bucket (y->seed))
		return bucket (x->seed) - bucket (y->seed);
	if (x->seed != y->seed)
		return x->seed < y->seed ? -1 : 1;
	if (x->type != y->type)
		return x->type - y->type;
	if (x->len != y->len)
		return x->len < y->len ? -1 : 1;
	return memcmp (x->rec, y->rec, x->len);
}

static void
be16 (unsigned char *p, unsigned v)
{
	p[0] = v >> 8;
	p[1] = v;
}

int
main (int argc, char **argv)
{
	FILE *f = fopen (argv[1], "rb"), *o;
	static unsigned char raw[4 << 20];
	long n, at = 0, i, k;
	int nr = 0, nu = 0, changed = 0;
	long mtot = 0;
	static Rec recs[8192];
	Color def[16];
	unsigned short shade[256 * AP_Q];
	if (!f)
		return 1;
	n = (long) fread (raw, 1, sizeof raw, f);
	fclose (f);
	for (i = 0; i < 16; i++)
	{
		def[i].r = def_lut_pal[i * 3];
		def[i].g = def_lut_pal[i * 3 + 1];
		def[i].b = def_lut_pal[i * 3 + 2];
		def[i].a = 0xff;
	}
	while (at + 10 <= n)
	{
		const unsigned char *h = raw + at;
		int nc = (h[8] << 8) | h[9], shielded = h[5], moved, nm = 0;
		Color cpal[256], op[16];
		long cnt[256];
		unsigned char *r, *p;
		if (at + 10 + 5L * nc > n)
			break;
		for (i = 0; i < nc; i++)
		{
			cpal[i].r = h[10 + i * 3];
			cpal[i].g = h[11 + i * 3];
			cpal[i].b = h[12 + i * 3];
			cpal[i].a = 0xff;
			cnt[i] = (h[10 + nc * 3 + i * 2] << 8) | h[11 + nc * 3 + i * 2];
		}
		moved = ap_orbit_palette (cpal, cnt, nc, shielded, def, op);
		cur_hw = moved ? op : def;
		ap_shade (shade, cpal, nc, NULL, shielded, host_pen_of, cur_hw);
		for (k = 0; k < 4096; k++)
			nm += ap_shade_memo[k] != 0;
		r = malloc (4 + 5 * nc + 18 + 2 + 4 * nm + 3 * nc);
		p = r;
		be16 (p, nc);
		p[2] = (shielded ? 1 : 0) | (moved ? 2 : 0);
		p[3] = 0;
		memcpy (p + 4, h + 10, 5 * nc);
		p += 4 + 5 * nc;
		if (moved)
		{
			static const int fp[6] = { 7, 8, 10, 11, 13, 15 };
			for (k = 0; k < 6; k++)
			{
				*p++ = op[fp[k]].r;
				*p++ = op[fp[k]].g;
				*p++ = op[fp[k]].b;
			}
			for (k = 0; k < 16; k++)
				if ((op[k].r != def[k].r || op[k].g != def[k].g
						|| op[k].b != def[k].b) && k != 7 && k != 8
						&& k != 10 && k != 11 && k != 13 && k != 15)
					fprintf (stderr, "fixed pen %ld moved\n", k);
			changed++;
		}
		be16 (p, nm);
		p += 2;
		for (k = 0; k < 4096; k++)
			if (ap_shade_memo[k])
			{
				be16 (p, k);
				be16 (p + 2, ap_shade_memo[k]);
				p += 4;
			}
		{	/* the map's dither pairs (agfx.c planar_of: ap_pair_n of its
			 * colours in the orbit's palette) */
			unsigned char pk[256], p1[256], p2[256];
			ap_pair_n (cpal, nc, host_pen_of, cur_hw, pk, p1, p2);
			for (k = 0; k < nc; k++)
			{
				*p++ = pk[k];
				*p++ = p1[k];
				*p++ = p2[k];
			}
		}
		mtot += nm;
		recs[nr].seed = ((unsigned long) h[0] << 24) | (h[1] << 16)
				| (h[2] << 8) | h[3];
		recs[nr].type = h[4];
		recs[nr].rec = r;
		recs[nr].len = p - r;
		nr++;
		at += 10 + 5L * nc;
	}
	qsort (recs, nr, sizeof *recs, cmp);
	for (i = 0; i < nr; i++)	/* the same record twice: once */
		if (!nu || cmp (&recs[nu - 1], &recs[i]))
			recs[nu++] = recs[i];
	o = fopen (argv[2], "wb");
	{
		unsigned char hd[8 + 48 + 1024];
		long off = sizeof hd + 10L * nu;
		memset (hd, 0, sizeof hd);
		memcpy (hd, "ORBT", 4);
		be16 (hd + 4, 3);
		be16 (hd + 6, nu);
		memcpy (hd + 8, def_lut_pal, 48);
		for (i = 0; i < nu; i++)
		{
			int b = bucket (recs[i].seed);
			unsigned char *e = hd + 56 + b * 4;
			if (!((e[2] << 8) | e[3]))
				be16 (e, i);
			be16 (e + 2, ((e[2] << 8) | e[3]) + 1);
		}
		fwrite (hd, 1, sizeof hd, o);
		for (i = 0; i < nu; i++)
		{
			unsigned char d[10];
			d[0] = recs[i].seed >> 24; d[1] = recs[i].seed >> 16;
			d[2] = recs[i].seed >> 8; d[3] = recs[i].seed;
			d[4] = recs[i].type;
			d[5] = 0;
			d[6] = off >> 24; d[7] = off >> 16; d[8] = off >> 8; d[9] = off;
			fwrite (d, 1, 10, o);
			off += recs[i].len + (recs[i].len & 1);
		}
		for (i = 0; i < nu; i++)
		{
			fwrite (recs[i].rec, 1, recs[i].len, o);
			if (recs[i].len & 1)
				fputc (0, o);
		}
		fclose (o);
		fprintf (stderr, "orbgen: %d records (%d distinct), %d with moved "
				"pens, %ld searches (%.1f a record), %ld bytes\n", nr, nu,
				changed, mtot, nr ? (double) mtot / nr : 0.0, off);
	}
	return 0;
}
