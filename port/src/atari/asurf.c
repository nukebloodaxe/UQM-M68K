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
	if (Fread (fh, 12, hdr) != 12 || memcmp (hdr, "SRF2", 4))
	{
		log_add (log_Warning, "surface pack: %s is not a SRF2 pack (tools/mksurf.py)", name);
		Fclose (fh);
		return 0;
	}
	surf_w = (hdr[4] << 8) | hdr[5];
	surf_h = (hdr[6] << 8) | hdr[7];
	surf_count = be32 (hdr + 8);
	surf_fh = fh;
	log_add (log_Info, "surface pack: %s, %lu worlds, %ux%u", name,
			surf_count, surf_w, surf_h);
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

static const unsigned char *
build_tab (const unsigned char *p)
{
	unsigned n = (p[0] << 8) | p[1], i, prev = 0;
	unsigned code = 0;
	p += 2;
	if (n == 1)
	{	/* one symbol, length 1: every index decodes it */
		memset (dlen, 1, sizeof dlen);
		memset (dsym, p[0], sizeof dsym);
		return p + 2;
	}
	for (i = 0; i < n; ++i, p += 2)
	{
		unsigned s = p[0], l = p[1], base, cnt;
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
	*crater = b[10] & 1;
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
