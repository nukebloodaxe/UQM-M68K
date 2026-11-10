/* asnd_dma.c - STE DMA-sound kernel.
 *
 * One 8-bit mono DMA stream at 12517 (or 6258) Hz, looping over a small
 * ring. The VBL keeps the ring filled LEAD bytes ahead of the DMA's play
 * position (asnd_vbl, called from hw.s):
 *   music  = pre-rendered PCM streamed from MUSIC.PAK (tools/mkmusic.py):
 *            main code reads it in chunks into a second ring (asnd_poll),
 *            the VBL copies from there - no MOD replay on the 68000;
 *   effects = up to MAXMIX samples at the DMA rate (converted by
 *            tools/mkpack.py). Music is signed with |m| <= 58, an effect
 *            is stored as s + 34 with |s| <= 34: music and two effects
 *            are mixed four samples at a time by long adds that cannot
 *            carry between bytes (asnd.s); a third effect is added byte
 *            by byte with saturation.
 * No Timer A, no GEMDOS call in an interrupt. Without MUSIC.PAK the game
 * has effects only and a tune that does not loop "plays" for 3 seconds.
 */
#include <stdlib.h>
#include <string.h>
#include <mint/osbind.h>
#include "libs/log.h"
#include "atari/asound.h"

extern unsigned long asnd_dmapos (void);
extern void asnd_copy (signed char *d, const signed char *s, long n);
extern void asnd_copyvol (signed char *d, const signed char *s, long n,
		const signed char *tab);
extern void asnd_zero (signed char *d, long n);
extern void asnd_mix1 (signed char *d, const signed char *mus,
		const signed char *fx, long n);
extern void asnd_mix2 (signed char *d, const signed char *mus,
		const signed char *fx1, const signed char *fx2, long n);
extern void asnd_mixz1 (signed char *d, const signed char *fx, long n);
extern void asnd_mixz2 (signed char *d, const signed char *fx1,
		const signed char *fx2, long n);
extern void asnd_addsat (signed char *d, const signed char *s, long n);
extern void asnd_dma_on (void *start, void *end, int mode);
extern void asnd_dma_off (void);
extern int atari_test_flag (const char *name);

#define TICKS_200 (*(volatile unsigned long *) 0x4baL)

#define RING 2048		/* DMA ring, bytes (power of 2) */
#define SRING 32768L		/* music read-ahead ring (power of 2) */
#define CHUNK 4096L		/* one disk read */
#define NVOICE 5
#define MAXMIX 3		/* effects mixed at once */

static signed char dring[RING] __attribute__ ((aligned (4)));
volatile unsigned char asnd_on;	/* hw.s: call asnd_vbl */
static unsigned short lead;	/* bytes kept ahead of the play position */
static unsigned short wpos;	/* next byte to fill (VBL only) */
static unsigned long snd_rate;
static unsigned char nosfx, snd_off;	/* NOSFX.TST, NOSOUND.TST */

/* effects: main code sets ptr/len, then len last; the VBL counts down */
static struct voice
{
	const signed char * volatile ptr;
	volatile long len;	/* bytes left, a multiple of 4; 0 = free */
	unsigned long start;	/* (order of starting: the oldest is dropped) */
} voice[NVOICE];
static unsigned long voice_seq;
static volatile unsigned char asnd_nvoice;	/* 0: no voice has a length */

/* music stream */
static signed char *sring;
static volatile unsigned short st_r;	/* VBL */
static volatile unsigned short st_w;	/* main */
static volatile unsigned char st_on, st_eof, st_pause, st_usevol;
static signed char st_vol[256];
static long mus_fh = -1;
static struct tune { unsigned long hash, off, total, loop, once; } *tunes;
static long ntunes;
static long st_pos, st_end, st_loop, st_fpos = -1;
static unsigned long st_base;
static int st_looping;
static int mplay, mloop;
static unsigned long mend;

/* statistics / tests */
volatile unsigned long asnd_resyncs, asnd_starved, asnd_filled;
static signed char *cap;
static long cap_n, cap_max;
static volatile unsigned char cap_go;	/* armed by the first tune */

static void
fill (signed char *d, long n)
{
	const signed char *ms = NULL;	/* music to mix from; NULL: silence */
	struct voice *va = NULL, *vb = NULL, *vc = NULL, *v;
	long off;
	if (st_on && !st_pause)
	{
		long r = st_r;
		long avail = ((unsigned short) (st_w - r) & (SRING - 1)) & ~3L;
		if (avail >= n && !st_usevol && SRING - r >= n)
		{	/* the usual case: straight from the read-ahead ring */
			ms = sring + r;
			st_r = (r + n) & (SRING - 1);
		}
		else
		{	/* ring wrap, volume table or the tune's end: into d first */
			long m = n < avail ? n : avail, left = m;
			signed char *dd = d;
			while (left)
			{
				long run = SRING - r;
				if (run > left)
					run = left;
				if (st_usevol)
					asnd_copyvol (dd, sring + r, run, st_vol);
				else
					asnd_copy (dd, sring + r, run);
				r = (r + run) & (SRING - 1);
				left -= run;
				dd += run;
			}
			st_r = r;
			if (m < n)
			{
				asnd_zero (d + m, n - m);
				if (st_eof)
					st_on = 0;	/* the tune is over */
				else
					asnd_starved++;
			}
			ms = d;
		}
	}
	if (asnd_nvoice)
		for (v = voice; v < voice + NVOICE; v++)
			if (v->len)
			{
				if (!va)
					va = v;
				else if (!vb)
					vb = v;
				else
				{
					vc = v;
					break;
				}
			}
	for (off = 0; off < n; )
	{
		long seg = n - off;
		signed char *dd = d + off;
		const signed char *src = ms ? ms + off : NULL;
		if (va && !va->len)
			va = NULL;
		if (vb && !vb->len)
			vb = NULL;
		if (!va)
			va = vb, vb = NULL;
		if (va && va->len < seg)
			seg = va->len;
		if (vb && vb->len < seg)
			seg = vb->len;
		if (!va)
		{
			if (!src)
				asnd_zero (dd, seg);
			else if (src != dd)
				asnd_copy (dd, src, seg);
		}
		else
		{
			if (!vb)
			{
				if (src)
					asnd_mix1 (dd, src, va->ptr, seg);
				else
					asnd_mixz1 (dd, va->ptr, seg);
			}
			else
			{
				if (src)
					asnd_mix2 (dd, src, va->ptr, vb->ptr, seg);
				else
					asnd_mixz2 (dd, va->ptr, vb->ptr, seg);
				vb->ptr += seg;
				vb->len -= seg;
			}
			va->ptr += seg;
			va->len -= seg;
		}
		off += seg;
	}
	if (vc)
	{
		long k = vc->len < n ? vc->len : n;
		asnd_addsat (d, vc->ptr, k);
		vc->ptr += k;
		vc->len -= k;
	}
	if (va || vb || vc)
	{	/* (count what is still playing) */
		int c = 0;
		for (v = voice; v < voice + NVOICE; v++)
			if (v->len)
				c++;
		asnd_nvoice = c;
	}
	if (cap_go && cap && cap_n + n <= cap_max)
	{
		memcpy (cap + cap_n, d, n);
		cap_n += n;
	}
	asnd_filled += n;
}

/* called by the VBL handler (hw.s) when asnd_on */
void
asnd_vbl (void)
{
	unsigned long play = asnd_dmapos () - (unsigned long) dring;
	long ahead, n;
	if (play >= RING)
		play = 0;
	ahead = (wpos - play) & (RING - 1);
	if (ahead > lead)
	{	/* the DMA got past us (a late VBL): start again just ahead */
		asnd_resyncs++;
		wpos = (play + 16) & (RING - 1) & ~3;
		ahead = 16;
	}
	n = (lead - ahead) & ~3L;
	while (n > 0)
	{
		long run = RING - wpos;
		if (run > n)
			run = n;
		fill (dring + wpos, run);
		wpos = (wpos + run) & (RING - 1);
		n -= run;
	}
}

/* ------------------------------------------------------------ set-up */
static void
set_rate (unsigned long rate)
{
	int mode;
	if (rate == snd_rate || snd_off)
		return;
	if (rate != 6258 && rate != 12517 && rate != 25033)
	{
		log_add (log_Warning, "sound: rate %lu not a DMA rate", rate);
		return;
	}
	if (snd_rate)
		log_add (log_Warning, "sound: rate %lu after %lu (rebuild UQM.PAK"
				" and MUSIC.PAK with the same RATE)", rate, snd_rate);
	asnd_on = 0;
	asnd_dma_off ();
	snd_rate = rate;
	mode = 0x80 | (rate == 6258 ? 0 : rate == 12517 ? 1 : 2);
	lead = (rate / 25 + 15) & ~15;		/* two VBLs */
	memset (dring, 0, RING);
	wpos = lead;
	asnd_dma_on (dring, dring + RING, mode);
	asnd_on = 1;
	log_add (log_Info, "sound: DMA %lu Hz mono, lead %u bytes", rate, lead);
}

void asnd_rate (unsigned long rate) { set_rate (rate); }
unsigned long asnd_get_rate (void) { return snd_rate; }

/* the assembler loops against plain C, on every start */
static int
selftest (void)
{
	static signed char m[64], f1[64], f2[64], c[64], t[256];
	int i, k, bad = 0;
	unsigned long r = 12345;
	for (i = 0; i < 256; i++)
		t[i] = (signed char) i / 2;
	for (k = 0; k < 96; k++)
	{
		int n = 4 + (k % 13) * 4, op = k % 8;
		for (i = 0; i < 64; i++)
		{
			r = r * 1103515245UL + 12345;
			m[i] = (k & 16) ? ((r >> 16) & 1 ? 58 : -58)
					: (signed char) ((r >> 16) % 117) - 58;
			f1[i] = (k & 16) ? ((r >> 17) & 1 ? 68 : 0) : (r >> 8) % 69;
			f2[i] = (k & 32) ? ((r >> 18) & 1 ? 68 : 0) : (r >> 24) % 69;
		}
		memcpy (c, m, 64);
		switch (op)
		{
		case 0: asnd_mix1 (c + 4, m + 4, f1, n); break;
		case 1: asnd_mix2 (c + 4, m + 4, f1, f2, n); break;
		case 2: asnd_mixz1 (c + 4, f1, n); break;
		case 3: asnd_mixz2 (c + 4, f1, f2, n); break;
		case 4: asnd_addsat (c + 4, f1, n); break;
		case 5: asnd_copy (c + 4, f2, n); break;
		case 6: asnd_copyvol (c + 4, f2, n, t); break;
		case 7: asnd_mix1 (c + 4, c + 4, f1, n); break;	/* in place */
		}
		for (i = 0; i < 64; i++)
		{
			int want = m[i], j = i - 4, v;
			if (j >= 0 && j < n)
				switch (op)
				{
				case 0: case 7: want = m[i] + f1[j] - 34; break;
				case 1: want = m[i] + f1[j] + f2[j] - 68; break;
				case 2: want = f1[j] - 34; break;
				case 3: want = f1[j] + f2[j] - 68; break;
				case 4: v = m[i] + f1[j] - 34;
					want = v > 127 ? 127 : v < -128 ? -128 : v; break;
				case 5: want = f2[j]; break;
				case 6: want = t[(unsigned char) f2[j]]; break;
				}
			if (c[i] != (signed char) want)
				bad++;
		}
	}
	memset (c, 1, 64);
	asnd_zero (c + 8, 44);
	for (i = 0; i < 64; i++)
		if (c[i] != (i >= 8 && i < 52 ? 0 : 1))
			bad++;
	return bad;
}



void
asnd_init (void)
{
	unsigned char hdr[16];
	long i;
	log_add (log_Info, "sound: mixer self-test %d bad", selftest ());
	nosfx = atari_test_flag ("NOSFX.TST");
	if (atari_test_flag ("NOSOUND.TST"))
	{
		log_add (log_Info, "sound: off (NOSOUND.TST)");
		snd_off = 1;
		return;
	}
	mus_fh = Fopen ("MUSIC.PAK", 0);
	if (mus_fh < 0 || Fread (mus_fh, 16, hdr) != 16
			|| memcmp (hdr, "UQMS", 4))
	{
		if (mus_fh >= 0)
			Fclose (mus_fh);
		mus_fh = -1;
		log_add (log_Info, "sound: no MUSIC.PAK - effects only");
	}
	else
	{
		unsigned long rate;
		memcpy (&rate, hdr + 4, 4);
		memcpy (&ntunes, hdr + 8, 4);
		tunes = malloc (ntunes * sizeof *tunes);
		sring = malloc (SRING);
		if (!tunes || !sring || Fread (mus_fh, ntunes * sizeof *tunes,
				tunes) != (long) (ntunes * sizeof *tunes))
		{
			Fclose (mus_fh);
			mus_fh = -1;
			ntunes = 0;
		}
		else
		{
			log_add (log_Info, "sound: MUSIC.PAK, %ld tunes", ntunes);
			set_rate (rate);
		}
	}
	if (atari_test_flag ("SNDCAP.TST"))
	{	/* test: keep what goes to the DMA ring, written at exit */
		cap_max = 400000L;
		cap = malloc (cap_max);
	}
	(void) i;
}

static void
cap_write (void)
{
	long fh = Fcreate ("SNDCAP.RAW", 0);
	if (fh >= 0)
	{
		Fwrite (fh, cap_n, cap);
		Fclose (fh);
	}
	log_add (log_Info, "sound: capture written, %ld bytes; %lu resyncs,"
			" %lu starved fills", cap_n, asnd_resyncs, asnd_starved);
	cap = NULL;
}

void
asnd_exit (void)
{
	asnd_on = 0;
	asnd_dma_off ();
	if (cap && cap_n)
		cap_write ();
	log_add (log_Info, "sound: %lu bytes played, %lu resyncs, %lu starved"
			" fills", asnd_filled, asnd_resyncs, asnd_starved);
}

void
asnd_log (void)
{
	if (snd_rate)
		log_add (log_Info, "sound: %lu bytes played, %lu resyncs, %lu"
				" starved fills", asnd_filled, asnd_resyncs, asnd_starved);
}

/* ------------------------------------------------------------ effects */
void
asnd_play (int ch, const signed char *data, unsigned long len,
		unsigned long rate)
{
	int i, n = 0, old = -1;
	(void) rate;
	if (!asnd_on || nosfx || ch < 0 || ch >= NVOICE)
		return;
	voice[ch].len = 0;
	len &= ~3UL;
	if (!len || !data)
		return;
	for (i = 0; i < NVOICE; i++)
		if (voice[i].len)
		{
			n++;
			if (old < 0 || (long) (voice[i].start - voice[old].start) < 0)
				old = i;
		}
	if (n >= MAXMIX)
		voice[old].len = 0;	/* the oldest makes room */
	voice[ch].ptr = data;
	voice[ch].start = ++voice_seq;
	voice[ch].len = len;
	asnd_nvoice = 1;	/* (the VBL counts again) */
}

void asnd_stop (int ch) { if (ch >= 0 && ch < NVOICE) voice[ch].len = 0; }
int asnd_playing (int ch) { return ch >= 0 && ch < NVOICE && voice[ch].len != 0; }
void asnd_volume (int ch, int vol) { (void) ch; (void) vol; }

/* a sample is about to be freed */
void
asnd_forget_data (const signed char *data, unsigned long len)
{
	int i;
	for (i = 0; i < NVOICE; i++)
	{
		const signed char *p = voice[i].ptr;
		if (voice[i].len && p >= data && p <= data + len)
			voice[i].len = 0;
	}
}

/* ------------------------------------------------------------ music */
/* tune handle for a content path ("base/battle/battle.mod"): index + 1,
 * 0 = not in MUSIC.PAK */
long
asnd_tune_find (const char *path)
{
	unsigned long h = 2166136261UL;
	long lo = 0, hi = ntunes - 1;
	for (; *path; path++)
	{
		unsigned char c = *path;
		if (c >= 'A' && c <= 'Z')
			c += 32;
		h = (h ^ c) * 16777619UL;
	}
	while (lo <= hi)
	{
		long mid = (lo + hi) >> 1;
		if (tunes[mid].hash == h)
			return mid + 1;
		if (tunes[mid].hash < h)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	return 0;
}

/* read the next chunk of the tune into the ring; 0 = nothing done */
static int
st_read (void)
{
	long used, n, w, r;
	if (!st_on || st_eof)
		return 0;
	w = st_w;
	used = (unsigned short) (w - st_r) & (SRING - 1);
	if (SRING - 4 - used < CHUNK)
		return 0;
	n = CHUNK;
	if (n > st_end - st_pos)
		n = st_end - st_pos;
	if (n > SRING - w)
		n = SRING - w;
	if (n > 0)
	{
		if (st_fpos != (long) (st_base + st_pos))
			Fseek (st_base + st_pos, mus_fh, 0);
		r = Fread (mus_fh, n, sring + w);
		if (r != n)
		{	/* read error: end the tune */
			st_fpos = -1;
			st_eof = 1;
			return 0;
		}
		st_pos += n;
		st_fpos = st_base + st_pos;
		st_w = (w + n) & (SRING - 1);
	}
	if (st_pos >= st_end)
	{
		if (st_looping)
			st_pos = st_loop;
		else
			st_eof = 1;
	}
	return 1;
}

/* main code, often: keeps the music ring topped up (one read a call) */
void
asnd_poll (void)
{
	if (st_on && !st_eof)
		st_read ();
	if (cap && cap_n > cap_max - RING)
		cap_write ();	/* (SNDCAP.TST: the buffer is full) */
}

void
asnd_music_play (const unsigned char *m, unsigned long l, int loop)
{
	long t = (long) l;	/* tune handle (asound.c) */
	(void) m;
	st_on = 0;
	mplay = 1;
	mloop = loop;
	mend = TICKS_200 + 3 * 200;
	if (mus_fh < 0 || t <= 0 || t > ntunes || !asnd_on)
		return;
	t--;
	st_r = st_w = 0;
	st_eof = 0;
	st_pause = 0;
	st_base = tunes[t].off;
	st_pos = 0;
	st_looping = loop;
	st_loop = tunes[t].loop;
	st_end = loop ? tunes[t].total : tunes[t].once;
	if (st_loop >= st_end)
		st_looping = 0;
	cap_go = 1;
	st_on = 1;	/* (the ring is empty: the VBL plays silence) */
	st_read ();
	st_read ();
	mend = 0;
}

void asnd_music_stop (void) { st_on = 0; mplay = 0; }

int
asnd_music_playing (void)
{
	/* (the seeded benchmark keeps its never-ending ditty, so that no
	 * ship pick or load falls into its timed frames; CPU2.TST runs on) */
	extern int atari_bench, atari_bench_cpu2;
	if (mplay && !mloop && (!atari_bench || atari_bench_cpu2))
	{
		if (mend ? (long) (TICKS_200 - mend) >= 0 : !st_on)
			mplay = 0;
	}
	return mplay;
}

void asnd_music_pause (int on) { st_pause = on; }

/* v: 0..256, 256 = full (asound.c scales UQM's volume: NORMAL_VOLUME and
 * the music volume option at 100 % give 256) */
void
asnd_music_volume (int v)
{
	int i;
	static int cur = 256;
	if (v >= 256)
	{
		st_usevol = 0;
		cur = 256;
		return;
	}
	if (v < 0)
		v = 0;
	if (v != cur)
		for (i = 0; i < 256; i++)
			st_vol[i] = (signed char) (((signed char) i * v) >> 8);
	cur = v;
	st_usevol = 1;
}
