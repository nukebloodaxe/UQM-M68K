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
/* asigil.c - the publishing sigil at start-up (stage 30)
 *
 * David's spinning sigil above "Nuke Bloodaxe M68K Ports" in UQM's subtitle
 * font (slides.fon): the mark of every port done by him and Claude, as in
 * Iron Seed's port. Shown once, before UQM's own splash, while the kernel
 * loads: starcon.c calls atari_sigil_start () before LoadKernel and
 * atari_sigil_finish () before SplashScreen. The data (UQM.PAK
 * "_sigil/anim", tools/mksigil.py) is freed at the end.
 *
 * Playback is a VBL hook (hw_vbl_hook): one frame a VBL, copied straight
 * into the screen on display. The copy starts at the VBL and is faster than
 * the beam (~80 bytes a row in ~600 cycles, the beam 512 a line, and it has
 * ~50 lines of start: the top border and the rows above the box), so it
 * never tears. Fades are palette steps (hw_pal_shadow).
 *
 * Not shown when a test hook (*.TST) or AUTOPLAY.TXT is next to the program
 * (scripted runs and the tools keep their timings); SIGIL.TST shows it
 * anyway, NOSIGIL.TST never.
 */
#include <string.h>
#include <stdlib.h>
#include "atari.h"
#include "auio.h"
#include "libs/log/uqmlog.h"

extern uio_DirHandle *contentDir;
extern long auio_pack_locate (void *, const char *, unsigned long *);
extern long auio_pack_read (unsigned long, void *, long);
extern int atari_flag_present (const char *name);
extern int atari_flag_glob (const char *pat);
extern void *volatile hw_shown;

#define FADE_IN   25		/* VBLs */
#define TEXT_AT   40		/* the text starts to show */
#define TEXT_BLUE 25		/* black -> blue */
#define TEXT_WHITE 40		/* blue -> white */
#define FADE_OUT  25
#define SG_MAXF   64		/* frames at most */
#define MIN_SHOW  230		/* VBLs before the fade-out may start (4.6 s) */

typedef struct
{
	unsigned short g0, ng, r0, nr;
	const unsigned short *w;
} SgFrame;

static unsigned char *sg_data;
static SgFrame *sg_fr;
static int sg_n, sg_bx, sg_by, sg_bg, sg_br;
static unsigned short sg_pal[16];	/* 4-bit levels: r << 8 | g << 4 | b */
static volatile long sg_t;		/* VBLs since the start */
static volatile long sg_out = -1;	/* VBL the fade-out began, -1 = not yet */
static volatile int sg_done;
static int sg_k;			/* the next frame */
static unsigned char *sg_scr;		/* the screen on display */

static unsigned short
rd16 (const unsigned char *p)
{
	return (unsigned short) (p[0] << 8 | p[1]);
}

/* STE colour nibble <-> 4-bit level */
static int
lv (int n)
{
	return ((n & 7) << 1) | ((n >> 3) & 1);
}

static int
nb (int v)
{
	return (v >> 1) | ((v & 1) << 3);
}

static unsigned short
ste (int r, int g, int b)
{
	return (unsigned short) (nb (r) << 8 | nb (g) << 4 | nb (b));
}

void asigil_copy (const void *src, void *dst, int ng, int nr);	/* amisc.s */

static void
sg_copy (const SgFrame *f)
{
	if (f->ng <= 10)
	{
		asigil_copy (f->w, sg_scr + (long) (sg_by + f->r0) * 160
				+ (sg_bx >> 4) * 8 + f->g0 * 8, f->ng, f->nr);
		return;
	}
	{
	const unsigned long *s = (const unsigned long *) f->w;
	unsigned char *d = sg_scr + (long) (sg_by + f->r0) * 160
			+ (sg_bx >> 4) * 8 + f->g0 * 8;
	int r, g;
	for (r = f->nr; r > 0; r--)
	{
		unsigned long *o = (unsigned long *) d;
		for (g = f->ng; g > 0; g--)
		{
			*o++ = *s++;
			*o++ = *s++;
		}
		d += 160;
	}
	}
}

static void
sg_hook (void)
{
	long t = sg_t;
	int lvl, i;
	int tr, tg, tb;
	if (sg_done)
		return;
	sg_copy (&sg_fr[sg_k]);
	if (++sg_k >= sg_n)
		sg_k = 0;
	/* the gold ramp's level, 0..16 */
	lvl = t >= FADE_IN ? 16 : (int) (t * 16 / FADE_IN);
	/* the text: black -> blue -> white, as the slideshow's subtitles */
	if (t < TEXT_AT)
		tr = tg = tb = 0;
	else if (t < TEXT_AT + TEXT_BLUE)
	{
		int k = (int) (t - TEXT_AT);
		tr = 0; tg = 6 * k / TEXT_BLUE; tb = 15 * k / TEXT_BLUE;
	}
	else if (t < TEXT_AT + TEXT_BLUE + TEXT_WHITE)
	{
		int k = (int) (t - TEXT_AT - TEXT_BLUE);
		tr = 15 * k / TEXT_WHITE; tg = 6 + 9 * k / TEXT_WHITE; tb = 15;
	}
	else
		tr = tg = tb = 15;
	if (sg_out >= 0)
	{
		long k = t - sg_out;
		int f = k >= FADE_OUT ? 0 : (int) (16 - k * 16 / FADE_OUT);
		if (f < lvl)
			lvl = f;
		tr = tr * f / 16; tg = tg * f / 16; tb = tb * f / 16;
		if (k > FADE_OUT)
			sg_done = 1;
	}
	{	/* the palette only when it moves */
		static long last = -1;
		long key = (long) lvl << 12 | tr << 8 | tg << 4 | tb;
		if (key == last)
		{
			sg_t = t + 1;
			return;
		}
		last = key;
	}
	hw_pal_shadow[0] = 0;
	hw_pal_shadow[1] = ste (tr, tg, tb);
	for (i = 2; i < 16; i++)
	{
		int c = sg_pal[i];
		hw_pal_shadow[i] = ste ((c >> 8) * lvl / 16, ((c >> 4) & 15) * lvl / 16,
				(c & 15) * lvl / 16);
	}
	hw_pal_dirty = 1;
	sg_t = t + 1;
}

static void
sg_free (void)
{
	free (sg_data);
	sg_fr = NULL;
	sg_data = NULL;
}

/* the data at the heap's low end: a filler takes the largest free block
 * but for the data's size (malloc splits off a block's top end), the data
 * then takes the rest exactly, the filler goes back. Allocations meanwhile
 * land where they would without the sigil (each from the top of the big
 * block), and once the data is freed it joins that block again: the heap
 * after the sigil is the one the sessions were checked with. */
extern long atari_heap_free (long *largest);
static void *
sg_low_alloc (long m)
{
	long big = 0, ns = 16 + ((m + 3) & ~3L);
	void *f, *p;
	atari_heap_free (&big);
	if (big < ns + 1024L * 1024)
		return NULL;
	f = malloc (big - ns - 16);
	p = malloc (m);
	free (f);
	return p;
}

void
atari_sigil_start (void)
{
	long n = 0, size = 0;
	const unsigned char *p, *end;
	int i, tg0, tng, tnr, ty;
	if (atari_flag_present ("NOSIGIL.TST"))
		return;
	if (!atari_flag_present ("SIGIL.TST")
			&& (atari_flag_glob ("*.TST") || atari_flag_present ("AUTOPLAY.TXT")))
		return;
	{
		unsigned long off;
		size = auio_pack_locate (contentDir, "_sigil/anim", &off);
		/* (the frame table after the data: one block for all) */
		sg_data = size > 64 ? sg_low_alloc (size + 4
				+ SG_MAXF * sizeof (SgFrame))
				: NULL;
		if (sg_data && auio_pack_read (off, sg_data, size) != size)
			size = 0;
	}
	if (!sg_data || size < 64 || memcmp (sg_data, "NBSG", 4))
	{
		free (sg_data);
		sg_data = NULL;
		log_add (log_Info, "sigil: not in UQM.PAK (rebuild it with tools/mkpack.py)");
		return;
	}
	p = sg_data + 4;
	end = sg_data + size;
	sg_n = rd16 (p); sg_bx = rd16 (p + 2); sg_by = rd16 (p + 4);
	sg_bg = rd16 (p + 6); sg_br = rd16 (p + 8);
	p += 10;
	for (i = 0; i < 16; i++, p += 2)
	{
		int w = rd16 (p);
		sg_pal[i] = (unsigned short) (lv (w >> 8) << 8 | lv (w >> 4) << 4
				| lv (w));
	}
	ty = rd16 (p); tg0 = rd16 (p + 2); tng = rd16 (p + 4); tnr = rd16 (p + 6);
	p += 8;
	sg_fr = (SgFrame *) (sg_data + ((size + 3) & ~3L));
	if (sg_n > SG_MAXF || ty + tnr > 240 || tg0 + tng > 20)
	{
		sg_free ();
		return;
	}
	sg_scr = (unsigned char *) hw_shown;
	/* black screen and palette, then the text (pen 1, still black) */
	for (i = 0; i < 16; i++)
		hw_pal_shadow[i] = 0;
	hw_pal_dirty = 1;
	memset (sg_scr, 0, 160L * 240);
	{
		const unsigned short *s = (const unsigned short *) p;
		int r, g, k;
		for (r = 0; r < tnr; r++)
		{
			unsigned short *d = (unsigned short *) (sg_scr
					+ (long) (ty + r) * 160 + tg0 * 8);
			for (g = 0; g < tng; g++)
				for (k = 0; k < 4; k++)
					*d++ = *s++;
		}
		p = (const unsigned char *) s;
	}
	for (i = 0; i < sg_n; i++)
	{
		SgFrame *f = &sg_fr[i];
		if (p + 8 > end)
			break;
		f->g0 = rd16 (p); f->ng = rd16 (p + 2);
		f->r0 = rd16 (p + 4); f->nr = rd16 (p + 6);
		f->w = (const unsigned short *) (p + 8);
		p += 8 + (long) f->ng * f->nr * 8;
		if (p > end || f->g0 + f->ng > sg_bg || f->r0 + f->nr > sg_br)
			break;
	}
	if (i < sg_n)
	{
		log_add (log_Info, "sigil: bad data at frame %d", i);
		sg_free ();
		return;
	}
	sg_t = 0;
	sg_k = 0;
	sg_out = -1;
	sg_done = 0;
	hw_vbl_hook = sg_hook;
	log_add (log_Info, "sigil: %d frames, %ld bytes", sg_n, size);
}

/* waits for the sigil's minimum time, fades it out, frees it */
void
atari_sigil_finish (void)
{
	long t0;
	if (!sg_data)
		return;
	t0 = sg_t;
	while (sg_t < MIN_SHOW)
		;
	sg_out = sg_t;
	while (!sg_done)
		;
	hw_vbl_hook = NULL;
	log_add (log_Info, "sigil: shown %ld VBLs (%ld while the kernel loaded)",
			sg_t, t0);
	memset (sg_scr, 0, 160L * 240);
	sg_free ();
}
