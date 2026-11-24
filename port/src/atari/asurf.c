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
/* asurf.c - (stage 27) the optional planet surface pack, SURF.PAK
 *
 * Made on the host by tools/mksurf.py from the oracle's `surfdump` (every
 * star system's worlds through the game's own generation). A world whose
 * key (rand_seed, planet type) is in the pack skips DeltaTopography, the
 * craters and the light map at orbit entry (~7.5 s on 8 MHz): its terrain
 * before the dither is decoded, the dither (crater worlds) and ValidateMap
 * run as in the game from the stored SysGenRNG state, and the light map is
 * the spread-scaled terrain minus a stored residual. Bit-exact by
 * construction; SURFCHK.TST computes the world as before too and compares
 * ("surface pack check: same"). NOSURF.TST = no pack.
 *
 * Where: SURF.PAK next to UQM.PRG, or the file named in SURF.LOC (one line,
 * e.g. D:\UQMSURF\SURF.PAK). Format: see tools/mksurf.py.
 */
#include <string.h>
#include <mint/osbind.h>
#include "libs/memlib.h"
#include "libs/log.h"
#include "atari/atari.h"
#include "atari/asurf.h"

extern int atari_flag_present (const char *);

#define MAXLEN 11

static long surf_fh = -1;
static int surf_tried;
static unsigned short surf_w, surf_h;
static unsigned long surf_count;
static long surf_hits, surf_miss;
static int surf_cdec;	/* SURFC.TST: the C decoder (else asurf.s) */
static int surf_fmt;	/* 2: SRF2 (MED residuals), 3: SRF3 (stage 29) */

static unsigned long
be32 (const unsigned char *p)
{
	return ((unsigned long) p[0] << 24) | ((unsigned long) p[1] << 16)
			| ((unsigned long) p[2] << 8) | p[3];
}

static int
surf_open (void)
{
	unsigned char hdr[12];
	char name[128];
	long fh;
	if (surf_tried)
		return surf_fh >= 0;
	surf_tried = 1;
	if (atari_flag_present ("NOSURF.TST"))
		return 0;
	surf_cdec = atari_flag_present ("SURFC.TST");
	strcpy (name, "SURF.PAK");
	fh = Fopen ("SURF.LOC", 0);
	if (fh >= 0)
	{
		long n = Fread (fh, sizeof name - 1, name);
		Fclose (fh);
		if (n > 0)
		{
			name[n] = 0;
			while (n > 0 && (name[n - 1] == '\r' || name[n - 1] == '\n'
					|| name[n - 1] == ' '))
				name[--n] = 0;
		}
		else
			strcpy (name, "SURF.PAK");
	}
	fh = Fopen (name, 0);
	if (fh < 0)
	{
		log_add (log_Info, "surface pack: none (%s)", name);
		return 0;
	}
	if (Fread (fh, 12, hdr) != 12 || (memcmp (hdr, "SRF2", 4)
			&& memcmp (hdr, "SRF3", 4)))
	{
		log_add (log_Warning, "surface pack: %s is not a SRF2/SRF3 pack (tools/mksurf.py)", name);
		Fclose (fh);
		return 0;
	}
	surf_w = (hdr[4] << 8) | hdr[5];
	surf_h = (hdr[6] << 8) | hdr[7];
	surf_count = be32 (hdr + 8);
	surf_fmt = hdr[3] - '0';
	surf_fh = fh;
	log_add (log_Info, "surface pack: %s (SRF%d), %lu worlds, %ux%u", name,
			surf_fmt, surf_count, surf_w, surf_h);
	return 1;
}

/* the world's blob (malloc'd, *len) or NULL */
static unsigned char *
surf_find (unsigned long seed, int type, long *len)
{
	unsigned char b[8], e[12 * 24];
	unsigned long first, last, i;
	unsigned bucket = (unsigned) ((seed ^ (seed >> 8) ^ (seed >> 16)
			^ (seed >> 24)) & 255);
	if (Fseek (12 + bucket * 4L, surf_fh, 0) != 12 + bucket * 4L
			|| Fread (surf_fh, 8, b) != 8)
		return NULL;
	first = be32 (b);
	last = be32 (b + 4);
	while (first < last)
	{
		unsigned long n = last - first;
		if (n > 24)
			n = 24;
		if (Fseek (12 + 257 * 4L + first * 12, surf_fh, 0)
				!= (long) (12 + 257 * 4L + first * 12)
				|| Fread (surf_fh, n * 12, e) != (long) (n * 12))
			return NULL;
		for (i = 0; i < n; ++i)
		{
			const unsigned char *p = e + i * 12;
			if (be32 (p) == seed && p[4] == type)
			{
				unsigned long off = be32 (p + 8);
				unsigned char *blob;
				*len = (p[6] << 8) | p[7];
				blob = HMalloc (*len + 4);	/* + 4: the bit reader's read-ahead */
				if (!blob)
					return NULL;
				if (Fseek (off, surf_fh, 0) != (long) off
						|| Fread (surf_fh, *len, blob) != *len)
				{
					HFree (blob);
					return NULL;
				}
				memset (blob + *len, 0, 4);
				return blob;
			}
		}
		first += n;
	}
	return NULL;
}

/* decode one stream (MED residuals, canonical Huffman) into out (w x h,
 * stride w) - or, with rows != NULL, into a 2-row ring and call put for
 * each finished row. Returns the byte after the stream or NULL. */
static unsigned char dlen[1 << MAXLEN], dsym[1 << MAXLEN]; /* (stage 28) */
static signed char *lt_topo;
static signed char lt_tab[256];
static int lt_w;
void asurf_dec (const unsigned short *bits, const unsigned char *dlen,
		signed char *out, const signed char *up0, long w, long h,
		signed char *topo, const signed char *ltab, const unsigned char *dsym);

/* (the codes in canonical order: build_tab keeps them) */
static unsigned char c_len[256], c_sym[256];
static int c_n;

static const unsigned char *
build_tab (const unsigned char *p)
{
	unsigned n = (p[0] << 8) | p[1], i, prev = 0;
	unsigned code = 0;
	p += 2;
	c_n = (int) n;
	if (n == 1)
	{	/* one symbol, length 1: every index decodes it */
		c_sym[0] = p[0];
		c_len[0] = 1;
		memset (dlen, 1, sizeof dlen);
		memset (dsym, p[0], sizeof dsym);
		return p + 2;
	}
	for (i = 0; i < n; ++i, p += 2)
	{
		unsigned s = p[0], l = p[1], base, cnt;
		c_sym[i] = (unsigned char) s;
		c_len[i] = (unsigned char) l;
		code <<= (l - prev);
		prev = l;
		base = code << (MAXLEN - l);
		cnt = 1u << (MAXLEN - l);
		memset (dlen + base, (int) l, cnt);
		memset (dsym + base, (int) s, cnt);
		code++;
	}
	return p;
}

/* (stage 29) SRF3: the multi-symbol table - per 11-bit index 8 bytes: the
 * bits used, the symbols decoded (up to 4 whose codes fit in the 11 bits),
 * the running sums after 1..4 of them (repeated past the last). asurf.s */
long asurf_t3 (const unsigned short *bits, const unsigned char *tab8,
		signed char *out, long n, long *state);
long asurf_m3 (const unsigned short *bits, const unsigned char *tab8,
		signed char *topo, long n, long *state, const signed char *lt2);
static signed char lt2[256];


/* fill t8[i] for the 2^(11 - bits) indices from i: d symbols decoded so
 * far (sums in sum[0..d-1]) in `bits` bits. Canonical codes: the codes
 * that fit (length <= 11 - bits) come first, in index order; the rest of
 * the range decodes no further symbol. */
static void
fill3 (unsigned char *t8, unsigned i, unsigned bits, unsigned d,
		const unsigned char *sum)
{
	unsigned end = i + (1u << (MAXLEN - bits)), k;
	unsigned long ea[2];
	unsigned char *e = (unsigned char *) ea, s2[4];
	if (d < 4)
	{
		int c;
		for (k = 0; k < d; k++)
			s2[k] = sum[k];
		for (c = 0; c < c_n && c_len[c] <= MAXLEN - bits; c++)
		{
			unsigned char base = d ? sum[d - 1] : 0;
			s2[d] = (unsigned char) (base + c_sym[c]);
			fill3 (t8, i, bits + c_len[c], d + 1, s2);
			i += 1u << (MAXLEN - bits - c_len[c]);
		}
	}
	if (i >= end)
		return;
	e[0] = (unsigned char) bits;
	e[1] = (unsigned char) d;
	for (k = 0; k < 4; k++)
		e[2 + k] = sum[k < d ? k : d - 1];
	e[6] = e[7] = 0;
	{	/* (8-byte entries: two longs) */
		unsigned long *q = (unsigned long *) (t8 + ((long) i << 3));
		unsigned long a = ea[0], b = ea[1];
		for (k = end - i; k; k--)
		{
			*q++ = a;
			*q++ = b;
		}
	}
}

void asurf_tab3 (unsigned char *t8, const unsigned char *clen,
		const unsigned char *csym, long ncodes);	/* asurf.s */
static int tab3chk = -1;	/* TAB3CHK.TST: fill3 too, compare */

static void
build_tab3 (unsigned char *t)
{
	if (c_n == 1)
	{	/* one symbol, length 1 (build_tab): 4 a lookup, 4 bits */
		unsigned char s = c_sym[0];
		unsigned i;
		for (i = 0; i < (1u << MAXLEN); i++, t += 8)
		{
			t[0] = 4;
			t[1] = 4;
			t[2] = s;
			t[3] = (unsigned char) (s + s);
			t[4] = (unsigned char) (s * 3);
			t[5] = (unsigned char) (s * 4);
			t[6] = t[7] = 0;
		}
		return;
	}
	asurf_tab3 (t, c_len, c_sym, c_n);
	if (tab3chk < 0)
		tab3chk = atari_flag_present ("TAB3CHK.TST");
	if (tab3chk)
	{
		static unsigned char z[4];
		unsigned char *u = HMalloc (8L << MAXLEN);
		if (u)
		{
			long k, bad = 0;
			memset (u, 0, 8L << MAXLEN);
			fill3 (u, 0, 0, 0, z);
			for (k = 0; k < (8L << MAXLEN); k++)
				bad += u[k] != t[k];
			log_add (log_Info, "srf3 table check: %ld bytes differ", bad);
			HFree (u);
		}
	}
}

/* one symbol through the single tables (the tail after asurf_t3/_m3, and
 * SURFC.TST's whole stream); st = bit buffer (left-aligned), bits in it,
 * stream pointer, running value */
static int
sym3 (long *st)
{
	unsigned long acc = (unsigned long) st[0];
	int nb = (int) st[1], ix;
	if (nb < MAXLEN)
	{
		const unsigned char *b = (const unsigned char *) st[2];
		acc |= (unsigned long) ((b[0] << 8) | b[1]) << (16 - nb);
		st[2] += 2;
		nb += 16;
	}
	ix = (int) (acc >> (32 - MAXLEN));
	acc <<= dlen[ix];
	nb -= dlen[ix];
	st[0] = (long) acc;
	st[1] = nb;
	st[3] = (signed char) (st[3] + dsym[ix]);
	return (int) st[3];
}

static void
dec_stream3 (const unsigned char *bits, signed char *out, long n, int light)
{
	long st[4], i = 0;
	unsigned char *t8 = NULL;
	st[0] = st[1] = st[3] = 0;
	st[2] = (long) bits;
	if (light)
		for (i = 0; i < 256; ++i)
			lt2[i] = lt_tab[i ^ 0x80];
	i = 0;
#ifdef __ATARI__
	if (!surf_cdec)
		t8 = HMalloc (8L << MAXLEN);	/* 16 KB, for this stream */
	if (t8)
	{
		build_tab3 (t8);
		i = light ? asurf_m3 ((const unsigned short *) bits, t8, out, n, st,
				lt2) : asurf_t3 ((const unsigned short *) bits, t8, out, n, st);
		HFree (t8);
	}
#endif
	for (; i < n; ++i)
	{
		int v = sym3 (st);
		if (light)
			out[i] = (signed char) (lt2[(unsigned char) out[i]] - v);
		else
			out[i] = (signed char) v;
	}
}

static int
med (int a, int b, int c)
{
	int mx = a > b ? a : b, mn = a > b ? b : a;
	if (c >= mx)
		return mn;
	if (c <= mn)
		return mx;
	return a + b - c;
}

/* rows: out = the whole map (stride w); every value written as SBYTE */
static const unsigned char *
dec_stream (const unsigned char *p, signed char *out, int w, int h,
		int ring)
{
	const unsigned char *bits;
	unsigned long acc = 0;
	int nb = 0, x, y;
	unsigned nbytes;
	p = build_tab (p);
	nbytes = (p[0] << 8) | p[1];
	bits = p + 2;
	p = bits + nbytes;
	if (surf_fmt == 3)
	{	/* (stage 29) ring: the light map step on lt_topo */
		dec_stream3 (bits, ring ? lt_topo : out, (long) w * h, ring);
		return p;
	}
#ifdef __ATARI__
	if (!surf_cdec)
	{	/* asurf.s */
		static signed char zrow[512];
		if (ring)
			memset (out + w, 0, w);
		asurf_dec ((const unsigned short *) bits, dlen, out,
				ring ? out + w : zrow, w, h, ring ? lt_topo : NULL, lt_tab,
				dsym);
		return p;
	}
#endif
	for (y = 0; y < h; ++y)
	{
		signed char *row = ring ? out + (y & 1) * w : out + (long) y * w;
		const signed char *up = ring ? out + ((y + 1) & 1) * w : row - w;
		for (x = 0; x < w; ++x)
		{
			unsigned ix;
			int pr;
			if (nb < MAXLEN)
			{
				acc = (acc << 16) | ((unsigned) bits[0] << 8) | bits[1];
				bits += 2;
				nb += 16;
			}
			ix = (unsigned) (acc >> (nb - MAXLEN)) & ((1 << MAXLEN) - 1);
			nb -= dlen[ix];
			if (y == 0)
				pr = x ? row[x - 1] : 0;
			else if (x == 0)
				pr = up[0];
			else
				pr = med (row[x - 1], up[x], up[x - 1]);
			row[x] = (signed char) (pr + dsym[ix]);
		}
		if (ring)
			atari_surf_row_hook (row, y);
	}
	return p;
}

/* the light map step: topo (final terrain) -> light map in place */
void
atari_surf_row_hook (signed char *mrow, int y)
{
	signed char *t = lt_topo + (long) y * lt_w;
	int x;
	for (x = 0; x < lt_w; ++x)
		t[x] = (signed char) (lt_tab[(unsigned char) t[x] ^ 0x80] - mrow[x]);
}

static unsigned char *cur_blob;
static long cur_len;
static int cur_crater;

int
atari_surf_load (unsigned long seed, int type, signed char *terr, int w,
		int h, unsigned long *rng0, unsigned long *rng1, int *crater)
{
	unsigned char *b;
	long len;
	if (cur_blob)
	{
		HFree (cur_blob);
		cur_blob = NULL;
	}
	if (!surf_open () || w != surf_w || h != surf_h)
		return 0;
	b = surf_find (seed, type, &len);
	if (!b)
	{
		surf_miss++;
		log_add (log_Info, "surface pack: world %08lx type %d not in the pack",
				seed, type);
		return 0;
	}
	*rng0 = be32 (b);
	*rng1 = be32 (b + 4);
	*crater = b[10] & 7;	/* (stage 29: bit 1 = a gas giant: stream T only;
				 * stage 36: bit 2 = the final terrain - no dither,
				 * no ValidateMap: mksurf.py FINAL=1) */
	cur_crater = *crater;
	cur_blob = b;
	cur_len = len;
	dec_stream (b + 12, terr, w, h, 0);
	surf_hits++;
	return 1;
}

/* after atari_surf_load: the light map from the final terrain, in place */
int
atari_surf_light (signed char *topo, int w, int h)
{
	static signed char ring[2 * 512];
	const unsigned char *p;
	int mn = (signed char) cur_blob[8], mx = (signed char) cur_blob[9];
	int med_ = (mn + mx) / 2, spread = mx - med_, sfact, v;
	if (!cur_blob || w > 512)
		return 0;
	if (spread == 0)
	{
		if (mx != 0)
			memset (topo, 0, (long) w * h);
	}
	else
	{
		sfact = spread < 10 ? 30 : spread < 30 ? 60 : 100;
		for (v = -128; v < 128; ++v)
		{	/* (stage 28: divs.w - |(v - med_) * sfact| < 32768) */
			long q = (long) ((v - med_) * sfact);
			__asm__ ("divs.w %1,%0" : "+d" (q) : "d" ((short) spread));
			lt_tab[v + 128] = (signed char) (short) q;
		}
		/* skip stream T */
		p = cur_blob + 12;
		{
			unsigned n = (p[0] << 8) | p[1];
			p += 2 + n * 2;
			p += 2 + ((p[0] << 8) | p[1]);
		}
		lt_topo = topo;
		lt_w = w;
		dec_stream (p, ring, w, h, 1);
	}
	HFree (cur_blob);
	cur_blob = NULL;
	return 1;
}

void
atari_surf_drop (void)
{
	if (cur_blob)
		HFree (cur_blob);
	cur_blob = NULL;
}

void
atari_surf_stats (long *hits, long *miss)
{
	*hits = surf_hits;
	*miss = surf_miss;
}
