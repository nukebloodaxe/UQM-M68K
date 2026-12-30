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
/* agfx.c - UQM graphics back end for the Atari STE (4 bit-planes).
 *
 * Canvas kinds
 *   CV_PLANAR  ST low-res layout (4 interleaved plane words per 16 px),
 *              optional 1-bit mask (1 = opaque). Screens and "for screen"
 *              images are planar.
 *   CV_IDX     8-bit indices + RGB palette + transparent index (images as
 *              loaded from the pack). Drawn through a planar cache that
 *              is rebuilt when the hardware palette or colormap changes.
 *   CV_RGB     32-bit colours with alpha (scaled/rotated/generated
 *              images such as planet surfaces). Also drawn via the cache.
 *
 * Colours become hardware pens through a 4096-entry LUT (STE 12-bit RGB
 * -> nearest of the 16 palette entries).
 */
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "amath.h"
#include "libs/graphics/gfx_common.h"
#include "libs/graphics/tfb_draw.h"
#include "libs/graphics/drawcmd.h"
#include "libs/graphics/cmap.h"
#include "libs/graphics/bbox.h"
#include "libs/graphics/context.h"
#include "libs/graphics/drawable.h"
#include "libs/log.h"
#include "libs/memlib.h"
#include "libs/uio.h"
#include "atari/atari.h"
#include "atari/agfx.h"
#include "atari/aplanet.h"
#include <mint/osbind.h>
static long xbios_blitmode (int m) { return Blitmode (m); }

#define SPACE_W 256	/* battle arena width (SPACE_WIDTH) */

enum { CV_PLANAR = 1, CV_IDX, CV_RGB };

/* 16 x 16 -> 32 bit product (one muls.w instead of __mulsi3). (Stage 42)
 * through amath.h's asm: as a plain C product gcc's loop optimiser turned
 * some back into long products - 8 __mulsi3 calls in cb_planar's row
 * loop (~400 cycles each, 3 a row of the alien's background) */
#define MUL16(a, b) atari_muls16 ((short) (a), (short) (b))

extern void c2p_row (const unsigned char *src, unsigned short *pl,
		unsigned short *mask, long groups, const unsigned long *ptab,
		const unsigned char *mtab);
extern void c2p_row_op (const unsigned char *src, unsigned short *pl,
		long groups, const unsigned long *ptab);
extern int atari_noastamp;
static const unsigned long *c2p_ptab;
static const unsigned char *c2p_mtab;

/* c2p_row against a plain C conversion; returns mismatches */
extern int atari_selftest_full (void);
static int
c2p_selftest (void)
{
	static unsigned long pt[256];
	static unsigned char mt[1024];
	unsigned char src[64];
	unsigned short pl[16], mk[4];
	unsigned short r = 777;
	int i, t, bad = 0;
	for (i = 0; i < 256; i++)
	{
		int col = i & 15;
		pt[i] = ((col & 1) ? 0x01000000UL : 0) | ((col & 2) ? 0x10000UL : 0)
				| ((col & 4) ? 0x100UL : 0) | ((col & 8) ? 1UL : 0);
		mt[i * 4] = i != 200;
	}
	pt[200] = 0;
	for (t = 0; t < (atari_selftest_full () ? 50 : 16); t++)
	{
		for (i = 0; i < 64; i++)
		{
			r ^= r << 7; r ^= r >> 9; r ^= r << 8;	/* xorshift16 */
			src[i] = r & 0xff;
			if (((unsigned long) (unsigned short) r * 5U) >> 16 == 0)
				src[i] = 200;	/* (r * 5 >> 16 == 0: one in five) */
		}
		c2p_row (src, pl, mk, 4, pt, mt);
		for (i = 0; i < 64; i++)
		{
			int g = i >> 4, b = 15 - (i & 15), col = src[i] & 15, k;
			int op = src[i] != 200;
			if (((mk[g] >> b) & 1) != op)
				bad++;
			for (k = 0; k < 4; k++)
				if (((pl[g * 4 + k] >> b) & 1) != (op && ((col >> k) & 1)))
					bad++;
		}
	}
	return bad;
}

typedef struct Canvas
{
	short kind;
	short w, h;
	short wpl;		/* 16-pixel groups per line */
	unsigned short *pl;	/* planar: h * wpl * 4 words */
	unsigned short *mask;	/* planar: h * wpl words, NULL = opaque */
	unsigned char *idx;	/* IDX: w*h */
	Color *pal;		/* IDX: 256 */
	short trans;		/* IDX: transparent index or -1 */
	Color *rgb;		/* RGB: w*h, alpha */
	struct Canvas *cache;	/* IDX/RGB: planar version */
	long cache_pal;		/* palette version the cache was built for */
	long cache_cmap;	/* colormap version (-1 none) */
	short cache_cmapidx;
	short has_clip;
	RECT clip;
	short own_mem;		/* free pl on delete */
	short ncolors;		/* IDX: palette entries used */
	unsigned char *cache_pens;	/* IDX: pens the cache was built with */
	unsigned char *used;	/* IDX: palette indices present (nused) */
	short nused;
	long cache_pserial;	/* pen serial of cmap_pens the cache matches */
	short solid;		/* planar: whole canvas one pen (>= 0), else -1 */
	short mask_full;	/* planar: mask has every pixel set (opaque) */
	long ok_serial;		/* IDX/RGB: atari_gfx_serial the cache was last
				 * found current at (for colormap ok_cmapidx) */
	short ok_cmapidx;
	unsigned short *pre;	/* planar cache, w <= 16: the 16 pre-shifted
				 * versions for astamp (h * 20 bytes each) */
	short spal;		/* IDX: a full-screen picture with its own 16
				 * colours (AIMG trans -2, tools/scrpal.py) */
	short preplanar;	/* spal: cache came planar from the pack */
	short rgbkey;		/* RGB: has a transparent colour (SDL colour
				 * key: pixels of that colour drawn later are
				 * transparent too - the credits' text frames) */
	Color key;
	short pkey;		/* PLANAR: colour key pen + 1 (0 none): the mask
				 * is made from the planes when it is drawn */
	/* (stage 45: these four are bytes, to make room for `born' without
	 * a larger Canvas - 4 bytes more moved the heap's layout) */
	signed char kdirty;	/* pkey: written since the mask was made */
	signed char penidx;	/* IDX: pens = indices (palette = the hardware
				 * one; planet sphere frames) */
	signed char dither;	/* IDX, opaque: ordered dither to the pens
				 * (planet maps; aplanet.c ap_pair) */
	signed char sp_state;	/* IDX: 0 not looked at, 1 sparse list, 2 no */
	unsigned char *bands;	/* spal: stage-12 bands ("BND0": u16 n, per
				 * band u16 first line + 16 x r, g, b) */
	long bc_ser;		/* IDX: the cache holds a comm-band conversion
				 * (comm bands' serial, 0 none) ... */
	short bc_y;		/* ... for the image's top at this screen y */
	short bc_xo;		/* (stage 19) ... with this many transparent
				 * pixels left of it: the image's screen x & 15,
				 * so the blit needs no shift */
	short pre_ix;		/* pre: its place in pre_reg (atari_pre_squeeze) */
	short sp_x, sp_y;	/* the screen place the list is for */
	unsigned short *sparse;	/* (stage 18) the few opaque pixels of a
				 * large colour-cycled overlay: {y, x, index} */
	short blk;		/* (stage 43) parts in the Canvas's own block (not
				 * freed by themselves): BLK_PL, BLK_MASK, BLK_IDX */
	long born;		/* (stage 45) atari_cv_born when made or last
				 * invalidated: a probe's note of what it is */
} Canvas;
static long atari_cv_born;
#define BLK_PL 1
#define BLK_MASK 2
#define BLK_IDX 4
/* (stage 43) small canvases come in one block with their planes and mask
 * (new_planar) or their index array (new_idx_z): one malloc, not three or
 * two (a ship's load: ~720 callocs, ~1500 cycles each in a late heap).
 * Larger ones keep separate blocks (one big block is harder to find).
 * NOCVBLK.TST: always separate. */
#define BLK_MAX 8192L
static int cv_noblk;
/* every TFB_DrawCanvas_* that writes into a canvas marks it */
/* (stage 47) a colour-keyed canvas whose writes are followed by rows
 * (atari_pkey_rows: comm.c's subtitle cache): while pkr_known, the
 * canvas is all key pen outside rows pkr_ky0 .. pkr_ky1 (a fill of all of
 * it with the key, then text glyphs), and pkey_canvas makes the masked
 * version of those rows only - the masked version's rows pkr_oy0 ..
 * pkr_oy1 are the only ones not zero. Any other write: not known (all
 * rows). NOPKROWS.TST: always all rows. */
struct Canvas;
static const struct Canvas *pkr_c;
static int pkr_known, pkr_ky0, pkr_ky1, pkr_oy0, pkr_oy1;
int atari_nopkrows;
static void kd_mark (void *t);
#define KD(t) do { if (((Canvas *) (t))->pkey) kd_mark (t); } while (0)
/* a write of rows y0 .. y1 that keeps pkr_known */
#define KDR(t, y0, y1) do { if (((Canvas *) (t))->pkey) { \
		((Canvas *) (t))->kdirty = 1; \
		if ((const struct Canvas *) (t) == pkr_c && pkr_known) { \
			if ((y0) < pkr_ky0 || pkr_ky1 <= pkr_ky0) pkr_ky0 = (y0); \
			if ((y1) > pkr_ky1) pkr_ky1 = (y1); } } } while (0)
/* astamp.s reads these */
_Static_assert (offsetof (Canvas, w) == 2 && offsetof (Canvas, h) == 4
		&& offsetof (Canvas, wpl) == 6 && offsetof (Canvas, pl) == 8
		&& offsetof (Canvas, mask) == 12 && offsetof (Canvas, mask_full) == 74
		&& offsetof (Canvas, pre) == 82,
		"Canvas layout (astamp.s)");
/* moves whenever a cached planar version may have become stale: hardware
 * palette, any colormap */
long atari_gfx_serial = 1;

static struct Canvas *screens[TFB_GFX_NUMSCREENS];
static struct Canvas *mainc;	/* == screens[TFB_SCREEN_MAIN] */
/* (stage 76) a draw onto the screen while a comm animation step runs with
 * the subtitle up, not through ovl_compose: comm.c must stamp the text
 * again after the step (atari_overlay_clean) */
static int ovl_on;
static long ovl_plain;
#define OVL_TOUCH(t) do { if (ovl_on && (struct Canvas *) (t) == mainc) \
		ovl_plain++; } while (0)
long atari_stat_rect, atari_stat_rect_px, atari_stat_img, atari_stat_rebuild;
long atari_stat_full;

/* ------------------------------------------------------------ battle
 * triple buffering with dirty-row erase.
 *
 * During a battle frame ("arena" drawing, between atari_arena_begin and
 * atari_arena_end) the main screen canvas points at a free buffer (not on
 * display, not waiting to be shown) and every draw ORs the 16-pixel
 * groups it touches into that buffer's per-line mask (bit 31 = group 0).
 * The arena's ClearDrawable then only erases what was drawn into that
 * buffer the last time it was used. Three buffers let the next frame be
 * drawn while the last one waits for its VBL.
 *
 * Draws outside the arena phase (status panel, menus) go to the newest
 * finished buffer ("front") and are recorded in sync_rows; each other
 * buffer collects those marks (acc_rows) and copies the groups from the
 * front before it is drawn into again. */
#define NBUF 3
static unsigned short *buf[NBUF];	/* display buffers (290 lines) */
static int arena_from_bg;	/* atari_arena_bg is starting the arena */
static int arena_bg_mode;
static int back;			/* buffer being drawn (arena phase) */
static int front;			/* newest finished buffer */
static int dbuf_on;
static int arena_rec, arena_clear_pending;
static unsigned long dirty[NBUF][240];
static int dirty_lo[NBUF], dirty_hi[NBUF];	/* marked rows [lo, hi) */
static unsigned long sync_rows[240];
static int sync_lo = 240, sync_hi;	/* rows [lo, hi) may be marked */
static unsigned long acc_rows[NBUF][240];
static int acc_lo[NBUF], acc_hi[NBUF];
static char full_clear[NBUF];
#define STAR_MAX 400
static void *star_list[NBUF][STAR_MAX];	/* groups the stars were drawn in */
static int star_n[NBUF];
extern void **pt_list, **pt_lend;
extern char pt_ovf;
extern void aerase_list (void **list, long n, long p01, long p23);
static unsigned long *mark_rows;	/* where draws to mainc are recorded */
/* arena draws: group-aligned rectangles per buffer (erased with afill);
 * the row masks above take over when the list is full */
#define RECT_MAX 160
static struct drect { short g0, ng, y, h; } drects[NBUF][RECT_MAX];
static int drect_n[NBUF];
_Static_assert (sizeof (int) == 4 && sizeof (struct drect) == 8, "drect");
/* astamp.s (battle sprites): window, back buffer, its rectangle list */
short ast_win[4];
unsigned short *ast_dst;
void *ast_dr;
int *ast_drn;
short ast_blit_min = 32767;
int ast_on;	/* (frame.c: abatch may run) */
_Static_assert (offsetof (Canvas, kind) == 0 && offsetof (Canvas, cache) == 30
		&& offsetof (Canvas, ok_serial) == 76
		&& offsetof (Canvas, ok_cmapidx) == 80
		&& offsetof (TFB_Image, NormalImg) == 0
		&& offsetof (TFB_Image, colormap_index) == 16
		&& offsetof (TFB_Image, NormalHs) == 24 && sizeof (int) == 4
		&& sizeof (HOT_SPOT) == 4 && CV_PLANAR == 1, "abatch (astamp.s)");
extern long astamp (const struct Canvas *p, long x, long y);
extern void aerase_rects (const void *list, long n, unsigned short *base,
		long hw);

/* The arena's window (stage 17). The battle's is (0,0)-(256,240): black,
 * group-aligned, erased by fills. Any other one (hyperspace and the solar
 * system view: the SIS window, 242 wide from x = 7; the latter over a
 * picture) is erased by copying from "prist", a copy of the window's
 * 16-pixel groups as they are with nothing drawn - so the frame's border
 * pixels that share the edge groups, and a background picture, come back
 * too. prist is taken from a buffer right after a full clear / background
 * draw and dropped when anything outside the arena phase draws there. */
static short aw_x0, aw_y0, aw_x1 = SPACE_W, aw_y1 = 240;
static short aw_ax0, aw_ax1 = SPACE_W;	/* its 16-pixel group box */
static void *prist_mem;
static unsigned short *prist;	/* row y at prist + y * 80 (window rows only) */
static int prist_ok;
static long prist_key = -1;
/* (stage 35) groups [prist_zg0, prist_zg1) of the pristine copy are black in
 * every row (hyperspace's window): erased by clearing, not copying.
 * PRISTCOPY.TST: always copied, as stage 34. */
static short prist_zg0, prist_zg1;
static int prist_nozero = -1;
static int prist_c = -1;	/* (stage 53) PRISTC.TST: arena_erase's C path */
extern void acopy_rects (const void *list, long n, unsigned short *dst,
		const unsigned short *src);
extern void acopy_list (void **list, long n, long delta);
long atari_stat_prist;

/* draw memo (frame.c): its panel's rectangle on the screen; what else
 * draws there (outside the arena phase) grows a dirty box, which the next
 * unchanged memo puts right by replaying itself clipped to it */
int atari_memo_valid;
static short memo_x0, memo_y0, memo_x1, memo_y1;
static short md_x0, md_y0, md_x1, md_y1;	/* x1 <= x0: clean */
void
atari_memo_watch (const RECT *r)
{
	memo_x0 = r->corner.x;
	memo_y0 = r->corner.y;
	memo_x1 = r->corner.x + r->extent.width;
	memo_y1 = r->corner.y + r->extent.height;
	md_x0 = md_y0 = md_x1 = md_y1 = 0;
	atari_memo_valid = mark_rows != NULL && !arena_rec;
}

static void
memo_touch (int x, int y, int w, int h)
{
	int x1 = x + w, y1 = y + h;
	if (x < memo_x0) x = memo_x0;
	if (y < memo_y0) y = memo_y0;
	if (x1 > memo_x1) x1 = memo_x1;
	if (y1 > memo_y1) y1 = memo_y1;
	if (x1 <= x || y1 <= y)
		return;
	if (md_x1 <= md_x0)
	{
		md_x0 = x; md_y0 = y; md_x1 = x1; md_y1 = y1;
		return;
	}
	if (x < md_x0) md_x0 = x;
	if (y < md_y0) md_y0 = y;
	if (x1 > md_x1) md_x1 = x1;
	if (y1 > md_y1) md_y1 = y1;
}

/* (stage 37) the dirty box made clean again, or one box (screen) added
 * to it: the lander's cursor (scan.c), drawn over the memo's panel and put
 * right by it only when it moves */
void
atari_memo_clean (void)
{
	md_x0 = md_y0 = md_x1 = md_y1 = 0;
}

void
atari_memo_touch (const RECT *r)
{
	if (atari_memo_valid)
		memo_touch (r->corner.x, r->corner.y, r->extent.width,
				r->extent.height);
}

/* the dirty box (screen): 0 = clean */
int
atari_memo_dirty (RECT *r)
{
	if (md_x1 <= md_x0)
		return 0;
	r->corner.x = md_x0;
	r->corner.y = md_y0;
	r->extent.width = md_x1 - md_x0;
	r->extent.height = md_y1 - md_y0;
	return 1;
}

static long arena_n0, arena_f0, arena_p0, arena_inval;
static short inv_x, inv_y, inv_w, inv_h;
static void
set_full_clear (void)
{
	int i;
	for (i = 0; i < NBUF; i++)
		full_clear[i] = 1;
	prist_ok = 0;
}

static inline unsigned long
group_mask (int x, int w)
{
	int g0 = x >> 4, g1 = (x + w - 1) >> 4;
	return (0xffffffffUL >> g0) & ~(0xffffffffUL >> (g1 + 1));
}

static unsigned long out_rows[240];	/* (stage 22) see mark */
static short out_lo = 240, out_hi;
static signed char arena_out_off;	/* NOARENAOUT.TST: stage 21's */
static void
mark (int x, int y, int w, int h)
{
	unsigned long m, *r;
	if (w <= 0 || h <= 0)
		return;
	m = group_mask (x, w);
	r = mark_rows + y;
	if (!arena_rec)
	{
		if (atari_memo_valid && x < memo_x1 && x + w > memo_x0
				&& y < memo_y1 && y + h > memo_y0)
			memo_touch (x, y, w, h);
		if (x < aw_ax1 && x + w > aw_ax0 && y < aw_y1 && y + h > aw_y0)
		{
			set_full_clear ();
			arena_inval++;
			inv_x = x; inv_y = y; inv_w = w; inv_h = h;
		}
		if (y < sync_lo) sync_lo = y;
		if (y + h > sync_hi) sync_hi = y + h;
	}
	else
	{
		if ((x >= aw_ax1 || x + w <= aw_ax0 || y >= aw_y1 || y + h <= aw_y0)
				&& !arena_out_off)
		{	/* (stage 22) drawn during an arena frame but outside its
			 * window (the lander's cargo ticks, FillLanderHold, from the
			 * collision check): not the arena's to erase - after the flip
			 * it goes to the other buffers like any draw on the screen
			 * (it was in one buffer of three) */
			if (atari_memo_valid && x < memo_x1 && x + w > memo_x0
					&& y < memo_y1 && y + h > memo_y0)
				memo_touch (x, y, w, h);
			if (y < out_lo) out_lo = y;
			if (y + h > out_hi) out_hi = y + h;
			r = out_rows + y;
			while (h--)
				*r++ |= m;
			return;
		}
		if (drect_n[back] < RECT_MAX)
		{
			struct drect *d = &drects[back][drect_n[back]++];
			d->g0 = x >> 4;
			d->ng = ((x + w - 1) >> 4) - d->g0 + 1;
			d->y = y;
			d->h = h;
			return;
		}
		if (y < dirty_lo[back]) dirty_lo[back] = y;
		if (y + h > dirty_hi[back]) dirty_hi[back] = y + h;
	}
	while (h--)
		*r++ |= m;
}

/* ------------------------------------------------------------ palette */
Color atari_pal[16];
static unsigned char lut[4096];
static int lut_lazy;	/* (stage 34) see atari_lut_fill */
#include "atari/alut_def.h"
long atari_pal_version = 1;
static int fade_last = -1;

static int
nearest (int r, int g, int b)
{
	int i, best = 0;
	long bd = 0x7fffffffL;
	for (i = 0; i < 16; i++)
	{
		long dr = r - atari_pal[i].r, dg = g - atari_pal[i].g,
				db = b - atari_pal[i].b;
		/* weight green most, as the eye does */
		long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
		if (d < bd)
		{
			bd = d;
			best = i;
		}
	}
	return best;
}

/* (stage 27) a palette that is the default one with a few pens changed
 * (the orbit view's): the default LUT's choice stands where it is an
 * unchanged pen and no changed pen is nearer (ties: the lower pen, as
 * build_lut); entries whose default choice changed get a full search.
 * ~10x faster than build_lut. Returns 0 if too many pens changed. */
static int
build_lut_near_default (void)
{
	lut_lazy = 0;
	static unsigned long dr[16][16], dg[16][16], db[16][16]; /* [level][pen] */
	unsigned char ch[16], isch[16];
	int nch = 0, i, c;
	for (i = 0; i < 16; i++)
	{
		isch[i] = atari_pal[i].r != def_lut_pal[i * 3]
				|| atari_pal[i].g != def_lut_pal[i * 3 + 1]
				|| atari_pal[i].b != def_lut_pal[i * 3 + 2];
		if (isch[i])
			ch[nch++] = i;
	}
	if (nch > 8)
		return 0;
	for (i = 0; i < 16; i++)
	{
		int v;
		for (v = 0; v < 16; v++)
		{
			short x = v * 17, e;
			e = x - atari_pal[i].r; dr[v][i] = (unsigned long) MUL16 (e, e) * 3;
			e = x - atari_pal[i].g; dg[v][i] = (unsigned long) MUL16 (e, e) * 4;
			e = x - atari_pal[i].b; db[v][i] = (unsigned long) MUL16 (e, e) * 2;
		}
	}
	for (c = 0; c < 4096; c += 16)
	{	/* r, g fixed: their part once, then b (as build_lut) */
		unsigned long srg[16];
		const unsigned long *a1 = dr[c >> 8], *a2 = dg[(c >> 4) & 15];
		int bb;
		for (i = 0; i < 16; i++)
			srg[i] = a1[i] + a2[i];
		for (bb = 0; bb < 16; bb++)
		{
			const unsigned long *a3 = db[bb];
			int best = def_lut[c + bb], k;
			unsigned long bd;
			if (isch[best])
			{	/* full search */
				best = 0;
				bd = srg[0] + a3[0];
				for (k = 1; k < 16; k++)
				{
					unsigned long d = srg[k] + a3[k];
					if (d < bd)
					{
						bd = d;
						best = k;
					}
				}
			}
			else
			{
				bd = srg[best] + a3[best];
				for (k = 0; k < nch; k++)
				{
					int p = ch[k];
					unsigned long d = srg[p] + a3[p];
					if (d < bd || (d == bd && p < best))
					{
						bd = d;
						best = p;
					}
				}
			}
			lut[c + bb] = best;
		}
	}
	return 1;
}

/* (stage 28) the orbit view's palette (aplanet.c ap_orbit_palette: only
 * pens 7, 8, 10, 11, 13, 15 move) and Super Melee's (pen 13): the nearest
 * of the ten pens that never move is a build-time table (mklut.py
 * def_lut_fix), so an entry is that pen against the six free ones. All
 * STE colours are multiples of 17 a gun: the distances / 289 fit a word
 * (3 dr^2 + 4 dg^2 + 2 db^2 <= 2025 in 4-bit steps) with the same order;
 * first best on ties as nearest (). Returns 0 if the palette is not such
 * a one (another pen changed, or a gun that is not a multiple of 17). */
static const unsigned char lut_free[6] = { 7, 8, 10, 11, 13, 15 };
static unsigned short wr[16][16], wg[16][16], wb[16][16]; /* [level][pen] */
/* (stage 34) the free-pens LUT made on demand: build_lut_free fills it
 * with 0xff and an entry is worked out at its first use (atari_lut_fill,
 * alut_free's choice for one colour). An orbit entry looked at a few
 * hundred of the 4096 colours, and the whole table was ~1.8M cycles.
 * Readers: lutv () in C; ap_shade_row's search (aplan.s) calls
 * atari_lut_fill itself; the whole table (lut_complete) before anything
 * that reads it blind (apoints, the star plotter, the self-tests).
 * LUTLAZY0.TST: the whole table at once (stage 28). */
static signed char lut_nolazy = -1;
int atari_lut_fills;	/* entries made on demand (UQM.LOG at orbit end) */

int
atari_lut_fill (long n)
{
	const unsigned short *R = wr[(n >> 8) & 15], *G = wg[(n >> 4) & 15],
			*B = wb[n & 15];
	int f = def_lut_fix[n], best = 7;
	unsigned short d, bd = R[7] + G[7] + B[7];
#define LF(q) d = R[q] + G[q] + B[q]; if (d < bd) { bd = d; best = q; }
	LF (8) LF (10) LF (11) LF (13) LF (15)
#undef LF
	d = R[f] + G[f] + B[f];
	if (d < bd || (d == bd && f < best))
		best = f;
	lut[n] = best;
	atari_lut_fills++;
	return best;
}

static inline int
lutv (int n)
{
	int v = lut[n];
	return v != 0xff ? v : atari_lut_fill (n);
}

/* every entry made (before a reader that does not check) */
void
atari_lut_complete (void)
{
	if (lut_lazy)
	{
		extern void alut_free (unsigned char *lut, const unsigned char *fix,
				const unsigned short *wr, const unsigned short *wg,
				const unsigned short *wb);
		alut_free (lut, def_lut_fix, wr[0], wg[0], wb[0]);
		lut_lazy = 0;
	}
}

static int
build_lut_free (void)
{
	int i, v;
	for (i = 0; i < 16; i++)
	{
		int r = atari_pal[i].r, g = atari_pal[i].g, b = atari_pal[i].b;
		if ((r >> 4) != (r & 15) || (g >> 4) != (g & 15)
				|| (b >> 4) != (b & 15))
			return 0;
		if (!((1u << i) & 0xad80u)	/* not a free pen: must be the default */
				&& (r != def_lut_pal[i * 3] || g != def_lut_pal[i * 3 + 1]
				|| b != def_lut_pal[i * 3 + 2]))
			return 0;
	}
	for (i = 0; i < 16; i++)
	{
		int pr = atari_pal[i].r & 15, pg = atari_pal[i].g & 15,
				pb = atari_pal[i].b & 15;
		for (v = 0; v < 16; v++)
		{
			short e;
			e = v - pr; wr[v][i] = (unsigned short) MUL16 (e, e) * 3;
			e = v - pg; wg[v][i] = (unsigned short) MUL16 (e, e) * 4;
			e = v - pb; wb[v][i] = (unsigned short) MUL16 (e, e) * 2;
		}
	}
	{	/* the loop in assembler (amisc.s; ~13x the C's speed) */
		extern void alut_free (unsigned char *lut, const unsigned char *fix,
				const unsigned short *wr, const unsigned short *wg,
				const unsigned short *wb);
		if (lut_nolazy < 0)
			lut_nolazy = atari_test_flag ("LUTLAZY0.TST");
		if (lut_nolazy)
		{
			alut_free (lut, def_lut_fix, wr[0], wg[0], wb[0]);
			lut_lazy = 0;
		}
		else
		{
			memset (lut, 0xff, sizeof lut);
			lut_lazy = 1;
		}
	}
	return 1;
}

static void
build_lut (void)
{
	lut_lazy = 0;
	/* the same choice as nearest (r * 17, g * 17, b * 17) for every
	 * 4-bit r, g, b, from per-gun distance tables: adds only (with three
	 * __mulsi3 per test it was 196608 calls, ~7 s, per palette change) */
	static unsigned long dr[16][16], dg[16][16], db[16][16]; /* [level][pen] */
	unsigned long srg[16];
	int r, g, b, i;
	for (i = 0; i < 16; i++)
		for (r = 0; r < 16; r++)
		{
			short v = r * 17, e;
			e = v - atari_pal[i].r; dr[r][i] = (unsigned long) MUL16 (e, e) * 3;
			e = v - atari_pal[i].g; dg[r][i] = (unsigned long) MUL16 (e, e) * 4;
			e = v - atari_pal[i].b; db[r][i] = (unsigned long) MUL16 (e, e) * 2;
		}
	for (r = 0; r < 16; r++)
		for (g = 0; g < 16; g++)
		{
			unsigned char *o = &lut[(r << 8) | (g << 4)];
			unsigned char cand[16];
			unsigned long u, m;
			int nc = 0, j = 0;
			for (i = 0; i < 16; i++)
			{
				srg[i] = dr[r][i] + dg[g][i];
				if (srg[i] < srg[j])
					j = i;
			}
			/* u = pen j's worst distance over b: the best distance never
			 * exceeds it, so a pen whose r+g part alone is above u never
			 * wins (nor ties) for any b - leave it out (4-5x fewer tests;
			 * the order, hence the first-best tie rule, is kept) */
			u = 0;
			for (b = 0; b < 16; b++)
				if ((m = srg[j] + db[b][j]) > u)
					u = m;
			for (i = 0; i < 16; i++)
				if (srg[i] <= u)
					cand[nc++] = i;
			for (b = 0; b < 16; b++)
			{
				const unsigned long *q = db[b];
				int best = cand[0], k;
				unsigned long bd = srg[best] + q[best];
				for (k = 1; k < nc; k++)
				{
					unsigned long d;
					i = cand[k];
					d = srg[i] + q[i];
					if (d < bd)
					{
						bd = d;
						best = i;
					}
				}
				o[b] = best;
			}
		}
}

static inline int
pen (Color c)
{
	return lutv (((c.r & 0xf0) << 4) | (c.g & 0xf0) | (c.b >> 4));
}

static unsigned short
ste_word (int r, int g, int b)
{
	/* STE: 4 bits per gun, bit 3 of each nibble is the LSB */
	r >>= 4; g >>= 4; b >>= 4;
	r = ((r >> 1) | ((r & 1) << 3));
	g = ((g >> 1) | ((g & 1) << 3));
	b = ((b >> 1) | ((b & 1) << 3));
	return (r << 8) | (g << 4) | b;
}

static Color spal_col[16];
static int spal_on;
/* stage 12: a banded screen picture - spal_col = band 0 (the top: the
 * shadow), the others from their first line on (Timer B splits) */
#define PB_MAX 32
static int spal_nb;
static short spal_line[PB_MAX];
static Color (*spal_bcol)[16];	/* malloc'd with the bands */
static const unsigned char *spal_bands;
static void pb_push (int fade);
int pb_noflag;		/* NOPBANDS.TST: pictures with one palette */
static void pb_off (void);

/* the picture's colours shown on row y */
static const Color *
spal_row (int y)
{
	int b = 0;
	while (b + 1 < spal_nb && spal_line[b + 1] <= y)
		b++;
	return spal_nb > 1 ? spal_bcol[b] : spal_col;
}

static void
push_palette (int fade)
{
	int i;
	const Color *src = spal_on ? spal_col : atari_pal;
	for (i = 0; i < 16; i++)
	{
		int r = src[i].r, g = src[i].g, b = src[i].b;
		/* (stage 43) mulu.w and the n / 255 identity (see cb_col below):
		 * the C was 3 __mulsi3 + 3 __divsi3 a colour, ~53k cycles a
		 * push - every frame of a fade (a system entry: 48 pushes, 2M) */
		if (fade < 255 && fade >= 0)
		{
			unsigned short n;
			n = atari_mulu16 (r, fade); r = (unsigned short) (n + 1 + (n >> 8)) >> 8;
			n = atari_mulu16 (g, fade); g = (unsigned short) (n + 1 + (n >> 8)) >> 8;
			n = atari_mulu16 (b, fade); b = (unsigned short) (n + 1 + (n >> 8)) >> 8;
		}
		else if (fade > 255 && fade <= 510)
		{
			unsigned short f = fade - 255, n;
			n = atari_mulu16 (255 - r, f); r += (unsigned short) (n + 1 + (n >> 8)) >> 8;
			n = atari_mulu16 (255 - g, f); g += (unsigned short) (n + 1 + (n >> 8)) >> 8;
			n = atari_mulu16 (255 - b, f); b += (unsigned short) (n + 1 + (n >> 8)) >> 8;
		}
		else if (fade < 255)
		{
			r = r * fade / 255;
			g = g * fade / 255;
			b = b * fade / 255;
		}
		else if (fade > 255)
		{
			int f = fade - 255;
			r += (255 - r) * f / 255;
			g += (255 - g) * f / 255;
			b += (255 - b) * f / 255;
		}
		hw_pal_shadow[i] = ste_word (r, g, b);
	}
	hw_pal_dirty = 1;
	if (spal_on && spal_nb > 1)
		pb_push (fade);
	else
		pb_off ();
	{
		extern void atari_cb_fade (int fade);
		atari_cb_fade (fade);
	}
}

static int pal_default;	/* atari_pal is apal.c's (the pack's PLN1 pens) */
/* (stage 36) atari_pal is these 16 colours (r, g, b bytes: a "PLNP") */
static int
pal_is (const unsigned char *rgb)
{
	int i;
	for (i = 0; i < 16; i++, rgb += 3)
		if (atari_pal[i].r != rgb[0] || atari_pal[i].g != rgb[1]
				|| atari_pal[i].b != rgb[2])
			return 0;
	return 1;
}
static int lut_nofree;	/* (stage 28) LUTFREE0.TST: no build_lut_free */

void
atari_set_palette (const Color *p)
{
	int i, same = 1;
	for (i = 0; i < 16; i++)
		if (memcmp (&p[i], &atari_pal[i], sizeof (Color)))
			same = 0;
	if (same)
		return;
	memcpy (atari_pal, p, sizeof atari_pal);
	{	/* the default palette's LUT is made at build time (mklut.py) */
		int k;
		for (k = 0; k < 16; k++)
			if (p[k].r != def_lut_pal[k * 3] || p[k].g != def_lut_pal[k * 3 + 1]
					|| p[k].b != def_lut_pal[k * 3 + 2])
				break;
		pal_default = k == 16;
		lut_lazy = 0;
		if (k == 16)
			memcpy (lut, def_lut, sizeof lut);
		else if (lut_nofree || !build_lut_free ())
		{
			if (!build_lut_near_default ())
				build_lut ();
		}
	}
	{	/* (stage 26) a palette seen before gets its version back: the
		 * caches made under the default palette stay good across Super
		 * Melee's menu (a new version each time made the battle's
		 * graphics converted at start-up stale: -0.5 fps) */
		/* (stage 46) four other palettes remembered, not one: the
		 * outfit's and the shipyard's get their versions back on a second
		 * visit (the starbase's kept pictures' planar versions stay
		 * good). PALSEEN1.TST: one, as before */
		static Color seen[5][16];
		static long seen_ver[5], ver_next = 1;
		static int seen_rr, seen_n = -1;
		int k = 0;
		if (seen_n < 0)
		{
			extern int atari_flag_present (const char *);
			seen_n = atari_flag_present ("PALSEEN1.TST") ? 1 : 4;
		}
		if (ver_next == 1)
			ver_next = atari_pal_version;
		if (!pal_default)
		{
			for (k = 1; k <= seen_n; k++)
				if (seen_ver[k] && !memcmp (seen[k], p, sizeof seen[k]))
					break;
			if (k > seen_n)
			{
				k = 1 + seen_rr;
				seen_rr = (seen_rr + 1) % seen_n;
				seen_ver[k] = 0;
			}
		}
		if (seen_ver[k] && !memcmp (seen[k], p, sizeof seen[k]))
			atari_pal_version = seen_ver[k];
		else
		{
			atari_pal_version = ++ver_next;
			memcpy (seen[k], p, sizeof seen[k]);
			seen_ver[k] = atari_pal_version;
		}
	}
	atari_gfx_serial++;
	push_palette (fade_last < 0 ? 255 : fade_last);
}

/* (stage 32) a sum of the main screen's 16-pixel groups g0..g0+ng-1 on
 * rows y0..y0+h-1: has anything been drawn there since? (the status
 * panel under an orbit's own pens, planets.c) */
unsigned long
atari_screen_sum (int g0, int ng, int y0, int h)
{
	unsigned long s = 0;
	int y, k;
	if (!mainc || g0 < 0 || ng <= 0 || g0 + ng > mainc->wpl || y0 < 0
			|| h <= 0 || y0 + h > mainc->h)
		return 0;
	for (y = y0; y < y0 + h; y++)
	{
		const unsigned short *p = mainc->pl + (MUL16 (y, mainc->wpl) + g0) * 4;
		for (k = ng * 4; k--; )
			s = ((s << 1) | (s >> 31)) + *p++;
	}
	return s;
}

/* (stage 26) Super Melee's palette: the default one with its brown
 * (pen 13: a few pixels of some ship icons, which go to the nearest other
 * pen meanwhile) made navy. The PC's ship boxes (0,0,99) were an exact
 * tie between black and blue (the first wins: black), the team list
 * (30,30,93) and the frames' shades went to black. Set at InitMelee, the
 * default back before a battle's loads and on leaving (NONAVY.TST: no
 * change). */
void
atari_set_melee_palette (void)
{
	extern const Color *atari_def_pal (void);
	Color p[16];
	if (atari_test_flag ("NONAVY.TST"))
		return;
	memcpy (p, atari_def_pal (), sizeof p);
	p[13].r = 0x11;
	p[13].g = 0x11;
	p[13].b = 0x55;
	p[13].a = 0xff;
	atari_set_palette (p);
}

/* (stage 33) the shipyard's palette: the default one with its cyan (pen
 * 11) made the hangar's teal and its dark red (pen 15) a dark navy. The
 * PC's bays (0,64,96: 8800 pixels) came out black, its dark blues (0,0,93)
 * too; cyan and dark red are a few dozen pixels there (to the nearest
 * other pen meanwhile). Set at the shipyard's start, the default back
 * when it is left (the starbase screen is drawn whole after it).
 * NOYARDPAL.TST: no change. */
void
atari_set_shipyard_palette (void)
{
	extern const Color *atari_def_pal (void);
	Color p[16];
	if (atari_test_flag ("NOYARDPAL.TST"))
		return;
	memcpy (p, atari_def_pal (), sizeof p);
	p[11].r = 0x00;
	p[11].g = 0x44;
	p[11].b = 0x66;
	p[11].a = 0xff;
	p[15].r = 0x00;
	p[15].g = 0x00;
	p[15].b = 0x66;
	p[15].a = 0xff;
	atari_set_palette (p);
}

/* (stage 33) the outfit screen's: its brown (pen 13, ~70 pixels there)
 * made the ship's teal ((0,54,78)..(0,70,105) on the PC: ~2500 pixels that
 * came out grey or black); cyan and dark red are used there. NOYARDPAL.TST:
 * no change. */
void
atari_set_outfit_palette (void)
{
	extern const Color *atari_def_pal (void);
	Color p[16];
	if (atari_test_flag ("NOYARDPAL.TST"))
		return;
	memcpy (p, atari_def_pal (), sizeof p);
	p[13].r = 0x00;
	p[13].g = 0x44;
	p[13].b = 0x66;
	p[13].a = 0xff;
	atari_set_palette (p);
}

/* ------------------------------------------------------------ screen palettes
 * A full-screen picture with its own 16 colours (title, main menu) is
 * stored as indices into them (tools/scrpal.py): it converts with pens =
 * indices, and while it is the background the hardware shows its colours
 * instead of atari_pal (fades included). The LUT and every other cache stay
 * with the default palette (a LUT change while the title showed made the
 * kernel's pre-converted battle graphics stale: 2% of the first battle).
 * Black and white are pens 0 and 1 in both, so the white menu texts and
 * the version string come out right. Any other full-screen picture puts
 * the default colours back. The hardware palette changes only after the
 * picture is on the screen. */
static int pal_push_pending;

static int spal_y;	/* the banded picture's top on the screen */

static void
pic_palette (const Canvas *c, int y)
{
	if (c->kind != CV_IDX || c->w < 288 || c->h < 180)
		return;
	if (c->spal && c->ncolors >= 16)
	{
		if (spal_on && !memcmp (spal_col, c->pal, sizeof spal_col)
				&& spal_bands == c->bands && (!c->bands || spal_y == y))
			return;
		{	/* (stage 84) the fade as it is now, on the hardware, before a
			 * picture with other colours is drawn onto the screen on
			 * display: after "SleepThreadUntil (FadeScreen (to black))"
			 * its last step could still wait for the next pump - the
			 * splash showed for 2-3 frames in the plain palette, 40 % lit */
			int f = GetFadeAmount ();
			if (f != fade_last)
			{
				extern volatile long hw_vbl_count;
				long v;
				fade_last = f;
				push_palette (f);
				v = hw_vbl_count;
				while (hw_vbl_count == v)
					;
			}
		}
		spal_y = y;
		memcpy (spal_col, c->pal, sizeof spal_col);
		spal_on = 1;
		spal_bands = c->bands;
		spal_nb = 0;
		free (spal_bcol);
		spal_bcol = NULL;
		if (c->bands && !pb_noflag
				&& (spal_bcol = malloc (PB_MAX * sizeof *spal_bcol)) != NULL)
		{
			const unsigned char *q = c->bands;
			int n = (q[0] << 8) | q[1], b, i;
			if (n > PB_MAX)
				n = PB_MAX;
			q += 2;
			for (b = 0; b < n; b++, q += 50)
			{
				spal_line[b] = ((q[0] << 8) | q[1]) + y;
				for (i = 0; i < 16; i++)
				{
					spal_bcol[b][i].r = q[2 + i * 3];
					spal_bcol[b][i].g = q[3 + i * 3];
					spal_bcol[b][i].b = q[4 + i * 3];
					spal_bcol[b][i].a = 255;
				}
			}
			spal_nb = n;
		}
		pal_push_pending = 1;
	}
	else if (spal_on)
	{
		spal_on = 0;
		spal_nb = 0;
		spal_bands = NULL;
		free (spal_bcol);
		spal_bcol = NULL;
		pal_push_pending = 1;
	}
}

static void
pal_push (void)
{
	if (pal_push_pending)
	{
		pal_push_pending = 0;
		push_palette (fade_last < 0 ? 255 : fade_last);
	}
}

/* is a picture's own palette showing? (restart.c fades out and puts the
 * default back when the main menu is left for the game) */
int
atari_pic_palette_active (void)
{
	return spal_on;
}

void
atari_pic_palette_reset (void)
{
	spal_on = 0;
	pal_push_pending = 1;
	pal_push ();
}

/* leaving a screen whose picture has its own colours (main menu, intro
 * slides) for one that may draw no full-screen picture (the game): fade
 * the hardware palette out (~0.1 s, UQM's fade level is not touched),
 * clear the screen, default colours back. The next screen starts black. */
void
atari_pic_palette_leave (void)
{
	extern volatile long hw_vbl_count;
	int f, from = fade_last < 0 ? 255 : fade_last;
	if (!spal_on)
		return;
	for (f = from; f > 0; f -= 48)
	{
		long v = hw_vbl_count;
		push_palette (f);
		while (hw_vbl_count == v)
			;
	}
	push_palette (0);
	{
		long v = hw_vbl_count;
		while (hw_vbl_count == v)
			;
	}
	memset (mainc->pl, 0, 320L * 240 / 2);
	spal_on = 0;
	push_palette (from);
}

/* ------------------------------------------------------------ canvases */
/* ------------------------------------------------------------ shared tables
 * Image palettes and pen tables are the same for all the frames of an
 * animation: one copy each, counted (they were 1 KB + 256 bytes per
 * image: 700 KB at a battle's start). Never written through a canvas. */
typedef struct Blob
{
	struct Blob *next;
	unsigned long hash;
	short refs, len;
} Blob;
#define BLOB_DATA(b) ((void *) ((b) + 1))
static Blob *blob_tab[64];
static Color *last_pal;	/* the last loaded picture's (see its loader) */
static const Color zero_pal[256];

static void *
blob_intern (const void *data, int len)
{
	/* (len is a multiple of 4 and data is word-aligned: long steps -
	 * a byte loop here cost 3 s when the melee menu loads) */
	const unsigned long *d = data;
	unsigned long h = 2166136261UL;
	Blob *b;
	int i, n = len >> 2;
	for (i = 0; i < n; i++)
		h = ((h << 5) | (h >> 27)) + d[i];
	h ^= h >> 13;
	for (b = blob_tab[h & 63]; b; b = b->next)
		if (b->hash == h && b->len == len)
		{
			const unsigned long *e = BLOB_DATA (b);
			for (i = 0; i < n && e[i] == d[i]; i++)
				;
			if (i == n)
			{
				b->refs++;
				return BLOB_DATA (b);
			}
		}
	b = malloc (sizeof *b + len);
	if (!b)
		return NULL;
	b->hash = h;
	b->len = len;
	b->refs = 1;
	b->next = blob_tab[h & 63];
	blob_tab[h & 63] = b;
	memcpy (BLOB_DATA (b), data, len);
	return BLOB_DATA (b);
}

/* (stage 42) planar_of's last pen check: the answer for these pens (a
 * cmp_cache entry at a pen serial) against these interned pens */
static const unsigned char *pm_pens;
static const void *pm_cp;
static long pm_ps;
static short pm_n;
static char pm_same;

static void
blob_release (const void *data)
{
	Blob *b, **pp;
	if (!data || data == (const void *) zero_pal)
		return;
	b = (Blob *) data - 1;
	if (--b->refs > 0)
		return;
	if (data == pm_cp)
		pm_cp = NULL;	/* (a new blob may come at this address) */
	for (pp = &blob_tab[b->hash & 63]; *pp; pp = &(*pp)->next)
		if (*pp == b)
		{
			*pp = b->next;
			break;
		}
	free (b);
}

/* a canvas's palette: n entries (pal[] must not be read past ncolors) */
static void
set_pal (struct Canvas *c, const Color *pal, int n);


static void
kd_mark (void *t)
{
	((Canvas *) t)->kdirty = 1;
	if ((const Canvas *) t == pkr_c)
		pkr_known = 0;
}

/* (stage 47) zero = 0: the caller writes all of the planes and the mask
 * (the pack's PLN0 / PLN1 / PLNP versions: calloc's clearing was ~3k
 * cycles a ship's frame) */
static int new_planar_zero = 1;
int atari_nopnz;	/* NOPNZ.TST: always cleared */

static Canvas *
new_planar (int w, int h, int withmask)
{
	int wpl = (w + 15) >> 4;
	long np = MUL16 (h, wpl) * 8L, nm = withmask ? np >> 2 : 0;
	Canvas *c;
	if (np + nm <= BLK_MAX && !cv_noblk)
	{
		if (new_planar_zero || atari_nopnz)
			c = calloc (1, sizeof *c + np + nm);
		else if ((c = malloc (sizeof *c + np + nm)) != NULL)
			memset (c, 0, sizeof *c);
		if (!c)
			return NULL;
		c->pl = (unsigned short *) (c + 1);
		c->mask = nm ? (unsigned short *) ((char *) (c + 1) + np) : NULL;
		c->blk = nm ? BLK_PL | BLK_MASK : BLK_PL;
		c->born = ++atari_cv_born;
		c->kind = CV_PLANAR;
		c->w = w;
		c->h = h;
		c->wpl = wpl;
		c->own_mem = 1;
		c->trans = -1;
		c->solid = -1;
		return c;
	}
	c = calloc (1, sizeof *c);
	if (!c)
		return NULL;
	c->born = ++atari_cv_born;
	c->kind = CV_PLANAR;
	c->w = w;
	c->h = h;
	c->wpl = wpl;
	if (new_planar_zero || atari_nopnz)
	{
		c->pl = calloc (MUL16 (h, c->wpl) * 4, 2);
		if (withmask)
			c->mask = calloc (MUL16 (h, c->wpl), 2);
	}
	else
	{
		c->pl = malloc (MUL16 (h, c->wpl) * 8L);
		if (withmask)
			c->mask = malloc (MUL16 (h, c->wpl) * 2L);
	}
	if (!c->pl || (withmask && !c->mask))
		log_add (log_Fatal, "out of memory: planar %dx%d", w, h);
	c->own_mem = 1;
	c->trans = -1;
	c->solid = -1;
	return c;
}

static Canvas *
new_rgb (int w, int h)
{
	Canvas *c = calloc (1, sizeof *c);
	c->born = ++atari_cv_born;
	c->kind = CV_RGB;
	c->w = w;
	c->h = h;
	c->rgb = calloc (MUL16 (w, h), sizeof (Color));
	if (!c->rgb)
		log_add (log_Fatal, "out of memory: rgb %dx%d", w, h);
	c->trans = -1;
	return c;
}

static void
set_pal (Canvas *c, const Color *pal, int n)
{
	const Color *old = c->pal;
	c->pal = blob_intern (pal, n * (int) sizeof (Color));
	c->ncolors = c->pal ? n : 0;
	if (!c->pal)
		log_add (log_Fatal, "out of memory: palette");
	blob_release (old);
}

static inline Color
pal_get (const Canvas *c, int i)
{
	Color z = {0, 0, 0, 0};
	return (unsigned) i < (unsigned) c->ncolors ? c->pal[i] : z;
}

/* (stage 21) zero = 0: the caller writes every index (the AIMG decoder:
 * calloc's clearing was ~0.16 s of a conversation's 286 frames) */
static Canvas *
new_idx_z (int w, int h, int zero)
{
	Canvas *c;
	long n = MUL16 (w, h);
	if (n <= BLK_MAX && !cv_noblk)
	{	/* (stage 43) the indices after the Canvas */
		c = zero ? calloc (1, sizeof *c + n) : malloc (sizeof *c + n);
		if (!c)
			return NULL;
		if (!zero)
			memset (c, 0, sizeof *c);
		c->idx = (unsigned char *) (c + 1);
		c->blk = BLK_IDX;
	}
	else
	{
		c = calloc (1, sizeof *c);
		if (!c)
			return NULL;
		c->idx = zero ? calloc (n, 1) : malloc (n);
	}
	c->kind = CV_IDX;
	c->born = ++atari_cv_born;
	c->w = w;
	c->h = h;
	if (!c->idx && w && h)
	{	/* (stage 17: s08 copied a ship's frame into NULL here) */
		log_add (log_Warning, "out of memory: image %dx%d", w, h);
		free (c);
		return NULL;
	}
	c->pal = (Color *) zero_pal;	/* shared; set_pal replaces it */
	c->ncolors = 256;
	c->trans = -1;
	return c;
}

static Canvas *
new_idx (int w, int h)
{
	return new_idx_z (w, h, 1);
}

/* Pre-shifted small sprites (stars, ion trails, small shots): for each
 * of the 16 pixel offsets and each row, AND masks for the two destination
 * groups, then the 4 plane words of the first and of the second group.
 * astamp.s draws these with 8 word operations a row, far below the
 * BLiTTER's set-up cost for 8 passes. */
#define PRE_POOL 240000L
static long pre_bytes;

/* the canvases that have them (atari_pre_squeeze drops them all when
 * memory runs out: they are an extra) */
#define PRE_REG 1024
static Canvas **pre_reg;
static int pre_n;
/* (stage 42) which arena session made each one (pre_gen[pre_ix]): a full
 * pool gives up the ones made before the current session (hyperspace
 * found 200 KB of the menus' and the IP's sprites in it - its stars got
 * none, and the BLiTTER's 8 passes cost ~4.8k cycles a star v ~1k) */
static unsigned short *pre_gen, pre_cur_gen;
static int pre_old_n;	/* entries made before the current session */
int atari_nopreevict;	/* NOPREEVICT.TST: stage 41's way */
int atari_nopenmemo;	/* NOPENMEMO.TST: planar_of's pen check every time */

static void
drop_pre (Canvas *p)
{
	pre_bytes -= p->h * 320L;
	free (p->pre);
	p->pre = NULL;
	if (pre_reg && p->pre_ix >= 0 && p->pre_ix < pre_n
			&& pre_reg[p->pre_ix] == p)
	{	/* (the last one takes its place) */
		if (pre_gen[p->pre_ix] != pre_cur_gen)
			pre_old_n--;
		Canvas *q = pre_reg[--pre_n];
		pre_reg[p->pre_ix] = q;
		pre_gen[p->pre_ix] = pre_gen[pre_n];
		q->pre_ix = p->pre_ix;
	}
	p->pre_ix = -1;
}

/* memory ran out (amain.c atari_squeeze): drop every pre-shifted copy;
 * nonzero if any was dropped */
int
atari_pre_squeeze (void)
{
	int n = pre_n;
	while (pre_n > 0)
		drop_pre (pre_reg[pre_n - 1]);
	if (n)
		log_add (log_Info, "memory low: %d pre-shifted sprites dropped", n);
	return n;
}

/* room for `need` more bytes and one more entry: drop all pre-shifted
 * copies made in earlier arena sessions (from the top: a drop moves the
 * last entry down into the slot, one already looked at). Their canvases
 * are looked at again (atari_gfx_serial): one drawn again gets its copy
 * back. 1 if there is room now. */
static long pre_evicted;
static int
pre_room (long need)
{
	int i, any = 0;
	if (pre_bytes + need <= PRE_POOL && pre_n < PRE_REG)
		return 1;
	if (atari_nopreevict || !pre_reg || pre_old_n <= 0)
		return 0;	/* (no older ones: not a walk of the list a sprite) */
	/* all of them at once: each round makes every canvas be looked at */
	for (i = pre_n - 1; i >= 0; i--)
		if (pre_gen[i] != pre_cur_gen)
		{
			drop_pre (pre_reg[i]);
			pre_evicted++;
			any = 1;
		}
	if (any)
		atari_gfx_serial++;
	return pre_bytes + need <= PRE_POOL && pre_n < PRE_REG;
}

static void
make_pre (Canvas *p)
{
	unsigned short *o, full;
	int n, y, k;
	/* (stage 17: not for the solar system view - a few sprites a frame;
	 * its copies stayed after the flight, ~38 KB in small blocks, and the
	 * heap later fragmented: s08's ship frames failed to load) */
	if (arena_bg_mode)
		return;
	if (p->pre || p->wpl != 1 || p->h > 16 || p->h < 1)
		return;
	{	/* an extra: not when the heap is getting short (looked at
		 * every 16th time: the free list is long) */
		static int tick, low;
		if (!(tick++ & 15))
			low = atari_heap_free (NULL) < 400 * 1024L;
		if (low)
			return;
	}
	if (!pre_reg)
	{
		pre_reg = malloc (PRE_REG * sizeof *pre_reg);
		pre_gen = malloc (PRE_REG * sizeof *pre_gen);
		if (!pre_gen)
		{
			free (pre_reg);
			pre_reg = NULL;
		}
	}
	if (!pre_reg || !pre_room (p->h * 320L))
		return;
	o = malloc (p->h * 320L);
	if (!o)
		return;
	p->pre = o;
	pre_bytes += p->h * 320L;
	p->pre_ix = (short) pre_n;
	pre_gen[pre_n] = pre_cur_gen;
	pre_reg[pre_n++] = p;
	full = 0xffff << (16 - p->w);
	/* row y of shift n at (n * h + y) * 10 words: ~M (2 words), the 4
	 * planes' high words, then their low words. Each row's five longs
	 * are shifted one bit per n (a shift by n each time cost ~1 s at
	 * start-up) */
	{
		int step = p->h * 10;
		for (y = 0; y < p->h; y++)
		{
			unsigned short m = (p->mask && !p->mask_full) ? p->mask[y] & full
					: full;
			const unsigned short *pl = p->pl + y * 4;
			unsigned long M = (unsigned long) m << 16;
			unsigned long A = (unsigned long) (pl[0] & m) << 16;
			unsigned long B = (unsigned long) (pl[1] & m) << 16;
			unsigned long C = (unsigned long) (pl[2] & m) << 16;
			unsigned long D = (unsigned long) (pl[3] & m) << 16;
			unsigned short *q = o + y * 10;
			for (n = 0; n < 16; n++, q += step)
			{
				q[0] = ~(unsigned short) (M >> 16);
				q[1] = ~(unsigned short) M;
				q[2] = (unsigned short) (A >> 16);
				q[3] = (unsigned short) (B >> 16);
				q[4] = (unsigned short) (C >> 16);
				q[5] = (unsigned short) (D >> 16);
				q[6] = (unsigned short) A;
				q[7] = (unsigned short) B;
				q[8] = (unsigned short) C;
				q[9] = (unsigned short) D;
				M >>= 1; A >>= 1; B >>= 1; C >>= 1; D >>= 1;
			}
		}
	}
	(void) k;
}

/* (stage 38) A second planar version for big pictures across a palette
 * change. The orbit's own pens, the shipyard's, Super Melee's: the status
 * panel's flagship picture (63 x 137, colormapped) and the like were
 * converted again at every switch, ~0.17 s each way (an orbit, the Starmap
 * from an orbit and back). planar_of parks the version of the palette it
 * leaves (with its pens, colormap serial, pen serial) and takes it back
 * when that palette version returns (palette versions: atari_set_palette).
 * IDX pictures of 4096+ pixels without comm bands, dither, picture palette
 * or pre-shifted copies; 4 slots; only with 150 KB of heap free; dropped
 * when the canvas changes (invalidate) or goes (free_canvas), and all of
 * them first when memory runs out (atari_park_squeeze). NOPARK.TST: off.
 * (Stage 45) 8 slots, two versions a canvas (PARK1.TST: one). */
#define NPARK 8	/* (stage 45: was 4) */
static struct
{
	struct Canvas *c, *p;
	long pal, cmap, pserial, age;
	short cmapidx;
	unsigned char *pens;
} park[NPARK];
static int park_next;
static long park_age;
int atari_nopark, atari_park1;
long atari_park_hits, atari_park_puts;
static void free_canvas (Canvas *c);

static void
park_drop (Canvas *c)
{
	int k;
	for (k = 0; k < NPARK; k++)
		if (park[k].c == c)
		{
			Canvas *p = park[k].p;
			park[k].c = NULL;
			park[k].p = NULL;
			blob_release (park[k].pens);
			park[k].pens = NULL;
			free_canvas (p);
		}
}

static void
park_slot_drop (int k)
{
	Canvas *p = park[k].p;
	park[k].c = NULL;
	park[k].p = NULL;
	blob_release (park[k].pens);
	park[k].pens = NULL;
	free_canvas (p);
}

int
atari_park_squeeze (void)
{
	int k, any = 0;
	for (k = 0; k < NPARK; k++)
		if (park[k].c)
		{
			park_drop (park[k].c);
			any = 1;
		}
	return any;
}

/* (stage 44) the colours an index image has, from whoever counted them
 * (plangen.c: the orbit's map), for its next dithered conversion only */
const unsigned char *atari_dith_hint_idx;
unsigned char atari_dith_hint_used[256];
/* (stage 49) and its pen pairs where plangen.c had them from UQM.PAK's
 * _orbt/all (ap_pair_n's k, p1, p2 by palette index), good while the
 * hardware palette is atari_dith_hint_hw; atari_orbt_chk (ORBCHK.TST):
 * the searches too, compared */
unsigned char atari_dith_hint_pr[3][256];
int atari_dith_hint_haspr, atari_orbt_chk;
Color atari_dith_hint_hw[16];
unsigned long atari_dith_hint_sum;	/* the colours the pairs were made
					 * for (a shielded world's map is
					 * tinted after: atari_dith_col_sum) */

/* (stage 49) a hash of the colours of the indices a picture has */
unsigned long
atari_dith_col_sum (const Color *pal, const unsigned char *used, int n)
{
	unsigned long h = 0x811c9dc5UL;
	int i;
	for (i = 0; i < n; i++)
		if (used[i])
			h = ((h << 5) | (h >> 27)) ^ ((unsigned long) i << 24
					| (unsigned long) pal[i].r << 16
					| (unsigned) pal[i].g << 8 | pal[i].b);
	return h;
}

static void
free_canvas (Canvas *c)
{
	if (c && c->pre)
		drop_pre (c);
	if (!c)
		return;
	if (c->kind == CV_IDX)
		park_drop (c);
	if (c->idx && c->idx == atari_dith_hint_idx)
		atari_dith_hint_idx = NULL;	/* (stage 44) */
	if (c->own_mem && !(c->blk & BLK_PL))
		free (c->pl);
	if (!(c->blk & BLK_MASK))
		free (c->mask);
	if (!(c->blk & BLK_IDX))
		free (c->idx);
	blob_release (c->pal);
	free (c->rgb);
	blob_release (c->cache_pens);
	free (c->used);
	free_canvas (c->cache);
	free (c->bands);
	if (c->sparse)
		free (c->sparse);
	free (c);
}

/* planar pixel access */
static inline int
pget (Canvas *c, int x, int y)
{
	unsigned short *p = c->pl + (atari_muls16 (y, c->wpl) + (x >> 4)) * 4;
	unsigned short b = 0x8000 >> (x & 15);
	return ((p[0] & b) ? 1 : 0) | ((p[1] & b) ? 2 : 0) | ((p[2] & b) ? 4 : 0)
			| ((p[3] & b) ? 8 : 0);
}

static inline void
pset (Canvas *c, int x, int y, int col)
{
	c->solid = -1;
	unsigned short *p = c->pl + (MUL16 (y, c->wpl) + (x >> 4)) * 4;
	unsigned short b = 0x8000 >> (x & 15), nb = ~b;
	p[0] = (col & 1) ? (p[0] | b) : (p[0] & nb);
	p[1] = (col & 2) ? (p[1] | b) : (p[1] & nb);
	p[2] = (col & 4) ? (p[2] | b) : (p[2] & nb);
	p[3] = (col & 8) ? (p[3] | b) : (p[3] & nb);
	if (c->mask)
		c->mask[MUL16 (y, c->wpl) + (x >> 4)] |= b;
}

static inline int
mget (Canvas *c, int x, int y)
{
	if (!c->mask)
		return 1;
	return (c->mask[MUL16 (y, c->wpl) + (x >> 4)] >> (15 - (x & 15))) & 1;
}

/* effective clip of a target canvas */
/* ---- partial redraws (setup menus, widgets.c)
 * Probe mode: draws to the main screen are not carried out; their
 * parameters go into a hash and their rows into up to 3 row intervals,
 * so a widget's appearance can be compared with what is on the screen.
 * Band: draws to the main screen are clipped to rows [y0, y1). */
int atari_probe;
static unsigned long probe_h;
static short probe_iv[3][2];
static int probe_n;
static int band_y0, band_y1 = 32767;

void
atari_set_band (int y0, int y1)
{
	band_y0 = y0;
	band_y1 = y1;
}

void
atari_probe_note (unsigned long v, int y0, int y1)
{
	int i;
	probe_h = (((probe_h << 5) | (probe_h >> 27)) ^ v) + (probe_h >> 11) + 1;
	if (y1 <= y0)
		return;
	if (y0 < 0) y0 = 0;
	if (y1 > 240) y1 = 240;
	for (i = 0; i < probe_n; i++)
		if (y0 <= probe_iv[i][1] + 2 && y1 + 2 >= probe_iv[i][0])
			break;
	if (i == probe_n && probe_n < 3)
	{
		probe_iv[i][0] = y0;
		probe_iv[i][1] = y1;
		probe_n++;
		return;
	}
	if (i == probe_n)
		i = probe_n - 1;
	if (y0 < probe_iv[i][0]) probe_iv[i][0] = y0;
	if (y1 > probe_iv[i][1]) probe_iv[i][1] = y1;
}

void
atari_probe_begin (void)
{
	atari_probe = 1;
	probe_h = 0;
	probe_n = 0;
}

unsigned long
atari_probe_end (short *iv, char *n)
{
	atari_probe = 0;
	memcpy (iv, probe_iv, sizeof probe_iv);
	*n = probe_n;
	return probe_h;
}

/* in probe mode a draw to the main screen is only noted */
#define PROBE(t, kind, a, b, c, d, y0, y1, onret) \
	if (atari_probe && (Canvas *) (t) == mainc) \
	{ \
		atari_probe_note ((unsigned long) (kind) ^ ((unsigned long) (a) << 8), \
				0, 0); \
		atari_probe_note ((unsigned long) (b), 0, 0); \
		atari_probe_note ((unsigned long) (c), 0, 0); \
		atari_probe_note ((unsigned long) (d), (y0), (y1)); \
		onret; \
	}

#define PROBING(t) (atari_probe && (Canvas *) (t) == mainc)

static void
get_clip (Canvas *c, int *x0, int *y0, int *x1, int *y1)
{
	*x0 = 0; *y0 = 0; *x1 = c->w; *y1 = c->h;
	if (c->has_clip)
	{
		int cx0 = c->clip.corner.x, cy0 = c->clip.corner.y;
		int cx1 = cx0 + c->clip.extent.width, cy1 = cy0 + c->clip.extent.height;
		if (cx0 > *x0) *x0 = cx0;
		if (cy0 > *y0) *y0 = cy0;
		if (cx1 < *x1) *x1 = cx1;
		if (cy1 < *y1) *y1 = cy1;
	}
	if (c == mainc)
	{	/* partial menu redraws: only rows [band_y0, band_y1) */
		if (band_y0 > *y0) *y0 = band_y0;
		if (band_y1 < *y1) *y1 = band_y1;
	}
}

/* pens of a colormap, cached per (index, version, palette); (stage 19)
 * the "version" is the map's ste_serial: pens come from the top 4 bits of
 * each gun, so a transform step the STE cannot show keeps them (and every
 * image cache made with them: cache_cmap) */
static struct { long ver, palver, pserial; unsigned char pens[256]; }
		cmp_cache[256];
static long pserial_next = 1;

int atari_quasi;	/* (stage 23) hyper.c: in QuasiSpace (NOQUASI.TST: 0) */
static UBYTE cmp_quasi[256];
static const unsigned char *
cmap_pens (TFB_ColorMap *cmap)
{
	int i, k = cmap->index & 255;
	if (cmp_cache[k].ver != cmap->ste_serial
			|| cmp_cache[k].palver != atari_pal_version
			|| cmp_quasi[k] != (UBYTE) atari_quasi)
	{
		Color cols[256];
		cmp_quasi[k] = (UBYTE) atari_quasi;
		int changed = cmp_cache[k].palver != atari_pal_version;
		GetColorMapColors (cols, cmap);
		for (i = 0; i < 256; i++)
		{
			int pn;
			if (atari_quasi && cols[i].r < 64 && cols[i].b < 64
					&& cols[i].g > cols[i].r)
			{	/* (stage 23) QuasiSpace: everything is a green on bright
				 * green, and the 16 pens have two greens - the flagship
				 * took the background's. A steeper curve: only the
				 * brightest stay the background's pen, then dark green,
				 * then black. */
				Color q = cols[i];
				q.g = (UBYTE) (MUL16 (q.g, q.g) >> 8);
				q.r >>= 1;
				q.b >>= 1;
				pn = pen (q);
			}
			else
				pn = pen (cols[i]);
			if (cmp_cache[k].pens[i] != pn)
			{
				cmp_cache[k].pens[i] = pn;
				changed = 1;
			}
		}
		/* the serial only moves when the pens really changed */
		if (changed || !cmp_cache[k].pserial)
			cmp_cache[k].pserial = pserial_next++;
		cmp_cache[k].ver = cmap->ste_serial;
		cmp_cache[k].palver = atari_pal_version;
	}
	return cmp_cache[k].pens;
}

/* Build/refresh the planar cache of an IDX or RGB canvas. cmap may be
 * NULL. Returns the planar canvas to draw. */
int atari_c2plog;	/* C2PLOG.TST: log large conversions */

/* SDL's colour key on a planar canvas (SetTransparentColor; the credits'
 * text frames are cleared to the key colour, then written on): drawn
 * somewhere, it is its cache - the planes without the key pen's pixels,
 * and a mask - rebuilt after any write into the canvas (kdirty) */
int atari_nopkasm;	/* (stage 47) NOPKASM.TST: pkey_canvas's C loop */

int atari_notrasm;	/* NOTRASM.TST: atari_text_char_trace's C loop */
static Canvas *
pkey_canvas (Canvas *c)
{
	int k = c->pkey - 1, y, g;
	unsigned short last = (c->w & 15) ? (unsigned short)
			(0xffff << (16 - (c->w & 15))) : 0xffff;
	const unsigned short *p = c->pl;
	unsigned short *q, *m;
	Canvas *o = c->cache;
	if (o && !c->kdirty)
		return o;
	if (!o)
	{
		o = c->cache = new_planar (c->w, c->h, 1);
		if (!o || !o->pl || !o->mask)
			return c;
		if (c == pkr_c)
			pkr_oy0 = pkr_oy1 = 0;	/* (calloc'ed) */
	}
	q = o->pl;
	m = o->mask;
	if (!atari_nopkasm)
	{	/* (stage 47) the loop in assembler: ~1/3 of the cycles */
		extern void apkey (const unsigned short *, unsigned short *,
				unsigned short *, long, long, unsigned long, unsigned long,
				long);
		int y0 = 0, y1 = c->h;
		if (c == pkr_c && pkr_known && !atari_nopkrows)
		{	/* (stage 47) the rows written since the canvas was all key;
			 * the masked version's other rows that are not zero cleared */
			int r;
			y0 = pkr_ky0 < 0 ? 0 : pkr_ky0;
			y1 = pkr_ky1 > c->h ? c->h : pkr_ky1;
			if (y1 < y0)
				y1 = y0;
			for (r = pkr_oy0; r < pkr_oy1; r++)
				if (r < y0 || r >= y1)
				{
					memset (q + MUL16 (r, c->wpl) * 4, 0, c->wpl * 8);
					memset (m + MUL16 (r, c->wpl), 0, c->wpl * 2);
				}
		}
		if (c == pkr_c)
		{
			pkr_oy0 = y0;
			pkr_oy1 = y1;
		}
		p += MUL16 (y0, c->wpl) * 4;
		q += MUL16 (y0, c->wpl) * 4;
		m += MUL16 (y0, c->wpl);
		apkey (p, q, m, y1 - y0, c->wpl,
				((k & 1) ? 0 : 0xffff0000UL) | ((k & 2) ? 0 : 0xffff),
				((k & 4) ? 0 : 0xffff0000UL) | ((k & 8) ? 0 : 0xffff), last);
	}
	else if ((c == pkr_c && ((pkr_oy0 = 0), (pkr_oy1 = c->h))) || 1)
	for (y = 0; y < c->h; y++)
		for (g = 0; g < c->wpl; g++, p += 4, q += 4)
		{
			unsigned short eq = ((k & 1) ? p[0] : ~p[0])
					& ((k & 2) ? p[1] : ~p[1])
					& ((k & 4) ? p[2] : ~p[2])
					& ((k & 8) ? p[3] : ~p[3]);
			unsigned short mk = (unsigned short) ~eq
					& (g == c->wpl - 1 ? last : 0xffff);
			*m++ = mk;
			q[0] = p[0] & mk;
			q[1] = p[1] & mk;
			q[2] = p[2] & mk;
			q[3] = p[3] & mk;
		}
	o->mask_full = 0;
	o->solid = -1;
	if (o->pre)
		drop_pre (o);
	c->kdirty = 0;
	return o;
}

extern void adither_c2p (const unsigned char *src, unsigned short *pl,
		long groups, const unsigned long *ptab, const unsigned char *t4);
int dith_noasm;		/* (stage 33) NODITHASM.TST: the C loop */
int dith_nomemo;	/* NODITHMEMO.TST: the pairs searched every time */
int dith_allcols;	/* (stage 44) NODITHUSED.TST: pairs for every palette colour */


/* (stage 38) An IDX picture's conversion in one c2p call: its rows,
 * padded to whole 16-pixel groups (with the transparent index, or 0 for
 * an opaque picture: those bits cleared after), are the planar canvas's
 * groups in order (row 0's, row 1's ...) - c2p_row's output for h x wpl
 * groups. A width of whole groups needs no copy. The per-row loop cost a
 * c2p call and two __mulsi3 a row (~3k cycles a row of a small picture:
 * hyperspace's 343 star frames at each entry, explosions, planets).
 * Pictures up to 4 KB padded; else the loop. NOC2P1.TST: always the loop;
 * C2P1CHK.TST: the loop too, compared (UQM.LOG at exit). */
static unsigned char c2p1_buf[4096];
int c2p1_off, c2p1_chk;
long atari_c2p1_n, atari_c2p1_bad;

static int
c2p_whole (Canvas *c, Canvas *p)
{
	int rem = c->w & 15, wpl = p->wpl, h = c->h, y, op;
	long gb = (long) wpl << 4, ng = MUL16 (h, wpl);
	const unsigned char *src = c->idx;
	unsigned short keep = (unsigned short) (0xffff << (16 - rem));
	op = c->trans < 0 && !atari_noastamp;
	if (!src || ng <= 0 || c->trans >= 256)
		return 0;	/* (an index past 255 cannot pad: the loop) */
	if (rem)
	{
		unsigned char *d = c2p1_buf, pad;
		int w = c->w, x;
		if (gb * h > (long) sizeof c2p1_buf)
			return 0;
		pad = c->trans >= 0 ? (unsigned char) c->trans : 0;
		for (y = h; --y >= 0; )
		{
			for (x = w; --x >= 0; )
				*d++ = *src++;
			for (x = (int) gb - w; --x >= 0; )
				*d++ = pad;
		}
		src = c2p1_buf;
	}
	if (op)
	{
		c2p_row_op (src, p->pl, ng, c2p_ptab);
		memset (p->mask, 0xff, ng * 2);
		if (rem)
		{	/* the padding's bits (opaque: pen 0 there) */
			unsigned short *d = p->pl + (wpl - 1) * 4, *m = p->mask + wpl - 1;
			for (y = h; --y >= 0; d += wpl * 4, m += wpl)
			{
				d[0] &= keep;
				d[1] &= keep;
				d[2] &= keep;
				d[3] &= keep;
				*m = keep;
			}
		}
	}
	else
		c2p_row (src, p->pl, p->mask, ng, c2p_ptab, c2p_mtab);
	atari_c2p1_n++;
	return 1;
}

/* C2P1CHK.TST: the same picture by the per-row loop, compared */
static void
c2p1_check (Canvas *c, Canvas *p)
{
	int full = c->w >> 4, rem = c->w & 15, y;
	unsigned short keep = 0xffff << (16 - rem);
	int op = c->trans < 0 && !atari_noastamp;
	long n = MUL16 (p->h, p->wpl);
	unsigned short *pl = malloc (n * 8), *mk = malloc (n * 2);
	if (!pl || !mk)
	{
		free (pl);
		free (mk);
		return;
	}
	for (y = 0; y < c->h; y++)
	{
		const unsigned char *s = c->idx + MUL16 (y, c->w);
		unsigned short *d = pl + MUL16 (y, p->wpl) * 4;
		unsigned short *m = mk + MUL16 (y, p->wpl);
		if (full && op)
		{
			c2p_row_op (s, d, full, c2p_ptab);
			memset (m, 0xff, full * 2);
		}
		else if (full)
			c2p_row (s, d, m, full, c2p_ptab, c2p_mtab);
		if (rem)
		{
			unsigned char t[16];
			memcpy (t, s + (full << 4), rem);
			memset (t + rem, 0, 16 - rem);
			d += full * 4;
			m += full;
			c2p_row (t, d, m, 1, c2p_ptab, c2p_mtab);
			d[0] &= keep;
			d[1] &= keep;
			d[2] &= keep;
			d[3] &= keep;
			m[0] &= keep;
		}
	}
	if (memcmp (pl, p->pl, n * 8) || memcmp (mk, p->mask, n * 2))
		atari_c2p1_bad++;
	free (pl);
	free (mk);
}

/* the indices an IDX picture has (once: c->used, c->nused) */
static void
idx_used (Canvas *c)
{
	unsigned char seen[256];
	long k, n = MUL16 (c->w, c->h);
	int i;
	memset (seen, 0, sizeof seen);
	for (k = 0; k < n; k++)
		seen[c->idx[k]] = 1;
	if (c->trans >= 0)
		seen[c->trans & 255] = 0;
	c->nused = 0;
	for (i = 0; i < 256; i++)
		if (seen[i])
			seen[c->nused++] = i;	/* (i >= nused: in place) */
	c->used = malloc (c->nused ? c->nused : 1);
	if (c->used)
		memcpy (c->used, seen, c->nused);
}

static Canvas *
planar_of (Canvas *c, TFB_ColorMap *cmap)
{
	Canvas *p;
	long cmv = cmap ? cmap->ste_serial : -1;
	int x, y;

	if (c->kind == CV_PLANAR)
		return c->pkey ? pkey_canvas (c) : c;
again:
	p = c->cache;
	if (p && c->preplanar && !cmap && c->spal)
		return p;	/* pens = indices: whatever the palette */
	if (p && c->cache_pal == atari_pal_version && c->cache_cmap == cmv
			&& (!cmap || c->cache_cmapidx == cmap->index))
		return p;
	if (p && cmap && c->cache_pal == atari_pal_version
			&& c->cache_cmapidx == cmap->index && c->cache_pserial)
	{	/* new colormap version: same pens as when the cache was built? */
		cmap_pens (cmap);
		if (cmp_cache[cmap->index & 255].pserial == c->cache_pserial)
		{
			c->cache_cmap = cmv;
			return p;
		}
	}
	if (p && p->w != c->w)
	{	/* a comm-band version made wider for its screen alignment */
		free_canvas (p);
		p = c->cache = NULL;
		c->bc_ser = 0;
		c->bc_xo = 0;
	}
	if (p && c->kind == CV_IDX && c->cache_pal != atari_pal_version
			&& c->cache_pal != -1 && !atari_nopark && !c->bc_ser && !p->pre
			&& !c->spal && !c->dither && !c->penidx && !c->preplanar
			&& MUL16 (c->w, c->h) >= 4096)
	{	/* (stage 38) another palette: its version parked, or park this */
		int k, k2 = -1, n = 0;
		for (k = 0; k < NPARK; k++)
			if (park[k].c == c)
			{
				if (park[k].pal == atari_pal_version)
					break;
				n++;
				if (k2 < 0 || park[k].age < park[k2].age)
					k2 = k;
			}
		if (k < NPARK)
		{	/* the palette came back: swap the two versions */
			park[k].age = ++park_age;
			Canvas *q = park[k].p;
			long pl = park[k].pal, cm = park[k].cmap, ps = park[k].pserial;
			short ci = park[k].cmapidx;
			unsigned char *pn = park[k].pens;
			park[k].p = p;
			park[k].pal = c->cache_pal;
			park[k].cmap = c->cache_cmap;
			park[k].pserial = c->cache_pserial;
			park[k].cmapidx = c->cache_cmapidx;
			park[k].pens = c->cache_pens;
			c->cache = q;
			c->cache_pal = pl;
			c->cache_cmap = cm;
			c->cache_pserial = ps;
			c->cache_cmapidx = ci;
			c->cache_pens = pn;
			c->ok_serial = 0;
			atari_park_hits++;
			goto again;
		}
		if (atari_heap_free (NULL) >= 150 * 1024L)
		{
			if (n >= (atari_park1 ? 1 : 2))
			{	/* (stage 45: a canvas keeps two other versions - the
				 * starbase, the outfit's palette and back - stage 38
				 * kept one; PARK1.TST: one) the oldest goes */
				k = k2;
				free_canvas (park[k].p);
				blob_release (park[k].pens);
			}
			else
			{
				k = park_next;
				park_next = (park_next + 1) & (NPARK - 1);
				if (park[k].c)
					park_slot_drop (k);
			}
			park[k].age = ++park_age;
			park[k].c = c;
			park[k].p = p;
			park[k].pal = c->cache_pal;
			park[k].cmap = c->cache_cmap;
			park[k].pserial = c->cache_pserial;
			park[k].cmapidx = c->cache_cmapidx;
			park[k].pens = c->cache_pens;
			c->cache = NULL;
			c->cache_pens = NULL;
			c->ok_serial = 0;
			p = NULL;
			atari_park_puts++;
		}
	}
	if (!p)
	{
		p = new_planar (c->w, c->h, 1);
		c->cache = p;
	}
	if (c->kind == CV_IDX && p && c->cache_pal == atari_pal_version
			&& c->cache_pens)
	{	/* colormap changed: rebuild only if the pens actually differ */
		const unsigned char *pens = cmap ? cmap_pens (cmap) : NULL;
		int i, same = 1;
		if (pens && !c->used)
		{	/* all of the palette's pens the same: no need to know which
			 * indices are used (that scan of every pixel was ~0.3 s of a
			 * ship's load once its planar versions came from the pack) */
			/* (stage 42) a ship's frames share the palette (interned
			 * cache_pens) and the colormap: the last answer again
			 * (memcmp of up to 256 bytes ~2.5k cycles, 168 images a
			 * ship's load). pserial moves when the pens change. */
			long ps = cmp_cache[cmap->index & 255].pserial;
			if (atari_nopenmemo || pens != pm_pens || ps != pm_ps
					|| c->cache_pens != pm_cp || c->ncolors != pm_n)
			{
				pm_same = !memcmp (pens, c->cache_pens, c->ncolors);
				pm_pens = pens;
				pm_ps = ps;
				pm_cp = c->cache_pens;
				pm_n = c->ncolors;
			}
			if (pm_same)
			{
				c->cache_cmap = cmv;
				c->cache_cmapidx = cmap->index;
				c->cache_pserial = cmp_cache[cmap->index & 255].pserial;
				return p;
			}
		}
		if (pens && !c->used)
			idx_used (c);	/* the indices it actually uses (once) */
		if (pens && c->used)
		{
			const unsigned char *u = c->used;
			for (i = c->nused; --i >= 0; u++)
				if (pens[*u] != c->cache_pens[*u])
				{
					same = 0;
					break;
				}
		}
		else if (pens)
		{
			for (i = 0; i < c->ncolors; i++)
				if (pens[i] != c->cache_pens[i])
				{
					same = 0;
					break;
				}
		}
		else
			same = 0;
		if (same)
		{
			c->cache_cmap = cmv;
			c->cache_cmapidx = cmap->index;
			c->cache_pserial = cmp_cache[cmap->index & 255].pserial;
			return p;
		}
	}
	atari_stat_rebuild++;
	c->bc_ser = 0;
	if (atari_c2plog && MUL16 (c->w, c->h) >= 8000)
		log_add (log_Info, "c2p %dx%d kind %d spal %d cmap %d (t %ld)", c->w, c->h,
				c->kind, c->spal, cmap ? cmap->index : -1, *(volatile long *) 0x4baL);
	if (p->pre)
		drop_pre (p);
	p->solid = -1;
	if (c->kind != CV_IDX)
	{	/* (IDX: every word of every row is written below) */
		memset (p->pl, 0, MUL16 (p->h, p->wpl) * 8);
		memset (p->mask, 0, MUL16 (p->h, p->wpl) * 2);
	}
	if (c->kind == CV_IDX)
	{
		unsigned char pens[256];
		int i;
		if (cmap)
			memcpy (pens, cmap_pens (cmap), 256);
		else
		{
			memset (pens, 0, 256);
			for (i = 0; i < c->ncolors; i++)
				pens[i] = (c->spal || c->penidx || c->dither)
						? i & 15 : pen (c->pal[i]);
		}
		{	/* with a colormap the pens are known by (index, pen serial):
			 * the last interned table is kept for the next image (a
			 * ship's frames all come here with the same one) */
			static const void *memo;
			static long memo_idx = -1, memo_ser;
			const void *oldp = c->cache_pens;
			long ser = cmap ? cmp_cache[cmap->index & 255].pserial : 0;
			if (cmap && ser && memo && memo_idx == cmap->index
					&& memo_ser == ser)
			{
				((Blob *) memo - 1)->refs++;
				c->cache_pens = memo;
			}
			else
			{
				c->cache_pens = blob_intern (pens, 256);
				if (cmap && ser && c->cache_pens)
				{
					blob_release (memo);
					memo = c->cache_pens;
					((Blob *) memo - 1)->refs++;
					memo_idx = cmap->index;
					memo_ser = ser;
				}
			}
			blob_release (oldp);
		}
		{	/* lookup tables for c2p_row (ablit.s), a few kept: keyed by
			 * the colormap pens' serial (0 = compare the pens) and the
			 * transparent index */
			static struct { long key; short trans, used; unsigned char pens[256];
					unsigned long ptab[256]; unsigned char mtab[1024]; } tc[4];
			static int tc_next;
			static const unsigned long pen4[16] = {
				0, 0x01000000UL, 0x10000UL, 0x01010000UL,
				0x100UL, 0x01000100UL, 0x10100UL, 0x01010100UL,
				1UL, 0x01000001UL, 0x10001UL, 0x01010001UL,
				0x101UL, 0x01000101UL, 0x10101UL, 0x01010101UL };
			long key = cmap ? cmp_cache[cmap->index & 255].pserial : 0;
			int e;
			for (e = 0; e < 4; e++)
				if (tc[e].used && tc[e].trans == c->trans && tc[e].key == key
						&& (key || !memcmp (tc[e].pens, pens, 256)))
					break;
			if (e == 4)
			{
				e = tc_next;
				tc_next = (tc_next + 1) & 3;
				memcpy (tc[e].pens, pens, 256);
				for (i = 0; i < 256; i++)
				{
					tc[e].ptab[i] = pen4[pens[i] & 15];
					tc[e].mtab[i * 4] = 1;
				}
				if (c->trans >= 0 && c->trans < 256)
				{
					tc[e].ptab[c->trans] = 0;
					tc[e].mtab[c->trans * 4] = 0;
				}
				tc[e].key = key;
				tc[e].trans = c->trans;
				tc[e].used = 1;
			}
			c2p_ptab = tc[e].ptab;
			c2p_mtab = tc[e].mtab;
		}
		if (c->dither && !cmap && c->w <= 1024)
		{	/* each row's pixels -> two pens and a 4x4 ordered dither
			 * between them, then the pens through the table (pens of
			 * this canvas are 0..15 = themselves: dither keeps them) */
			static const unsigned char bay[4][4] = { {0, 8, 2, 10},
					{12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5} };
			unsigned char dp1[256], dp2[256], dk[256], *tmp;
			int full = c->w >> 4, rem = c->w & 15, ng = full + (rem != 0),
					i, x;
			unsigned short keep = rem ? 0xffff << (16 - rem) : 0xffff;
			tmp = malloc (ng * 16);
			if (!tmp)
				goto plain;
			{	/* (stage 33) the pairs of the last palette drawn (the
				 * orbit's map is drawn again and again in one palette;
				 * 128 searches were ~0.3 s each time) */
				static Color mpal[256];
				static unsigned char mp1[256], mp2[256], mk[256], mdone[256];
				static int mn = -1;
				static long mver;
				int nc = c->ncolors < 256 ? c->ncolors : 256;
				if (!(nc == mn && mver == atari_pal_version && !dith_nomemo
						&& !memcmp (mpal, c->pal, nc * sizeof (Color))))
				{	/* another palette: nothing known */
					memset (mdone, 0, sizeof mdone);
					memset (mk, 0, 256);
					memset (mp1, 0, 256);
					memset (mp2, 0, 256);
					memcpy (mpal, c->pal, nc * sizeof (Color));
					mn = nc;
					mver = atari_pal_version;
				}
				{	/* (stage 44) only the colours the image has (amark):
					 * an orbit's map has 19-96 of its 128 (~13k cycles a
					 * search); NODITHUSED.TST: all */
					unsigned char used[256];
					Color todo[256];
					unsigned char ti[256], tk[256], t1[256], t2[256];
					int nt = 0;
					if (dith_allcols)
						memset (used, 1, sizeof used);
					else if (c->idx == atari_dith_hint_idx)
					{	/* plangen.c counted them already (once) */
						memcpy (used, atari_dith_hint_used, sizeof used);
						atari_dith_hint_idx = NULL;
						if (atari_dith_hint_haspr && !memcmp (atari_dith_hint_hw,
								atari_pal, sizeof atari_dith_hint_hw)
								&& atari_dith_col_sum (c->pal, used, nc)
								== atari_dith_hint_sum)
						{	/* (stage 49) and their pairs */
							int bad = 0;
							for (i = 0; i < nc; i++)
								if (used[i] && !mdone[i])
								{
									if (atari_orbt_chk)
									{
										extern void ap_pair_n (const Color *,
												int, int (*) (int, int, int),
												const Color *, unsigned char *,
												unsigned char *,
												unsigned char *);
										unsigned char q[3];
										ap_pair_n (&c->pal[i], 1, atari_pen_of,
												atari_pal, q, q + 1, q + 2);
										bad += q[0] != atari_dith_hint_pr[0][i]
												|| q[1] != atari_dith_hint_pr[1][i]
												|| q[2] != atari_dith_hint_pr[2][i];
									}
									mk[i] = atari_dith_hint_pr[0][i];
									mp1[i] = atari_dith_hint_pr[1][i];
									mp2[i] = atari_dith_hint_pr[2][i];
									mdone[i] = 1;
								}
							if (atari_orbt_chk)
								log_add (log_Info, "orbit table check: map "
										"pairs %d differ", bad);
						}
						atari_dith_hint_haspr = 0;
					}
					else
					{
						memset (used, 0, sizeof used);
						amark (c->idx, (long) MUL16 (c->w, c->h), used);
					}
					for (i = 0; i < nc; i++)
						if (used[i] && !mdone[i])
						{
							todo[nt] = c->pal[i];
							ti[nt++] = (unsigned char) i;
						}
					if (nt)
					{
						if (!dith_noasm)
						{	/* (the same pairs, one pair table: aplanet.c) */
							extern void ap_pair_n (const Color *, int,
									int (*) (int, int, int), const Color *,
									unsigned char *, unsigned char *,
									unsigned char *);
							ap_pair_n (todo, nt, atari_pen_of, atari_pal, tk,
									t1, t2);
						}
						else
						for (i = 0; i < nt; i++)
						{
							int a, b2;
							tk[i] = (unsigned char) ap_pair (todo[i].r,
									todo[i].g, todo[i].b, atari_pen_of,
									atari_pal, &a, &b2);
							t1[i] = (unsigned char) a;
							t2[i] = (unsigned char) b2;
						}
						for (i = 0; i < nt; i++)
						{
							mk[ti[i]] = tk[i];
							mp1[ti[i]] = t1[i];
							mp2[ti[i]] = t2[i];
							mdone[ti[i]] = 1;
						}
					}
				}
				memcpy (dk, mk, 256);
				memcpy (dp1, mp1, 256);
				memcpy (dp2, mp2, 256);
			}
			memset (tmp, 0, ng * 16);
			if (c->trans < 0 && !dith_noasm)
			{	/* (stage 33) the dither in the c2p (astamp.s
				 * adither_c2p): per row its 4 column phases' tables */
				unsigned char *t16 = malloc (16 * 256);
				if (t16)
				{
					int ph, v;
					for (ph = 0; ph < 16; ph++)
					{
						unsigned char lim = bay[ph >> 2][ph & 3];
						unsigned char *t = t16 + ph * 256;
						for (v = 0; v < 256; v++)
							t[v] = (unsigned char) ((lim < dk[v] ? dp2[v]
									: dp1[v]) << 2);
					}
					for (y = 0; y < c->h; y++)
					{
						const unsigned char *s = c->idx + MUL16 (y, c->w);
						unsigned short *d = p->pl + MUL16 (y, p->wpl) * 4;
						unsigned short *m = p->mask + MUL16 (y, p->wpl);
						if (rem && y == c->h - 1)
						{	/* (the last row: not past the image's end) */
							memcpy (tmp, s, c->w);
							s = tmp;
						}
						adither_c2p (s, d, ng, c2p_ptab, t16 + (y & 3) * 1024);
						memset (m, 0xff, ng * 2);
						d += (ng - 1) * 4;
						m[ng - 1] &= keep;
						d[0] &= keep;
						d[1] &= keep;
						d[2] &= keep;
						d[3] &= keep;
					}
					free (t16);
					free (tmp);
					goto dith_done;
				}
			}
			for (y = 0; y < c->h; y++)
			{
				const unsigned char *s = c->idx + MUL16 (y, c->w),
						*by = bay[y & 3];
				unsigned short *d = p->pl + MUL16 (y, p->wpl) * 4;
				unsigned short *m = p->mask + MUL16 (y, p->wpl);
				for (x = 0; x < c->w; x++)
				{
					int v = s[x];
					tmp[x] = by[x & 3] < dk[v] ? dp2[v] : dp1[v];
				}
				memset (m, 0xff, ng * 2);
				if (c->trans >= 0)
				{	/* (stage 24) a transparent index: pen 0, mask off */
					for (x = 0; x < c->w; x++)
						if (s[x] == c->trans)
						{
							tmp[x] = 0;
							m[x >> 4] &= ~(0x8000 >> (x & 15));
						}
				}
				c2p_row_op (tmp, d, ng, c2p_ptab);
				d += (ng - 1) * 4;
				m[ng - 1] &= keep;
				d[0] &= keep;
				d[1] &= keep;
				d[2] &= keep;
				d[3] &= keep;
			}
			free (tmp);
		dith_done:
			;
		}
		else
	plain:
		if (!c2p1_off && c2p_whole (c, p))
		{	/* (stage 38) whole picture in one c2p call */
			if (c2p1_chk)
				c2p1_check (c, p);
		}
		else
		{
			int full = c->w >> 4, rem = c->w & 15;
			unsigned short keep = 0xffff << (16 - rem);
			int op = c->trans < 0 && !atari_noastamp;
			for (y = 0; y < c->h; y++)
			{
				const unsigned char *s = c->idx + MUL16 (y, c->w);
				unsigned short *d = p->pl + MUL16 (y, p->wpl) * 4;
				unsigned short *m = p->mask + MUL16 (y, p->wpl);
				if (rem && MUL16 (c->h - y, c->w) >= (full + 1) * 16)
				{	/* the partial last group straight from the row: the
					 * bytes past its end are the next rows' (inside the
					 * image), their bits are cleared after (was a padded
					 * copy and a second call per row) */
					if (op)
					{
						c2p_row_op (s, d, full + 1, c2p_ptab);
						memset (m, 0xff, full * 2);
						m[full] = keep;
					}
					else
					{
						c2p_row (s, d, m, full + 1, c2p_ptab, c2p_mtab);
						m[full] &= keep;
					}
					d += full * 4;
					d[0] &= keep;
					d[1] &= keep;
					d[2] &= keep;
					d[3] &= keep;
					continue;
				}
				if (full && op)
				{	/* opaque image: no mask lane */
					c2p_row_op (s, d, full, c2p_ptab);
					memset (m, 0xff, full * 2);
				}
				else if (full)
					c2p_row (s, d, m, full, c2p_ptab, c2p_mtab);
				if (rem)
				{	/* the last group through a padded copy */
					unsigned char t[16];
					memcpy (t, s + (full << 4), rem);
					memset (t + rem, 0, 16 - rem);
					d += full * 4;
					m += full;
					c2p_row (t, d, m, 1, c2p_ptab, c2p_mtab);
					d[0] &= keep;
					d[1] &= keep;
					d[2] &= keep;
					d[3] &= keep;
					m[0] &= keep;
				}
			}
		}
	}
	else
	{
		for (y = 0; y < c->h; y++)
		{
			const Color *s = c->rgb + MUL16 (y, c->w);
			for (x = 0; x < c->w; x++)
			{
				if (s[x].a < 128)
					continue;
				if (c->rgbkey && s[x].r == c->key.r && s[x].g == c->key.g
						&& s[x].b == c->key.b)
					continue;
				pset (p, x, y, pen (s[x]));
			}
		}
	}
	{	/* fully opaque? then blits can skip the mask */
		unsigned short last = (p->w & 15) ? (unsigned short)
				(0xffff << (16 - (p->w & 15))) : 0xffff;
		const unsigned short *m = p->mask;
		int r, k;
		p->mask_full = 1;
		for (r = 0; r < p->h && p->mask_full; r++)
		{
			for (k = 1; k < p->wpl; k++)
				if (*m++ != 0xffff)
					p->mask_full = 0;
			if (*m++ != last)
				p->mask_full = 0;
		}
	}
	c->cache_pal = atari_pal_version;
	c->cache_cmap = cmv;
	c->cache_cmapidx = cmap ? cmap->index : -1;
	c->cache_pserial = cmap ? cmp_cache[cmap->index & 255].pserial : 0;
	return p;
}

static void
invalidate (Canvas *c)
{
	c->born = ++atari_cv_born;	/* (stage 45) another picture now */
	if (c->kind == CV_IDX)
		park_drop (c);
	c->preplanar = 0;
	if (c->cache)
		c->cache_pal = -1;
	c->ok_serial = 0;
}

/* ------------------------------------------------------------ comm bands
 * (stage 12) The alien window of the comm screen in many more colours:
 * Timer B splits every H lines (hw.s cb_split) give each band of the
 * window its own colours for the pens the frame, the status panel and the
 * subtitles do not use on those lines. tools/commfit.py fits each race
 * offline (_comm/<race> in UQM.PAK): per band the palette entries present
 * there (of colormap 10, 11) and a greedy medoid order - rep 0, rep 1 ...,
 * with the members each one takes over. Here: the free pens of a band take
 * the first n reps; a free pen shows its rep's colour in the *current*
 * colormap, so the comm screen's colormap animations and fades only
 * rewrite the band palettes - the frames keep their pens, no redraw.
 * Alien frames (IDX, drawn with colormap 10/11 into the window) convert
 * through the band of each row (cb_planar); anything else drawn there
 * keeps the default pens, which are left alone where they are needed. */
#define CB_MAXB 32
typedef struct { long off; short line, next; unsigned short col[16]; } CbEnt;
_Static_assert (sizeof (CbEnt) == 40, "CbEnt (hw.s CB_SIZE)");
extern void * volatile hw_cb_pend, * volatile hw_cb_active;
extern volatile long hw_cb_late, hw_cb_splits;
static struct
{
	int loaded;		/* fit read, pens made */
	int draw;		/* alien frames convert banded */
	int hw;			/* the hardware shows the bands */
	int wx, wy, ww, wh;	/* the window on the screen */
	int H, nb, ih, nS, ncm;
	unsigned char S[8];
	unsigned char *fit;	/* the _comm file */
	long fitlen;
	const unsigned char *band[CB_MAXB];	/* each band's part of it */
	unsigned char *pm;	/* [cm 0/1][band][256] pens, 0xff not known */
	unsigned short (*rep)[16];	/* per band: 0xffff default colour,
					 * else (cm - 10) << 8 | index */
	unsigned short resv[CB_MAXB];	/* pens used outside the window */
	unsigned short tpens;	/* the subtitles' pens */
	long ser;		/* moves when the pens change */
	long cmver[2];		/* colormap versions the colours came from */
	long cmser[2];		/* ... and their ste_serials (the words) */

	int col_ok;		/* col[][] made from rep[][] and those versions */
	int col_stale;		/* (stage 19) ... the words w[][] are; col[][]
				 * itself waits for cb_col_make */
	int hwsame;		/* the last cb_colours changed no STE colour */
	Color (*col)[16];	/* current colours (not faded) */
	unsigned short (*w)[16];	/* ... as STE palette words */
	int fade;
	long late0, splits0;
} cb;
static long cb_ser_next = 1;
static int cb_hold;	/* (stage 52) new pens' colours wait for the redraw */
static signed char sale_on;	/* (stage 54) a sale's start: the bands black */
static char cb_name[48];	/* (stage 52) the fit's name in UQM.PAK */
void atari_comm_end (void);
int cb_logflag, cb_bltflag, cb_convlog;	/* ..., CBCONV.TST */	/* CBLOG.TST, CBBLT.TST */

static int
pen_at (const unsigned short *pl, int x)
{
	const unsigned short *g = pl + (x >> 4) * 4;
	int k = 15 - (x & 15);
	return ((g[0] >> k) & 1) | (((g[1] >> k) & 1) << 1)
			| (((g[2] >> k) & 1) << 2) | (((g[3] >> k) & 1) << 3);
}

/* the pens on the window's lines left and right of it (frame, panel) */
static int
cb_scan (void)
{
	int y, x, b, changed = 0;
	unsigned short m[CB_MAXB];
	unsigned short gm[20];
	unsigned char gx[20];
	unsigned long mlast[20][2];	/* (stage 77) each group's last planes */
	unsigned short macc[20], g;	/* and their pens */
	int ngx = 0;
	memset (m, 0, sizeof m);
	memset (mlast, 0xff, sizeof mlast);	/* (before the first row: all four */
	for (g = 0; g < 20; g++)		/* planes $ffff, whose pens are */
		macc[g] = 0x8000;		/* pen 15's alone - as computed) */
	/* (stage 21) a 16-pixel group at a time: the pens present among the
	 * group's pixels outside the window, found by plane logic (each round
	 * takes every pixel with the first one's pen); was chk_pen_at per pixel,
	 * ~400 cycles each (0.42 s at every conversation's start) */
	for (x = 0; x < 20; x++)
	{
		unsigned short w = 0xffff;
		int g0 = x << 4, g1 = g0 + 16, a = cb.wx, z = cb.wx + cb.ww;
		if (a < g1 && z > g0)
		{	/* columns a..z-1 are the window */
			int lo = a > g0 ? a - g0 : 0, hi = z < g1 ? z - g0 : 16;
			w &= ~((unsigned short) (0xffffu >> lo)
					& (unsigned short) (0xffffu << (16 - hi)));
		}
		gm[x] = w;
		if (w)
			gx[ngx++] = (unsigned char) x;	/* (stage 30) groups to look at */
	}
	b = 0;
	x = 0;	/* (stage 33) the row in its band: no divide a row */
	for (y = cb.wy; y < cb.wy + cb.ih && y < 240; y++)
	{
		const unsigned short *pr = mainc->pl + MUL16 (y, 80);
		unsigned short acc = 0;
		int i;
		if (x == cb.H)
			b++, x = 0;
		x++;
		for (i = 0; i < ngx; i++)
		{
			const unsigned short *pl = pr + (gx[i] << 2);
			register unsigned short rem = gm[gx[i]];
			register unsigned short p0, p1, p2, p3;
			/* (stage 77) the group as on the row above (the panel's
			 * backgrounds and frames repeat down the screen): its pens
			 * again - two compares, not the plane rounds (cb_scan was
			 * ~0.73M cycles of every conversation's start) */
			if (((const unsigned long *) pl)[0] == mlast[i][0]
					&& ((const unsigned long *) pl)[1] == mlast[i][1])
			{
				acc |= macc[i];
				continue;
			}
			mlast[i][0] = ((const unsigned long *) pl)[0];
			mlast[i][1] = ((const unsigned long *) pl)[1];
			p0 = pl[0], p1 = pl[1], p2 = pl[2], p3 = pl[3];
			if ((unsigned short) (p0 + 1) <= 1 && (unsigned short) (p1 + 1) <= 1
					&& (unsigned short) (p2 + 1) <= 1
					&& (unsigned short) (p3 + 1) <= 1)
			{	/* (stage 30) one pen in the whole group */
				g = 1 << ((p0 & 1) | (p1 & 2) | (p2 & 4) | (p3 & 8));
			}
			else
			{
				g = 0;
				while (rem)
				{
					register unsigned short bit = rem & -rem, s = rem;
					register int k = 0;
					if (p0 & bit) k = 1, s &= p0; else s &= ~p0;
					if (p1 & bit) k |= 2, s &= p1; else s &= ~p1;
					if (p2 & bit) k |= 4, s &= p2; else s &= ~p2;
					if (p3 & bit) k |= 8, s &= p3; else s &= ~p3;
					g |= 1 << k;
					rem &= ~s;
				}
			}
			macc[i] = g;
			acc |= g;
		}
		m[b] |= acc;
	}
	if (cb_logflag)
	{	/* the old per-pixel way, compared */
		unsigned short o[CB_MAXB];
		memset (o, 0, sizeof o);
		for (y = cb.wy; y < cb.wy + cb.ih && y < 240; y++)
		{
			const unsigned short *pl = mainc->pl + MUL16 (y, 80);
			b = (y - cb.wy) / cb.H;
			for (x = 0; x < 320; x++)
			{
				if (x == cb.wx)
					x = cb.wx + cb.ww;
				if (x < 320)
					o[b] |= 1 << pen_at (pl, x);
			}
		}
		log_add (log_Info, "comm bands: scan check %s",
				memcmp (o, m, sizeof o) ? "DIFFERS" : "same");
	}
	for (b = 0; b < cb.nb; b++)
		if (m[b] != cb.resv[b])
		{
			cb.resv[b] = m[b];
			changed = 1;
		}
	return changed;
}

static inline unsigned short
rd16 (const unsigned char *p)
{	/* (stage 29) a word read where it is even (big-endian: the same) */
	if (!((unsigned long) p & 1))
		return *(const unsigned short *) p;
	return (p[0] << 8) | p[1];
}

/* pens of every member of every band from the fit, for the free pens */
static void
cb_pens_c (void)
{
	int b, i, k;
	for (b = 0; b < cb.nb; b++)
	{
		const unsigned char *q = cb.band[b];
		int M = rd16 (q), nrep, nf = 0;
		const unsigned char *mem = q + 2, *init = mem + M * 2;
		unsigned char pen[512], fp[16];
		unsigned short taken = cb.resv[b] | cb.tpens;
		for (i = 0; i < cb.nS; i++)
			taken |= 1 << cb.S[i];
		for (i = 0; i < 16; i++)
		{
			cb.rep[b][i] = 0xffff;
			if (!(taken & (1 << i)))
				fp[nf++] = i;
		}
		if (M > 512)
			M = 512;
		for (i = 0; i < M; i++)
			pen[i] = init[i];
		q = init + M + (M & 1);
		nrep = rd16 (q);
		q += 2;
		for (k = 0; k < nrep; k++)
		{
			int slot = rd16 (q), nm = rd16 (q + 2);
			q += 4;
			if (k < nf)
			{
				cb.rep[b][fp[k]] = rd16 (mem + slot * 2);
				for (i = 0; i < nm; i++)
				{
					int m = rd16 (q + i * 2);
					if (m < M)
						pen[m] = fp[k];
				}
			}
			q += nm * 2;
		}
		for (i = 0; i < M; i++)
		{
			unsigned short v = rd16 (mem + i * 2);
			int cm = (v >> 8) & 1;
			if (cm < cb.ncm)
				cb.pm[((long) cm * cb.nb + b) * 256 + (v & 255)] = pen[i];
		}
	}
}

extern void acb_moves (const unsigned short *, long, unsigned char *, long,
		long);
extern void acb_pm (const unsigned short *, long, const unsigned char *,
		unsigned char *, unsigned char *);

static void __attribute__ ((noinline))	/* (two callers: one copy) */
cb_pens (void)
{
	int b, i, k;
	memset (cb.pm, 0xff, (long) cb.nb * 256 * cb.ncm);
	for (b = 0; b < cb.nb; b++)
		if ((unsigned long) cb.band[b] & 1)
			break;
	if (b < cb.nb || atari_flag_present ("CBPENSC.TST"))
	{
		cb_pens_c ();
		goto done;
	}
	/* (stage 33) the same with word reads (the bands are even: mkpack's
	 * file, walked in atari_comm_begin) and only the reps that get a
	 * free pen walked; was ~0.08 s of Hayes' start through rd16 */
	for (b = 0; b < cb.nb; b++)
	{
		const unsigned char *q = cb.band[b];
		int M = *(const unsigned short *) q, nrep, nf = 0;
		const unsigned short *mem = (const unsigned short *) (q + 2), *r;
		const unsigned char *init = q + 2 + M * 2;
		unsigned char pen[512], fp[16];
		unsigned char *pm0 = cb.pm + (long) b * 256;
		unsigned char *pm1 = cb.pm + ((long) cb.nb + b) * 256;
		unsigned short taken = cb.resv[b] | cb.tpens;
		for (i = 0; i < cb.nS; i++)
			taken |= 1 << cb.S[i];
		for (i = 0; i < 16; i++)
		{
			cb.rep[b][i] = 0xffff;
			if (!(taken & (1 << i)))
				fp[nf++] = i;
		}
		if (M > 512)
			M = 512;
		memcpy (pen, init, M);
		r = (const unsigned short *) (init + M + (M & 1));
		nrep = *r++;
		for (k = 0; k < nrep && k < nf; k++)
		{
			unsigned short nm = r[1], f = fp[k];
			const unsigned short *e = r + 2 + nm;
			cb.rep[b][f] = mem[r[0]];
			/* (stage 48) the loops in assembler (amisc.s; ~0.1 s of a
			 * conversation's start in C) */
			acb_moves (r + 2, nm, pen, M, f);
			r = e;
		}
		acb_pm (mem, M, pen, pm0, cb.ncm > 1 ? pm1 : NULL);
	}
done:
	cb.ser = cb_ser_next++;
	cb.col_ok = 0;
}

extern int atari_cm_ste_off;

/* the bands' colours from the current colormaps (versions remembered).
 * (stage 17) Nothing when no colormap moved, and only the colours the
 * bands use are fetched (was all 512 at every alien draw: 250k cycles). */
const Color *atari_native_colors (NativePalette *p);
static unsigned char ste_nib[256];	/* a gun's STE nibble */
extern void acb_words (const Color *c, unsigned short *out,
		const unsigned char *nib);
extern long acb_bands (const unsigned short *rep, unsigned short *w,
		const unsigned short *wt, const unsigned short *defw, long n);
static int
cb_colours (void)
{
	TFB_ColorMap *cm[2];
	int k, b, p, changed = 0;
	int ste_changed = 0;
	for (k = 0; k < 2; k++)
	{
		cm[k] = TFB_GetColorMap (10 + k);
		if ((cm[k] ? cm[k]->version : -2) != cb.cmver[k])
			changed = 1;
		cb.cmver[k] = cm[k] ? cm[k]->version : -2;
		/* (stage 19) ... and as the STE shows them: only then are the
		 * words below made again (it was 84k cycles for every step of a
		 * transform; most steps stay inside one STE level) */
		if ((cm[k] ? cm[k]->ste_serial : -2) != cb.cmser[k])
			ste_changed = 1;
		cb.cmser[k] = cm[k] ? cm[k]->ste_serial : -2;
	}
	if (changed)
		cb.col_stale = 1;	/* (the 8-bit colours did move: fades) */
	if (ste_changed || !cb.col_ok)
	{	/* (stage 18) cb.hwsame: no colour moved by a whole STE step (a
		 * colormap transform's small steps - Hayes' lights - mostly do
		 * not): the hardware table is already right */
		static const Color black;
		static unsigned short wt[512];	/* STE word of map k colour i */
		static long wtver[2] = { -3, -3 };
		const Color *pc[2];
		unsigned short defw[16];
		int moved = !cb.col_ok;
		pc[0] = cm[0] ? atari_native_colors (cm[0]->palette) : NULL;
		pc[1] = cm[1] ? atari_native_colors (cm[1]->palette) : NULL;
		if (!ste_nib[255])
			for (p = 0; p < 256; p++)
				ste_nib[p] = ((p >> 5) | ((p >> 1) & 8));
		for (k = 0; k < 2; k++)
			if (wtver[k] != cb.cmser[k] || !cb.col_ok)
			{	/* once per map step: 256 words, not 16 per band */
				wtver[k] = cb.cmser[k];
				if (!pc[k])
					memset (wt + (k << 8), 0, 512);
				else
					acb_words (pc[k], wt + (k << 8), ste_nib);
			}
		for (p = 0; p < 16; p++)
			defw[p] = ((unsigned short) ste_nib[atari_pal[p].r] << 8)
					| (ste_nib[atari_pal[p].g] << 4) | ste_nib[atari_pal[p].b];
		/* (stage 19) only the STE words here, in assembler (amisc.s);
		 * the colours themselves (cb.col: fades, cb_nearest, the CBLOG
		 * check) are made when one of those asks (cb_col_make). It was
		 * 164k cycles for every step of a colormap transform. */
		if (acb_bands (cb.rep[0], cb.w[0], wt, defw, (long) cb.nb * 16))
			moved = 1;
		(void) b;
		(void) black;
		cb.col_ok = 1;
		cb.col_stale = 1;
		cb.hwsame = !moved;
	}
	else
		cb.hwsame = 1;
	for (k = 0; k < 2; k++)
		if (cm[k])
			TFB_ReturnColorMap (cm[k]);
	return changed;
}

/* the band colours behind the kept words (see cb_colours) */
static void
cb_col_make (void)
{
	static const Color black;
	TFB_ColorMap *cm[2];
	const Color *pc[2];
	int k, b, p;
	if (!cb.col_stale || !cb.col || !cb.rep)
		return;
	for (k = 0; k < 2; k++)
	{
		cm[k] = TFB_GetColorMap (10 + k);
		pc[k] = cm[k] ? atari_native_colors (cm[k]->palette) : NULL;
	}
	for (b = 0; b < cb.nb; b++)
	{
		const unsigned short *rp = cb.rep[b];
		Color *o = cb.col[b];
		for (p = 0; p < 16; p++, o++)
		{
			unsigned short r = *rp++;
			if (r == 0xffff)
				*o = atari_pal[p];
			else
			{
				const Color *m = pc[(r >> 8) & 1];
				*o = m ? m[r & 255] : black;
			}
		}
	}
	for (k = 0; k < 2; k++)
		if (cm[k])
			TFB_ReturnColorMap (cm[k]);
	cb.col_stale = 0;
}

static unsigned short
fade_word (Color c, int fade)
{
	int r = c.r, g = c.g, b = c.b;
	if (fade == 255)
		return ((unsigned short) ste_nib[c.r] << 8) | (ste_nib[c.g] << 4)
				| ste_nib[c.b];
	/* (stage 24) n / 255 for n <= 65025 is (n + 1 + (n >> 8)) >> 8, the
	 * products 16-bit: was three __mulsi3 + __divsi3 a colour, 432
	 * colours a fade step of a banded screen (0.2 s) */
#define DIV255(n) ((unsigned short) ((n) + 1 + ((n) >> 8)) >> 8)
	if (fade < 255)
	{
		unsigned short f = fade < 0 ? 0 : fade, n;
		n = (unsigned short) r * f; r = DIV255 (n);
		n = (unsigned short) g * f; g = DIV255 (n);
		n = (unsigned short) b * f; b = DIV255 (n);
	}
	else if (fade > 255)
	{
		unsigned short f = fade - 255 > 255 ? 255 : fade - 255, n;
		n = (unsigned short) (255 - r) * f; r += DIV255 (n);
		n = (unsigned short) (255 - g) * f; g += DIV255 (n);
		n = (unsigned short) (255 - b) * f; b += DIV255 (n);
	}
	return ste_word (r, g, b);
}

/* ------------------------------------------------------------ hardware bands
 * The tables hw.s walks (comm window, banded screen pictures): word n,
 * then n CbEnt. Three, so the one written is never the one Timer B walks
 * nor the one waiting for the VBL (a half-written table tore a frame). */
#define HWB_MAX 34
static unsigned short *hwb_buf[3];	/* (malloc'd while bands show: the
					 * heap is tight at the intro) */
RECT atari_text_box;	/* (stage 23) font.c: the string's box on the screen */
int atari_notxtcon;	/* NOTXTCON.TST */
Color atari_text_want;	/* (stage 24) font.c: the text colour asked for */
int atari_txtcon23;	/* TXTCON23.TST: stage 23's rule (same pen only) */
long atari_stat_txtcon;
static int hwb_owner;		/* 0 none, 1 comm, 2 picture */
static long hwb_wbad, hwb_wchk;	/* CBLOG.TST: kept words v colours */
static long hwb_clash;	/* a table written while on display */
#define HWB_BYTES (2 + HWB_MAX * sizeof (CbEnt))

/* while bands show, blits go through the CPU: the BLiTTER holds the bus
 * 64 accesses at a time (shared mode), which with a split's own set-up
 * made ~1 split in 10 miss its blank while the comm alien talked */
extern int atari_blitter;
static int hwb_blt_keep = -1;
static int hwb_owner_on (void) { return hwb_owner != 0; }
static short hwb_bmin_keep;

/* n bands from line[b] with colours col[b] (faded here); restore >= 0:
 * from that line on the shadow's colours again. No split may fall on
 * lines 196-202 (the bottom border's Timer B; none at 200 lines). */
int atari_vofs_lines;	/* (stage 40) buffer line shown on display line 0 */
int atari_hz60;		/* (stage 40) 60 Hz frames (224 lines) */
int atari_layout200;	/* (stage 94) the screens laid out in 320 x 200 */
int atari_lines200;	/* (stage 57) no overscan: 200 lines, no border trick */
int atari_view60 = -1;	/* (stage 40) 60 Hz: buffer lines left out above
			 * (0-16; -1: by screen, atari_view60_push) */
void atari_set_hz60 (int on);
void atari_set_display (int mode);

static void
hwb_push (int owner, int n, const short *line, Color (*col)[16], int fade,
		int restore, unsigned short (*words)[16])
{
	unsigned short *t = NULL;
	CbEnt *e, *prev = NULL;
	int b, p, k, cnt = 0;
	for (k = 0; k < 3; k++)
		if (!hwb_buf[k] && !(hwb_buf[k] = malloc (HWB_BYTES)))
			return;		/* (no bands: the plain palette) */
	if (!ste_nib[255])
		for (k = 0; k < 256; k++)
			ste_nib[k] = ((k >> 5) | ((k >> 1) & 8));
	{	/* (stage 18) pending first: the VBL moves it to active between
		 * the two reads - read the other way round, a table that had
		 * just gone live looked free and was written over while the
		 * raster code walked it (s03: one frame with Timer B at line 21
		 * taken for the border, "with a target in another screen") */
		void *pend = hw_cb_pend, *act;
		act = hw_cb_active;
		for (k = 0; k < 3; k++)
			if ((void *) hwb_buf[k] != act && (void *) hwb_buf[k] != pend)
				break;
		t = hwb_buf[k < 3 ? k : 0];
		if ((void *) t == hw_cb_active)
			hwb_clash++;	/* (must stay 0) */
	}
	e = (CbEnt *) (t + 1);
	for (b = 0; b < n && cnt < HWB_MAX - 1; b++)
	{
		unsigned short wb[16], *w = wb;
		if (fade == 255 && words)
		{
			w = words[b];	/* (the comm bands keep them) */
			if (cb_logflag)
			{	/* CBLOG.TST: they must be the colours' words */
				for (p = 0; p < 16; p++)
					if (w[p] != fade_word (col[b][p], 255))
						hwb_wbad++;
				hwb_wchk += 16;
			}
		}
		else if (fade == 255)
		{
			const Color *c = col[b];
			unsigned short *o = wb;
			for (p = 16; p--; c++)
				*o++ = ((unsigned short) ste_nib[c->r] << 8)
						| (ste_nib[c->g] << 4) | ste_nib[c->b];
		}
		else
			for (p = 0; p < 16; p++)
				wb[p] = fade_word (col[b][p], fade);
		if (prev)
		{	/* (16 words as 8 longs: memcmp / memcpy calls were 30k
			 * cycles a push) */
			const unsigned long *a = (const unsigned long *) w;
			const unsigned long *q = (const unsigned long *) prev->col;
			if (a[0] == q[0] && a[1] == q[1] && a[2] == q[2] && a[3] == q[3]
					&& a[4] == q[4] && a[5] == q[5] && a[6] == q[6]
					&& a[7] == q[7])
				continue;
		}
		e->line = line[b] - atari_vofs_lines;	/* (stage 40) display lines */
		if (e->line < 2)
		{	/* above display line 2 (a view offset): the top's colours
			 * (hw.s VBL: entries at line 0) - the last such one */
			e->line = 0;
			if (prev && prev->line == 0)
				e = prev, cnt--;
		}
		else if (atari_lines200)
		{	/* (stage 94b) no border, no Timer B for it: 196 - 199 like
			 * any line (at 195 the intro's slides, their last band from
			 * 196, had one line in its colours), nothing from 200 */
			if (e->line >= 200)
				break;
		}
		else if (e->line >= 196 && e->line <= 202)	/* (the border's lines) */
			e->line = e->line < 200 ? 195 : 203;
		if (prev && e->line && e->line <= prev->line)
			continue;
		e->off = MUL16 (e->line, 160);
		{
			const unsigned long *a = (const unsigned long *) w;
			unsigned long *q = (unsigned long *) e->col;
			q[0] = a[0]; q[1] = a[1]; q[2] = a[2]; q[3] = a[3];
			q[4] = a[4]; q[5] = a[5]; q[6] = a[6]; q[7] = a[7];
		}
		prev = e++;
		cnt++;
	}
	if (restore >= 0 && atari_lines200 && restore - atari_vofs_lines >= 200)
		restore = -1;
	if (restore >= 0)
	{
		restore -= atari_vofs_lines;
		if (restore < 2)
			restore = 0;	/* (hmm: the shadow's colours from the top) */
		else if (!atari_lines200 && restore >= 196 && restore <= 202)
			restore = restore < 200 ? 195 : 203;
		e->line = restore;
		e->off = ((long) restore * 160) | 0x80000000L;	/* the shadow */
		memset (e->col, 0, sizeof e->col);
		e++;
		cnt++;
	}
	{	/* DE ends to count after each split: to the next one's line L-2,
		 * or to the border's (bit 15: hw.s resumes the chain after it) */
		CbEnt *q = (CbEnt *) (t + 1);
		for (k = 0; k < cnt; k++, q++)
		{
			q->next = 0;
			if (k + 1 < cnt)
			{
				int l = q->line, l2 = q[1].line;
				q->next = (l < 196 && l2 >= 203) ? (0x8000
						| (l < 194 ? 194 - l : 196 - l)) : l2 - l - 1;
				/* (stage 58) the hand-over to the border's Timer B
				 * at line 194, not 196: 5 lines of slack for a disk
				 * read's held interrupts (hw.s hw_bl_eff: the same
				 * for frames without such bands, during reads) */
			}
		}
	}
	*t = cnt;
	hwb_owner = owner;
	if (hwb_blt_keep < 0 && !cb_bltflag)
	{
		hwb_blt_keep = atari_blitter;
		hwb_bmin_keep = ast_blit_min;
		atari_blitter = 0;
		ast_blit_min = 32767;
	}
	hw_cb_pend = cnt ? (void *) t : (void *) -1L;
}

static void
hwb_off (int owner)
{
	if (hwb_owner != owner)
		return;
	hwb_owner = 0;
	hw_cb_pend = (void *) -1L;
	{	/* the plain palette from the next frame on */
		extern volatile long hw_vbl_count;
		long v = hw_vbl_count;
		while (hw_vbl_count == v)
			;
	}
	if (hwb_blt_keep >= 0)
	{
		atari_blitter = hwb_blt_keep;
		ast_blit_min = hwb_bmin_keep;
		hwb_blt_keep = -1;
	}
	{	/* (no table in use after that VBL) */
		int k;
		for (k = 0; k < 3; k++)
		{
			free (hwb_buf[k]);
			hwb_buf[k] = NULL;
		}
	}
}

/* comm: one band per H lines of the window, the default colours below */
static void
cb_push (void)
{
	short line[CB_MAXB];
	int b;
	if (!cb.hw || sale_on)	/* (stage 54: black until the sale's redraw) */
		return;
	for (b = 0; b < cb.nb; b++)
		line[b] = cb.wy + b * cb.H;
	if (cb.fade != 255 || cb_logflag || !cb.col_ok)
		cb_col_make ();
	hwb_push (1, cb.nb, line, cb.col, cb.fade, cb.wy + cb.ih,
			cb.col_ok ? cb.w : NULL);
}

/* a banded screen picture: band 0 is the shadow (the top), the others
 * from their first lines */
static void
pb_push (int fade)
{
	if (spal_nb < 2)
		return;
	hwb_push (2, spal_nb - 1, spal_line + 1, spal_bcol + 1, fade, -1, NULL);
}

static void
pb_off (void)
{
	if (hwb_owner == 2)
		hwb_off (2);
}

void
atari_cb_fade (int fade)
{
	cb.fade = fade;
	if (cb.hw && !cb_hold)
		cb_push ();
}

static void
cb_hw_on (void)
{
	if (cb.hw)
		return;
	cb.hw = 1;
	cb_push ();
}

static void
cb_hw_off (void)
{
	if (cb.hw)
	{
		cb.hw = 0;
		hwb_off (1);
	}
}

/* comm.c: the window is drawn (frame, panel, title in place); load the
 * race's fit. textf/textb: the subtitles' colours. */
static void cbp_drop (void);
static int cbp_sale;
void
atari_comm_begin (const char *res, Color textf, Color textb, int wx, int wy,
		int ww)
{
	extern void *auio_load (uio_DirHandle *, const char *, long *);
	extern uio_DirHandle *contentDir;
	char name[64];
	const char *a, *z;
	const unsigned char *q;
	int b, i;
	extern void atari_overlay_prep (void);
	atari_comm_end ();
	atari_overlay_prep ();	/* (stage 75: before any hold) */
	if (atari_flag_present ("NOCBANDS.TST"))
		return;
	/* "comm.<race>.graphics" -> _comm/<race> */
	if (strncmp (res, "comm.", 5))
		return;
	a = res + 5;
	z = strchr (a, '.');
	if (!z || z - a > 40)
		return;
	strcpy (name, "_comm/");
	memcpy (name + 6, a, z - a);
	name[6 + (z - a)] = 0;
	cb.fit = auio_load (contentDir, name, &cb.fitlen);
	if (!cb.fit)
		return;
	strcpy (cb_name, name);	/* (stage 52: atari_comm_panel_pens reloads it) */
	q = cb.fit;
	if (cb.fitlen < 16 || memcmp (q, "ACBF", 4) || rd16 (q + 4) != 1)
		goto bad;
	cb.H = rd16 (q + 6);
	cb.nb = rd16 (q + 8);
	cb.ih = rd16 (q + 10);
	cb.nS = q[12];
	if (cb.H < 2 || cb.nb < 1 || cb.nb > CB_MAXB || cb.nS > 8)
		goto bad;
	memcpy (cb.S, q + 13, cb.nS);
	q += 13 + cb.nS;
	if ((q - cb.fit) & 1)
		q++;
	cb.ncm = 1;
	for (b = 0; b < cb.nb; b++)
	{	/* (the file is ours: walk it, checking only its length) */
		int M = rd16 (q), nrep;
		cb.band[b] = q;
		if (cb.ncm == 1)
		{	/* (colormap 11 members: Ur-Quan) */
			const unsigned char *u = q + 2;
			for (i = M; --i >= 0; u += 2)
				if (*u & 1)
				{
					cb.ncm = 2;
					break;
				}
		}
		q += 2 + M * 3 + (M & 1);
		nrep = rd16 (q);
		q += 2;
		for (i = 0; i < nrep; i++)
			q += 4 + rd16 (q + 2) * 2;
		if (q > cb.fit + cb.fitlen)
			goto bad;
	}
	cb.pm = malloc ((long) cb.nb * 256 * cb.ncm);
	cb.rep = malloc ((long) cb.nb * sizeof *cb.rep);
	cb.col = malloc ((long) cb.nb * sizeof *cb.col);
	cb.w = calloc (cb.nb, sizeof *cb.w);
	if (!cb.pm || !cb.rep || !cb.col || !cb.w)
		goto bad;
	cb.wx = wx;
	cb.wy = wy;
	cb.ww = ww;
	cb.tpens = (1 << pen (textf)) | (1 << pen (textb));
	cb.fade = fade_last < 0 ? 255 : fade_last;
	cb_scan ();
	cb_pens ();
	cb_colours ();
	free (cb.fit);		/* (the pens are made: up to 24 KB back) */
	cb.fit = NULL;
	cb.loaded = cb.draw = 1;
	cb.late0 = hw_cb_late;
	cb.splits0 = hw_cb_splits;
		{ extern unsigned long hw_cb_wp[4]; extern unsigned long cb_wp0;
		  cb_wp0 = hw_cb_wp[0] + hw_cb_wp[1] + hw_cb_wp[2] + hw_cb_wp[3];
		  log_add (log_Info, "bands: %lu so far", cb_wp0); }
	log_add (log_Info, "comm bands: %s, %d bands of %d lines (t %ld)", name,
			cb.nb, cb.H, *(volatile long *) 0x4baL);
	{	/* (stage 90) the alien's converted frames (31-86 KB a race) read
		 * whole here, before the window shows: each step of an animation
		 * read them in 8 KB pieces under the bands (some of them twice) */
		extern int auio_pack_keep (unsigned long, long, long);
		extern int atari_musmode;	/* 0 the pack, else modules */
		extern int asnd_ahead_tiles (void);	/* (stage 92: no samples) */
		extern long auio_pack_locate (void *, const char *, unsigned long *);
		extern long atari_heap_free (long *largest);
		extern int atari_nocbpl, atari_flag_present (const char *);
		unsigned long off;
		long big, sz, fr = atari_heap_free (&big);
		strcpy (name, cbp_sale ? "_cbps/" : "_cbpl/");
		strcat (name, cb_name + 6);
		sz = atari_nocbpl || atari_flag_present ("NOCBKEEP.TST") ? 0
				: auio_pack_locate (contentDir, name, &off);
		/* a module comes after this: its samples scaled beforehand (up
		 * to ~210 KB, a third of the mixer's time) go before it */
		if (sz > 0 && fr > sz + 250 * 1024L)
			log_add (log_Info, "comm bands: %s, %ld KB, %s", name, sz >> 10,
					auio_pack_keep (off, sz, atari_musmode
					&& !asnd_ahead_tiles () ? 320 * 1024L : 65536L) ? "held in RAM" : "not held");
	}
	if (cb_convlog)
	{
		char t[CB_MAXB * 5 + 8];
		int n = 0;
		for (b = 0; b < cb.nb; b++)
			n += sprintf (t + n, " %04x", cb.resv[b]);
		log_add (log_Info, "cbconv window %d,%d w %d tpens %04x resv%s",
				wx, wy, ww, cb.tpens, t);
	}
	return;
bad:
	log_add (log_Warning, "comm bands: %s unusable", name);
	atari_comm_end ();
}

/* (stage 52) Something new drawn beside the window while the bands show
 * (the cargo display of Hayes' or the Melnorme's sales, in the status
 * panel): its pens were not in the panel when the window opened, so on
 * the window's lines they showed the alien's band colours. Two parts:
 * atari_comm_panel_pens (when the display opens) counts the pens outside
 * the window band by band and keeps, where the panel drew, the caller's
 * colours (the cargo display's background, selection and text: pens
 * 9-11) and then the most used new pens (its icons), as many as leave
 * a band CB_PANEL_FREE free pens for the alien - never taken away while
 * the conversation lasts; if a band gained one its free pens are dealt
 * out again and 1 is returned: the caller draws the alien whole
 * (converted for the new pens) and calls atari_comm_rescan_done, which
 * shows the new band colours (so the picture is never in the plain
 * colour of a pen it lost). atari_comm_panel_fix (after each draw there)
 * gives every pixel outside the window whose pen a band does not keep
 * the nearest pen it does keep (the elements' small icons).
 * NOCOMMRS.TST: neither (the panel in the alien's colours, as before). */
#define CB_PANEL_FREE 8
static struct cbfix
{	/* (malloc'ed while a conversation keeps panel pens) */
	unsigned short gm[20];		/* each group's pixels outside the window */
	unsigned char gx[20];		/* the groups with any */
	short ngx;
	unsigned short bad[CB_MAXB];	/* per band: the pens it does not keep */
	unsigned char pmap[CB_MAXB][16];	/* pen -> the nearest kept pen */
} *cbf;
static int cb_pmap_on;
static unsigned short cb_wish;	/* the caller's colours' pens */

/* the pens present among a group's pixels (planes p0-p3, rem = the
 * pixels to look at): per present pen its pixel mask in m[pen] */
static unsigned short
cb_group_pens (unsigned short p0, unsigned short p1, unsigned short p2,
		unsigned short p3, unsigned short rem, unsigned short *m)
{
	unsigned short acc = 0;
	if ((unsigned short) (p0 + 1) <= 1 && (unsigned short) (p1 + 1) <= 1
			&& (unsigned short) (p2 + 1) <= 1 && (unsigned short) (p3 + 1) <= 1)
	{	/* one pen in the whole group (a background) */
		int k = (p0 & 1) | (p1 & 2) | (p2 & 4) | (p3 & 8);
		m[k] = rem;
		return rem ? 1 << k : 0;
	}
	while (rem)
	{
		unsigned short bit = rem & -rem, s = rem;
		int k = 0;
		if (p0 & bit) k = 1, s &= p0; else s &= ~p0;
		if (p1 & bit) k |= 2, s &= p1; else s &= ~p1;
		if (p2 & bit) k |= 4, s &= p2; else s &= ~p2;
		if (p3 & bit) k |= 8, s &= p3; else s &= ~p3;
		acc |= 1 << k;
		m[k] = s;
		rem &= ~s;
	}
	return acc;
}

static void __attribute__ ((optimize ("Os")))	/* (once a sale) */
cb_outside_groups (unsigned short *gm, unsigned char *gx, int *ngx)
{
	int x;
	*ngx = 0;
	for (x = 0; x < 20; x++)
	{
		unsigned short w = 0xffff;
		int g0 = x << 4, g1 = g0 + 16, a = cb.wx, z = cb.wx + cb.ww;
		if (a < g1 && z > g0)
		{
			int lo = a > g0 ? a - g0 : 0, hi = z < g1 ? z - g0 : 16;
			w &= ~((unsigned short) (0xffffu >> lo)
					& (unsigned short) (0xffffu << (16 - hi)));
		}
		gm[x] = w;
		if (w)
			gx[(*ngx)++] = (unsigned char) x;
	}
}

static unsigned short
cb_kept (int b)
{
	unsigned short k = cb.resv[b] | cb.tpens;
	int i;
	for (i = 0; i < cb.nS; i++)
		k |= 1 << cb.S[i];
	return k;
}

static void __attribute__ ((optimize ("Os")))	/* (once a sale) */
cb_pmap_make (void)
{
	int b, p, q, n;
	if (!cbf && !(cbf = malloc (sizeof *cbf)))
		return;
	long dd[16][16];	/* (stage 53: the pens' distances once, not
				 * per band - ~1M cycles) */
	cb_outside_groups (cbf->gm, cbf->gx, &n);
	cbf->ngx = n;
	for (p = 0; p < 16; p++)
		for (q = 0; q < 16; q++)
		{
			long dr, dg, db;
			dr = atari_pal[p].r - atari_pal[q].r;
			dg = atari_pal[p].g - atari_pal[q].g;
			db = atari_pal[p].b - atari_pal[q].b;
			dd[p][q] = MUL16 (dr, dr) * 3 + MUL16 (dg, dg) * 4
					+ MUL16 (db, db) * 2;
		}
	for (b = 0; b < cb.nb; b++)
	{
		unsigned short k = cb_kept (b);
		cbf->bad[b] = ~k;
		for (p = 0; p < 16; p++)
		{
			long bd = 0x7fffffffL;
			int best = 0;
			if (k & (1 << p))
			{
				cbf->pmap[b][p] = p;
				continue;
			}
			for (q = 0; q < 16; q++)
				if ((k & (1 << q)) && dd[p][q] < bd)
				{
					bd = dd[p][q];
					best = q;
				}
			cbf->pmap[b][p] = best;
		}
	}
	cb_pmap_on = 1;
}

static int
cb_panel_off (void)
{
	static signed char off = -1;
	if (off < 0)
		off = atari_flag_present ("NOCOMMRS.TST");
	return off;
}

int __attribute__ ((optimize ("Os")))	/* (once a sale) */
atari_comm_panel_pens (const Color *wish, int nwish)
{
	extern void acb_count (const unsigned short *, const unsigned char *,
			const unsigned short *, long, unsigned short *);
	static signed char cchk = -1;
	unsigned short gm[20];
	unsigned short (*cnt)[16];
	unsigned char gx[20];
	int ngx, y, b, x, grew = 0;
	if (cb_panel_off () || !cb.loaded || !cb.draw || !cb.pm)
		return 0;
	if (cchk < 0)
		cchk = atari_flag_present ("PCNTCHK.TST");
	/* (freed before anything else is allocated) */
	if (!(cnt = calloc (cb.nb, sizeof *cnt)))
		return 0;
	cb_outside_groups (gm, gx, &ngx);
	/* (stage 53) the count in assembler (the C below: PCNTCHK.TST counts
	 * both ways and logs any difference) - a band's pixels fit a word */
	for (y = cb.wy, b = 0, x = 0; y < cb.wy + cb.ih && y < 240; y++)
	{
		if (x == cb.H)
			b++, x = 0;
		x++;
		acb_count (mainc->pl + MUL16 (y, 80), gx, gm, ngx, cnt[b]);
	}
	if (cchk)
	for (y = cb.wy, b = 0, x = 0; y < cb.wy + cb.ih && y < 240; y++)
	{
		const unsigned short *pr = mainc->pl + MUL16 (y, 80);
		int i;
		if (x == cb.H)
		{
			int k, bad = 0;
			for (k = 0; k < 16; k++)
				bad += cnt[b][k] != 0;
			if (bad)
				log_add (log_Info, "pcntchk: band %d differs", b);
			b++, x = 0;
		}
		x++;
		for (i = 0; i < ngx; i++)
		{
			const unsigned short *pl = pr + (gx[i] << 2);
			unsigned short m[16], acc;
			int k;
			acc = cb_group_pens (pl[0], pl[1], pl[2], pl[3], gm[gx[i]], m);
			for (k = 0; acc; k++, acc >>= 1)
				if (acc & 1)
				{
					unsigned short v = m[k];
					while (v)
					{
						v &= v - 1;
						cnt[b][k]--;
					}
				}
		}
	}
	if (cchk)
	{	/* (the C counted down from the assembler's counts: all zero) */
		int k, bad = 0;
		for (k = 0; k < 16; k++)
			bad += cnt[b][k] != 0;
		log_add (log_Info, "pcntchk: %s", bad ? "last band differs" : "done");
		free (cnt);
		cchk = 0;	/* (once: then count again for real) */
		return atari_comm_panel_pens (wish, nwish);
	}
	cb_wish = 0;
	for (b = 0; b < nwish; b++)
		cb_wish |= 1 << pen (wish[b]);
	for (b = 0; b < cb.nb; b++)
	{
		unsigned short kept = cb_kept (b);
		int nfree = 0, allow, p;
		for (p = 0; p < 16; p++)
			nfree += !(kept & (1 << p));
		allow = nfree - CB_PANEL_FREE;
		for (p = 0; p < 16; p++)
			if (!(kept & (1 << p)) && cnt[b][p])
				break;
		if (p < 16)
		{	/* the panel drew here: its own colours first (in the caller's
			 * order: the cargo display's background, selection, text),
			 * then the most used */
			int w;
			for (w = 0; w < nwish && allow > 0; w++)
			{
				int q = pen (wish[w]);
				if (kept & (1 << q))
					continue;
				kept |= 1 << q;
				cb.resv[b] |= 1 << q;
				grew = 1;
				allow--;
			}
		}
		while (allow-- > 0)
		{	/* the most used pen not kept yet */
			int best = -1;
			for (p = 0; p < 16; p++)
				if (!(kept & (1 << p)) && cnt[b][p]
						&& (best < 0 || cnt[b][p] > cnt[b][best]))
					best = p;
			if (best < 0)
				break;
			kept |= 1 << best;
			cb.resv[b] |= 1 << best;
			grew = 1;
		}
	}
	if (cb_convlog)
	{
		char t[CB_MAXB * 5 + 8];
		int n = 0;
		for (b = 0; b < cb.nb; b++)
			n += sprintf (t + n, " %04x", cb.resv[b]);
		log_add (log_Info, "comm bands: the panel's pens%s, resv%s",
				grew ? " (grew)" : "", t);
	}
	free (cnt);
	cb_pmap_make ();
	if (!grew)
		return 0;
	{	/* cb.band[] pointed into the fit, freed once the pens were made
		 * (atari_comm_begin): read again for the new deal, freed before
		 * anything else is allocated */
		extern void *auio_load (uio_DirHandle *, const char *, long *);
		extern uio_DirHandle *contentDir;
		long len;
		unsigned char *f = auio_load (contentDir, cb_name, &len);
		const unsigned char *q;
		if (!f || len != cb.fitlen || memcmp (f, "ACBF", 4))
		{	/* (the pens stay as they were: the panel's pixels go to the
			 * nearest kept pen anyway) */
			free (f);
			return 0;
		}
		q = f + 13 + cb.nS;
		if ((q - f) & 1)
			q++;
		for (b = 0; b < cb.nb; b++)
		{
			int M = rd16 (q), nrep, i;
			cb.band[b] = q;
			q += 2 + M * 3 + (M & 1);
			nrep = rd16 (q);
			q += 2;
			for (i = 0; i < nrep; i++)
				q += 4 + rd16 (q + 2) * 2;
		}
		cb_pens ();	/* (cb.ser moves: every frame converts again) */
		/* (stage 53) from the sale's set of the pack's frames, where its
		 * pens are these (each record checked as before) */
		{
			static signed char nocbps = -1;
			if (nocbps < 0)
				nocbps = atari_flag_present ("NOCBPS.TST");
			if (!nocbps)
			{
				cbp_drop ();
				cbp_sale = 1;
			}
		}
		for (b = 0; b < cb.nb; b++)
			cb.band[b] = NULL;
		free (f);
	}
	cb_hold = 1;
	return 1;
}

void __attribute__ ((optimize ("Os")))	/* (once a sale) */
atari_comm_rescan_done (void)
{
	if (!cb_hold)
		return;
	cb_hold = 0;
	cb_colours ();
	if (cb.hw)
		cb_push ();
	log_add (log_Info, "comm bands: the panel's pens kept, the alien drawn"
			" again (t %ld)", *(volatile long *) 0x4baL);
}

/* (stage 54) A sale's start (Hayes', the Melnorme's): the cargo display
 * is drawn, its pens counted and kept, the alien converted and drawn again
 * - ~0.6 s in which the panel showed in the alien's band colours and then
 * the alien was redrawn in pieces (David, stage 53). Now every band is
 * black first (the window and the panel on its lines); once the cargo
 * display is drawn, the window is black with a message in a pen the panel
 * does not use on the message's lines - that pen shows the text colour
 * there, all else stays black - while the pens are counted; black again
 * for the redraw; then the new colours at once. NOSALEBK.TST: not. */
static signed char sale_p = -1;
static long sale_t;

static void
sale_bands (int p, int ty0, int ty1)
{	/* every band black; pen p (>= 0) light on the bands of rows ty0-ty1 */
	Color (*bc)[16];
	short line[CB_MAXB];
	int b;
	if (!(bc = calloc (cb.nb, sizeof *bc)))	/* (black) */
		return;
	for (b = 0; b < cb.nb; b++)
	{
		line[b] = cb.wy + b * cb.H;
		if (p >= 0 && line[b] < ty1 && line[b] + cb.H > ty0)
		{
			bc[b][p].r = 0xff;
			bc[b][p].g = 0xff;
			bc[b][p].b = 0xb8;
		}
	}
	hwb_push (1, cb.nb, line, bc, 255, cb.wy + cb.ih, NULL);
	free (bc);
}

static void
sale_shot (void)
{	/* SALESHOT.TST under autoplay: a shot at each step (SALnn.SHT) */
	extern int autoplay_on;
	extern void autoplay_platform_shot (const char *);
	static int n;
	char nm[8];
	if (autoplay_on && n < 40 && atari_flag_present ("SALESHOT.TST"))
	{
		sprintf (nm, "SAL%02d", n++);
		autoplay_platform_shot (nm);
	}
}

static void
sale_wait (int vbls)
{	/* (not under autoplay: its clock is virtual) */
	extern int autoplay_on;
	extern volatile long hw_vbl_count;
	long v = hw_vbl_count;
	if (!autoplay_on)
		while (hw_vbl_count - v < vbls)
			;
}

/* the bands black (1: done - a sale with the comm bands showing) */
int __attribute__ ((optimize ("Os")))	/* (once a sale) */
atari_comm_sale_black (void)
{
	extern volatile long hw_vbl_count;
	sale_on = 0;
	if (cb_panel_off () || !cb.loaded || !cb.draw || !cb.pm || !cb.hw
			|| atari_flag_present ("NOSALEBK.TST"))
		return 0;
	sale_bands (-1, 0, 0);
	sale_wait (1);
	sale_on = 1;
	sale_p = -1;
	sale_t = hw_vbl_count;
	sale_shot ();
	return 1;
}

int
atari_comm_sale_on (void)
{
	return sale_on;
}

/* a pen not used outside the window on screen rows ty0 to ty1 - 1 (the
 * message's), not black's, that the plain palette draws exactly: -1 none;
 * *c = the colour that draws in it */
int __attribute__ ((optimize ("Os")))
atari_comm_sale_pen (int ty0, int ty1, Color *c)
{
	extern void acb_count (const unsigned short *, const unsigned char *,
			const unsigned short *, long, unsigned short *);
	static const Color black;
	unsigned short gm[20], cnt[16];
	unsigned char gx[20];
	int ngx, y, p, pb;
	if (!sale_on)
		return -1;
	memset (cnt, 0, sizeof cnt);
	cb_outside_groups (gm, gx, &ngx);
	if (ty0 < cb.wy)
		ty0 = cb.wy;
	if (ty1 > cb.wy + cb.ih)
		ty1 = cb.wy + cb.ih;
	/* (whole bands: the pen shows on every line of the message's bands) */
	ty0 = cb.wy + (ty0 - cb.wy) / cb.H * cb.H;
	ty1 = cb.wy + (ty1 - cb.wy + cb.H - 1) / cb.H * cb.H;
	for (y = ty0; y < ty1 && y < 240; y++)
		acb_count (mainc->pl + MUL16 (y, 80), gx, gm, ngx, cnt);
	pb = pen (black);
	for (p = 15; p > 0; p--)
		if (!cnt[p] && p != pb && pen (atari_pal[p]) == p)
		{
			*c = atari_pal[p];
			return p;
		}
	return -1;
}

/* the message is drawn in pen p on rows ty0 to ty1 - 1: show it */
void __attribute__ ((optimize ("Os")))
atari_comm_sale_show (int p, int ty0, int ty1)
{
	extern volatile long hw_vbl_count;
	if (!sale_on || p < 0)
		return;
	sale_bands (p, ty0, ty1);
	sale_p = p;
	sale_t = hw_vbl_count;
	sale_shot ();
}

/* before the alien's redraw: the message stays at least 0.6 s, then black */
void __attribute__ ((optimize ("Os")))
atari_comm_sale_dark (void)
{
	extern volatile long hw_vbl_count;
	if (!sale_on)
		return;
	if (sale_p >= 0)
	{
		long left = 30 - (hw_vbl_count - sale_t);
		if (left > 0)
			sale_wait ((int) left);
		sale_bands (-1, 0, 0);
		sale_wait (1);
	}
	sale_p = -1;
}

/* the redraw done: the bands' colours (new ones if the pens grew) */
void __attribute__ ((optimize ("Os")))
atari_comm_sale_end (void)
{
	if (!sale_on)
		return;
	sale_on = 0;
	if (cb_hold)
		atari_comm_rescan_done ();
	else if (cb.hw)
	{
		cb_colours ();
		cb_push ();
	}
	sale_shot ();
}

/* the pixels outside the window whose pen their band does not keep: the
 * nearest kept one (cb_pmap) */
void
atari_comm_panel_fix (int y0, int y1)
{	/* (rows y0 to y1 - 1 of the screen; -1, -1: all the window's) */
	const unsigned short *gm, *bad;
	const unsigned char *gx;
	int ngx, y, b, x, ye;
	if (!cb_pmap_on || !cbf || !cb.loaded || !cb.draw)
		return;
	gm = cbf->gm;
	gx = cbf->gx;
	ngx = cbf->ngx;
	bad = cbf->bad;
	if (y0 < cb.wy)
		y0 = cb.wy;
	ye = cb.wy + cb.ih;
	if (y1 >= 0 && y1 < ye)
		ye = y1;
	if (ye > 240)
		ye = 240;
	if (y0 >= ye)
		return;
	b = (y0 - cb.wy) / cb.H;
	x = (y0 - cb.wy) - b * cb.H;
	if (y1 >= 0)
	{	/* a redraw in the caller's colours only (the cargo display's
		 * amounts, its selection): per row only the pens of those a band
		 * does not keep, found by plane logic, in the panel's groups */
		unsigned char kl[16];
		int nk = 0, lb = -1, g0 = (cb.wx + cb.ww) >> 4;
		for (y = y0; y < ye; y++)
		{
			unsigned short *pr = mainc->pl + MUL16 (y, 80);
			int i;
			if (x == cb.H)
				b++, x = 0;
			x++;
			if (b != lb)
			{
				unsigned short bs = bad[b] & cb_wish;
				int k;
				lb = b;
				for (nk = 0, k = 0; bs; k++, bs >>= 1)
					if (bs & 1)
						kl[nk++] = (unsigned char) k;
			}
			if (!nk)
				continue;
			for (i = 0; i < ngx; i++)
			{
				unsigned short *pl = pr + (gx[i] << 2);
				unsigned short q0 = pl[0], q1 = pl[1], q2 = pl[2], q3 = pl[3];
				int j, chg = 0;
				if (gx[i] < g0)
					continue;
				for (j = 0; j < nk; j++)
				{
					int k = kl[j], t = cbf->pmap[b][k];
					unsigned short v = gm[gx[i]]
							& ((k & 1) ? q0 : ~q0) & ((k & 2) ? q1 : ~q1)
							& ((k & 4) ? q2 : ~q2) & ((k & 8) ? q3 : ~q3);
					if (!v)
						continue;
					pl[0] = (t & 1) ? (pl[0] | v) : (pl[0] & ~v);
					pl[1] = (t & 2) ? (pl[1] | v) : (pl[1] & ~v);
					pl[2] = (t & 4) ? (pl[2] | v) : (pl[2] & ~v);
					pl[3] = (t & 8) ? (pl[3] | v) : (pl[3] & ~v);
					chg = 1;
				}
				if (chg && mark_rows)	/* (NULL: nothing records draws) */
					mark (gx[i] << 4, y, 16, 1);
			}
		}
		return;
	}
	{	/* every pixel outside the window: its pen found (stage 53: in
		 * assembler, the pens of a band as p ^ the kept pen it gets) */
		extern long acb_remap (unsigned short *, const unsigned char *,
				const unsigned short *, long, const unsigned char *);
		unsigned char xr[16];
		int lb = -1, k;
		for (y = y0; y < ye; y++)
		{
			if (x == cb.H)
				b++, x = 0;
			x++;
			if (b != lb)
			{
				lb = b;
				for (k = 0; k < 16; k++)
					xr[k] = (bad[b] >> k) & 1 ? k ^ cbf->pmap[b][k] : 0;
			}
			if (acb_remap (mainc->pl + MUL16 (y, 80), gx, gm, ngx, xr)
					&& mark_rows)	/* (NULL: nothing records draws) */
				mark (gx[0] << 4, y, (gx[ngx - 1] + 1 - gx[0]) << 4, 1);
		}
	}
}

/* the conversation summary covers the window with text: plain pens */
void
atari_comm_suspend (int on)
{
	if (!cb.loaded)
		return;
	if (on)
	{
		cb.draw = 0;
		cb_hw_off ();
	}
	else
		cb.draw = 1;	/* hardware again once the background is drawn */
}

/* (stage 39) the conversation is over: every band's alien pens black (the
 * plain ones - the panel's - keep their colours), and drawing from now on
 * with the plain pens, so comm.c can paint the window black with
 * "Communications terminated" in red before atari_comm_end hands the
 * screen to the plain palette: the frozen picture in the wrong colours
 * while the next screen loads is not seen. 1 = the bands were showing. */
int
atari_comm_blackout (void)
{
	static const Color black;
	Color (*bc)[16];
	short line[CB_MAXB];
	int b, p;
	if (!cb.loaded || !cb.hw || !cb.rep || !cb.col
			|| atari_flag_present ("NOCOMMEND.TST"))
		return 0;
	cb_col_make ();
	bc = malloc ((long) cb.nb * sizeof *bc);
	if (!bc)
		return 0;
	for (b = 0; b < cb.nb; b++)
	{
		line[b] = cb.wy + b * cb.H;
		for (p = 0; p < 16; p++)
			bc[b][p] = cb.rep[b][p] == 0xffff ? cb.col[b][p] : black;
	}
	hwb_push (1, cb.nb, line, bc, cb.fade, cb.wy + cb.ih, NULL);
	free (bc);
	cb.draw = 0;
	return 1;
}

/* (stage 39) the message stays half a second (not under autoplay: its
 * clock is virtual, the wait would only slow the runs) */
void
atari_comm_hold (void)
{
	extern int autoplay_on;
	extern volatile long hw_vbl_count;
	long v = hw_vbl_count;
	if (autoplay_on)
	{	/* COMMSHOT.TST: a shot of it (ENDnn.SHT) */
		extern void autoplay_platform_shot (const char *);
		static int n;
		char nm[8];
		if (atari_flag_present ("COMMSHOT.TST"))
		{
			sprintf (nm, "END%02d", n++ % 100);
			autoplay_platform_shot (nm);
		}
		return;
	}
	{
		extern volatile unsigned char hw_hz60;
		while (hw_vbl_count - v < (hw_hz60 ? 30 : 25))
			;
	}
}

extern long atari_chk_runs[4], atari_chk_bad[4];
static int chk_on;
long atari_ovl_nomem (void);
void
atari_comm_end (void)
{
	extern long atari_ovl_n, atari_ovl_nm;
	extern void atari_overlay_drop (void);
	if (chk_on > 0)
		log_add (log_Info, "SUBCHK: checks between steps %ld (%ld bad), after"
				" the frames %ld (%ld bad)", atari_chk_runs[0], atari_chk_bad[0],
				atari_chk_runs[1], atari_chk_bad[1]);
	if (atari_ovl_n || atari_ovl_nomem ())
		log_add (log_Info, "comm: %ld stamps composed with the subtitle (%ld"
				" of them under it by its mask), %ld drawn without (no memory"
				" for the scratch copy)", atari_ovl_n, atari_ovl_nm,
				atari_ovl_nomem ());
	atari_ovl_n = atari_ovl_nm = 0;
	atari_overlay_drop ();
	if (cb.loaded)
	{
		extern long cbp_hits, cbp_miss, cbp_chk_bad;
		extern void atari_cbp_drop (void);
		log_add (log_Info, "comm bands: frames from the pack %ld, checked"
				" and converted %ld%s", cbp_hits, cbp_miss,
				cbp_chk_bad ? " (CBPLCHK: some DIFFER)" : "");
		cbp_hits = cbp_miss = 0;
		{ extern int auio_pack_keep (unsigned long, long, long);
		  auio_pack_keep (0, 0, 0); }	/* (stage 90) */
		atari_cbp_drop ();
	}
	if (cb.loaded)
	{
		extern volatile short hw_cb_lhist[72], hw_cb_ld;
		char b[300];
		int i, n = 0;
		if (cb_logflag)
			log_add (log_Info, "comm bands: kept words checked %ld, %ld bad",
					hwb_wchk, hwb_wbad);
		{
			extern long atari_xf_steps, atari_xf_listed, atari_xf_act,
					atari_xf_chg, atari_xf_same;
			log_add (log_Info, "comm bands: colormap transform steps %ld"
					" (%ld listed, %ld colours in all), STE-same %ld,"
					" colours moved %ld", atari_xf_steps, atari_xf_listed,
					atari_xf_act, atari_xf_same, atari_xf_chg);
			atari_xf_steps = atari_xf_listed = atari_xf_act = atari_xf_chg
					= atari_xf_same = 0;
		}
		if (hwb_clash)
			log_add (log_Warning, "comm bands: %ld tables written while on"
					" display", hwb_clash);
		for (i = 0; i < 72 && n < 280; i++)
			if (hw_cb_lhist[i])
				n += sprintf (b + n, " %d:%d", i, hw_cb_lhist[i]);
		b[n] = 0;
		{	/* (stage 88) by the talk's first text, and in all of it */
			extern unsigned long hw_cb_wp[4];
			extern unsigned long cb_wp0;
			log_add (log_Info, "comm bands: %lu splits' colours in after"
					" their line's pixels began", hw_cb_wp[0] + hw_cb_wp[1]
					+ hw_cb_wp[2] + hw_cb_wp[3] - cb_wp0);
		}
		log_add (log_Info, "comm bands: end, splits %ld, late %ld (left:count%s; last %d)",
				hw_cb_splits - cb.splits0, hw_cb_late - cb.late0, b, hw_cb_ld);
		{	/* (stage 63) and what they interrupted */
			extern void atari_cb_lpc_log (const char *);
			atari_cb_lpc_log ("comm end");
		}
		memset ((void *) hw_cb_lhist, 0, sizeof hw_cb_lhist);
	}
	cb_hw_off ();
	cb.loaded = cb.draw = 0;
	cb_hold = 0;
	cb_pmap_on = 0;
	cb_wish = 0;
	free (cbf);
	cbf = NULL;
	free (cb.fit);
	free (cb.pm);
	free (cb.rep);
	free (cb.col);
	free (cb.w);
	cb.w = NULL;
	cb.fit = NULL;
	cb.pm = NULL;
	cb.rep = NULL;
	cb.col = NULL;
	cb.ser = 0;
}

/* nearest of a band's colours (members the fit never saw there) */
static int
cb_nearest (int b, Color c)
{
	int p, best = 0;
	long bd = 0x7fffffffL;
	unsigned short taken = cb.resv[b] | cb.tpens;
	cb_col_make ();
	for (p = 0; p < 16; p++)
	{
		long dr, dg, db, d;
		if ((taken & (1 << p)) && cb.rep[b][p] == 0xffff)
		{	/* a pen kept for the panel: only if it is a static one */
			int i, st = 0;
			for (i = 0; i < cb.nS; i++)
				st |= cb.S[i] == p;
			if (!st)
				continue;
		}
		dr = c.r - cb.col[b][p].r;
		dg = c.g - cb.col[b][p].g;
		db = c.b - cb.col[b][p].b;
		/* (|dr| etc. <= 255: 16-bit products) */
		d = MUL16 (dr, dr) * 3 + MUL16 (dg, dg) * 4 + MUL16 (db, db) * 2;
		if (d < bd)
		{
			bd = d;
			best = p;
		}
	}
	return best;
}

int atari_fliptst;
int cb_noalign;	/* NOCBALN.TST: stage 18's unaligned, always masked ones */
int cb_c2pmask;	/* NOCBOP.TST: opaque frames through c2p_row's mask lane */
int cb_nodirect;	/* NOCBDIRECT.TST: rows copied to line up first (stage 41) */

extern void amark (const unsigned char *s, long n, unsigned char *used);

/* (stage 48) the aliens' frames already converted (tools/cbplan.py:
 * _cbpl/<race> in UQM.PAK, for the pens the sessions keep out of the
 * window). gfxload.c tags each frame of an alien's "AANP" bundle with its
 * cel number (atari_cb_tag); cb_planar finds a tagged frame's record, makes
 * the same pen lookups the conversion would (cb_nearest for indices the
 * fit never saw there, so cb.pm ends as it would have), checks each pen
 * the image uses against the file's and reads the planes (and a mask)
 * straight into the planar version. Anything else - another position,
 * other kept pens, an older pack - is converted as before. NOCBPL.TST:
 * never; CBPLCHK.TST: both, compared (log "cbpl check"). */
#define CBT_MAX 192
static struct { const Canvas *c; long born; short k; } cbt[CBT_MAX];
static int cbt_n;
static char cbt_race[24];
static unsigned char *cbp_ix;	/* the file's head and record offsets */
static unsigned long cbp_off;	/* its place in the pack */
static int cbp_state;		/* 0 not looked for, 1 cbp_ix, -1 none */
static int cbp_sale;	/* (stage 53) 1: _cbps/<race>, the frames for the
			 * pens kept once a sale's cargo display shows */
int atari_nocbpl, atari_cbplchk;
long cbp_hits, cbp_miss, cbp_chk_bad;

static void
cbp_drop (void)
{
	if (cbp_ix)
		free (cbp_ix);
	cbp_ix = NULL;
	cbp_state = 0;
}

void
atari_cbp_drop (void)
{
	cbp_drop ();
	cbp_sale = 0;
}

void
atari_cb_tag (TFB_Canvas cv, const char *ani, int k)
{
	static const char *last;	/* (the same name for all its cels:
					 * parsed at the first) */
	static int last_ok, last_k = -2;
	const char *r, *e;
	int n;
	if (k > 0 && ani == last && k == last_k + 1)
	{
		last_k = k;
		if (last_ok && cv && cbt_n < CBT_MAX)
		{
			cbt[cbt_n].c = (const Canvas *) cv;
			cbt[cbt_n].born = ((const Canvas *) cv)->born;
			cbt[cbt_n].k = (short) k;
			cbt_n++;
		}
		return;
	}
	last = ani;
	last_ok = 0;
	last_k = k;
	if (!ani || strncmp (ani, "base/comm/", 10))
		return;
	r = ani + 10;
	e = strchr (r, '/');
	n = e ? (int) (e - r) : 0;
	if (!n || n >= (int) sizeof cbt_race || strncmp (e + 1, r, n)
			|| strcmp (e + 1 + n, ".ani"))
		return;
	if (k == 0 || strncmp (cbt_race, r, n) || cbt_race[n])
	{	/* a new load of an alien's frames */
		cbt_n = 0;
		memcpy (cbt_race, r, n);
		cbt_race[n] = 0;
		cbp_drop ();
	}
	last_ok = 1;
	if (cv && cbt_n < CBT_MAX)
	{
		cbt[cbt_n].c = (const Canvas *) cv;
		cbt[cbt_n].born = ((const Canvas *) cv)->born;
		cbt[cbt_n].k = (short) k;
		cbt_n++;
	}
}

static unsigned long
rd32b (const unsigned char *q)
{
	return ((unsigned long) q[0] << 24) | ((unsigned long) q[1] << 16)
			| ((unsigned long) q[2] << 8) | q[3];
}

static int cb_nearest (int b, Color c);
extern long acbp_pens (const unsigned char *, long, const unsigned char *);
extern void acbp_mask (unsigned short *, long, long, long);

/* 1: p's planes and mask are the frame's banded conversion */
static int
cbp_fill (Canvas *c, Canvas *p, int xs, int ys, int xo, int cmi,
		TFB_ColorMap *cmap, Color *cols, int *have_cols, int *opq)
{
	extern long auio_pack_locate (void *, const char *, unsigned long *);
	extern long auio_pack_read (unsigned long, void *, long);
	extern long auio_pack_read_in (unsigned long, void *, long);
	extern uio_DirHandle *contentDir;
	unsigned char h18[18], *hb, *q;
	unsigned long roff;
	int i, k = -1, ncel, ncm, hlen, flags, nseg, wpl, ok = 1;
	long np;
	if (atari_nocbpl)
		return 0;
	for (i = 0; i < cbt_n; i++)
		if (cbt[i].c == c && cbt[i].born == c->born)
		{
			k = cbt[i].k;
			break;
		}
	if (k < 0)
		return 0;
	if (!cbp_state)
	{
		char name[40];
		long sz;
		unsigned char h20[20];
		cbp_state = -1;
		strcpy (name, cbp_sale ? "_cbps/" : "_cbpl/");
		strcat (name, cbt_race);
		sz = auio_pack_locate (contentDir, name, &cbp_off);
		if (sz >= 20 && auio_pack_read (cbp_off, h20, 20) == 20
				&& !memcmp (h20, "ACBP", 4) && rd16 (h20 + 4) == 1)
		{
			long n = 20 + 4L * rd16 (h20 + 16) * rd16 (h20 + 14);
			if (n <= sz && (cbp_ix = malloc (n)) != NULL)
			{
				memcpy (cbp_ix, h20, 20);
				if (auio_pack_read (cbp_off + 20, cbp_ix + 20, n - 20)
						== n - 20)
					cbp_state = 1;
				else
					cbp_drop (), cbp_state = -1;
			}
		}
	}
	if (cbp_state < 0)
		return 0;
	if (rd16 (cbp_ix + 6) != cb.wx || rd16 (cbp_ix + 8) != cb.wy
			|| rd16 (cbp_ix + 10) != cb.H || rd16 (cbp_ix + 12) != cb.nb)
		return 0;
	ncm = rd16 (cbp_ix + 14);
	ncel = rd16 (cbp_ix + 16);
	if (k >= ncel || cmi >= ncm)
		return 0;
	roff = rd32b (cbp_ix + 20 + 4 * (k * ncm + cmi));
	if (!roff || auio_pack_read (cbp_off + roff, h18, 18) != 18)
		return 0;
	hlen = rd16 (h18);
	flags = rd16 (h18 + 14);
	nseg = rd16 (h18 + 16);
	wpl = rd16 (h18 + 12);
	if (rd16 (h18 + 2) != xs || rd16 (h18 + 4) != ys || rd16 (h18 + 6) != c->w
			|| rd16 (h18 + 8) != c->h || rd16 (h18 + 10) != xo
			|| wpl != p->wpl || hlen < 18)
		return 0;
	hb = malloc (hlen);
	if (!hb)
		return 0;
	if (auio_pack_read (cbp_off + roff, hb, hlen) != hlen)
	{
		free (hb);
		return 0;
	}
	q = hb + 18;
	for (i = 0; i < nseg && ok; i++)
	{	/* the pens, looked up as the conversion would */
		int b = q[0], n = q[1], j;
		unsigned char *pm = cb.pm + ((long) cmi * cb.nb + b) * 256;
		q += 6;
		for (j = 0; j < n; j++, q += 2)
		{
			int ix, pn, done = (int) acbp_pens (q, n - j, pm);
			j += done;
			q += done * 2;
			if (j >= n)
				break;
			ix = q[0];
			pn = pm[ix];
			if (pn == 0xff)
			{
				if (!*have_cols)
				{
					GetColorMapColors (cols, cmap);
					*have_cols = 1;
				}
				pn = pm[ix] = cb_nearest (b, cols[ix]);
			}
			if ((q[1] & 0x80) && (q[1] & 15) != pn)
			{
				ok = 0;
				break;
			}
		}
	}
	np = MUL16 (c->h, wpl) * 8L;
	if (ok && auio_pack_read_in (cbp_off + roff + hlen, p->pl, np) != np)
		ok = 0;
	if (ok && !(flags & 1) && auio_pack_read_in (cbp_off + roff + hlen + np,
			p->mask, np >> 2) != np >> 2)
		ok = 0;
	if (ok && (flags & 1))
	{	/* opaque: the mask is all ones but the last group's padding */
		int rem = (c->w + xo) & 15, y, g;
		unsigned short last = rem ? 0xffff << (16 - rem) : 0xffff;
		acbp_mask (p->mask, c->h, wpl, last);
		(void) y;
		(void) g;
	}
	if (ok && (flags & 2))
	{	/* the xo pixels left of the image: index 0's pen of each band */
		unsigned short mm = 0xffff << (16 - xo);
		q = hb + 18;
		for (i = 0; i < nseg; i++)
		{
			int b = q[0], n = q[1], r0 = rd16 (q + 2), r1 = rd16 (q + 4), y;
			int pn = cb.pm[((long) cmi * cb.nb + b) * 256] & 15;
			q += 6 + n * 2;
			for (y = r0; y < r1; y++)
			{
				unsigned short *d = p->pl + MUL16 (y, wpl) * 4;
				d[0] = (d[0] & ~mm) | (pn & 1 ? mm : 0);
				d[1] = (d[1] & ~mm) | (pn & 2 ? mm : 0);
				d[2] = (d[2] & ~mm) | (pn & 4 ? mm : 0);
				d[3] = (d[3] & ~mm) | (pn & 8 ? mm : 0);
			}
		}
	}
	free (hb);
	if (ok)
		cbp_hits++;
	else
		cbp_miss++;
	*opq = flags & 1;
	return ok;
}

/* an alien frame's planar version, each row through its band's pens;
 * the image's top is at screen line ys */
static Canvas *
cb_planar (Canvas *c, int xs, int ys, TFB_ColorMap *cmap)
{
	static const unsigned long pen4[16] = {
		0, 0x01000000UL, 0x10000UL, 0x01010000UL,
		0x100UL, 0x01000100UL, 0x10100UL, 0x01010100UL,
		1UL, 0x01000001UL, 0x10001UL, 0x01010001UL,
		0x101UL, 0x01000101UL, 0x10101UL, 0x01010101UL };
	unsigned long *ptab;
	unsigned char *mtab;
	Canvas *p = c->cache;
	int y, b = 0, lastb = -1, cmi = cmap->index & 1, nb_y = 0;
	/* (stage 19) the planar version starts xo pixels in, so that it lies
	 * on the screen's 16-pixel groups where the frame is drawn: the CPU
	 * blit (the BLiTTER is off while the bands show) then moves whole
	 * longs instead of shifting every plane word (ablit_mask, sh = 0) */
	int xo = cb_noalign ? 0 : (xs & 15), pw = c->w + xo;
	int full = pw >> 4, rem = pw & 15;
	unsigned short keep = 0xffff << (16 - rem);
	Color cols[256];
	int have_cols = 0, opaque, nidx;
	unsigned char *rowb = NULL;
	unsigned short *chk = NULL;
	if (p && c->bc_ser == cb.ser && c->bc_y == ys && c->bc_xo == xo)
		return p;
	if (p && p->w != pw)
	{
		free_canvas (p);
		p = c->cache = NULL;
		c->bc_ser = 0;
	}
	if (!p)
		p = c->cache = new_planar (pw, c->h, 1);
	if (!p || !p->pl || !p->mask)
		return NULL;
	if (cbp_fill (c, p, xs, ys, xo, cmi, cmap, cols, &have_cols, &opaque))
	{
		if (!atari_cbplchk)
		{
			if (p->pre)
				drop_pre (p);
			atari_stat_rebuild++;
			p->solid = -1;
			goto made;
		}
		chk = malloc (MUL16 (c->h, p->wpl) * 10L);
		if (chk)
			memcpy (chk, p->pl, MUL16 (c->h, p->wpl) * 8L),
			memcpy (chk + MUL16 (c->h, p->wpl) * 4L, p->mask,
					MUL16 (c->h, p->wpl) * 2L);
	}
	ptab = malloc (256 * 4 + 1024 + (xo ? pw + 16 : 0));
	if (!ptab)
		return NULL;
	mtab = (unsigned char *) (ptab + 256);
	if (xo)
	{
		rowb = mtab + 1024;
		memset (rowb, c->trans >= 0 ? c->trans : 0, xo);
	}
	opaque = c->trans < 0 || c->trans > 255
			|| !memchr (c->idx, c->trans, MUL16 (c->w, c->h));
	if (p->pre)
		drop_pre (p);
	atari_stat_rebuild++;
	p->solid = -1;
	for (y = 0; y < 256; y++)
		mtab[y * 4] = y != c->trans;
	/* (the frames index the colormap: indices past the image's own
	 * palette do occur - the window's edge columns) */
	nidx = 256;
	for (y = 0; y < c->h; y++)
	{
		const unsigned char *s = c->idx + MUL16 (y, c->w);
		unsigned short *d = p->pl + MUL16 (y, p->wpl) * 4;
		unsigned short *m = p->mask + MUL16 (y, p->wpl);
		if (xo && (!opaque || cb_c2pmask || cb_nodirect || full < 2))
		{
			memcpy (rowb + xo, s, c->w);
			s = rowb;
		}
		if (lastb < 0 || ys + y >= nb_y)
		{	/* (stage 47) the divide only where the band can change (it
			 * was one a row: ~0.1 s of a conversation's start) */
			b = (ys + y - cb.wy) / cb.H;
			if (ys + y < cb.wy)
				b = 0;
			if (b >= cb.nb)
				b = cb.nb - 1;
			nb_y = b >= cb.nb - 1 ? 32767 : cb.wy + MUL16 (b + 1, cb.H);
		}
		if (b != lastb)
		{	/* this band's pens; indices the fit never saw in this band
			 * (but used in these rows) get the nearest of its colours */
			unsigned char *pm = cb.pm + ((long) cmi * cb.nb + b) * 256;
			union { unsigned char c[256]; unsigned long l[64]; } uu;
			unsigned char *used = uu.c;
			int i, i4, r0 = y, r1 = cb.wy + (b + 1) * cb.H - ys;
			lastb = b;
			if (b == cb.nb - 1 || r1 > c->h)
				r1 = c->h;
			memset (used, 0, 256);
			/* (stage 21) the band's rows are contiguous: one pass in
			 * assembler (was ~66 cycles a pixel through two indices) */
			if (r1 > r0)
				amark (c->idx + MUL16 (r0, c->w),
						MUL16 (r1 - r0, c->w), used);
			/* (the margin and the last group's padding: index 0 when the
			 * frame has no transparent one - those pixels can show) */
			used[c->trans >= 0 && c->trans < 256 ? c->trans : 0] = 1;
			/* (stage 31) four indices at a time: most are not used */
			for (i4 = 0; i4 < (nidx >> 2); i4++)
			{
			if (!uu.l[i4])
				continue;
			for (i = i4 << 2; i < (i4 << 2) + 4; i++)
			{
				int pn;
				if (!used[i])
					continue;	/* (stage 21) not in these rows: its
							 * entry is never read */
				pn = pm[i];
				if (pn == 0xff)
				{
					if (used[i] && i != c->trans)
					{
						if (!have_cols)
						{
							GetColorMapColors (cols, cmap);
							have_cols = 1;
						}
						pn = pm[i] = cb_nearest (b, cols[i]);
					}
					else
						pn = 0;
				}
				ptab[i] = pen4[pn & 15];
			}
			}
			if (c->trans >= 0 && c->trans < 256)
				ptab[c->trans] = 0;
		}
		/* (stage 31) an opaque frame (the alien's background): its mask
		 * is all ones - no mask lane (NOCBOP.TST: as before) */
		if (opaque && !cb_c2pmask)
		{
			int k;
			if (xo && s != rowb)
			{	/* (stage 42) the first group from a 16-byte copy, the
				 * rest straight from the image's row (its rowb copy
				 * was a byte loop, ~20 cycles a pixel) */
				unsigned char t[16];
				memset (t, c->trans >= 0 ? c->trans : 0, xo);
				memcpy (t + xo, s, 16 - xo);
				c2p_row_op (t, d, 1, ptab);
				c2p_row_op (s + 16 - xo, d + 4, full - 1, ptab);
				s -= xo;	/* (as rowb: s[x + xo] = pixel x) */
			}
			else if (full)
				c2p_row_op (s, d, full, ptab);
			for (k = 0; k < full; k++)
				m[k] = 0xffff;
		}
		else if (full)
			c2p_row (s, d, m, full, ptab, mtab);
		if (rem)
		{
			unsigned char t[16];
			memcpy (t, s + (full << 4), rem);
			memset (t + rem, c->trans >= 0 ? c->trans : 0, 16 - rem);
			d += full * 4;
			m += full;
			if (opaque && !cb_c2pmask)
			{
				c2p_row_op (t, d, 1, ptab);
				m[0] = 0xffff;
			}
			else
				c2p_row (t, d, m, 1, ptab, mtab);
			d[0] &= keep;
			d[1] &= keep;
			d[2] &= keep;
			d[3] &= keep;
			m[0] &= keep;
		}
	}
	if (cb_convlog)
		log_add (log_Info, "cbconv %dx%d at %d,%d xo %d ser %ld cm %d op %d",
				c->w, c->h, xs, ys, xo, cb.ser, cmap->index, opaque);
	if (atari_c2plog && MUL16 (c->w, c->h) >= 8000)
		log_add (log_Info, "c2p banded %dx%d at %d,%d (t %ld)", c->w, c->h,
				xs, ys, *(volatile long *) 0x4baL);
	free (ptab);
	if (chk)
	{	/* CBPLCHK.TST: the file's against the conversion */
		long n = MUL16 (c->h, p->wpl) * 4L;
		int bad = memcmp (chk, p->pl, n * 2)
				|| memcmp (chk + n, p->mask, n >> 1);
		if (bad)
			cbp_chk_bad++;
		log_add (log_Info, "cbpl check %dx%d at %d,%d cm %d: %s", c->w, c->h,
				xs, ys, cmap->index, bad ? "DIFFERS" : "same");
		free (chk);
	}
made:
	/* no transparent pixel: the blit needs no mask (its edge masks keep
	 * it off the xo pixels left of the image - they are never asked for) */
	p->mask_full = opaque && !cb_noalign;
	c->cache_pal = -1;	/* (planar_of: not a plain conversion) */
	c->ok_serial = 0;
	c->bc_ser = cb.ser;
	c->bc_y = ys;
	c->bc_xo = xo;
	return p;
}

/* atari_stamp: an alien frame? -> its banded planar version (else NULL) */
static Canvas *
cb_stamp (Canvas *src, int xs, int ys, TFB_ColorMap *cmap)
{
	if (!cb.draw || !cmap || cmap->index < 10 || cmap->index >= 10 + cb.ncm
			|| src->kind != CV_IDX)
		return NULL;
	if (ys + src->h <= cb.wy || ys >= cb.wy + cb.ih)
		return NULL;
	if (cb_colours () && cb.hw && !cb_hold
			&& (!cb.hwsame || cb.fade != 255))
		cb_push ();	/* a colormap step: new band colours only */
	if (src->w >= 200 && src->h >= 100 && cb_logflag)
	{
		extern volatile short hw_cb_lhist[72], hw_cb_ld;
		char b[300];
		int i, n = 0;
		for (i = 0; i < 72 && n < 280; i++)
			if (hw_cb_lhist[i])
				n += sprintf (b + n, " %d:%d", i, hw_cb_lhist[i]);
		b[n] = 0;
		log_add (log_Info, "comm bands: splits %ld late %ld vbl %ld (%s; last %d)",
				hw_cb_splits - cb.splits0, hw_cb_late - cb.late0,
				*(volatile long *) &hw_vbl_count, b, hw_cb_ld);
	}
	if (!cb.hw && src->w >= 200 && src->h >= 100)
		cb_hw_on ();	/* the background: bands from the next frame */
	return cb_planar (src, xs, ys, cmap);
}


/* commanim.c: a colormap step while the bands show is a change of the
 * band colours only - nothing has to be drawn again. 0 = no bands (the
 * caller redraws the alien as the PC does). */
int
atari_comm_recolour (void)
{
	if (!cb.draw || !cb.hw)
		return 0;
	if (cb_colours () && !cb_hold && (!cb.hwsame || cb.fade != 255))
		cb_push ();
	return 1;
}

/* ------------------------------------------------------------ blitter
 * Generic planar blit: copy src rect (sx,sy,w,h) to dst at (dx,dy).
 * mode 0 = masked copy (src->mask or opaque), 1 = fill mask with colour
 * 'col', 2 = copy using an external mask. Clipped by the caller. */
extern void atext (unsigned short *dst, const unsigned short *mask,
		long rows, long words, long shift, long dstride, long pen);
extern void aerase (unsigned short *base, unsigned long *rows, long nrows,
		long p01, long p23);
extern void async_rows (unsigned short *dst, const unsigned short *src,
		unsigned long *rows, long nrows);
extern void afill (unsigned short *d, long h, long ng, long dstride,
		long lmask, long rmask, long col);
extern void ablit_mask (unsigned short *d, const unsigned short *s,
		const unsigned short *m, long h, long ngroups, long sh, long dstride,
		long sstride, long mstride, long lmask, long rmask);

/* ------------------------------------------------------------ STE BLiTTER
 * Masked copy of a 4-plane source through its 1-plane mask: per plane,
 * dest &= ~mask (OP 4), then dest |= src (OP 7); sources are 0 outside
 * their mask. Opaque sources: dest = src (OP 3). Shared bus mode with
 * Atari's restart loop, so Timer B (bottom border) is never held up. */
#define BLT ((volatile unsigned char *) 0xffff8a00L)
#define BW(o) (*(volatile unsigned short *) (BLT + (o)))
#define BL(o) (*(volatile unsigned long *) (BLT + (o)))
#define BB(o) (*(volatile unsigned char *) (BLT + (o)))
int atari_blitter;		/* 1 = present and used */
/* (stage 20) Blits whose destination is the screen on display go through
 * the CPU. The BLiTTER does a masked stamp as two passes per plane and a
 * copy one plane after the other, each across the whole rectangle: where
 * the beam passes while it works it shows planes half written - the
 * orbit's sphere flickered and the scan map (at the screen's bottom)
 * showed garbage. A CPU blit writes the four planes of a group together.
 * Back buffers (battle, lander, Sol, hyperspace) keep the BLiTTER.
 * VISBLT.TST: stage 19's way. */
static int vis_blt;
extern void * volatile hw_shown;
/* (while the arena runs - battle, lander, Sol, hyperspace - only small
 * panel draws reach the screen on display: they keep the BLiTTER, the
 * melee lost 0.3 fps by the CPU) */
#define ON_DISPLAY(p) (!vis_blt && !dbuf_on && (unsigned long) \
		((const char *) (p) - (const char *) hw_shown) < 160UL * 240)
long atari_stat_blits;

static inline void
blt_go (void)
{
	__asm__ volatile (
		"	move.b	#0x80,(%0)\n"
		"1:	tas	(%0)\n"
		"	nop\n"
		"	bmi.s	1b\n"
		: : "a" (BLT + 0x3c) : "cc", "memory");
}

static void
blt_masked (Canvas *dst, int dx, int dy, Canvas *src, int sx, int sy,
		int w, int h)
{
	int dg0 = dx >> 4, dg1 = (dx + w - 1) >> 4, nd = dg1 - dg0 + 1;
	int sg0 = sx >> 4, sg1 = (sx + w - 1) >> 4, ns = sg1 - sg0 + 1;
	unsigned short lm = 0xffff >> (dx & 15);
	unsigned short rm = 0xffff << (15 - ((dx + w - 1) & 15));
	/* with X count 1 the blitter applies the Y increment after an FXSR
	 * prefetch (found by blt_selftest): make such blits 2 words wide,
	 * the second one masked off entirely */
	if (nd == 1)
	{
		lm &= rm;
		if ((sx & 15) > (dx & 15))
		{
			nd = 2;
			rm = 0;
		}
	}
	int fxsr = (sx & 15) > (dx & 15);
	int nfsr = nd + fxsr > ns;
	int reads = nd + fxsr - nfsr;
	int skew = ((dx & 15) - (sx & 15)) & 15;
	unsigned short *d = dst->pl + (MUL16 (dy, dst->wpl) + dg0) * 4;
	unsigned short *sp = src->pl + (MUL16 (sy, src->wpl) + sg0) * 4;
	int p;

	atari_stat_blits++;
	BW (0x28) = lm;
	BW (0x2a) = 0xffff;
	BW (0x2c) = rm;
	BW (0x2e) = 8;
	BW (0x30) = dst->wpl * 8 - (nd - 1) * 8;
	BW (0x36) = nd;
	BB (0x3a) = 2;		/* HOP: source */
	BB (0x3d) = skew | (fxsr ? 0x80 : 0) | (nfsr ? 0x40 : 0);
	if (src->mask && !src->mask_full)
	{
		unsigned short *mp = src->mask + MUL16 (sy, src->wpl) + sg0;
		BW (0x20) = 2;
		BW (0x22) = src->wpl * 2 - (reads - 1) * 2;
		BB (0x3b) = 4;	/* ~s & d */
		for (p = 0; p < 4; p++)
		{
			BL (0x24) = (unsigned long) mp;
			BL (0x32) = (unsigned long) (d + p);
			BW (0x38) = h;
			blt_go ();
		}
		BB (0x3b) = 7;	/* s | d */
	}
	else
		BB (0x3b) = 3;	/* s */
	BW (0x20) = 8;
	BW (0x22) = src->wpl * 8 - (reads - 1) * 8;
	for (p = 0; p < 4; p++)
	{
		BL (0x24) = (unsigned long) (sp + p);
		BL (0x32) = (unsigned long) (d + p);
		BW (0x38) = h;
		blt_go ();
	}
}

/* a solid pen through a sprite's mask (STAMPFILL: warp-in trails, shield
 * and cloak flashes): the mask passes of blt_masked with a per-plane OP,
 * s | d where the pen has the plane's bit, ~s & d where it has not */
static void
blt_fillmask (Canvas *dst, int dx, int dy, Canvas *src, int sx, int sy,
		int w, int h, int col)
{
	int dg0 = dx >> 4, dg1 = (dx + w - 1) >> 4, nd = dg1 - dg0 + 1;
	int sg0 = sx >> 4, sg1 = (sx + w - 1) >> 4, ns = sg1 - sg0 + 1;
	unsigned short lm = 0xffff >> (dx & 15);
	unsigned short rm = 0xffff << (15 - ((dx + w - 1) & 15));
	if (nd == 1)
	{	/* (the X count 1 + FXSR quirk: see blt_masked) */
		lm &= rm;
		if ((sx & 15) > (dx & 15))
		{
			nd = 2;
			rm = 0;
		}
	}
	int fxsr = (sx & 15) > (dx & 15);
	int nfsr = nd + fxsr > ns;
	int reads = nd + fxsr - nfsr;
	int skew = ((dx & 15) - (sx & 15)) & 15;
	unsigned short *d = dst->pl + (MUL16 (dy, dst->wpl) + dg0) * 4;
	unsigned short *mp = src->mask + MUL16 (sy, src->wpl) + sg0;
	int p;

	atari_stat_blits++;
	BW (0x28) = lm;
	BW (0x2a) = 0xffff;
	BW (0x2c) = rm;
	BW (0x2e) = 8;
	BW (0x30) = dst->wpl * 8 - (nd - 1) * 8;
	BW (0x36) = nd;
	BB (0x3a) = 2;		/* HOP: source */
	BB (0x3d) = skew | (fxsr ? 0x80 : 0) | (nfsr ? 0x40 : 0);
	BW (0x20) = 2;
	BW (0x22) = src->wpl * 2 - (reads - 1) * 2;
	for (p = 0; p < 4; p++)
	{
		BB (0x3b) = (col >> p) & 1 ? 7 : 4;
		BL (0x24) = (unsigned long) mp;
		BL (0x32) = (unsigned long) (d + p);
		BW (0x38) = h;
		blt_go ();
	}
}

/* the same on the CPU */
static void
fill_mask_cpu (Canvas *dst, int dx, int dy, Canvas *src, int sx, int sy,
		int w, int h, int col)
{
	int dg0 = dx >> 4, dg1 = (dx + w - 1) >> 4, y, g;
	unsigned short lm = 0xffff >> (dx & 15);
	unsigned short rm = 0xffff << (15 - ((dx + w - 1) & 15));
	long sbit0 = ((long) dg0 << 4) - dx + sx;	/* source bit of dg0's pixel 0 */
	int sg0 = (int) (sbit0 >> 4), sh = (int) (sbit0 & 15);
	int ng = dg1 - dg0 + 1, swpl = src->wpl;
	unsigned short c0 = (col & 1) ? 0xffff : 0, c1 = (col & 2) ? 0xffff : 0;
	unsigned short c2 = (col & 4) ? 0xffff : 0, c3 = (col & 8) ? 0xffff : 0;
	for (y = 0; y < h; y++)
	{
		unsigned short *d = dst->pl + (MUL16 (dy + y, dst->wpl) + dg0) * 4;
		const unsigned short *mr = src->mask + MUL16 (sy + y, swpl);
		for (g = 0; g < ng; g++, d += 4)
		{
			int sg = sg0 + g;
			unsigned long a = (sg >= 0 && sg < swpl) ? mr[sg] : 0;
			unsigned long b = (sg + 1 >= 0 && sg + 1 < swpl) ? mr[sg + 1] : 0;
			unsigned short m = (unsigned short) (((a << 16) | b) >> (16 - sh));
			if (g == 0) m &= lm;
			if (g == ng - 1) m &= rm;
			if (!m)
				continue;
			d[0] = (d[0] & ~m) | (c0 & m);
			d[1] = (d[1] & ~m) | (c1 & m);
			d[2] = (d[2] & ~m) | (c2 & m);
			d[3] = (d[3] & ~m) | (c3 & m);
		}
	}
}

/* group-aligned rectangle to all-0 (pen 0) or all-1 (pen 15) planes:
 * one blit, the 4 planes as consecutive words */
static void
blt_fill (unsigned short *d, int ng, int h, long dstride, int ones)
{
	BW (0x28) = 0xffff;
	BW (0x2a) = 0xffff;
	BW (0x2c) = 0xffff;
	BW (0x2e) = 2;
	BW (0x30) = dstride - (ng * 4 - 1) * 2;
	BW (0x36) = ng * 4;
	BB (0x3a) = 0;		/* HOP: all ones */
	BB (0x3b) = ones ? 15 : 0;
	BB (0x3d) = 0;
	BL (0x32) = (unsigned long) d;
	BW (0x38) = h;
	blt_go ();
}

int atari_fillmask_blt = 1;	/* 0: StampFill on the CPU (self-test) */

#ifndef BLT_CORE_MIN
#define BLT_CORE_MIN 3
#endif
static int blt_core_min = 3;	/* (set at start-up after the self-test) */
static void blit_core (Canvas *dst, int dx, int dy, Canvas *src, int sx,
		int sy, int w, int h, int mode, int col, unsigned short *xmask,
		int xwpl);

extern void afill_cvm (unsigned short *pl, unsigned short *mask, long h,
		long wpl, long last, long c01, long c23);
int atari_nofillcvm;	/* (stage 76) NOFILCVM.TST: blit_core's C loop */

static void
blit (Canvas *dst, int dx, int dy, Canvas *src, int sx, int sy, int w, int h,
		int mode, int col, unsigned short *xmask, int xwpl)
{
	KD (dst);
	blit_core (dst, dx, dy, src, sx, sy, w, h, mode, col, xmask, xwpl);
}

static void
blit_core (Canvas *dst, int dx, int dy, Canvas *src, int sx, int sy, int w,
		int h, int mode, int col, unsigned short *xmask, int xwpl)
{
	int y;
	if (dst == mainc && mark_rows)
		mark (dx, dy, w, h);
	/* a fill of the whole canvas makes it one pen (font backings) */
	dst->solid = (mode == 1 && !xmask && dx == 0 && dy == 0 && w == dst->w
			&& h == dst->h) ? col : -1;
	if (mode == 1 && !xmask && dst->mask && dx == 0 && dy == 0 && w == dst->w
			&& h == dst->h)
	{	/* a whole masked canvas in one pen (font backings): the generic
		 * loop below, without its per-group source fetches */
		unsigned short last = 0xffff << (15 - ((w - 1) & 15));
		unsigned short c0 = (col & 1) ? 0xffff : 0, c1 = (col & 2) ? 0xffff : 0;
		unsigned short c2 = (col & 4) ? 0xffff : 0, c3 = (col & 8) ? 0xffff : 0;
		unsigned short *d = dst->pl, *dm = dst->mask;
		int g, n = dst->wpl - 1;
		if (dst->wpl <= 41 && !atari_nofillcvm)
		{	/* (stage 76) in assembler: ClearDrawable of the subtitle
			 * cache was ~126k cycles a page */
			afill_cvm (d, dm, h, dst->wpl, last,
					((long) c0 << 16) | c1, ((long) c2 << 16) | c3);
			return;
		}
		for (y = 0; y < h; y++)
		{
			for (g = 0; g < n; g++, d += 4)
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
		return;
	}
	if (mode == 1 && src && src->mask && !src->mask_full && !dst->mask)
	{	/* a sprite's shape in one pen (StampFill): was filled as its
		 * whole bounding rectangle by the fast path below */
		if (atari_blitter && atari_fillmask_blt
				&& MUL16 (((dx + w - 1) >> 4) - (dx >> 4) + 1, h) >= 3
				&& !ON_DISPLAY (dst->pl))
			blt_fillmask (dst, dx, dy, src, sx, sy, w, h, col);
		else
			fill_mask_cpu (dst, dx, dy, src, sx, sy, w, h, col);
		return;
	}
	if (mode == 1 && !dst->mask)
	{	/* fast path: assembler solid fill */
		int dg0 = dx >> 4, dg1 = (dx + w - 1) >> 4;
		afill (dst->pl + (MUL16 (dy, dst->wpl) + dg0) * 4, h, dg1 - dg0 + 1,
				dst->wpl * 8L, 0xffff >> (dx & 15),
				(0xffff << (15 - ((dx + w - 1) & 15))) & 0xffff, col);
		return;
	}
	if (mode == 0 && src && !dst->mask && atari_blitter
			&& MUL16 (((dx + w - 1) >> 4) - (dx >> 4) + 1, h) >= blt_core_min
			&& !ON_DISPLAY (dst->pl))
	{	/* hardware (tiny ones are cheaper on the CPU). Stage 22,
		 * BLTTIME.TST (500 masked blits, 5 ms ticks, BLiTTER / CPU):
		 * 9x4 43/47, 9x9 50/72, 12x16 69/119, 40x8 72/96 - the BLiTTER
		 * wins from 9x4 up; blt_core_min stays 3 (BLT_CORE_MIN) */
		blt_masked (dst, dx, dy, src, sx, sy, w, h);
		return;
	}
	if (mode == 0 && src && !dst->mask)
	{	/* fast path: assembler masked copy */
		int dg0 = dx >> 4, dg1 = (dx + w - 1) >> 4;
		long sbit0 = ((long) dg0 << 4) - dx + sx;
		int sg0 = (int) (sbit0 >> 4), sh = (int) (sbit0 & 15);
		ablit_mask (dst->pl + (MUL16 (dy, dst->wpl) + dg0) * 4,
				src->pl + (MUL16 (sy, src->wpl) + sg0) * 4,
				(src->mask && !src->mask_full) ? src->mask + MUL16 (sy, src->wpl) + sg0 : NULL,
				h, dg1 - dg0 + 1, sh, dst->wpl * 8L, src->wpl * 8L,
				src->wpl * 2L, 0xffff >> (dx & 15),
				(0xffff << (15 - ((dx + w - 1) & 15))) & 0xffff);
		return;
	}
	int shift = (dx & 15) - (sx & 15);
	int dg0 = dx >> 4, dg1 = (dx + w - 1) >> 4;
	unsigned short lmask = 0xffff >> (dx & 15);
	unsigned short rmask = 0xffff << (15 - ((dx + w - 1) & 15));

	for (y = 0; y < h; y++)
	{
		unsigned short *drow = dst->pl + (MUL16 ((dy + y), dst->wpl)) * 4;
		unsigned short *dmrow = dst->mask ? dst->mask + MUL16 ((dy + y), dst->wpl) : NULL;
		unsigned short *srow = src ? src->pl + (MUL16 ((sy + y), src->wpl)) * 4 : NULL;
		unsigned short *mrow = NULL;
		int g;
		if (mode == 2)
			mrow = xmask + MUL16 ((sy + y), xwpl);
		else if (src && src->mask)
			mrow = src->mask + MUL16 ((sy + y), src->wpl);

		for (g = dg0; g <= dg1; g++)
		{
			/* source bit position of the first pixel of dst group g */
			long sbit = ((long) g << 4) - dx + sx;
			unsigned short m, s0, s1, s2, s3, edge;
			int sg = (int) (sbit >> 4);	/* may be -1 */
			int sh = (int) (sbit & 15);
			unsigned long t;

#define FETCH(row, stride, off, out) do { \
	unsigned long a_ = (sg >= 0 && sg < src_wpl) ? (row)[MUL16 (sg, (stride)) + (off)] : 0; \
	unsigned long b_ = (sg + 1 >= 0 && sg + 1 < src_wpl) ? (row)[MUL16 ((sg + 1), (stride)) + (off)] : 0; \
	t = (a_ << 16) | b_; out = (unsigned short) (t >> (16 - sh)); } while (0)

			int src_wpl = mode == 2 ? xwpl : (src ? src->wpl : 0);
			if (mrow)
			{
				FETCH (mrow, 1, 0, m);
			}
			else
				m = 0xffff;
			edge = 0xffff;
			if (g == dg0)
				edge &= lmask;
			if (g == dg1)
				edge &= rmask;
			m &= edge;
			if (!m)
				continue;
			{
				unsigned short *d = drow + g * 4;
				unsigned short nm = ~m;
				if (mode == 1)
				{
					d[0] = (d[0] & nm) | ((col & 1) ? m : 0);
					d[1] = (d[1] & nm) | ((col & 2) ? m : 0);
					d[2] = (d[2] & nm) | ((col & 4) ? m : 0);
					d[3] = (d[3] & nm) | ((col & 8) ? m : 0);
				}
				else
				{
					src_wpl = src->wpl;
					FETCH (srow, 4, 0, s0);
					FETCH (srow, 4, 1, s1);
					FETCH (srow, 4, 2, s2);
					FETCH (srow, 4, 3, s3);
					d[0] = (d[0] & nm) | (s0 & m);
					d[1] = (d[1] & nm) | (s1 & m);
					d[2] = (d[2] & nm) | (s2 & m);
					d[3] = (d[3] & nm) | (s3 & m);
				}
				if (dmrow)
					dmrow[g] |= m;
			}
#undef FETCH
		}
	}
	(void) shift;
}

extern int atari_selftest_full (void);

/* (stage 19) ablit_mask's shift-free path (source and destination groups
 * line up) against a plain C loop: masked and opaque, 1..7 groups, every
 * edge mask. Returns the number of bad cases. */
static int
ablit0_selftest (int n)
{
	/* (malloc'd, not BSS: the heap is tight at the intro) */
	unsigned short *sp = malloc ((6 * 8 * 5 + 2 * 8 * 10 * 4) * 2);
	unsigned short *sm = sp + 6 * 8 * 4, *da = sm + 6 * 8, *db = da + 8 * 10 * 4;
	unsigned short r = 23456;
	int i, bad = 0;
	if (!sp)
		return -1;
#define RND() (r ^= r << 7, r ^= r >> 9, r ^= r << 8, (int) (r & 0x7fff))
	for (i = 0; i < n; i++)
	{
		int ng = 1 + i % 7, h = 1 + RND () % 6, g0 = RND () % (10 - ng + 1);
		int op = (i / 7) & 1, k, y, g, pl;
		unsigned short lm = 0xffff >> (RND () & 15);
		unsigned short rm = 0xffff << (RND () & 15);
		if ((i & 3) == 0)
			lm = rm = 0xffff;
		for (k = 0; k < 6 * 8; k++)
		{
			int q = RND ();
			sm[k] = (q & 3) == 0 ? 0 : (q & 3) == 1 ? 0xffff : RND () | RND ();
			for (pl = 0; pl < 4; pl++)
				sp[k * 4 + pl] = (RND () ^ (r << 1)) & (op ? 0xffff : sm[k]);
		}
		for (k = 0; k < 8 * 10 * 4; k++)
			da[k] = db[k] = RND () ^ (r << 1);
		for (y = 0; y < h; y++)
			for (g = 0; g < ng; g++)
			{
				unsigned short m = op ? 0xffff : sm[y * 8 + g];
				if (g == 0) m &= lm;
				if (g == ng - 1) m &= rm;
				for (pl = 0; pl < 4; pl++)
				{
					unsigned short *d = &da[((y + 1) * 10 + g0 + g) * 4 + pl];
					*d = (*d & ~m) | (sp[(y * 8 + g) * 4 + pl] & m);
				}
			}
		ablit_mask (db + (10 + g0) * 4, sp, op ? NULL : sm, h, ng, 0, 80, 64,
				16, lm, rm);
		if (memcmp (da, db, 8 * 10 * 4 * 2))
			bad++;
	}
#undef RND
	free (sp);
	return bad;
}

/* (stage 33) ablit_mask's opaque shifted path (no mask, sh 1..15) against
 * the formula of its generic loop: dest group g, plane k = (S[g] << sh |
 * S[g+1] >> (16 - sh)) through the edge masks. Returns the bad cases. */
static int
aosh_selftest (int n)
{
	unsigned short *sp = malloc ((9 * 4 * 3 + 2 * 12 * 4 * 4) * 2);
	unsigned short *da = sp + 9 * 4 * 3, *db = da + 12 * 4 * 4;
	unsigned short r = 4321;
	int i, bad = 0;
	if (!sp)
		return -1;
#define RND() (r ^= r << 7, r ^= r >> 9, r ^= r << 8, (int) (r & 0x7fff))
	for (i = 0; i < n; i++)
	{
		int ng = 1 + i % 8, h = 1 + RND () % 3, g0 = RND () % (12 - ng + 1);
		int sh = 1 + (i / 8) % 15, k, y, g, pl;
		unsigned short lm = 0xffff >> (RND () & 15);
		unsigned short rm = 0xffff << (RND () & 15);
		if ((i & 3) == 0)
			lm = rm = 0xffff;
		for (k = 0; k < 9 * 4 * 3; k++)
			sp[k] = RND () ^ (r << 1);
		for (k = 0; k < 12 * 4 * 4; k++)
			da[k] = db[k] = RND () ^ (r << 1);
		for (y = 0; y < h; y++)
			for (g = 0; g < ng; g++)
			{
				unsigned short m = 0xffff;
				if (g == 0) m &= lm;
				if (g == ng - 1) m &= rm;
				for (pl = 0; pl < 4; pl++)
				{
					unsigned long t = ((unsigned long) sp[(y * 9 + g) * 4 + pl]
							<< 16) | sp[(y * 9 + g + 1) * 4 + pl];
					unsigned short v = (unsigned short) (t >> (16 - sh));
					unsigned short *d = &da[((y + 1) * 12 + g0 + g) * 4 + pl];
					*d = (*d & ~m) | (v & m);
				}
			}
		ablit_mask (db + (12 + g0) * 4, sp, NULL, h, ng, sh, 96, 72, 0,
				lm, rm);
		if (memcmp (da, db, 12 * 4 * 4 * 2))
			bad++;
	}
#undef RND
	free (sp);
	return bad;
}

/* (stage 33) afill (its middle groups by a jump into predecrement movems)
 * against a C loop: 1..20 groups, edge masks, pens. Returns the bad cases. */
static int
afill_selftest (int n)
{
	unsigned short *a = malloc (2 * 20 * 4 * 6 * 2);
	unsigned short *b = a + 20 * 4 * 6;
	unsigned short r = 777;
	int i, bad = 0;
	if (!a)
		return -1;
#define RND() (r ^= r << 7, r ^= r >> 9, r ^= r << 8, (int) (r & 0x7fff))
	for (i = 0; i < n; i++)
	{
		int ng = 1 + i % 20, h = 1 + RND () % 4, g0 = RND () % (20 - ng + 1);
		int col = RND () & 15, k, y, g, pl;
		unsigned short lm = 0xffff >> (RND () & 15);
		unsigned short rm = 0xffff << (RND () & 15);
		for (k = 0; k < 20 * 4 * 6; k++)
			a[k] = b[k] = RND () ^ (r << 1);
		for (y = 0; y < h; y++)
			for (g = 0; g < ng; g++)
			{
				unsigned short m = 0xffff;
				if (g == 0) m &= lm;
				if (g == ng - 1) m &= rm;
				for (pl = 0; pl < 4; pl++)
				{
					unsigned short *d = &a[((y + 1) * 20 + g0 + g) * 4 + pl];
					*d = (*d & ~m) | (((col >> pl) & 1) ? m : 0);
				}
			}
		afill (b + (20 + g0) * 4, h, ng, 160, lm, rm, col);
		if (memcmp (a, b, 20 * 4 * 6 * 2))
			bad++;
	}
#undef RND
	free (a);
	return bad;
}

/* Blitter self-test: random masked blits, hardware vs the CPU routine.
 * Returns the number of mismatching cases (0 = good). */
static int
blt_selftest (int n)
{
	/* 128 pixels wide (alignments and shifts are what matter; at full
	 * width the set-up and compares were most of 1.5 s at every start) */
#define TW 128
	Canvas *a = new_planar (TW, 48, 0), *b = new_planar (TW, 48, 0);
	Canvas *sp = new_planar (64, 40, 1);
	unsigned short r = 12345;
	int i, bad = 0, keep = atari_blitter;
	/* xorshift16: word shifts only (the 32-bit LCG went through __mulsi3
	 * ~5000 times a case: 400 cases were 130 s of black screen at boot) */
#define RND() (r ^= r << 7, r ^= r >> 9, r ^= r << 8, (int) (r & 0x7fff))
	if (!a || !b || !sp || !a->pl || !b->pl || !sp->pl || !sp->mask)
		return -1;
	for (i = 0; i < n; i++)
	{
		int w = 1 + RND () % 60, h = 1 + RND () % 40, k, x, y;
		int sx = RND () % 8, sy = RND () % 4, dx = RND () % (TW - 20) - 8, dy = RND () % 12;
		int cw = w, ch = h, csx = sx, csy = sy;
		if (sx + w > 64) w = 64 - sx;
		if (sy + h > 40) h = 40 - sy;
		cw = w; ch = h;
		/* random sprite, 0 outside its mask (a new one every 8th case,
		 * every 4th with SELFTEST.TST; the cases between take other
		 * shifts and clips of it) */
		if ((i & (atari_selftest_full () ? 3 : 7)) == 0)
		{
		for (k = 0; k < 40 * 4 * 4; k++)
			sp->pl[k] = RND () ^ (r << 1);
		for (k = 0; k < 40 * 4; k++)
			sp->mask[k] = RND () | RND ();
		for (y = 0; y < 40; y++)
			for (x = 0; x < 4; x++)
			{
				unsigned short m = sp->mask[y * 4 + x];
				for (k = 0; k < 4; k++)
					sp->pl[(y * 4 + x) * 4 + k] &= m;
			}
		}
		/* random background now and then; else the last case's result
		 * (a and b are equal after a good case) */
		if ((i & 7) == 0)
		{
			for (k = 0; k < 48 * TW / 4; k++)
				a->pl[k] = RND () ^ (r << 1);
			memcpy (b->pl, a->pl, 48 * TW / 2L);
		}
		if (dx < 0) { csx -= dx; cw += dx; dx = 0; }
		if (dx + cw > TW) cw = TW - dx;
		if (dy + ch > 48) ch = 48 - dy;
		if (cw <= 0)
			continue;
		atari_blitter = 0;
		if (i % 3 == 2)
		{	/* StampFill: a pen through the mask */
			int col = RND () & 15;
			fill_mask_cpu (a, dx, dy, sp, csx, csy, cw, ch, col);
			blt_fillmask (b, dx, dy, sp, csx, csy, cw, ch, col);
		}
		else
		{
		blit (a, dx, dy, sp, csx, csy, cw, ch, 0, 0, NULL, 0);
		blt_masked (b, dx, dy, sp, csx, csy, cw, ch);
		}
		if (memcmp (a->pl, b->pl, 48 * TW / 2L))
		{
			if (bad < 5)
			{
				int q, nq = 0;
				log_add (log_Warning, "blitter test %d: w %d h %d sx %d sy %d dx %d dy %d",
						i, cw, ch, csx, csy, dx, dy);
				for (q = 0; q < 48 * TW / 4 && nq < 4; q++)
					if (a->pl[q] != b->pl[q])
					{
						log_add (log_Warning, "  row %d group %d plane %d: cpu %04x blt %04x",
								q / (TW / 4), (q % (TW / 4)) / 4, q % 4, a->pl[q], b->pl[q]);
						nq++;
					}
			}
			bad++;
			memcpy (b->pl, a->pl, 48 * TW / 2L);
		}
	}
#undef RND
#undef TW
	atari_blitter = keep;
	free_canvas (a);
	free_canvas (b);
	free_canvas (sp);
	return bad;
}

/* clip a draw of an object at (x,y) size (w,h) to the target; returns 0
 * if nothing is visible; adjusts source offset */
static int
clip_rect (Canvas *t, int *x, int *y, int *w, int *h, int *sx, int *sy)
{
	int x0, y0, x1, y1;
	get_clip (t, &x0, &y0, &x1, &y1);
	if (*x < x0) { *sx += x0 - *x; *w -= x0 - *x; *x = x0; }
	if (*y < y0) { *sy += y0 - *y; *h -= y0 - *y; *y = y0; }
	if (*x + *w > x1) *w = x1 - *x;
	if (*y + *h > y1) *h = y1 - *y;
	return *w > 0 && *h > 0;
}

/* generic pixel write for non-planar targets */
static void
put_any (Canvas *t, int x, int y, Color c)
{
	if (t->kind == CV_PLANAR)
	{
		if (c.a < 128 && t->mask)
		{	/* transparent (WriteFramePixelColors with alpha: the shield
			 * halo's inside was opaque black) */
			unsigned short *p = t->pl + (MUL16 (y, t->wpl) + (x >> 4)) * 4;
			unsigned short nb = ~(0x8000 >> (x & 15));
			p[0] &= nb;
			p[1] &= nb;
			p[2] &= nb;
			p[3] &= nb;
			t->mask[MUL16 (y, t->wpl) + (x >> 4)] &= nb;
			t->solid = -1;
			t->mask_full = 0;
		}
		else
			pset (t, x, y, pen (c));
	}
	else if (t->kind == CV_RGB)
		t->rgb[MUL16 (y, t->w) + x] = c;
	else
	{	/* IDX target: nearest palette entry (rare) */
		int i, best = 0;
		long bd = 0x7fffffffL;
		for (i = 0; i < 256; i++)
		{
			Color q = pal_get (t, i);
			long dr = c.r - q.r, dg = c.g - q.g, db = c.b - q.b;
			long d = dr * dr + dg * dg + db * db;
			if (i != t->trans && d < bd) { bd = d; best = i; }
		}
		t->idx[MUL16 (y, t->w) + x] = best;
	}
	invalidate (t);
}

static Color
get_any (Canvas *c, int x, int y)
{
	Color z = {0, 0, 0, 0};
	if (x < 0 || y < 0 || x >= c->w || y >= c->h)
		return z;
	if (c->kind == CV_RGB)
		return c->rgb[MUL16 (y, c->w) + x];
	if (c->kind == CV_IDX)
	{
		int v = c->idx[MUL16 (y, c->w) + x];
		z = pal_get (c, v);
		z.a = (v == c->trans) ? 0 : 255;
		return z;
	}
	z = atari_pal[pget (c, x, y)];
	z.a = mget (c, x, y) ? 255 : 0;
	return z;
}

static int
opaque_any (Canvas *c, int x, int y)
{
	if (x < 0 || y < 0 || x >= c->w || y >= c->h)
		return 0;
	if (c->kind == CV_RGB)
	{
		const Color *q = &c->rgb[MUL16 (y, c->w) + x];
		return q->a >= 128 && !(c->rgbkey && q->r == c->key.r
				&& q->g == c->key.g && q->b == c->key.b);
	}
	if (c->kind == CV_IDX)
		return c->idx[MUL16 (y, c->w) + x] != c->trans;
	return mget (c, x, y);
}

/* ------------------------------------------------------------ API */
static void
draw_canvas (Canvas *src, TFB_ColorMap *cmap, int x, int y, Canvas *t,
		int fillmode, Color fill)
{
	int sx = 0, sy = 0, w = src->w, h = src->h;
	if (t->kind != CV_PLANAR)
	{	/* slow path: per pixel */
		int i, j;
		int x0, y0, x1, y1;
		get_clip (t, &x0, &y0, &x1, &y1);
		for (j = 0; j < h; j++)
			for (i = 0; i < w; i++)
			{
				int tx = x + i, ty = y + j;
				if (tx < x0 || ty < y0 || tx >= x1 || ty >= y1)
					continue;
				if (!opaque_any (src, i, j))
					continue;
				put_any (t, tx, ty, fillmode ? fill : get_any (src, i, j));
			}
		return;
	}
	src = planar_of (src, cmap);
	if (!clip_rect (t, &x, &y, &w, &h, &sx, &sy))
		return;
	blit (t, x, y, src, sx, sy, w, h, fillmode ? 1 : 0, pen (fill), NULL, 0);
}

static int
mode_skips (DrawMode mode)
{
	if (mode.kind == DRAW_ALPHA && mode.factor < 128)
		return 1;
	if (mode.kind == DRAW_ADDITIVE && mode.factor <= 0)
		return 1;
	return 0;
}

static unsigned long dsq[511];	/* (stage 83) d * d for d = -255..255 */
static char dsq_ok;
int atari_noadn;	/* (stage 83) NOADN.TST: disp_nearest's search in C */
extern long adisp_near (const unsigned char *sc, long r, long g, long b,
		const unsigned long *q);

/* (stage 83) the screen line of a work canvas's row 0 while the flash
 * makes a frame of a rectangle of the screen (flash.c): its rows are
 * matched against the picture bands of the lines they will be shown on.
 * Before, the frame's row j took the bands of screen line j - the main
 * menu's highlighted item was worked out in the colours of the top of the
 * picture (wrong pens in its text). */
int atari_add_yoff;

/* nearest pen of what the screen shows: a picture's own 16 colours when
 * one is up (pens = its indices), else the default palette's LUT */
static int
disp_nearest (int r, int g, int b, int y)
{
	int i, best = 0;
	long bd = 0x7fffffffL;
	const Color *sc;
	if (!spal_on)
		return lutv (((r & 0xf0) << 4) | (g & 0xf0) | (b >> 4));
	sc = spal_row (y);
	/* (stage 83) the squares from a table: the same sums (3 r2 + 4 g2 +
	 * 2 b2), no multiplies - the main menu's flash asks this 16 times for
	 * each pen map */
	if (!dsq_ok)
	{
		for (i = 0; i < 256; i++)
			dsq[255 + i] = dsq[255 - i] = (unsigned long) i * i;
		dsq_ok = 1;
	}
	if (!atari_noadn)
		return (int) adisp_near ((const unsigned char *) sc, r, g, b,
				dsq + 255);
	{
		const unsigned long *q = dsq + 255;
		for (i = 0; i < 16; i++)
		{
			unsigned long a = q[r - sc[i].r], c = q[g - sc[i].g],
					e = q[b - sc[i].b];
			long d = (long) ((a << 1) + a + (c << 2) + (e << 1));
			if (d < bd)
			{
				bd = d;
				best = i;
			}
		}
	}
	return best;
}

/* DRAW_ADDITIVE (UQM's flash overlays: the main menu's highlighted item is
 * white text on black added at -3/16 .. +3/16): target + source * factor /
 * 255 per pixel, factor < 0 subtracts; black source pixels change nothing
 * (stage 9 drew the overlay as an opaque picture: a black box around the
 * text). Per pixel in C: small images, and the flash caches its frames. */
/* one (source pen << 4 | target pen) pair: 0x80 | pen to write, or 0x40
 * leave the pixel (a black source without lift; the same pen where there
 * is no mask to add to) */
static int
add_col (Color s, int tpen, const Color *dpal, int factor, int lift, int ty,
		int masked)
{
	Color d = dpal[tpen];
	int r, g, b, np;
	if (!(s.r | s.g | s.b) && !lift)
		return 0x40;
	r = d.r + (MUL16 (s.r, factor) >> 8) + lift;
	g = d.g + (MUL16 (s.g, factor) >> 8) + lift;
	b = d.b + (MUL16 (s.b, factor) >> 8) + lift;
	r = r < 0 ? 0 : r > 255 ? 255 : r;
	g = g < 0 ? 0 : g > 255 ? 255 : g;
	b = b < 0 ? 0 : b > 255 ? 255 : b;
	np = disp_nearest (r, g, b, ty);
	return (np == tpen && !masked) ? 0x40 : 0x80 | np;
}

static int
add_pair (int k, const Color *dpal, int factor, int lift, int ty, int masked)
{
	Color s = atari_pal[k >> 4], d = dpal[k & 15];
	int r, g, b, np;
	if (!(s.r | s.g | s.b) && !lift)
		return 0x40;
	r = d.r + (MUL16 (s.r, factor) >> 8) + lift;
	g = d.g + (MUL16 (s.g, factor) >> 8) + lift;
	b = d.b + (MUL16 (s.b, factor) >> 8) + lift;
	r = r < 0 ? 0 : r > 255 ? 255 : r;
	g = g < 0 ? 0 : g > 255 ? 255 : g;
	b = b < 0 ? 0 : b > 255 ? 255 : b;
	np = disp_nearest (r, g, b, ty);
	return (np == (k & 15) && !masked) ? 0x40 : 0x80 | np;
}

int atari_noaddfast;	/* NOADDF.TST: per pixel through get_any / put_any */
int atari_noaddgrp;	/* (stage 83) NOADDG.TST: the IDX overlay pixel by pixel */
int atari_addgchk;	/* (stage 83) ADDGCHK.TST: both, compared */
long atari_addg_n, atari_addg_chk, atari_addg_diff;
extern void aidx_gm (const unsigned char *idx, long w, long v,
		unsigned short *gm);
extern void aadd_grp (unsigned short *tp, const unsigned short *gm, long ng,
		const unsigned char *map, unsigned short *tm);
int atari_nosparse;	/* NOSPARSE.TST: colour-cycled overlays by c2p + blit */

static void
draw_additive (Canvas *src, int x, int y, Canvas *t, int factor)
{
	int i, j, x0, y0, x1, y1, lift = 0;
	int yo = t == mainc ? 0 : atari_add_yoff;	/* (stage 83) */
	/* a highlight (the melee ship pick, the game's menus: the original at
	 * 1.0 <-> 1.5 times its brightness) hardly moves a pen of 16 - the
	 * cursor was invisible: above 1.0 the cell is also lifted towards
	 * white (+76 at 1.5), black included (blue panel -> light blue) */
	if (factor > 255)
		lift = MUL16 (factor - 255, 5) >> 3;
	/* a small step (the main menu's +-3/16) often lands on the same pen
	 * of 16: doubled, the selected item visibly pulses grey -> white ->
	 * grey -> dark grey (the PC's is a gentle glow) */
	if (factor > -128 && factor < 128)
		factor *= 2;
	get_clip (t, &x0, &y0, &x1, &y1);
	if (src->kind == CV_PLANAR && t->kind == CV_PLANAR && !src->pkey
			&& !atari_noaddfast)
	{	/* (stage 18) planar onto planar - every highlight and overlay
		 * the flash makes: the result pen only depends on the two pens
		 * (and the row's colours under a picture palette), so it is
		 * worked out once per pair. Was ~3500 cycles a pixel through
		 * get_any / put_any: the shipyard's cursor took 1.9 s a flash
		 * frame, a menu highlight ~0.2 s. Same pixels as the loop below. */
		unsigned char memo[256];
		const Color *dpal = NULL;
		int i0 = x < x0 ? x0 - x : 0, i1 = src->w;
		if (x + i1 > x1)
			i1 = x1 - x;
		for (j = 0; j < src->h; j++)
		{
			int ty = y + j;
			const unsigned short *sp, *sm;
			unsigned short *tp, *tm;
			const Color *rp;
			if (ty < y0 || ty >= y1)
				continue;
			rp = spal_on ? spal_row (ty + yo) : atari_pal;
			if (rp != dpal)
			{
				dpal = rp;
				memset (memo, 0xff, sizeof memo);
			}
			sp = src->pl + MUL16 (j, src->wpl) * 4;
			sm = src->mask ? src->mask + MUL16 (j, src->wpl) : NULL;
			tp = t->pl + MUL16 (ty, t->wpl) * 4;
			tm = t->mask ? t->mask + MUL16 (ty, t->wpl) : NULL;
			if (i0 >= i1)
				continue;
			if (!(x & 15) && !i0)
			{	/* source and target groups line up (the flash's frames):
				 * 16 pixels at a time - every pixel of the group with
				 * the same pen pair as its first one left is found by
				 * plane logic and written together; flat areas take 1-3
				 * rounds a group instead of 16 pixels at ~600 cycles */
				int ng = (i1 + 15) >> 4, g;
				unsigned short lastm = (i1 & 15) ? (unsigned short)
						(0xffff << (16 - (i1 & 15))) : 0xffff;
				const unsigned short *sq = sp;
				unsigned short *q = tp + ((x >> 4) << 2);
				unsigned short *tmq = tm ? tm + (x >> 4) : NULL;
				for (g = 0; g < ng; g++, sq += 4, q += 4)
				{
					register unsigned short rem = sm ? sm[g] : 0xffff;
					register unsigned short s0, s1, s2, s3, t0, t1, t2, t3;
					unsigned short wrote = 0;
					if (g == ng - 1)
						rem &= lastm;
					if (!rem)
						continue;
					s0 = sq[0]; s1 = sq[1]; s2 = sq[2]; s3 = sq[3];
					t0 = q[0]; t1 = q[1]; t2 = q[2]; t3 = q[3];
					do
					{
						register unsigned short b = rem & -rem, m = rem;
						register int k = 0;
						int np;
						if (s0 & b) k = 16, m &= s0; else m &= ~s0;
						if (s1 & b) k |= 32, m &= s1; else m &= ~s1;
						if (s2 & b) k |= 64, m &= s2; else m &= ~s2;
						if (s3 & b) k |= 128, m &= s3; else m &= ~s3;
						if (t0 & b) k |= 1, m &= t0; else m &= ~t0;
						if (t1 & b) k |= 2, m &= t1; else m &= ~t1;
						if (t2 & b) k |= 4, m &= t2; else m &= ~t2;
						if (t3 & b) k |= 8, m &= t3; else m &= ~t3;
						rem &= ~m;
						np = memo[k];
						if (np == 0xff)
							np = memo[k] = add_pair (k, dpal, factor, lift,
									ty + yo, tm != NULL);
						if (np & 0x40)
							continue;
						wrote |= m;
						if (np & 1) t0 |= m; else t0 &= ~m;
						if (np & 2) t1 |= m; else t1 &= ~m;
						if (np & 4) t2 |= m; else t2 &= ~m;
						if (np & 8) t3 |= m; else t3 &= ~m;
					}
					while (rem);
					if (wrote)
					{
						q[0] = t0; q[1] = t1; q[2] = t2; q[3] = t3;
						if (tmq)
							tmq[g] |= wrote;
					}
				}
				continue;
			}
			{	/* running bit masks and group pointers: no variable
				 * shifts, no indexing in the pixel loop */
				register const unsigned short *sq = sp + ((i0 >> 4) << 2);
				register unsigned short *q = tp + (((x + i0) >> 4) << 2);
				register unsigned short sb = 0x8000 >> (i0 & 15);
				register unsigned short tb = 0x8000 >> ((x + i0) & 15);
				const unsigned short *smq = sm ? sm + (i0 >> 4) : NULL;
				unsigned short *tmq = tm ? tm + ((x + i0) >> 4) : NULL;
				unsigned short smw = smq ? *smq : 0xffff;
				int n = i1 - i0;
				do
				{
					if (smw & sb)
					{
						register int k = 0;
						int np;
						if (sq[0] & sb) k = 16;
						if (sq[1] & sb) k |= 32;
						if (sq[2] & sb) k |= 64;
						if (sq[3] & sb) k |= 128;
						if (q[0] & tb) k |= 1;
						if (q[1] & tb) k |= 2;
						if (q[2] & tb) k |= 4;
						if (q[3] & tb) k |= 8;
						np = memo[k];
						if (np == 0xff)
							np = memo[k] = add_pair (k, dpal, factor, lift,
									ty + yo, tm != NULL);
						if (!(np & 0x40))
						{
							if (np & 1) q[0] |= tb; else q[0] &= ~tb;
							if (np & 2) q[1] |= tb; else q[1] &= ~tb;
							if (np & 4) q[2] |= tb; else q[2] &= ~tb;
							if (np & 8) q[3] |= tb; else q[3] &= ~tb;
							if (tmq)
								*tmq |= tb;
						}
					}
					if (!(sb >>= 1))
					{
						sb = 0x8000;
						sq += 4;
						if (smq)
							smw = *++smq;
					}
					if (!(tb >>= 1))
					{
						tb = 0x8000;
						q += 4;
						if (tmq)
							tmq++;
					}
				}
				while (--n);
			}
		}
		t->solid = -1;
		invalidate (t);
		return;
	}
	if (src->kind == CV_IDX && t->kind == CV_PLANAR && !atari_noaddfast
			&& src->ncolors > 0 && src->ncolors <= 256)
	{	/* (stage 21) an indexed source onto planar: the main menu's item
		 * overlays (newgame-001..005, 114 x 21 etc.). Through the loop
		 * below each pixel cost ~5000 cycles under the menu's picture
		 * bands (get_any, then disp_nearest's 16-pen search): ~1.5 s for
		 * each of the flash's 8 cached frames, made again after every
		 * cursor move - the menu crawled at ~2 frames a second. The
		 * result pen only depends on (source index, target pen, the
		 * row's colours): memoised per palette run of rows. Same pixels
		 * as the loop below (NOADDF.TST). */
		int nc = src->ncolors;
		unsigned char *memo;
		unsigned short *chk_res = NULL, *chk_pl = NULL;
		long chk_n = 0, chk_m = 0;
		/* (stage 83) the overlay in groups: the main menu's flash frames
		 * (114 x 21 .. 139 x 27, two colours: black and the text's) took
		 * 230-380 ticks each through the loop below - 8 of them after
		 * every cursor move, the menu stalling ~2-3 s. Each colour that
		 * adds anything gets a 16-pen map per band of rows (16
		 * disp_nearest), its pixels a mask a group (aidx_gm), and the map
		 * goes onto the planes by rounds of plane logic (aadd_grp): the
		 * same pens as the loop below (add_col for every pen pair).
		 * Needs the source's left edge on a group's: the flash's frames
		 * (at 0, 0) are. NOADDG.TST: the loop below. */
		if (!(x & 15) && x >= x0 && x + src->w <= x1 && nc <= 16
				&& !atari_noaddgrp)
		{
			int ng = (src->w + 15) >> 4, v, nact = 0;
			unsigned char act[16], map[16][16];
			unsigned short *gm = malloc ((size_t) ng * 2);
			const Color *dpal = NULL;
			int masked = t->mask != NULL;
			if (gm && atari_addgchk && y >= 0 && y + src->h <= t->h)
			{	/* the rows as they were, to run the loop below too */
				chk_n = MUL16 (src->h, t->wpl) << 2;
				chk_m = t->mask ? MUL16 (src->h, t->wpl) : 0;
				chk_pl = malloc ((size_t) (chk_n + chk_m) * 4);
				if (chk_pl)
				{
					memcpy (chk_pl, t->pl + (MUL16 (y, t->wpl) << 2),
							chk_n * 2);
					if (chk_m)
						memcpy (chk_pl + chk_n, t->mask
								+ MUL16 (y, t->wpl), chk_m * 2);
				}
			}
			if (gm)
			{
				atari_addg_n++;
				for (v = 0; v < nc; v++)
				{
					Color c = src->pal[v];
					if (v != src->trans && ((c.r | c.g | c.b) || lift))
						act[nact++] = v;
				}
				for (j = 0; j < src->h && nact; j++)
				{
					int ty = y + j, k;
					const Color *rp;
					unsigned short *tp, *tmr;
					if (ty < y0 || ty >= y1)
						continue;
					rp = spal_on ? spal_row (ty + yo) : atari_pal;
					if (rp != dpal)
					{
						dpal = rp;
						for (k = 0; k < nact; k++)
						{
							int p;
							for (p = 0; p < 16; p++)
								map[k][p] = add_col (src->pal[act[k]], p,
										dpal, factor, lift, ty + yo, masked);
						}
					}
					tp = t->pl + (MUL16 (ty, t->wpl) << 2) + ((x >> 4) << 2);
					tmr = masked ? t->mask + MUL16 (ty, t->wpl) + (x >> 4)
							: NULL;
					for (k = 0; k < nact; k++)
					{
						aidx_gm (src->idx + MUL16 (j, src->w), src->w,
								act[k], gm);
						aadd_grp (tp, gm, ng, map[k], tmr);
					}
				}
				free (gm);
				if (!chk_pl)
				{
					t->solid = -1;
					invalidate (t);
					return;
				}
				/* ADDGCHK: keep this result, the old rows back, then
				 * the loop below; compared at its end */
				chk_res = chk_pl + chk_n + chk_m;
				memcpy (chk_res, t->pl + (MUL16 (y, t->wpl) << 2),
						chk_n * 2);
				if (chk_m)
					memcpy (chk_res + chk_n, t->mask + MUL16 (y, t->wpl),
							chk_m * 2);
				memcpy (t->pl + (MUL16 (y, t->wpl) << 2), chk_pl, chk_n * 2);
				if (chk_m)
					memcpy (t->mask + MUL16 (y, t->wpl), chk_pl + chk_n,
							chk_m * 2);
			}
		}
		memo = malloc ((size_t) nc << 4);
		if (memo)
		{
			const Color *dpal = NULL;
			int i0 = x < x0 ? x0 - x : 0, i1 = src->w;
			int masked = t->mask != NULL;
			if (x + i1 > x1)
				i1 = x1 - x;
			for (j = 0; j < src->h && i0 < i1; j++)
			{
				int ty = y + j, n;
				const unsigned char *ip;
				const Color *rp;
				register unsigned short *q;
				register unsigned short tb;
				unsigned short *tmq;
				if (ty < y0 || ty >= y1)
					continue;
				rp = spal_on ? spal_row (ty + yo) : atari_pal;
				if (rp != dpal)
				{
					dpal = rp;
					memset (memo, 0xff, (size_t) nc << 4);
				}
				ip = src->idx + MUL16 (j, src->w) + i0;
				q = t->pl + ((MUL16 (ty, t->wpl) + ((x + i0) >> 4)) << 2);
				tmq = masked ? t->mask + MUL16 (ty, t->wpl)
						+ ((x + i0) >> 4) : NULL;
				tb = 0x8000 >> ((x + i0) & 15);
				n = i1 - i0;
				do
				{
					int v = *ip++;
					if (v != src->trans && v < nc)
					{
						register int tp = 0, np;
						unsigned char *mp;
						if (q[0] & tb) tp = 1;
						if (q[1] & tb) tp |= 2;
						if (q[2] & tb) tp |= 4;
						if (q[3] & tb) tp |= 8;
						mp = memo + (v << 4) + tp;
						np = *mp;
						if (np == 0xff)
							np = *mp = add_col (src->pal[v], tp, dpal,
									factor, lift, ty + yo, masked);
						if (!(np & 0x40))
						{
							if (np & 1) q[0] |= tb; else q[0] &= ~tb;
							if (np & 2) q[1] |= tb; else q[1] &= ~tb;
							if (np & 4) q[2] |= tb; else q[2] &= ~tb;
							if (np & 8) q[3] |= tb; else q[3] &= ~tb;
							if (tmq)
								*tmq |= tb;
						}
					}
					if (!(tb >>= 1))
					{
						tb = 0x8000;
						q += 4;
						if (tmq)
							tmq++;
					}
				}
				while (--n);
			}
			free (memo);
			if (chk_res)
			{
				long k, d = 0;
				const unsigned short *a = t->pl + (MUL16 (y, t->wpl) << 2);
				for (k = 0; k < chk_n; k++)
					d += a[k] != chk_res[k];
				a = t->mask + MUL16 (y, t->wpl);
				for (k = 0; k < chk_m; k++)
					d += a[k] != chk_res[chk_n + k];
				atari_addg_chk++;
				if (d)
					atari_addg_diff++;
			}
			free (chk_pl);
			t->solid = -1;
			invalidate (t);
			return;
		}
	}
	for (j = 0; j < src->h; j++)
	{
		int ty = y + j;
		if (ty < y0 || ty >= y1)
			continue;
		for (i = 0; i < src->w; i++)
		{
			int tx = x + i, r, g, b;
			Color s, d;
			if (tx < x0 || tx >= x1 || !opaque_any (src, i, j))
				continue;
			s = get_any (src, i, j);
			if (!(s.r | s.g | s.b) && !lift)
				continue;
			if (t->kind == CV_PLANAR)
				d = (spal_on ? spal_row (ty + yo) : atari_pal)[pget (t, tx, ty)];
			else
				d = get_any (t, tx, ty);
			r = d.r + (MUL16 (s.r, factor) >> 8) + lift;
			g = d.g + (MUL16 (s.g, factor) >> 8) + lift;
			b = d.b + (MUL16 (s.b, factor) >> 8) + lift;
			r = r < 0 ? 0 : r > 255 ? 255 : r;
			g = g < 0 ? 0 : g > 255 ? 255 : g;
			b = b < 0 ? 0 : b > 255 ? 255 : b;
			if (t->kind == CV_PLANAR)
				pset (t, tx, ty, disp_nearest (r, g, b, ty + yo));
			else
			{
				d.r = r; d.g = g; d.b = b;
				put_any (t, tx, ty, d);
			}
		}
	}
	invalidate (t);
}

void
TFB_DrawCanvas_Image (TFB_Image *img, int x, int y, int scale,
		int scaleMode, TFB_ColorMap *cmap, DrawMode mode, TFB_Canvas target)
{
	KD (target);
	OVL_TOUCH (target);
	Canvas *src;
	Color none = {0, 0, 0, 0};
	if (!img)
		return;
	PROBE (target, 1, x, y, (long) img->NormalImg, scale,
			y - img->NormalHs.y - 2, y - img->NormalHs.y
			+ ((Canvas *) img->NormalImg)->h + 2, goto out)
	atari_stat_img++;
	if (mode.kind == DRAW_ADDITIVE && mode.factor
			&& (scale == 0 || scale == GSCALE_IDENTITY))
	{	/* (the flash overlays and highlights; also subtracts) */
		src = img->NormalImg;
		draw_additive (src, x - img->NormalHs.x, y - img->NormalHs.y,
				target, mode.factor);
		goto out;
	}
	if (mode_skips (mode))
		goto out;
	if (scale != 0 && scale != GSCALE_IDENTITY)
	{
		TFB_DrawImage_FixScaling (img, scale, TFB_SCALE_NEAREST);
		src = img->ScaledImg;
		x -= img->last_scale_hs.x;
		y -= img->last_scale_hs.y;
	}
	else
	{
		src = img->NormalImg;
		x -= img->NormalHs.x;
		y -= img->NormalHs.y;
	}
	if (target == mainc)
		pic_palette (src, y);
	draw_canvas (src, cmap, x, y, target, 0, none);
	pal_push ();
out:
	if (cmap)
		TFB_ReturnColorMap (cmap);
	(void) scaleMode;
}

/* (stage 18) A large image that is mostly holes and is drawn again and
 * again with a moving colormap (the shipyard's power lines: 207 x 96, 969
 * pixels, 15 colour steps a second - each one a 1.2M-cycle c2p of the
 * whole frame and a masked blit): its opaque pixels are listed once, by
 * palette index, for its place on the screen, and set there with the
 * colormap's current pens (amisc.s asparse, ~100 cycles a pixel). Looked
 * at only when the image comes back under another colormap version, used
 * only unclipped. Same pixels as the blit. Returns 0: draw it as usual.
 * List: word count of indices, then per index {index, n, n x {group byte
 * offset, bit}}. */
extern long atari_heap_free (long *largest);
extern void asparse (void *base, const unsigned short *list, long n,
		long pen);

#define SPARSE_MIN 4096
#define SPARSE_MAX 2048

/* (stage 96) The 200-line layout leaves out rows of such a picture (ste200.c
 * ste_cut_stamp: drawn in clipped strips, so never sparse - the shipyard
 * stood still ~0.3 s at each colour step). ste_cut_cycle sets the rows here
 * around one DrawStamp: the list is made without them, or nothing is drawn
 * and atari_sparse_did stays 0. */
const unsigned char *atari_sparse_cut;
int atari_sparse_did;
static const unsigned char *sparse_lcut;	/* the last list's */

static int
sparse_stamp (Canvas *c, TFB_ColorMap *cmap, int x, int y, int x0, int y0,
		int x1, int y1, int oy)
{
	const unsigned char *cut = atari_sparse_cut;
	const unsigned char *pens;
	const unsigned short *e;
	int n;
	if (c->sp_state == 2 || atari_nosparse)
		return 0;
	if (!c->sp_state && MUL16 (c->w, c->h) < SPARSE_MIN)
	{
		c->sp_state = 2;	/* small: never */
		return 0;
	}
	if (!c->sp_state && (!c->cache || c->cache_cmap == cmap->ste_serial
			|| c->cache_cmapidx != cmap->index))
		return 0;	/* not (yet) a colour cycle */
	{
		int top = y, bot = y + c->h;
		if (cut)
		{	/* (rows of the stamp's origin oy, 0 up) */
			const unsigned char *q;
			for (q = cut; *q != 255 && oy + *q < bot; q++)
			{
				if (oy + *q < y)
					top--;
			}
			bot -= q - cut;
		}
		if (x < x0 || top < y0 || x + c->w > x1 || bot > y1)
			return 0;	/* clipped: the blit */
	}
	if (!c->sp_state || c->sp_x != x || c->sp_y != y || sparse_lcut != cut)
	{
		long k, np = MUL16 (c->w, c->h), cnt = 0;
		const unsigned char *s = c->idx;
		unsigned short *o, cntof[256];
		unsigned short *at[256];
		int px, py, tr = c->trans, ni = 0;
		free (c->sparse);
		c->sparse = NULL;
		c->sp_state = 2;
		memset (cntof, 0, sizeof cntof);
		for (k = 0; k < np && cnt <= SPARSE_MAX; k++)
			if (s[k] != tr)
			{
				cnt++;
				if (!cntof[s[k]]++)
					ni++;
			}
		if (cnt > SPARSE_MAX || cnt * 8 > np || !cnt
				|| atari_heap_free (NULL) < 96 * 1024L)	/* (stage 90: was
				 * 256 - a talk's holds in RAM had switched it off) */
			return 0;
		o = c->sparse = malloc (2 + ni * 4L + cnt * 4);
		if (!o)
			return 0;
		if (cut)
		{	/* the pixels of the rows left in only */
			const unsigned char *q = cut;
			memset (cntof, 0, sizeof cntof);
			ni = 0;
			for (py = 0; py < c->h; py++)
			{
				while (*q != 255 && oy + *q < y + py)
					q++;
				if (*q != 255 && oy + *q == y + py)
					continue;
				for (px = 0; px < c->w; px++)
					if (s[(long) MUL16 (py, c->w) + px] != tr
							&& !cntof[s[(long) MUL16 (py, c->w) + px]]++)
						ni++;
			}
		}
		*o++ = ni;
		for (k = 0; k < 256; k++)
			if (cntof[k])
			{
				*o++ = k;
				*o++ = cntof[k];
				at[k] = o;
				o += cntof[k] * 2;
			}
		int up = 0;	/* rows left out so far */
		const unsigned char *q = cut;
		for (py = 0; py < c->h; py++)
		{
			if (cut)
			{
				while (*q != 255 && oy + *q < y + py)
					q++, up++;
				if (*q != 255 && oy + *q == y + py)
				{
					s += c->w;
					continue;
				}
			}
			for (px = 0; px < c->w; px++, s++)
				if (*s != tr)
				{
					int tx = x + px;
					*at[*s]++ = MUL16 (y + py - up, 160) + ((tx >> 4) << 3);
					*at[*s]++ = 0x8000 >> (tx & 15);
				}
		}
		sparse_lcut = cut;
		c->sp_state = 1;
		c->sp_x = x;
		c->sp_y = y;
	}
	pens = cmap_pens (cmap);
	e = c->sparse;
	for (n = *e++; n--; )
	{
		int ix = e[0], k = e[1];
		asparse (mainc->pl, e + 2, k, pens[ix]);
		e += 2 + k * 2;
	}
	mainc->solid = -1;
	return 1;
}

/* (stage 20) The comm subtitle as an overlay. An animation step draws the
 * alien's frames onto the screen on display and comm.c puts the subtitle
 * back over them afterwards: where the beam passed between the two, the
 * frame showed without its text (the Ur-Quan probe's eyes ate the
 * subtitle, flashing, in real time on Steem). The PC draws both into a
 * back buffer. Here, while comm.c's animation step runs with a subtitle
 * up (atari_overlay_use), a stamp onto the screen that meets the
 * subtitle cache's box is made in a scratch copy of its 16-pixel groups -
 * the screen's pixels, the frame, the text over it - and copied back in
 * one pass. comm.c names the cache by calling atari_overlay_capture
 * around its stamp of it (position as drawn). NOSUBCMP.TST: off.
 * (stage 75) The scratch copy is made when the conversation begins
 * (atari_overlay_prep), before a tune or speech is held whole in RAM: it
 * was made at the first stamp under the text, after the holds, and with
 * less than 96 KB free then the composition was off for good - the eyes
 * ate the subtitle again (Steem: 49 KB free under the Ur-Quan tune's
 * hold). If it cannot be had, it is tried again at the next stamp; the
 * stamps drawn without it are counted (comm end). */
#define OVL_H 112
static long ovl_nomem;
static TFB_Image *ovl_img;
static int ovl_x, ovl_y, ovl_cap, ovl_on, ovl_off = -1;
static Canvas *ovl_s;
long atari_ovl_n;	/* stamps composed (logged at comm end) */
/* (stage 76) the text mask way (ovl_compose): comm.c bumps atari_ovl_gen
 * when new text goes into the subtitle cache; atari_stamp notes where the
 * first stamp of each text landed (ovl_v*: its clipped rectangle on the
 * screen); ovl_tmask makes the text's 1-plane mask at its place on the
 * screen (20 words a row) once a text. */
long atari_ovl_gen;
long atari_ovl_nm;	/* of atari_ovl_n: drawn under the text by its mask */
static long ovl_vgen = -1, ovl_tmgen = -1;
static int ovl_vx0, ovl_vy0, ovl_vx1, ovl_vy1;
static unsigned short *ovl_tm;
static int ovl_tmcap, ovl_tmx, ovl_tmy, ovl_tmrows;
static Canvas *ovl_tmop;
static signed char ovl_nomask = -1;	/* NOSUBMSK.TST: the scratch way */

void
atari_overlay_capture (int on)
{
	ovl_cap = on;
}

/* (stage 76) a step's stamps that met the text but were drawn plainly
 * over it (ovl_compose returned 0 after its intersection test): with none
 * (and the composition on), comm.c need not stamp the text again after
 * the step - every frame under it came by its mask or the scratch copy,
 * which leave the text whole. NOSUBSKP.TST: always again. */
static int ovl_step_on;
static signed char ovl_noskip = -1;

void
atari_overlay_use (int on)
{
	if (ovl_off < 0)
		ovl_off = atari_flag_present ("NOSUBCMP.TST");
	ovl_on = on && ovl_img && !ovl_off;
	if (on)
	{
		ovl_plain = 0;
		ovl_step_on = ovl_on;
	}
}

int
atari_overlay_clean (void)
{
	if (ovl_noskip < 0)
		ovl_noskip = atari_flag_present ("NOSUBSKP.TST");
	return ovl_step_on && !ovl_plain && !ovl_noskip;
}

static int
ovl_scratch (void)
{
	if (ovl_s)
		return 1;
	if (!(ovl_s = new_planar (320, OVL_H, 0)) || !ovl_s->pl)
	{
		if (ovl_s)
			free_canvas (ovl_s);
		ovl_s = NULL;
		return 0;
	}
	return 1;
}

/* (stage 75) at the conversation's start (atari_comm_begin) */
void
atari_overlay_prep (void)
{
	if (ovl_off < 0)
		ovl_off = atari_flag_present ("NOSUBCMP.TST");
	if (!ovl_off)
		ovl_scratch ();
}

long
atari_ovl_nomem (void)
{
	return ovl_nomem;
}

void
atari_overlay_drop (void)
{
	ovl_nomem = 0;
	ovl_img = NULL;
	ovl_on = ovl_cap = 0;
	ovl_vgen = ovl_tmgen = -1;
	free (ovl_tm);
	ovl_tm = NULL;
	ovl_tmcap = 0;
	if (ovl_s)
	{
		free_canvas (ovl_s);
		ovl_s = NULL;
	}
}

/* (stage 76) Only the rows that meet the subtitle's box are composed;
 * the frame's rows above and below it go straight onto the screen (they
 * have no text to lose). The copies in and out are acopy_grp (ablit.s,
 * half the cycles of gcc's loop), and an opaque frame's copy in is its
 * edge groups only (the blit overwrites the groups between). Stage 75:
 * ~44k cycles a conversation frame in the two copies. NOSUBROW.TST: the
 * whole frame composed and copied as before. */
extern void acopy_grp (void *dst, const void *src, long rows, long ng,
		long dstride, long sstride);
extern void ablit_maskx (unsigned short *d, const unsigned short *s,
		const unsigned short *m, const unsigned short *t, long h, long ng,
		long dstride, long sstride, long mstride, long tstride, long lmask,
		long rmask);
static signed char ovl_allrows = -1;

/* (stage 76) The subtitle's text pixels as a 1-plane mask at their place
 * on the screen, for the rows and columns where the text's first stamp
 * landed (atari_stamp: ovl_v*) - that is where the text is on the
 * screen: ovl_tm row r is screen row ovl_vy0 + r, 20 words (16 pixels
 * each). Made once a text (atari_ovl_gen) and place; 0 = cannot (no full
 * stamp seen for this text, no memory). */
static int
ovl_tmask (Canvas *op)
{
	unsigned short col[20];
	int y, k, g, sh, rows = ovl_vy1 - ovl_vy0, k0, k1;
	if (ovl_vgen != atari_ovl_gen || rows <= 0)
		return 0;
	if (ovl_tm && ovl_tmgen == atari_ovl_gen && ovl_tmop == op
			&& ovl_tmx == ovl_x && ovl_tmy == ovl_y)
		return 1;
	if (rows > ovl_tmcap)
	{
		free (ovl_tm);
		ovl_tm = malloc (rows * 40L);
		ovl_tmcap = ovl_tm ? rows : 0;
		if (!ovl_tm)
			return 0;
	}
	memset (ovl_tm, 0, rows * 40L);
	for (g = 0; g < 20; g++)
	{	/* the columns the stamp reached */
		int g0 = g << 4, a = ovl_vx0 > g0 ? ovl_vx0 - g0 : 0;
		int z = ovl_vx1 < g0 + 16 ? ovl_vx1 - g0 : 16;
		col[g] = z > a ? (unsigned short) ((0xffffu >> a)
				& (0xffffu << (16 - z))) : 0;
	}
	sh = ovl_x & 15;
	/* the cache's words that reach the stamp's columns */
	k0 = (ovl_vx0 - (ovl_x & ~15)) >> 4;
	k1 = ((ovl_vx1 - 1 - (ovl_x & ~15)) >> 4) + 1;
	if (k0 < 0)
		k0 = 0;
	if (k1 > op->wpl)
		k1 = op->wpl;
	for (y = ovl_vy0; y < ovl_vy1; y++)
	{
		int r = y - ovl_y;
		const unsigned short *m;
		unsigned short *t = ovl_tm + MUL16 (y - ovl_vy0, 20);
		if (r < 0 || r >= op->h)
			continue;
		m = op->mask + MUL16 (r, op->wpl);
		for (k = k0, g = (ovl_x >> 4) + k0; k < k1; k++, g++)
		{	/* (ovl_x may be negative: its groups off the left skipped) */
			unsigned short w = m[k];
			if (!w)
				continue;
			if (g >= 0 && g < 20)
				t[g] |= w >> sh;
			if (sh && g + 1 >= 0 && g + 1 < 20)
				t[g + 1] |= (unsigned short) (w << (16 - sh));
		}
		for (g = (ovl_vx0 >> 4); g <= ((ovl_vx1 - 1) >> 4); g++)
			t[g] &= col[g];
	}
	ovl_tmgen = atari_ovl_gen;
	ovl_tmop = op;
	ovl_tmx = ovl_x;
	ovl_tmy = ovl_y;
	return 1;
}

static int
ovl_compose (int x, int y, Canvas *src, int sx, int sy, int w, int h)
{
	Canvas *ov = ovl_img->NormalImg, *op;
	int ix0, iy0, ix1, iy1, cy0, cy1, g0, ng, direct;
	unsigned short *scr, *scp;
	if (!ov)
		return 0;
	ix0 = x > ovl_x ? x : ovl_x;
	iy0 = y > ovl_y ? y : ovl_y;
	ix1 = x + w < ovl_x + ov->w ? x + w : ovl_x + ov->w;
	iy1 = y + h < ovl_y + ov->h ? y + h : ovl_y + ov->h;
	if (ix1 <= ix0 || iy1 <= iy0)
		return 0;	/* not under the subtitle: a plain blit */
	ovl_plain++;	/* (until it is drawn here: below) */
	if (ovl_allrows < 0)
		ovl_allrows = atari_flag_present ("NOSUBROW.TST");
	cy0 = iy0;	/* the rows composed */
	cy1 = iy1;
	if (ovl_allrows)
	{	/* (as before stage 76) */
		cy0 = y;
		cy1 = y + h;
	}
	if (mainc->wpl != 20 || mainc->mask)
		return 0;
	op = planar_of (ov, NULL);
	if (!op || !op->mask || op->mask_full)
		return 0;
	if (ovl_nomask < 0)
		ovl_nomask = atari_flag_present ("NOSUBMSK.TST");
	/* (stage 76) the text's mask at the frame's place: the cache's own
	 * when it sits on a group boundary and the frame lies inside the
	 * columns its stamp reached (the usual: no mask to make); else
	 * ovl_tmask's */
	direct = !(ovl_x & 15) && ovl_x >= 0 && ovl_vgen == atari_ovl_gen
			&& x >= ovl_vx0 && x + w <= ovl_vx1;
	if (!ovl_nomask && !ovl_allrows && !((sx - x) & 15)
			&& (direct || ovl_tmask (op)))
	{	/* (stage 76) The text is on the screen already: the frame goes
		 * straight onto it through its mask less the text's pixels -
		 * each group written once, the text never touched (what the
		 * scratch way below shows, without its copies) */
		int g0 = x >> 4, ng = ((x + w - 1) >> 4) - g0 + 1;
		int sg0 = (sx - x + (g0 << 4)) >> 4;
		const unsigned short *tp;
		long ts;
		/* the rows with text on the screen (the stamp's rectangle);
		 * the frame's others straight on */
		int ty0 = y > ovl_vy0 ? y : ovl_vy0, ty1 = y + h < ovl_vy1
				? y + h : ovl_vy1;
		if (ty1 <= ty0)
			ty0 = ty1 = y + h;
		if (ty0 > y)
			blit (mainc, x, y, src, sx, sy, w, ty0 - y, 0, 0, NULL, 0);
		if (y + h > ty1)
			blit (mainc, x, ty1, src, sx, sy + (ty1 - y), w, y + h - ty1,
					0, 0, NULL, 0);
		if (ty1 <= ty0)
		{	/* (no text on the screen in its rows) */
			ovl_plain--;
			return 1;
		}
		sy += ty0 - y;
		if (direct)
		{
			tp = op->mask + MUL16 (ty0 - ovl_y, op->wpl) + (g0 - (ovl_x >> 4));
			ts = op->wpl * 2L;
		}
		else
		{
			tp = ovl_tm + MUL16 (ty0 - ovl_vy0, 20) + g0;
			ts = 40;
		}
		KD (mainc);
		if (mark_rows)
			mark (x, ty0, w, ty1 - ty0);
		mainc->solid = -1;
		ablit_maskx (mainc->pl + (MUL16 (ty0, 20) + g0) * 4,
				src->pl + (MUL16 (sy, src->wpl) + sg0) * 4,
				(src->mask && !src->mask_full)
				? src->mask + MUL16 (sy, src->wpl) + sg0 : NULL,
				tp, ty1 - ty0, ng, 160, src->wpl * 8L, src->wpl * 2L, ts,
				0xffff >> (x & 15),
				(0xffff << (15 - ((x + w - 1) & 15))) & 0xffff);
		atari_ovl_n++;
		atari_ovl_nm++;
		ovl_plain--;
		return 1;
	}
	if (cy1 - cy0 > OVL_H)
		return 0;
	if (!ovl_scratch ())
	{
		ovl_nomem++;	/* (drawn as before; tried again next time) */
		return 0;
	}
	/* the rows above and below the subtitle's: straight on */
	if (cy0 > y)
		blit (mainc, x, y, src, sx, sy, w, cy0 - y, 0, 0, NULL, 0);
	if (y + h > cy1)
		blit (mainc, x, cy1, src, sx, sy + (cy1 - y), w, y + h - cy1,
				0, 0, NULL, 0);
	sy += cy0 - y;
	h = cy1 - cy0;
	y = cy0;
	g0 = x >> 4;
	ng = ((x + w - 1) >> 4) - g0 + 1;
	scr = mainc->pl + (MUL16 (y, 20) + g0) * 4;
	scp = ovl_s->pl + g0 * 4;
	/* the screen's groups ... */
	if ((src->mask && !src->mask_full) || ovl_allrows)
		acopy_grp (scp, scr, h, ng, 160, 160);
	else
	{	/* an opaque frame: only its edge groups keep screen pixels */
		if (x & 15)
			acopy_grp (scp, scr, h, 1, 160, 160);
		if (((x + w) & 15) && (ng > 1 || !(x & 15)))
			acopy_grp (scp + (ng - 1) * 4, scr + (ng - 1) * 4, h, 1,
					160, 160);
	}
	/* ... the frame, the text over it ... */
	blit_core (ovl_s, x, 0, src, sx, sy, w, h, 0, 0, NULL, 0);
	blit_core (ovl_s, ix0, iy0 - y, op, ix0 - ovl_x, iy0 - ovl_y,
			ix1 - ix0, iy1 - iy0, 0, 0, NULL, 0);
	/* ... back in one pass: each group's four planes together */
	KD (mainc);
	if (mark_rows)
		mark (g0 << 4, y, ng << 4, h);
	acopy_grp (scr, scp, h, ng, 160, 160);
	atari_ovl_n++;
	ovl_plain--;
	return 1;
}

/* (stage 75) SUBCHK.TST: the subtitle's text pixels on the screen are
 * noted after each animation step's redraw (comm.c UpdateAnimations) and
 * compared at the next step's start and after its frames: any that
 * changed - a frame drawn over the text - are logged (UQM.LOG "SUBCHK").
 * Slow (a pixel at a time): a test, not for play. */
#define CHK_MAX 16000
extern volatile long hw_vbl_count;
static short *chk_x, *chk_y;
static unsigned char *chk_p;
static int chk_n, chk_on = -1;
long atari_chk_bad[4], atari_chk_runs[4];

static int
chk_pen_at (const Canvas *c, int x, int y)
{
	const unsigned short *w = (const unsigned short *) c->pl
			+ ((long) y * c->wpl + (x >> 4)) * 4;
	unsigned short b = 0x8000 >> (x & 15);
	return ((w[0] & b) ? 1 : 0) | ((w[1] & b) ? 2 : 0)
			| ((w[2] & b) ? 4 : 0) | ((w[3] & b) ? 8 : 0);
}

int
atari_ovl_chk_on (void)
{
	if (chk_on < 0)
	{
		chk_on = atari_flag_present ("SUBCHK.TST");
		if (chk_on)
		{
			chk_x = malloc (CHK_MAX * 2L);
			chk_y = malloc (CHK_MAX * 2L);
			chk_p = malloc (CHK_MAX);
			if (!chk_x || !chk_y || !chk_p)
				chk_on = 0;
		}
	}
	return chk_on;
}

void
atari_ovl_snap (void)
{
	Canvas *ov, *op;
	int x, y;
	chk_n = 0;
	if (!atari_ovl_chk_on () || !ovl_img || !mainc || mainc->wpl != 20)
		return;
	ov = ovl_img->NormalImg;
	op = ov ? planar_of (ov, NULL) : NULL;
	if (!op || !op->mask)
		return;
	for (y = 0; y < op->h; y++)
	{
		int sy = ovl_y + y;
		if (sy < 0 || sy >= 240)
			continue;
		if (ovl_vgen == atari_ovl_gen && (sy < ovl_vy0 || sy >= ovl_vy1))
			continue;	/* (stage 76) only where its stamp put the text */
		for (x = 0; x < op->w && chk_n < CHK_MAX; x++)
		{
			int sx = ovl_x + x, pp;
			if (ovl_vgen == atari_ovl_gen && (sx < ovl_vx0 || sx >= ovl_vx1))
				continue;
			if (sx < 0 || sx >= 320 || !(op->mask[(long) y * op->wpl
					+ (x >> 4)] & (0x8000 >> (x & 15))))
				continue;
			pp = chk_pen_at (op, x, y);
			if (chk_pen_at (mainc, sx, sy) != pp)
				continue;	/* (clipped off: not on the screen) */
			chk_x[chk_n] = sx;
			chk_y[chk_n] = sy;
			chk_p[chk_n++] = pp;
		}
	}
}

void
atari_ovl_check (int where)
{
	int i, bad = 0, x0 = 999, x1 = -1, y0 = 999, y1 = -1;
	if (!chk_on || !chk_n)
		return;
	atari_chk_runs[where]++;
	for (i = 0; i < chk_n; i++)
		if (chk_pen_at (mainc, chk_x[i], chk_y[i]) != chk_p[i])
		{
			bad++;
			if (chk_x[i] < x0) x0 = chk_x[i];
			if (chk_x[i] > x1) x1 = chk_x[i];
			if (chk_y[i] < y0) y0 = chk_y[i];
			if (chk_y[i] > y1) y1 = chk_y[i];
		}
	if (bad)
	{
		if (atari_chk_bad[where]++ < 12)
			log_add (log_Info, "SUBCHK: %s: %d of %d text pixels changed at"
					" %d-%d, %d-%d (vbl %ld)", where == 0 ? "between steps"
					: where == 1 ? "after the frames" : "other", bad, chk_n,
					x0, x1, y0, y1, *(volatile long *) &hw_vbl_count);
	}
}

/* Stamp straight onto the main screen (TFB_Prim_Stamp, unscaled):
 * clipped to the current context, no draw command. */
void
atari_stamp (TFB_Image *img, int x, int y, TFB_ColorMap *cmap,
		DrawMode mode, const RECT *clip)
{
	Canvas *src;
	int sx = 0, sy = 0, w, h, x0 = 0, y0 = 0, x1 = 320, y1 = 240;
	if (atari_probe && mainc)
	{	/* (stage 45) which picture (made / changed since) and colormap */
		atari_probe_note ((unsigned long) ((Canvas *) img->NormalImg)->born,
				0, 0);
		atari_probe_note (cmap ? ((unsigned long) cmap->index << 24)
				^ (unsigned long) cmap->ste_serial : 0xffffffffUL, 0, 0);
	}
	PROBE (mainc, 1, x, y, (long) img->NormalImg, 0, y - img->NormalHs.y - 2,
			y - img->NormalHs.y + ((Canvas *) img->NormalImg)->h + 2, goto out)
	atari_stat_img++;
	if (mode.kind != DRAW_REPLACE && mode_skips (mode))
		goto out;
	src = img->NormalImg;
	x -= img->NormalHs.x;
	y -= img->NormalHs.y;
	int capd = 0;
	if (ovl_cap)
	{	/* (comm.c: this is the subtitle cache, see ovl_compose) */
		ovl_cap = 0;
		ovl_img = img;
		ovl_x = x;
		ovl_y = y;
		capd = ovl_vgen != atari_ovl_gen;	/* (a new text's first) */
	}
	w = src->w;
	h = src->h;
	if (clip && clip->extent.width)
	{
		if (clip->corner.x > 0) x0 = clip->corner.x;
		if (clip->corner.y > 0) y0 = clip->corner.y;
		if (clip->corner.x + clip->extent.width < 320)
			x1 = clip->corner.x + clip->extent.width;
		if (clip->corner.y + clip->extent.height < 240)
			y1 = clip->corner.y + clip->extent.height;
	}
	if (band_y0 > y0) y0 = band_y0;
	if (band_y1 < y1) y1 = band_y1;
	if (x < x0) { sx = x0 - x; w -= sx; x = x0; }
	if (y < y0) { sy = y0 - y; h -= sy; y = y0; }
	if (x + w > x1) w = x1 - x;
	if (y + h > y1) h = y1 - y;
	if (capd)
	{	/* (stage 76) where this text's full stamp is on the screen */
		ovl_vgen = atari_ovl_gen;
		ovl_vx0 = x;
		ovl_vy0 = y;
		ovl_vx1 = w > 0 && h > 0 ? x + w : x;
		ovl_vy1 = w > 0 && h > 0 ? y + h : y;
	}
	if (w > 0 && h > 0)
	{	/* only now (visible) make sure the planar version is current */
		Canvas *bsrc = cb.draw ? cb_stamp (src, x - sx, y - sy, cmap) : NULL;
		pic_palette (src, y - sy);
		if (!bsrc && cmap && src->kind == CV_IDX && src->sp_state != 2
				&& (src->sp_state == 1 || (src->cache
				&& src->cache_cmap != cmap->ste_serial))
				&& src->trans >= 0 && !src->spal && mainc->wpl == 20
				&& !mainc->mask && (atari_sparse_cut
				? sparse_stamp (src, cmap, x - sx, y - sy, x0, y0, x1, y1,
					y - sy + img->NormalHs.y)
				: sparse_stamp (src, cmap, x - sx, y - sy,
					x, y, x + w, y + h, 0)))
		{
			atari_sparse_did = 1;
			OVL_TOUCH (mainc);	/* (stage 76: the sparse way is not composed) */
			if (mark_rows)
				mark (x, y, w, h);
			pal_push ();
			goto out;
		}
		if (atari_sparse_cut)
			goto out;	/* (stage 96: the caller's strips then) */
		if (bsrc)
			sx += src->bc_xo;	/* (the banded version's left margin) */
		src = bsrc ? bsrc : planar_of (src, cmap);
		if (src && !(ovl_on && img != ovl_img
				&& ovl_compose (x, y, src, sx, sy, w, h)))
			blit (mainc, x, y, src, sx, sy, w, h, 0, 0, NULL, 0);
		pal_push ();
	}
out:
	if (cmap)
		TFB_ReturnColorMap (cmap);
}

/* (stage 37) TFB_Prim_Stamp onto the screen outside the arena phase (the
 * Starmap's ~500 stars, the lander's scan map replays, menus): a plain
 * unscaled replace without the probe, comm bands, subtitle overlay, a
 * picture's palette or the sparse path - the same clip, planar cache,
 * marking and blit as atari_stamp, without the colormap's reference and
 * mutex. 0 = not taken (the caller goes the usual way). NOLEANSTAMP.TST:
 * never taken. */
extern TFB_ColorMap *atari_peek_colormap (int index);
static signed char lean_off = -1;
int
atari_stamp_lean (TFB_Image *img, int x, int y, DrawMode mode,
		const RECT *clip)
{
	Canvas *src = img->NormalImg, *p;
	TFB_ColorMap *cmap = NULL;
	int sx = 0, sy = 0, w, h, x0 = 0, y0 = 0, x1 = 320, y1 = 240;
	if (lean_off)
	{
		if (lean_off > 0)
			return 0;
		lean_off = atari_test_flag ("NOLEANSTAMP.TST") ? 1 : 0;
		if (lean_off)
			return 0;
	}
	if (mode.kind != DRAW_REPLACE || arena_rec || atari_probe || cb.draw
			|| ovl_cap || ovl_on || mainc->mask
			|| atari_sparse_cut)	/* (stage 96: atari_stamp's part) */
		return 0;
	if (src->kind == CV_IDX)
	{
		if (src->w >= 288 && src->h >= 180)
			return 0;	/* (a picture: pic_palette) */
		if (img->colormap_index != -1)
		{
			cmap = atari_peek_colormap (img->colormap_index);
			if (!cmap)
				return 0;
			if (src->sp_state != 2 && (src->sp_state == 1 || (src->cache
					&& src->cache_cmap != cmap->ste_serial))
					&& src->trans >= 0 && !src->spal)
				return 0;	/* (the sparse path may take it) */
		}
	}
	else if (src->kind != CV_PLANAR)
		return 0;
	atari_stat_img++;
	x -= img->NormalHs.x;
	y -= img->NormalHs.y;
	w = src->w;
	h = src->h;
	if (clip && clip->extent.width)
	{
		if (clip->corner.x > 0) x0 = clip->corner.x;
		if (clip->corner.y > 0) y0 = clip->corner.y;
		if (clip->corner.x + clip->extent.width < 320)
			x1 = clip->corner.x + clip->extent.width;
		if (clip->corner.y + clip->extent.height < 240)
			y1 = clip->corner.y + clip->extent.height;
	}
	if (band_y0 > y0) y0 = band_y0;
	if (band_y1 < y1) y1 = band_y1;
	if (x < x0) { sx = x0 - x; w -= sx; x = x0; }
	if (y < y0) { sy = y0 - y; h -= sy; y = y0; }
	if (x + w > x1) w = x1 - x;
	if (y + h > y1) h = y1 - y;
	if (w <= 0 || h <= 0)
		return 1;
	if (src->kind == CV_PLANAR)
		p = src;
	else
	{
		p = src->cache;
		if (!p || src->cache_pal != atari_pal_version
				|| src->cache_cmap != (cmap ? cmap->ste_serial : -1)
				|| (cmap && src->cache_cmapidx != cmap->index))
			p = planar_of (src, cmap);
		if (!p)
			return 1;
	}
	blit (mainc, x, y, p, sx, sy, w, h, 0, 0, NULL, 0);
	pal_push ();
	return 1;
}

/* TFB_Prim_StampFill straight onto the main screen (unscaled): the
 * sprite's shape in one colour, clipped to the current context. The
 * planar version (for its mask) is the one the stamps use, so filled and
 * normal draws of one image do not rebuild each other's cache. */
static Canvas *stamp_canvas (TFB_Image *img);

void
atari_stampfill (TFB_Image *img, int x, int y, Color color, DrawMode mode,
		const RECT *clip)
{
	OVL_TOUCH (mainc);
	Canvas *src = img->NormalImg, *p;
	int sx = 0, sy = 0, w, h, x0 = 0, y0 = 0, x1 = 320, y1 = 240;
	PROBE (mainc, 2, x, y, (long) img->NormalImg,
			((long) color.r << 16) | (color.g << 8) | color.b,
			y - img->NormalHs.y - 2, y - img->NormalHs.y + src->h + 2, return)
	if (mode.kind != DRAW_REPLACE && mode_skips (mode))
		return;
	x -= img->NormalHs.x;
	y -= img->NormalHs.y;
	w = src->w;
	h = src->h;
	if (clip && clip->extent.width)
	{
		if (clip->corner.x > 0) x0 = clip->corner.x;
		if (clip->corner.y > 0) y0 = clip->corner.y;
		if (clip->corner.x + clip->extent.width < 320)
			x1 = clip->corner.x + clip->extent.width;
		if (clip->corner.y + clip->extent.height < 240)
			y1 = clip->corner.y + clip->extent.height;
	}
	if (band_y0 > y0) y0 = band_y0;
	if (band_y1 < y1) y1 = band_y1;
	if (x < x0) { sx = x0 - x; w -= sx; x = x0; }
	if (y < y0) { sy = y0 - y; h -= sy; y = y0; }
	if (x + w > x1) w = x1 - x;
	if (y + h > y1) h = y1 - y;
	if (w <= 0 || h <= 0)
		return;
	p = stamp_canvas (img);
	if (!p)
		p = planar_of (src, NULL);
	if (p)
		blit (mainc, x, y, p, sx, sy, w, h, 1, pen (color), NULL, 0);
}

/* atari_stamp for DrawBatch in the arena phase (DRAW_REPLACE, unscaled,
 * dirty rectangles on): the same clip, cache check, marking and blit,
 * without the general-purpose layers. Returns 0 if it cannot be used. */
extern TFB_ColorMap *atari_peek_colormap (int index);

static int
atari_stamp_fast_c (TFB_Image *img, int x, int y, const RECT *clip)
{
	Canvas *src = img->NormalImg, *p;
	TFB_ColorMap *cmap = NULL;
	int sx = 0, sy = 0, w, h, x0 = 0, y0 = 0, x1 = 320, y1 = 240;
	if (!arena_rec || mainc->mask)
		return 0;
	if (src->kind == CV_IDX && img->colormap_index != -1)
	{
		cmap = atari_peek_colormap (img->colormap_index);
		if (!cmap)
			return 0;
	}
	atari_stat_img++;
	x -= img->NormalHs.x;
	y -= img->NormalHs.y;
	w = src->w;
	h = src->h;
	if (clip && clip->extent.width)
	{
		if (clip->corner.x > 0) x0 = clip->corner.x;
		if (clip->corner.y > 0) y0 = clip->corner.y;
		if (clip->corner.x + clip->extent.width < 320)
			x1 = clip->corner.x + clip->extent.width;
		if (clip->corner.y + clip->extent.height < 240)
			y1 = clip->corner.y + clip->extent.height;
	}
	if (x < x0) { sx = x0 - x; w -= sx; x = x0; }
	if (y < y0) { sy = y0 - y; h -= sy; y = y0; }
	if (x + w > x1) w = x1 - x;
	if (y + h > y1) h = y1 - y;
	if (w <= 0 || h <= 0)
		return 1;
	if (src->kind == CV_PLANAR)
		p = src;
	else
	{
		p = src->cache;
		if (!p || src->cache_pal != atari_pal_version
				|| src->cache_cmap != (cmap ? cmap->ste_serial : -1)
				|| (cmap && src->cache_cmapidx != cmap->index))
			p = planar_of (src, cmap);
		if (!p)
			return 1;
	}
	{	/* mark (arena): a group-aligned rectangle */
		int g0 = x >> 4, ng = ((x + w - 1) >> 4) - g0 + 1;
		if (drect_n[back] < RECT_MAX)
		{
			struct drect *d = &drects[back][drect_n[back]++];
			d->g0 = g0;
			d->ng = ng;
			d->y = y;
			d->h = h;
		}
		else
		{
			unsigned long m = group_mask (x, w), *r = mark_rows + y;
			int k = h;
			if (y < dirty_lo[back]) dirty_lo[back] = y;
			if (y + h > dirty_hi[back]) dirty_hi[back] = y + h;
			while (k--)
				*r++ |= m;
		}
		mainc->solid = -1;
		if (atari_blitter && MUL16 (ng, h) >= 3 && !ON_DISPLAY (mainc->pl))
			blt_masked (mainc, x, y, p, sx, sy, w, h);
		else
		{
			long sbit0 = ((long) g0 << 4) - x + sx;
			int sg0 = (int) (sbit0 >> 4), sh = (int) (sbit0 & 15);
			ablit_mask (mainc->pl + (MUL16 (y, mainc->wpl) + g0) * 4,
					p->pl + (MUL16 (sy, p->wpl) + sg0) * 4,
					(p->mask && !p->mask_full) ? p->mask + MUL16 (sy, p->wpl) + sg0 : NULL,
					h, ng, sh, mainc->wpl * 8L, p->wpl * 8L,
					p->wpl * 2L, 0xffff >> (x & 15),
					(0xffff << (15 - ((x + w - 1) & 15))) & 0xffff);
		}
	}
	return 1;
}

int atari_noastamp;	/* test hook NOASTAMP.TST: the C path below */
int atari_nopre;	/* test hook NOPRE.TST: no pre-shifted sprites */

/* the current planar version of an image (with its pre-shifted data if
 * it is small), or NULL (no colormap) */
static Canvas *
stamp_canvas (TFB_Image *img)
{
	Canvas *src = img->NormalImg, *p;
	if (src->kind == CV_PLANAR)
		return src;
	if (src->ok_serial == atari_gfx_serial
			&& src->ok_cmapidx == (short) img->colormap_index)
		return src->cache;
	{	/* (re)validate the planar cache, as atari_stamp_fast_c does */
		TFB_ColorMap *cmap = NULL;
		if (src->kind == CV_IDX && img->colormap_index != -1)
		{
			cmap = atari_peek_colormap (img->colormap_index);
			if (!cmap)
				return NULL;
		}
		p = src->cache;
		if (!p || src->cache_pal != atari_pal_version
				|| src->cache_cmap != (cmap ? cmap->ste_serial : -1)
				|| (cmap && src->cache_cmapidx != cmap->index))
			p = planar_of (src, cmap);
		if (!p)
			return NULL;
		src->ok_serial = atari_gfx_serial;
		src->ok_cmapidx = (short) img->colormap_index;
		if (!p->pre && !atari_nopre)
			make_pre (p);
	}
	return p;
}

/* (stage 33) frame.c atari_draw_stamp_off: frame f's image stamped at
 * (x, y) into target's canvas (planar), as TFB_Prim_Stamp + draw_canvas
 * would (the hot spot, the colormap's pens, the target's clip; its mask
 * ORed). 0: not done here (the caller takes the general path). */
int atari_nostampinto;	/* NOSTAMPINTO.TST */
int
atari_stamp_into (TFB_Image *target, FRAME f, int x, int y)
{
	TFB_Image *img = f->image;
	Canvas *t, *p, *src;
	int sx = 0, sy = 0, w, h;
	if (atari_nostampinto || !img || !target)
		return 0;
	t = target->NormalImg;
	src = img->NormalImg;
	if (!t || t->kind != CV_PLANAR || t->pkey || !src || src->kind == CV_RGB)
		return 0;
	img->NormalHs = f->HotSpot;
	p = stamp_canvas (img);
	if (!p || p->kind != CV_PLANAR)
		return 0;
	x -= f->HotSpot.x;
	y -= f->HotSpot.y;
	w = p->w;
	h = p->h;
	atari_stat_img++;
	if (!clip_rect (t, &x, &y, &w, &h, &sx, &sy))
		return 1;
	t->solid = -1;
	if (!t->mask)
	{
		blit (t, x, y, p, sx, sy, w, h, 0, 0, NULL, 0);
		return 1;
	}
	{	/* the planes by ablit_mask; the target's mask words ORed as
		 * blit_core's loop does */
		int dg0 = x >> 4, dg1 = (x + w - 1) >> 4, r, g;
		long sbit0 = ((long) dg0 << 4) - x + sx;
		int sg0 = (int) (sbit0 >> 4), sh = (int) (sbit0 & 15);
		unsigned short lm = 0xffff >> (x & 15);
		unsigned short rm = (0xffff << (15 - ((x + w - 1) & 15))) & 0xffff;
		ablit_mask (t->pl + (MUL16 (y, t->wpl) + dg0) * 4,
				p->pl + (MUL16 (sy, p->wpl) + sg0) * 4,
				(p->mask && !p->mask_full) ? p->mask + MUL16 (sy, p->wpl) + sg0
				: NULL, h, dg1 - dg0 + 1, sh, t->wpl * 8L, p->wpl * 8L,
				p->wpl * 2L, lm, rm);
		for (r = 0; r < h; r++)
		{
			unsigned short *dm = t->mask + MUL16 (y + r, t->wpl);
			const unsigned short *mr = p->mask ? p->mask + MUL16 (sy + r, p->wpl)
					: NULL;
			for (g = dg0; g <= dg1; g++)
			{
				long sbit = ((long) g << 4) - x + sx;
				int sg = (int) (sbit >> 4), s2 = (int) (sbit & 15);
				unsigned short m;
				if (mr)
				{	/* (blit_core's FETCH) */
					unsigned long a_ = (sg >= 0 && sg < p->wpl) ? mr[sg] : 0;
					unsigned long b_ = (sg + 1 >= 0 && sg + 1 < p->wpl)
							? mr[sg + 1] : 0;
					m = (unsigned short) (((a_ << 16) | b_) >> (16 - s2));
				}
				else
					m = 0xffff;
				if (g == dg0)
					m &= lm;
				if (g == dg1)
					m &= rm;
				dm[g] |= m;
			}
		}
	}
	return 1;
}

/* for astamp: only in the arena phase */
void *
atari_stamp_canvas (TFB_Image *img)
{
	return ast_on ? stamp_canvas (img) : NULL;
}

/* Battle graphics are converted when they are loaded (init.c,
 * load_animation), not on first use in the middle of the fight: the
 * first seconds of a battle used to run at 16 fps because of it. */
int atari_nopreconv;	/* test hook NOPRECONV.TST */

void
atari_preconvert_image (TFB_Image *img)
{
	if (img && img->NormalImg && !atari_nopreconv)
		stamp_canvas (img);
}

int
atari_stamp_fast (TFB_Image *img, int x, int y, const RECT *clip)
{
	Canvas *p = atari_stamp_canvas (img);
	if (p && astamp (p, x - img->NormalHs.x, y - img->NormalHs.y))
		return 1;
	return atari_stamp_fast_c (img, x, y, clip);
}

void
TFB_DrawCanvas_FilledImage (TFB_Image *img, int x, int y, int scale,
		int scaleMode, Color color, DrawMode mode, TFB_Canvas target)
{
	KD (target);
	OVL_TOUCH (target);
	Canvas *src;
	if (!img || mode_skips (mode))
		return;
	PROBE (target, 2, x, y, (long) img->NormalImg,
			((long) color.r << 16) | (color.g << 8) | color.b,
			y - img->NormalHs.y - 2, y - img->NormalHs.y
			+ ((Canvas *) img->NormalImg)->h + 2, return)
	if (scale != 0 && scale != GSCALE_IDENTITY)
	{
		TFB_DrawImage_FixScaling (img, scale, TFB_SCALE_NEAREST);
		src = img->ScaledImg;
		x -= img->last_scale_hs.x;
		y -= img->last_scale_hs.y;
	}
	else
	{
		src = img->NormalImg;
		x -= img->NormalHs.x;
		y -= img->NormalHs.y;
	}
	draw_canvas (src, NULL, x, y, target, 1, color);
	(void) scaleMode;
}

/* packed 1-bit masks of font glyphs, cached by glyph (the data pointer
 * and size must match too, in case a font was freed and reloaded) */
#define GCACHE 1024
static struct gmask
{
	const TFB_Char *fc;
	const BYTE *data;
	short w, h;
	unsigned short *m;
} gcache[GCACHE];
/* (stage 47, tried: the glyphs' trace masks kept while a conversation
 * runs - their small blocks left the heap slower for the rest of the
 * session: loads ~2-5 % slower in t_races) */

static const unsigned short *
glyph_mask (const TFB_Char *fc, int w, int h, int wpl)
{
	struct gmask *e = &gcache[((unsigned long) fc >> 2) & (GCACHE - 1)];
	const BYTE *row;
	unsigned short *m;
	int i, j, g;
	if (e->fc == fc && e->data == fc->data && e->w == w && e->h == h)
		return e->m;
	free (e->m);
	e->fc = NULL;
	e->m = m = malloc (MUL16 (wpl, h) * 2);
	if (!m)
		return NULL;
	if (!atari_notrasm)
	{	/* (stage 47) the loop in assembler */
		extern void aglyph (const unsigned char *, unsigned short *, long,
				long, long);
		aglyph (fc->data, m, w, h, fc->pitch);
	}
	else
	for (j = 0, row = fc->data; j < h; j++, row += fc->pitch)
	{
		const BYTE *sp = row;
		for (g = 0; g < wpl; g++)
		{
			unsigned short bits = 0;
			int n = w - (g << 4);
			if (n > 16)
				n = 16;
			for (i = 0; i < n; i++)
				bits = (bits << 1) | (*sp++ >> 7);
			*m++ = bits << (16 - n);
		}
	}
	e->fc = fc;
	e->data = fc->data;
	e->w = w;
	e->h = h;
	return e->m;
}

int atari_norowpen;	/* NOROWPEN.TST: gradient glyphs by the sprite path */

void
TFB_DrawCanvas_FontChar (TFB_Char *fc, TFB_Image *backing, int x, int y,
		DrawMode mode, TFB_Canvas target)
{
	KD (target);
	OVL_TOUCH (target);
	Canvas *t = target, *bk;
	int w, h, sx = 0, sy = 0, i, j, wpl;
	static unsigned short *mbuf;
	static long mbuf_size;
	if (!fc || !backing || mode_skips (mode))
		return;
	PROBE (t, 3, x, y, (long) fc, (long) backing, y - fc->HotSpot.y,
			y - fc->HotSpot.y + fc->extent.height, return)
	w = fc->extent.width;
	h = fc->extent.height;
	x -= fc->HotSpot.x;
	y -= fc->HotSpot.y;
	bk = planar_of (backing->NormalImg, NULL);
	if (t->kind != CV_PLANAR)
	{
		int x0, y0, x1, y1;
		get_clip (t, &x0, &y0, &x1, &y1);
		for (j = 0; j < h; j++)
			for (i = 0; i < w; i++)
				if (fc->data[j * fc->pitch + i] >= 128 && x + i >= x0
						&& y + j >= y0 && x + i < x1 && y + j < y1
						&& i < bk->w && j < bk->h)
					put_any (t, x + i, y + j, atari_pal[pget (bk, i, j)]);
		return;
	}
	/* glyph -> 1-bit mask, and the backing (text colours) ANDed with it:
	 * a small masked sprite for the fast path (blitter / ablit_mask) */
	if (w > bk->w)
		w = bk->w;
	if (h > bk->h)
		h = bk->h;
	if (w <= 0 || h <= 0)
		return;
	wpl = (w + 15) >> 4;
	if (MUL16 (wpl, h) * 5 > mbuf_size)
	{
		free (mbuf);
		mbuf_size = MUL16 (wpl, h) * 5;
		mbuf = malloc (mbuf_size * 2);
		if (!mbuf)
		{
			mbuf_size = 0;
			return;
		}
	}
	{
		static Canvas tmp;
		unsigned short *pl = mbuf + MUL16 (wpl, h);
		const unsigned short *m = glyph_mask (fc, w, h, wpl);
		const unsigned short *bp = bk->pl;
		int g, bstep = bk->wpl * 4;
		if (!m)
			return;
		{	/* one pen under the whole glyph? (plain text, not gradients) */
			unsigned short any[4] = {0, 0, 0, 0};
			int full[4] = {1, 1, 1, 1}, k, uni = 1;
			const unsigned short *mm = m, *bq = bp;
			if (bk->solid >= 0)
			{	/* solid backing: known without looking */
				for (k = 0; k < 4; k++)
					any[k] = (bk->solid >> k) & 1;
				j = h;		/* skip the scan */
			}
			else
				j = 0;
			for (; j < h; j++, bq += bstep)
				for (g = 0; g < wpl; g++)
				{
					unsigned short mk = *mm++;
					for (k = 0; k < 4; k++)
					{
						unsigned short v = bq[g * 4 + k] & mk;
						any[k] |= v;
						if (v != mk)
							full[k] = 0;
					}
				}
			for (k = 0; k < 4; k++)
				if (any[k] && !full[k])
					uni = 0;
			if (uni && !t->mask)
			{
				int ow = w, ox = x, oy = y, oh = h, pen = (any[0] ? 1 : 0) | (any[1] ? 2 : 0)
						| (any[2] ? 4 : 0) | (any[3] ? 8 : 0);
				if (!clip_rect (t, &x, &y, &w, &h, &sx, &sy))
					return;
				if (sx == 0 && w == ow)
				{
					if (t == mainc && mark_rows)
						mark (x, y, w, h);
					t->solid = -1;
					atext (t->pl + (MUL16 (y, t->wpl) + (x >> 4)) * 4,
							m + MUL16 (sy, wpl), h, wpl, x & 15,
							t->wpl * 8L, pen);
					return;
				}
				/* clipped on the left or right: undo, take the sprite path */
				x = ox; y = oy; w = ow; h = oh; sx = sy = 0;
			}
			else if (!uni && !t->mask && !atari_norowpen && h <= 64)
			{	/* (stage 26) one pen per row under the glyph (the font
				 * gradients: every row of their backing is one colour):
				 * atext per run of rows of the same pen. 25k cycles a
				 * gradient character through the sprite path. Rows
				 * without glyph pixels go with either neighbour. */
				signed char rp[64];
				int ok = 1, ow = w, ox = x, oy = y, oh = h;
				mm = m;
				bq = bp;
				for (j = 0; j < h && ok; j++, bq += bstep)
				{
					unsigned short ra[4] = {0, 0, 0, 0}, rf = 1;
					unsigned short allm = 0;
					for (g = 0; g < wpl; g++)
					{
						unsigned short mk = *mm++;
						allm |= mk;
						for (k = 0; k < 4; k++)
						{
							unsigned short v = bq[g * 4 + k] & mk;
							ra[k] |= v;
							if (v && v != mk)
								rf = 0;
						}
					}
					if (!allm)
						rp[j] = -1;
					else
					{
						int pen = (ra[0] ? 1 : 0) | (ra[1] ? 2 : 0)
								| (ra[2] ? 4 : 0) | (ra[3] ? 8 : 0);
						/* every word of the row: each plane all or none */
						if (rf)
						{
							const unsigned short *m2 = mm - wpl;
							for (g = 0; g < wpl && rf; g++)
								for (k = 0; k < 4; k++)
									if (((pen >> k) & 1)
											&& (bq[g * 4 + k] & m2[g]) != m2[g])
										rf = 0;
						}
						if (!rf)
							ok = 0;
						rp[j] = pen;
					}
				}
				if (ok && clip_rect (t, &x, &y, &w, &h, &sx, &sy)
						&& sx == 0 && w == ow)
				{
					int j0, pen = -1;
					unsigned short *d0 = t->pl + (MUL16 (y, t->wpl) + (x >> 4)) * 4;
					long ds = t->wpl * 8L;
					if (t == mainc && mark_rows)
						mark (x, y, w, h);
					t->solid = -1;
					/* empty rows take the next pen (or the last) */
					for (j = sy + h - 1; j >= sy; j--)
						if (rp[j] < 0)
							rp[j] = pen;
						else
							pen = rp[j];
					for (j = sy; j < sy + h; j = j0)
					{
						pen = rp[j];
						for (j0 = j + 1; j0 < sy + h && rp[j0] == pen; j0++)
							;
						if (pen >= 0)
							atext ((unsigned short *) ((char *) d0
									+ (j - sy) * ds),
									m + MUL16 (j, wpl), j0 - j, wpl, x & 15,
									ds, pen);
					}
					return;
				}
				x = ox; y = oy; w = ow; h = oh; sx = sy = 0;
			}
		}
		memcpy (mbuf, m, MUL16 (wpl, h) * 2);
		{	/* the backing's colours under the glyph */
			const unsigned short *mm = m, *bq = bp;
			unsigned short *o = pl;
			for (j = 0; j < h; j++, bq += bstep)
				for (g = 0; g < wpl; g++, o += 4)
				{
					unsigned short mk = *mm++;
					o[0] = bq[g * 4] & mk;
					o[1] = bq[g * 4 + 1] & mk;
					o[2] = bq[g * 4 + 2] & mk;
					o[3] = bq[g * 4 + 3] & mk;
				}
		}
		tmp.kind = CV_PLANAR;
		tmp.w = w;
		tmp.h = h;
		tmp.wpl = wpl;
		tmp.mask = mbuf;
		tmp.pl = mbuf + MUL16 (wpl, h);
		if (!clip_rect (t, &x, &y, &w, &h, &sx, &sy))
			return;
		blit (t, x, y, &tmp, sx, sy, w, h, 0, 0, NULL, 0);
	}
}

/* (stage 84) the loader's memo of the last picture's palette let go: after
 * the intro this one 92-byte block (the last slide's) stood in the middle
 * of the heap - 553 KB the largest free block of 1129, not 1073 */
void
atari_last_pal_drop (void)
{
	blob_release (last_pal);
	last_pal = NULL;
}

/* ---- text runs straight to the main screen (font.c, _text_blt): the
 * per-string work (backing, pen, clip) is done once in atari_text_begin,
 * each glyph then only needs its mask and atext. Glyphs clipped on the
 * left or right, gradient backings and other draw modes take the usual
 * route through TFB_DrawCanvas_FontChar. */
static struct { int pen, x0, y0, x1, y1, bw, bh; Canvas *t;
		short rowmode; signed char rp[64]; } txt;
#define SLT_ROWS 200
/* (stage 84) a slide's subtitle as masks: atari_slt_* below */
static struct { unsigned short *f, *o; int cap, ok, y0, rows, g0, g1, r0, r1;
		signed char pf[SLT_ROWS], po[SLT_ROWS]; Color a[2], b[2];
		int lvl; } slt;
int atari_norowtxt;	/* NOROWTXT.TST: gradient strings glyph by glyph
			 * through TFB_DrawCanvas_FontChar (stage 35's way) */
int atari_notext;	/* test hook NOTEXT.TST */
int atari_notextoff;	/* NOTXTOFF.TST: off-screen text glyph by glyph
			 * through TFB_DrawCanvas_FontChar (stage 18) */
int atari_text_trace;	/* font.c: the string is a trace pass (see
			 * atari_text_char_trace) */

/* (stage 19) target NULL = the main screen; else an off-screen planar
 * frame without a mask (the comm subtitle cache: a page's text went
 * glyph by glyph through the general path, ~10k cycles each, five times
 * over for the trace - up to a second without a frame at a page start) */
int
atari_text_begin_on (TFB_Canvas target, TFB_Image *backing, DrawMode mode,
		int y)
{
	Canvas *t = target ? (Canvas *) target : mainc, *bk;
	if (atari_notext || mode.kind != DRAW_REPLACE || !t || t->kind != CV_PLANAR
			|| t->mask || !backing || (t != mainc && atari_notextoff))
		return 0;
	bk = planar_of (backing->NormalImg, NULL);
	if (!bk)
		return 0;
	txt.rowmode = 0;
	if (bk->solid < 0)
	{	/* (stage 36) a gradient backing - the status panel's and the
		 * menus' effect fonts: every row one pen? Then each glyph is
		 * TFB_DrawCanvas_FontChar's row-pen path (the same pixels)
		 * without its per-glyph scans and draw command (~23k cycles a
		 * glyph): atari_text_char by runs of rows */
		int j, g, k, ok = bk->h <= 64 && bk->kind == CV_PLANAR
				&& !atari_norowpen && !atari_norowtxt && !atari_text_trace;
		const unsigned short *row = bk->pl;
		unsigned short last = 0xffff << ((16 - (bk->w & 15)) & 15);
		for (j = 0; j < bk->h && ok; j++, row += bk->wpl * 4)
		{
			int pen = 0;
			for (k = 0; k < 4 && ok; k++)
			{
				unsigned short a = 0, o = 0;
				for (g = 0; g < bk->wpl; g++)
				{
					unsigned short v = row[g * 4 + k], m = g == bk->wpl - 1
							? last : 0xffff;
					a |= (unsigned short) (~v & m);
					o |= (unsigned short) (v & m);
				}
				if (a && o)
					ok = 0;
				else if (o)
					pen |= 1 << k;
			}
			txt.rp[j] = (signed char) pen;
		}
		if (!ok)
			return 0;
		txt.rowmode = 1;
		txt.pen = -1;
		txt.t = t;
		atari_text_box.extent.width = 0;
		txt.bw = bk->w;
		txt.bh = bk->h;
		get_clip (t, &txt.x0, &txt.y0, &txt.x1, &txt.y1);
		if (y + 40 <= txt.y0 || y - 40 >= txt.y1)
			return 2;
		return 1;
	}
	txt.pen = bk->solid;
	txt.t = t;
	if (slt.cap && t == mainc)
		;			/* (stage 84: masks only, no pen to find) */
	else if (spal_on && t == mainc)
	{	/* over a picture with its own colours: the nearest of those (the
		 * slides' subtitles fade from blue to white) */
		Color c = get_any (backing->NormalImg, 0, 0);
		long bd = 0x7fffffffL;
		int i;
		for (i = 0; i < 16; i++)
		{	/* (banded picture: summed over the bands the glyphs' rows
			 * reach - a pen is a different colour in each) */
			long d = 0;
			int yy;
			const Color *last = NULL;
			for (yy = y - 10; yy <= y + 3; yy++)
			{
				const Color *sc = spal_row (yy);
				short dr, dg, db;
				if (sc == last)
					continue;
				last = sc;
				dr = c.r - sc[i].r;
				dg = c.g - sc[i].g;
				db = c.b - sc[i].b;
				d += MUL16 (dr, dr) * 3 + MUL16 (dg, dg) * 4
						+ MUL16 (db, db) * 2;
			}
			if (d < bd)
			{
				bd = d;
				txt.pen = i;
			}
		}
	}
	else if (t == mainc && atari_text_box.extent.width > 0
			&& !atari_text_trace && !atari_notxtcon && !hwb_owner_on ())
	{	/* (stage 23) text that would not show: every point sampled under
		 * it already has its pen (two colours the PC tells apart share a
		 * pen of the 16 - the status panel's date, dark green on green;
		 * "CAPTAIN", blue on blue). Then the nearest other pen. */
		short bx = atari_text_box.corner.x, by = atari_text_box.corner.y;
		short bw = atari_text_box.extent.width;
		short bh = atari_text_box.extent.height, i, j, n = 0, bg = -1;
		BYTE cnt[16];
		memset (cnt, 0, sizeof cnt);
		{	/* (stage 51) the 4 columns and 3 rows once, not 24 divides */
			short pxs[4], pys[3];
			for (i = 1; i <= 4; i++)
				pxs[i - 1] = bx + atari_divs16 (MUL16 (bw, i), 5);
			for (j = 1; j <= 3; j++)
				pys[j - 1] = by + atari_divs16 (MUL16 (bh, j), 4);
			for (j = 0; j < 3; j++)
				for (i = 0; i < 4; i++)
				{
					short px = pxs[i], py = pys[j];
					if (px < 0 || py < 0 || px >= t->w || py >= t->h)
						continue;
					n++;
					cnt[pget (t, px, py) & 15]++;
				}
		}
		/* (stage 24) the background = the pen under 3/4 of the points;
		 * text too near it (the same pen, or a pen that only differs a
		 * little: the PC menus' selected item, cyan on light blue) takes
		 * the pen nearest its colour among those that stand out */
		for (i = 0; i < 16; i++)
			if (cnt[i] * 4 >= n * 3)
				bg = i;
#define TXT_FAR 40000L
#define PEN_D(P, Q) (MUL16 ((P).r - (Q).r, (P).r - (Q).r) * 3 \
		+ MUL16 ((P).g - (Q).g, (P).g - (Q).g) * 4 \
		+ MUL16 ((P).b - (Q).b, (P).b - (Q).b) * 2)
		if (n >= 6 && bg >= 0 && (bg == txt.pen || (!atari_txtcon23
				&& PEN_D (atari_pal[txt.pen], atari_pal[bg]) < TXT_FAR)))
		{
			Color c = atari_txtcon23 ? get_any (backing->NormalImg, 0, 0)
					: atari_text_want;
			long bd = 0x7fffffffL, bd2 = 0x7fffffffL;
			short best = -1, best2 = txt.pen;
			/* brighter or darker than the background, as asked for */
#define PEN_L(P) ((short) ((P).r * 3 + (P).g * 4 + (P).b * 2))
			short lb = PEN_L (atari_pal[bg]);
			short up = PEN_L (c) >= lb;
			for (i = 0; i < 16; i++)
			{
				long d = PEN_D (c, atari_pal[i]);
				if (i == bg)
					continue;
				if (d < bd2)
					bd2 = d, best2 = i;	/* (stage 23: any other pen) */
				if (d < bd && PEN_D (atari_pal[i], atari_pal[bg]) >= TXT_FAR
						&& (PEN_L (atari_pal[i]) >= lb) == up)
					bd = d, best = i;
			}
			txt.pen = (best >= 0 && !atari_txtcon23) ? best : best2;
			atari_stat_txtcon++;
		}
	}
	atari_text_box.extent.width = 0;
	txt.bw = bk->w;
	txt.bh = bk->h;
	get_clip (t, &txt.x0, &txt.y0, &txt.x1, &txt.y1);
	/* baseline far outside the clip rows: nothing of it can show
	 * (2 = skip the string; no font here has glyphs over 40 rows) */
	if (y + 40 <= txt.y0 || y - 40 >= txt.y1)
		return 2;
	return 1;
}

int
atari_text_begin (TFB_Image *backing, DrawMode mode, int y)
{
	return atari_text_begin_on (NULL, backing, mode, y);
}

/* (stage 48) a string's glyphs as one mask (font.c _text_blt hands a
 * buffer on its stack): each glyph of the fast path is ORed into the
 * string's mask (amisc.s aglor) where it was drawn (atext) one by one,
 * and at the string's end the mask - for a trace pass its four copies,
 * amisc.s atrline - is drawn by one atext over the screen's own groups.
 * Only for traced strings (font_DrawTracedText: the subtitles, the
 * slides' text), where the text pass then costs one atext.
 * The same pixels: every glyph of a pass is one pen. Rows outside the
 * buffer, gradient strings and menu probes: glyph by glyph as before.
 * NOTLINE.TST: always glyph by glyph. */
#define TL_RW 40	/* rows of the string's mask (base .. base + 39) */
#define TL_WS 22	/* words a row: up to 20 groups, a zero word each side */
static struct { unsigned short *L; int on, base, ws, g0, r0, r1, c0, c1;
		int k0, k1, all, memo; Canvas *mt; int mx0, my0, mx1, my1, mr0, mr1;
		} tl;
int atari_notline;
/* (stage 48) font_DrawTracedText: its buffer for both passes, and which
 * pass this is (1 the trace, 2 the text): a trace pass whose glyphs all
 * went into the string's mask leaves it for the text pass - the same
 * glyphs at the same places - which then is that mask in its own pen */
unsigned short *atari_tl_keep;
int atari_tl_pass;
extern void aglor (unsigned short *, const unsigned short *, long, long,
		long, long);
extern void atrline (const unsigned short *, unsigned short *, long, long,
		long);

void
atari_text_line_begin (unsigned short *buf, int y)
{
	int g1;
	tl.on = 0;
	if (atari_notline || !atari_tl_pass || !txt.t || txt.rowmode || txt.pen < 0
			|| PROBING (txt.t) || txt.x1 <= txt.x0)
		return;
	if (atari_tl_pass != 2)
		tl.memo = 0;
	tl.g0 = txt.x0 >> 4;
	g1 = (txt.x1 - 1) >> 4;
	tl.ws = g1 - tl.g0 + 3;
	if (tl.ws > TL_WS || g1 >= txt.t->wpl)
	{
		tl.memo = 0;
		return;
	}
	tl.all = 1;
	tl.L = atari_tl_keep ? atari_tl_keep : buf;
	tl.base = y - 30;
	tl.r0 = tl.c0 = TL_RW;
	tl.r1 = tl.c1 = 0;
	tl.k0 = TL_WS;
	tl.k1 = -1;
	tl.on = 1;
}

/* the glyph's mask m (h rows of wpl words) with its top left at gx, gy:
 * 1 = in the string's mask */
static int
tl_add (const unsigned short *m, int gx, int gy, int h, int wpl)
{
	int r = gy - tl.base, lo = r - 2, hi = r + h + 2;
	if (r < 1 || r + h + 1 > TL_RW)
		return 0;
	/* (logical rows -1 .. TL_RW are buffer rows 0 .. TL_RW + 1; the
	 * rows from two above to two below the glyphs are zero or mask) */
	if (tl.c1 <= tl.c0)
	{
		memset (tl.L + MUL16 (lo + 1, tl.ws), 0, MUL16 (hi - lo, tl.ws) * 2);
		tl.c0 = lo;
		tl.c1 = hi;
	}
	else
	{
		if (lo < tl.c0)
		{
			memset (tl.L + MUL16 (lo + 1, tl.ws), 0,
					MUL16 (tl.c0 - lo, tl.ws) * 2);
			tl.c0 = lo;
		}
		if (hi > tl.c1)
		{
			memset (tl.L + MUL16 (tl.c1 + 1, tl.ws), 0,
					MUL16 (hi - tl.c1, tl.ws) * 2);
			tl.c1 = hi;
		}
	}
	aglor (tl.L + MUL16 (r + 1, tl.ws) + 1 + ((gx >> 4) - tl.g0), m, h, wpl,
			gx & 15, tl.ws * 2L);
	if (r < tl.r0)
		tl.r0 = r;
	if (r + h > tl.r1)
		tl.r1 = r + h;
	r = (gx >> 4) - tl.g0;	/* (the words it reaches) */
	if (r < tl.k0)
		tl.k0 = r;
	if (r + wpl > tl.k1)
		tl.k1 = r + wpl;
	return 1;
}

/* (stage 84) A slide's subtitle as two masks, faded by its pens.
 * The slide shows (intro, ending) draw a text in the fade colour, then
 * cross-fade it to white with a black outline over half a second; the way
 * out the other way round. Until now: no cross-fade (stage 1), each line
 * painted twice, letter by letter, onto the screen on display - 0.17 to
 * 0.75 s of visible typing a text on the 8 MHz STE. Now atari_slt_begin /
 * _end around the traced strings catch each string's mask (stage 48's) in
 * two 1-plane masks of the text's rows - the letters and what the outline
 * adds - and draw nothing; atari_slt_colors names the colours the fade
 * runs between and atari_slt_step (0-255) sets the masks' pixels to the
 * pens nearest that moment's colours, each palette band of the picture
 * with its own (one pen for all of a line's bands before). The way out
 * has its masks already. NOSLT.TST: the old way. */
static signed char slt_off = -1;
extern int atari_notrace;	/* font.c */
extern void aslt_rows (unsigned short *dst, const unsigned short *f,
		const unsigned short *o, long rows, long groups,
		const unsigned long *sel);

void
atari_slt_free (void)
{
	free (slt.f);
	slt.f = slt.o = NULL;
	slt.cap = slt.ok = 0;
}

/* strings drawn from now on go into the masks: screen rows y0 .. y0 +
 * rows - 1; 0 = not possible (draw as before) */
int
atari_slt_begin (int y0, int rows)
{
	atari_slt_free ();
	if (slt_off < 0)
		slt_off = atari_flag_present ("NOSLT.TST");
	if (y0 < 0)
		rows += y0, y0 = 0;
	if (y0 + rows > 240)
		rows = 240 - y0;
	if (slt_off || atari_notext || atari_notline || atari_notrace
			|| rows <= 0 || rows > SLT_ROWS || !mainc || mainc->wpl != 20)
		return 0;
	slt.f = calloc (rows, 80);
	if (!slt.f)
		return 0;
	slt.o = slt.f + MUL16 (rows, 20);
	slt.y0 = y0;
	slt.rows = rows;
	slt.g0 = 20;
	slt.g1 = 0;
	slt.r0 = rows;
	slt.r1 = 0;
	slt.cap = slt.ok = 1;
	return 1;
}

/* a string's mask (tl: its letters) into the two (atari_text_line_end) */
static void
slt_line (void)
{
	unsigned short tb[(TL_RW + 2) * TL_WS];
	int a = tl.r0 - 1, b = tl.r1 + 1, r, g;
	int k0 = tl.k0 - 1, k1 = tl.k1 + 1;	/* (the words it reaches) */
	if (atari_tl_pass != 1 || !atari_text_trace || !tl.all || txt.t != mainc)
	{
		slt.ok = 0;
		return;
	}
	if (k0 < 0)
		k0 = 0;
	if (k1 > tl.ws - 2)
		k1 = tl.ws - 2;
	atrline (tl.L + MUL16 (a, tl.ws) + 1, tb, b - a, tl.ws - 2, tl.ws);
	if (tl.g0 + k0 < slt.g0)
		slt.g0 = tl.g0 + k0;
	if (tl.g0 + k1 > slt.g1)
		slt.g1 = tl.g0 + k1;
	for (r = a; r < b; r++)
	{	/* (buffer row r + 1; word 0 of a row is the zero word left of g0) */
		const unsigned short *l = tl.L + MUL16 (r + 1, tl.ws) + 1;
		const unsigned short *t = tb + MUL16 (r - a, tl.ws) + 1;
		int y = tl.base + r - slt.y0;
		unsigned short *f, *o;
		int in = r >= tl.r0 && r < tl.r1;
		if (tl.base + r < txt.y0 || tl.base + r >= txt.y1)
			continue;
		if (y < 0 || y >= slt.rows)
		{
			slt.ok = 0;
			return;
		}
		f = slt.f + MUL16 (y, 20) + tl.g0;
		o = slt.o + MUL16 (y, 20) + tl.g0;
		if (y < slt.r0)
			slt.r0 = y;
		if (y >= slt.r1)
			slt.r1 = y + 1;
		for (g = k0; g < k1; g++)
		{
			unsigned short w = in ? l[g] : 0, q = t[g];
			if (!(w | q))
				continue;
			/* a later line over an earlier one, as they are drawn */
			o[g] = (o[g] | q) & ~w;
			f[g] = (f[g] & ~q) | w;
		}
	}
}

/* the strings are in: 1 = the masks hold them all, 0 = draw as before */
int
atari_slt_end (void)
{
	slt.cap = 0;
	if (!slt.ok || slt.r1 <= slt.r0)
	{
		atari_slt_free ();
		return 0;
	}
	return 1;
}

int
atari_slt_have (void)
{
	return slt.f != NULL && !slt.cap;
}

/* from: letters f0 and outline o0 (0) to f1 and o1 (255) */
void
atari_slt_colors (Color f0, Color o0, Color f1, Color o1)
{
	slt.a[0] = f0;
	slt.a[1] = o0;
	slt.b[0] = f1;
	slt.b[1] = o1;
	slt.lvl = -1;
	memset (slt.pf, -1, sizeof slt.pf);
	memset (slt.po, -1, sizeof slt.po);
}

/* the pen of 16 nearest c, in the STE's 16 levels a gun */
static int
slt_near (const Color *pal, Color c)
{
	static unsigned short sq[31];	/* d * d, d + 15 */
	int i, best = 0;
	unsigned short bd = 0xffff;
	const unsigned short *qr, *qg, *qb;
	if (!sq[0])
		for (i = 0; i < 31; i++)
			sq[i] = MUL16 (i - 15, i - 15);
	qr = sq + 15 - (c.r >> 4);
	qg = sq + 15 - (c.g >> 4);
	qb = sq + 15 - (c.b >> 4);
	for (i = 0; i < 16; i++, pal++)
	{
		unsigned short a = qr[pal->r >> 4], g = qg[pal->g >> 4];
		unsigned short b = qb[pal->b >> 4], d = a + a + a + (g << 2) + b + b;
		if (d < bd)
			bd = d, best = i;
	}
	return best;
}

static Color
slt_mix (Color a, Color b, int k)
{
	a.r += atari_divs16 (MUL16 (b.r - a.r, k), 255);
	a.g += atari_divs16 (MUL16 (b.g - a.g, k), 255);
	a.b += atari_divs16 (MUL16 (b.b - a.b, k), 255);
	return a;
}

#define SLT_STEPS 10	/* pen changes a fade (it lasts 26 VBLs) */
void
atari_slt_step (int amount)
{
	int lv = amount >= 255 ? SLT_STEPS
			: atari_divs16 (MUL16 (amount, SLT_STEPS), 255);
	int y, y1, k = atari_divs16 (MUL16 (lv, 255), SLT_STEPS);
	Color cf, co;
	if (!slt.f || lv == slt.lvl)
		return;
	slt.lvl = lv;
	cf = slt_mix (slt.a[0], slt.b[0], k);
	co = slt_mix (slt.a[1], slt.b[1], k);
	mainc->solid = -1;
	for (y = slt.r0; y < slt.r1; y = y1)
	{
		const Color *pal = spal_on ? spal_row (slt.y0 + y) : atari_pal;
		int pf = slt_near (pal, cf), po = slt_near (pal, co), i;
		unsigned long sel[4];
		y1 = slt.r1;		/* the band's end */
		if (spal_on)
			for (i = 1; i < spal_nb; i++)
				if (spal_line[i] > slt.y0 + y)
				{
					if (spal_line[i] - slt.y0 < y1)
						y1 = spal_line[i] - slt.y0;
					break;
				}
		if (slt.pf[y] == pf && slt.po[y] == po)
			continue;	/* (this band's pens stay) */
		slt.pf[y] = pf;
		slt.po[y] = po;
		for (i = 0; i < 2; i++)
		{
			int p = i ? po : pf;
			sel[i * 2] = (p & 1 ? 0xffff0000UL : 0) | (p & 2 ? 0xffff : 0);
			sel[i * 2 + 1] = (p & 4 ? 0xffff0000UL : 0)
					| (p & 8 ? 0xffff : 0);
		}
		if (slt.g1 > slt.g0)
			aslt_rows (mainc->pl + (MUL16 (slt.y0 + y, 20) + slt.g0) * 4,
					slt.f + MUL16 (y, 20) + slt.g0,
					slt.o + MUL16 (y, 20) + slt.g0, y1 - y,
					slt.g1 - slt.g0, sel);
	}
}

/* the text pass of a traced string: 1 = drawn from the trace pass's mask */
int
atari_text_line_memo (int y)
{
	Canvas *t = txt.t;
	int ya, yb;
	if (slt.cap && atari_tl_pass == 2)
	{	/* (stage 84) the trace pass has put both into the masks */
		tl.on = 0;
		return 1;
	}
	if (!tl.memo || atari_tl_pass != 2 || !tl.on)
		return tl.memo = 0;
	tl.memo = 0;
	if (t != tl.mt || txt.x0 != tl.mx0 || txt.y0 != tl.my0
			|| txt.x1 != tl.mx1 || txt.y1 != tl.my1 || y - 30 != tl.base)
		return 0;
	tl.on = 0;
	ya = tl.base + tl.mr0;
	yb = tl.base + tl.mr1;
	if (ya < txt.y0)
		ya = txt.y0;
	if (yb > txt.y1)
		yb = txt.y1;
	if (yb <= ya)
		return 1;
	KDR (t, ya, yb);
	t->solid = -1;
	atext (t->pl + (MUL16 (ya, t->wpl) + tl.g0 - 1) * 4,
			tl.L + MUL16 (ya - tl.base + 1, tl.ws), yb - ya, tl.ws, 0,
			t->wpl * 8L, txt.pen);
	return 1;
}

void
atari_text_line_end (void)
{
	Canvas *t = txt.t;
	const unsigned short *src;
	unsigned short tb[(TL_RW + 2) * TL_WS];
	int a, b, ya, yb, ws = tl.ws, g = tl.g0 - 1;
	if (!tl.on)
		return;
	tl.on = 0;
	if (tl.r1 <= tl.r0)
		return;
	if (slt.cap)
	{
		slt_line ();
		return;
	}
	if (atari_text_trace && atari_tl_pass == 1 && tl.all && atari_tl_keep
			&& tl.L == atari_tl_keep && (t != mainc || !mark_rows))
	{	/* kept for the text pass */
		tl.memo = 1;
		tl.mr0 = tl.r0;
		tl.mr1 = tl.r1;
		tl.mt = t;
		tl.mx0 = txt.x0;
		tl.my0 = txt.y0;
		tl.mx1 = txt.x1;
		tl.my1 = txt.y1;
	}
	if (atari_text_trace)
	{	/* the four copies: rows r0 - 1 .. r1 */
		int k0 = tl.k0 - 1, k1 = tl.k1 + 1;	/* (the words it can reach) */
		if (k0 < 0)
			k0 = 0;
		if (k1 > tl.ws - 3)
			k1 = tl.ws - 3;
		a = tl.r0 - 1;
		b = tl.r1 + 1;
		atrline (tl.L + MUL16 (a, tl.ws) + 1 + k0, tb, b - a, k1 - k0 + 1,
				tl.ws);
		src = tb;
		ws = k1 - k0 + 3;
		g += k0;
	}
	else
	{
		a = tl.r0;
		b = tl.r1;
		src = tl.L + MUL16 (a + 1, tl.ws);
	}
	ya = tl.base + a;
	yb = tl.base + b;
	if (ya < txt.y0)
		ya = txt.y0;
	if (yb > txt.y1)
		yb = txt.y1;
	if (yb <= ya)
		return;
	atext (t->pl + (MUL16 (ya, t->wpl) + g) * 4,
			src + MUL16 (ya - tl.base - a, ws), yb - ya, ws, 0,
			t->wpl * 8L, txt.pen);
}

/* A trace pass (font_DrawTracedText: the string in the trace colour one
 * pixel left, right, up and down, then the text itself over it): the
 * four copies of a glyph as one mask of (w + 2) x (h + 2), one atext.
 * The same pixels as four passes: they are all one pen. */
void
atari_text_char_trace (TFB_Char *fc, TFB_Image *backing, int x, int y,
		DrawMode mode)
{
	Canvas *t = txt.t;
	int w = fc->extent.width, h = fc->extent.height, wpl, wd, hd, sy = 0;
	int gx = x - fc->HotSpot.x - 1, gy = y - fc->HotSpot.y - 1, j, g;
	const unsigned short *m, *tm;
	unsigned short dm[192];
	if (w > txt.bw)
		w = txt.bw;
	if (h > txt.bh)
		h = txt.bh;
	if (w <= 0 || h <= 0)
		return;
	wpl = (w + 15) >> 4;
	wd = (w + 2 + 15) >> 4;
	hd = h + 2;
	if (gx < txt.x0 || gx + w + 2 > txt.x1 || MUL16 (wd, hd) > 192
			|| PROBING (t))
	{	/* clipped sideways (or a menu probe): the four copies, each by
		 * the general path */
		tl.all = 0;
		TFB_DrawCanvas_FontChar (fc, backing, x - 1, y, mode, t);
		TFB_DrawCanvas_FontChar (fc, backing, x + 1, y, mode, t);
		TFB_DrawCanvas_FontChar (fc, backing, x, y - 1, mode, t);
		TFB_DrawCanvas_FontChar (fc, backing, x, y + 1, mode, t);
		return;
	}
	if (gy >= txt.y1 || gy + hd <= txt.y0)
		return;
	{
		const struct gmask *e = &gcache[((unsigned long) fc >> 2) & (GCACHE - 1)];
		m = (e->fc == fc && e->data == fc->data && e->w == w && e->h == h)
				? e->m : glyph_mask (fc, w, h, wpl);
	}
	if (!m)
		return;
	if (tl.on && !tl_add (m, gx + 1, gy + 1, h, wpl))
		tl.all = 0;
	else if (tl.on)
	{	/* (stage 48) in the string's mask: the rest as below */
		if (gy < txt.y0) { sy = txt.y0 - gy; hd -= sy; gy = txt.y0; }
		if (gy + hd > txt.y1) hd = txt.y1 - gy;
		if (hd <= 0)
			return;
		KDR (t, gy, gy + hd);
		if (t == mainc && mark_rows)
			mark (gx, gy, w + 2, hd);
		t->solid = -1;
		return;
	}
	if (!atari_notrasm)
	{	/* (stage 47) the loop in assembler (dm cleared there) */
		extern void atrace (const unsigned short *, unsigned short *, long,
				long, long);
		atrace (m, dm, h, wpl, wd);
	}
	else if (memset (dm, 0, MUL16 (wd, hd) * 2))
	for (j = 0; j < h; j++, m += wpl)
	{
		unsigned short *up = dm + MUL16 (j, wd), *mid = up + wd, *dn = mid + wd;
		unsigned short c1 = 0, c2 = 0;
		for (g = 0; g < wd; g++)
		{
			unsigned short v = g < wpl ? m[g] : 0;
			unsigned short s1 = (v >> 1) | c1, s2 = (v >> 2) | c2;
			c1 = v << 15;
			c2 = v << 14;
			up[g] |= s1;		/* the copy one row up */
			dn[g] |= s1;		/* one row down */
			mid[g] |= v | s2;	/* one pixel left, one right */
		}
	}
	tm = dm;
	if (gy < txt.y0) { sy = txt.y0 - gy; hd -= sy; gy = txt.y0; }
	if (gy + hd > txt.y1) hd = txt.y1 - gy;
	if (hd <= 0)
		return;
	KDR (t, gy, gy + hd);
	if (t == mainc && mark_rows)
		mark (gx, gy, w + 2, hd);
	t->solid = -1;
	atext (t->pl + (MUL16 (gy, t->wpl) + (gx >> 4)) * 4, tm + MUL16 (sy, wd),
			hd, wd, gx & 15, t->wpl * 8L, txt.pen);
}

void
atari_text_char (TFB_Char *fc, TFB_Image *backing, int x, int y, DrawMode mode)
{
	Canvas *t = txt.t;
	int w = fc->extent.width, h = fc->extent.height, wpl, sy = 0;
	int gx = x - fc->HotSpot.x, gy = y - fc->HotSpot.y;
	const unsigned short *m;
	PROBE (t, 3, x, y, (long) fc, txt.rowmode ? (long) backing : txt.pen, gy,
			gy + h, return)
	if (w > txt.bw)
		w = txt.bw;
	if (h > txt.bh)
		h = txt.bh;
	if (w <= 0 || h <= 0)
		return;
	if (gx < txt.x0 || gx + w > txt.x1)
	{	/* clipped sideways: the general path */
		TFB_DrawCanvas_FontChar (fc, backing, x, y, mode, t);
		return;
	}
	if (gy >= txt.y1 || gy + h <= txt.y0)
		return;
	wpl = (w + 15) >> 4;
	{
		const struct gmask *e = &gcache[((unsigned long) fc >> 2) & (GCACHE - 1)];
		m = (e->fc == fc && e->data == fc->data && e->w == w && e->h == h)
				? e->m : glyph_mask (fc, w, h, wpl);
	}
	if (!m)
		return;
	if (tl.on && tl_add (m, gx, gy, h, wpl))
	{	/* (stage 48) in the string's mask */
		if (gy < txt.y0) { sy = txt.y0 - gy; h -= sy; gy = txt.y0; }
		if (gy + h > txt.y1) h = txt.y1 - gy;
		if (h <= 0)
			return;
		KDR (t, gy, gy + h);
		if (t == mainc && mark_rows)
			mark (gx, gy, w, h);
		t->solid = -1;
		return;
	}
	if (gy < txt.y0) { sy = txt.y0 - gy; h -= sy; gy = txt.y0; }
	if (gy + h > txt.y1) h = txt.y1 - gy;
	if (h <= 0)
		return;
	KDR (t, gy, gy + h);
	if (t == mainc && mark_rows)
		mark (gx, gy, w, h);
	t->solid = -1;
	if (txt.rowmode)
	{	/* (stage 36) as TFB_DrawCanvas_FontChar's row-pen path: a row
		 * without glyph pixels takes the next row's pen (or none), then
		 * one atext per run of rows of one pen */
		signed char rp[64];
		int j, j0, pen = -1, g;
		unsigned short *d0 = t->pl + (MUL16 (gy, t->wpl) + (gx >> 4)) * 4;
		long ds = t->wpl * 8L;
		for (j = sy + h - 1; j >= sy; j--)
		{
			const unsigned short *mr = m + MUL16 (j, wpl);
			unsigned short allm = 0;
			for (g = 0; g < wpl; g++)
				allm |= mr[g];
			if (!allm)
				rp[j] = (signed char) pen;
			else
				rp[j] = (signed char) (pen = txt.rp[j]);
		}
		for (j = sy; j < sy + h; j = j0)
		{
			pen = rp[j];
			for (j0 = j + 1; j0 < sy + h && rp[j0] == pen; j0++)
				;
			if (pen >= 0)
				atext ((unsigned short *) ((char *) d0 + (j - sy) * ds),
						m + MUL16 (j, wpl), j0 - j, wpl, gx & 15, ds, pen);
		}
		return;
	}
	atext (t->pl + (MUL16 (gy, t->wpl) + (gx >> 4)) * 4, m + MUL16 (sy, wpl),
			h, wpl, gx & 15, t->wpl * 8L, txt.pen);
}

/* (stage 79) a plain string's characters in one assembler loop
 * (agame.s atext_run): font.c _text_blt's loop and atari_text_char's
 * usual path - ASCII, the glyph's mask cached, not clipped sideways -
 * with this canvas' set-up once a string; any other glyph through
 * atari_text_char (atr_char_c), a byte over 127 back to font.c's loop.
 * The same glyphs, places and order. NOATR.TST: font.c's loop alone. */
struct atr_job {
	const unsigned char *p;
	long n;
	short ox, oy, cx, cy, clx, cly, clw, clh;
	const TFB_Char *cd;
	long first, num;
	short x0, y0, x1, y1, bw, bh, pen, twpl;
	unsigned short *pl;
	Canvas *t;
	const struct gmask *gc;
	short domark, pad;
	short *solidp;
};
_Static_assert (offsetof (struct atr_job, cd) == 24
		&& offsetof (struct atr_job, x0) == 36
		&& offsetof (struct atr_job, pl) == 52
		&& offsetof (struct atr_job, domark) == 64
		&& sizeof (struct gmask) == 16 && GCACHE == 1024
		&& offsetof (struct atr_job, solidp) == 68
		&& sizeof (TFB_Char) == 20 && offsetof (TFB_Char, data) == 12,
		"atr_job (agame.s atext_run)");
extern void atext_run (struct atr_job *j);
static TFB_Image *atr_bk;
static DrawMode atr_mode;
int atari_noatr;	/* NOATR.TST */

void
atr_char_c (const TFB_Char *fc, long x, long y)
{
	atari_text_char ((TFB_Char *) fc, atr_bk, (int) x, (int) y, atr_mode);
}

void
atr_mark (long x, long y, long w, long h)
{
	mark ((int) x, (int) y, (int) w, (int) h);
}

/* 1: done from *pp on (*pp, *pn, *pox where it stopped); 0: not here */
int
atari_text_run (const unsigned char **pp, long *pn, short *pox, int oy,
		int cx, int cy, const RECT *clip, const TFB_Char *cd, long first,
		long num, TFB_Image *backing, DrawMode mode)
{
	struct atr_job J;
	Canvas *t = txt.t;
	if (atari_noatr || !t || txt.rowmode || tl.on || PROBING (t) || t->pkey
			|| t->kind != CV_PLANAR)
		return 0;
	J.p = *pp;
	J.n = *pn;
	J.ox = *pox;
	J.oy = oy;
	J.cx = cx;
	J.cy = cy;
	J.clx = clip->corner.x;
	J.cly = clip->corner.y;
	J.clw = clip->extent.width;
	J.clh = clip->extent.height;
	J.cd = cd;
	J.first = first;
	J.num = num;
	J.x0 = txt.x0;
	J.y0 = txt.y0;
	J.x1 = txt.x1;
	J.y1 = txt.y1;
	J.bw = txt.bw;
	J.bh = txt.bh;
	J.pen = txt.pen;
	J.twpl = t->wpl;
	J.pl = t->pl;
	J.t = t;
	J.gc = gcache;
	J.domark = t == mainc && mark_rows;
	J.solidp = &t->solid;
	atr_bk = backing;
	atr_mode = mode;
	atext_run (&J);
	*pp = J.p;
	*pn = J.n;
	*pox = J.ox;
	return 1;
}

/* Arena phase: put the back buffer's window (x, y, w, h) back to its
 * background "key" (a pen: cleared to it; 0x100 + n: a picture the caller
 * draws). 1 = done from the buffer's own records; 0 = the caller must
 * paint the whole window now, then call arena_snapshot (key). */
static void
arena_lists_reset (void)
{
	star_n[back] = 0;
	drect_n[back] = 0;
	pt_ovf = 0;
	if (dirty_hi[back] > dirty_lo[back])
		memset (dirty[back] + dirty_lo[back], 0,
				(dirty_hi[back] - dirty_lo[back]) * sizeof dirty[0][0]);
	dirty_lo[back] = 240;
	dirty_hi[back] = 0;
}

static int
arena_erase (int x, int y, int w, int h, long key)
{
	Canvas *t = mainc;
	if (x != aw_x0 || y != aw_y0 || x + w != aw_x1 || y + h != aw_y1)
	{	/* another window: every buffer starts again */
		aw_x0 = x; aw_y0 = y; aw_x1 = x + w; aw_y1 = y + h;
		aw_ax0 = x & ~15;
		aw_ax1 = (x + w + 15) & ~15;
		set_full_clear ();
		if (prist_mem)
			free (prist_mem);
		prist_mem = NULL;
		prist = NULL;
	}
	if (x == 0 && y == 0 && h == ScreenHeight && w == SPACE_W && key < 16)
	{	/* the battle's: fills */
		long p01, p23;
		int col = key;
		if (full_clear[back])
			goto full;
		p01 = ((col & 1) ? 0xffff0000L : 0) | ((col & 2) ? 0xffffL : 0);
		p23 = ((col & 4) ? 0xffff0000L : 0) | ((col & 8) ? 0xffffL : 0);
		aerase_list (star_list[back], star_n[back], p01, p23);
		star_n[back] = 0;
		{
			struct drect *d = drects[back];
			int k;
			int hw = atari_blitter && (col == 0 || col == 15);
			if (col == 0 && !atari_noastamp)
				aerase_rects (d, drect_n[back], t->pl, atari_blitter);
			else
			for (k = drect_n[back]; --k >= 0; d++)
				if (hw && d->ng * d->h >= 8)
					blt_fill (t->pl + d->y * 80 + d->g0 * 4, d->ng, d->h,
							160L, col);
				else
					afill (t->pl + d->y * 80 + d->g0 * 4, d->h, d->ng, 160L,
							0xffffL, 0xffffL, col);
			drect_n[back] = 0;
		}
		if (pt_ovf)
		{	/* the star list overflowed: rows were marked anywhere */
			pt_ovf = 0;
			dirty_lo[back] = 0;
			dirty_hi[back] = 240;
		}
		if (dirty_hi[back] > dirty_lo[back])
			aerase (t->pl + dirty_lo[back] * 80, dirty[back] + dirty_lo[back],
					dirty_hi[back] - dirty_lo[back], p01, p23);
		dirty_lo[back] = 240;
		dirty_hi[back] = 0;
		return 1;
	}
	/* a window with a border or a picture: from the pristine copy */
	if (!prist)
	{	/* (never squeezes: only when the heap has it to spare) */
		extern long atari_heap_free (long *largest);
		long big, need = 160L * h + 16;
		if (atari_heap_free (&big) - need >= 160 * 1024L && big >= need)
			prist_mem = malloc (need);
		if (prist_mem)
			prist = (unsigned short *) prist_mem - (long) y * 80;
		prist_ok = 0;
	}
	if (!prist || !prist_ok || prist_key != key)
		goto full;
	if (full_clear[back] || pt_ovf || dirty_hi[back] > dirty_lo[back])
	{	/* the whole window */
		struct drect d;
		d.g0 = aw_ax0 >> 4;
		d.ng = (aw_ax1 - aw_ax0) >> 4;
		d.y = y;
		d.h = h;
		acopy_rects (&d, 1, t->pl, prist);
		atari_stat_prist++;
	}
	else
	{	/* only what lies in the window's groups and rows: prist holds
		 * nothing else (records past it - a sprite clipped at the window's
		 * edge, the lander's group 16 - copied stray memory in) */
		/* (stage 53) the star entries in assembler; the rectangles
		 * clipped into two lists, copied and cleared in one call each
		 * (were ~27k cycles a hyperspace frame in C, a call a rectangle;
		 * PRISTC.TST: the C as before) */
		extern void aprist_pts (void **, long, unsigned short *,
				const unsigned short *, const long *);
		void **sl = star_list[back];
		struct drect *d = drects[back];
		int k, g0 = aw_ax0 >> 4, g1 = aw_ax1 >> 4;
		long lo = (long) aw_y0 * 160, hi = (long) aw_y1 * 160;
		int zg0 = prist_zg0, zg1 = prist_zg1, nz = 0;
		static struct drect zl[RECT_MAX], cl[RECT_MAX * 2];
		if (prist_c < 0)
		{
			extern int atari_flag_present (const char *);
			prist_c = atari_flag_present ("PRISTC.TST");
		}
		if (!prist_c && drect_n[back] >= 10)
		{	/* (only for many rectangles - hyperspace has ~26 a frame; the
			 * IP view's few cost more set-up than they saved) */
			long lim[4];	/* lo, hi; g0, g1, zg0, zg1 */
			short *ls = (short *) (lim + 2);
			int nc = 0, ay0 = aw_y0, ay1 = aw_y1;
			lim[0] = lo;
			lim[1] = hi;
			ls[0] = g0;
			ls[1] = g1;
			ls[2] = zg0;
			ls[3] = zg1;
			aprist_pts (sl, star_n[back], t->pl, prist, lim);
			{
				extern long aclip_rects (const struct drect *, long,
						const short *, struct drect *, struct drect *);
				short cl6[6];
				long r;
				cl6[0] = g0; cl6[1] = g1; cl6[2] = ay0; cl6[3] = ay1;
				cl6[4] = zg1 > zg0 ? zg0 : 0x7fff;
				cl6[5] = zg1 > zg0 ? zg1 : 0x7fff;
				r = aclip_rects (d, drect_n[back], cl6, cl, zl);
				nc = (unsigned short) r;
				nz = (unsigned short) (r >> 16);
				(void) k;
			}
			if (nc)
				acopy_rects (cl, nc, t->pl, prist);
			if (nz)
				aerase_rects (zl, nz, t->pl, atari_blitter);
		}
		else
		{
		for (k = star_n[back]; --k >= 0; sl++)
		{
			long o = (char *) *sl - (char *) t->pl;
			int g;
			if (o < lo || o >= hi)
				continue;
			g = atari_umod16 (o, 160) >> 3;	/* (0 <= o < 38400) */
			if (g >= prist_zg0 && g < prist_zg1)
			{	/* (stage 35) black there */
				unsigned long *q = (unsigned long *) *sl;
				q[0] = 0;
				q[1] = 0;
			}
			else if (g >= g0 && g < g1)
			{
				unsigned long *q = (unsigned long *) *sl;
				const unsigned long *p = (const unsigned long *)
						((char *) prist + o);
				q[0] = p[0];
				q[1] = p[1];
			}
		}
		for (k = drect_n[back]; --k >= 0; d++)
		{
			struct drect c = *d;
			if (c.g0 < g0)
			{
				c.ng -= g0 - c.g0;
				c.g0 = g0;
			}
			if (c.g0 + c.ng > g1)
				c.ng = g1 - c.g0;
			if (c.y < aw_y0)
			{
				c.h -= aw_y0 - c.y;
				c.y = aw_y0;
			}
			if (c.y + c.h > aw_y1)
				c.h = aw_y1 - c.y;
			if (c.ng <= 0 || c.h <= 0)
				continue;
			if (zg1 > zg0 && c.g0 < zg1 && c.g0 + c.ng > zg0)
			{	/* (stage 35) the black groups cleared, the rest copied */
				int e = c.g0 + c.ng;
				int m0 = c.g0 > zg0 ? c.g0 : zg0, m1 = e < zg1 ? e : zg1;
				struct drect q = c;
				if (c.g0 < m0)
				{
					q.ng = m0 - c.g0;
					acopy_rects (&q, 1, t->pl, prist);
				}
				if (e > m1)
				{
					q.g0 = m1;
					q.ng = e - m1;
					acopy_rects (&q, 1, t->pl, prist);
				}
				c.g0 = m0;
				c.ng = m1 - m0;
				zl[nz++] = c;
			}
			else
				acopy_rects (&c, 1, t->pl, prist);
		}
		if (nz)
			aerase_rects (zl, nz, t->pl, atari_blitter);
		}
	}
	full_clear[back] = 0;
	arena_lists_reset ();
	return 1;
full:
	atari_stat_full++;
	full_clear[back] = 0;
	arena_lists_reset ();
	return 0;
}

/* the back buffer's window has just been painted with its background */
static void
arena_snapshot (long key)
{
	struct drect d;
	if (!prist)
		return;
	d.g0 = aw_ax0 >> 4;
	d.ng = (aw_ax1 - aw_ax0) >> 4;
	d.y = aw_y0;
	d.h = aw_y1 - aw_y0;
	acopy_rects (&d, 1, prist, mainc->pl);
	prist_ok = 1;
	prist_key = key;
	/* (stage 35) the longest run of groups black in every row */
	prist_zg0 = prist_zg1 = 0;
	if (prist_nozero < 0)
	{
		extern int atari_flag_present (const char *);
		prist_nozero = atari_flag_present ("PRISTCOPY.TST");
	}
	if (!prist_nozero)
	{
		int g, y, b0 = 0, b1 = 0, r0 = -1;
		for (g = d.g0; g <= d.g0 + d.ng; g++)
		{
			int z = g < d.g0 + d.ng;
			for (y = d.y; z && y < d.y + d.h; y++)
			{
				const unsigned long *p = (const unsigned long *)
						(prist + (long) y * 80 + g * 4);
				if (p[0] | p[1])
					z = 0;
			}
			if (z && r0 < 0)
				r0 = g;
			else if (!z && r0 >= 0)
			{
				if (g - r0 > b1 - b0)
				{
					b0 = r0;
					b1 = g;
				}
				r0 = -1;
			}
		}
		prist_zg0 = (short) b0;
		prist_zg1 = (short) b1;
	}
}

/* A filled rectangle on the screen, called by TFB_Prim_FillRect before it
 * builds a draw command: what TFB_DrawScreen_Rect -> TFB_DrawCanvas_Rect
 * -> blit would do, in 16-bit arithmetic and one function (the status
 * panel draws five a frame while a captain's window closes: ~7000 cycles
 * each through the layers). Returns 0 for the cases it leaves to them.
 * RECTSLOW.TST: always 0. */
int atari_rectslow;
int
atari_rect_fast (RECT *r, Color color, DrawMode mode)
{
	OVL_TOUCH (mainc);
	extern void atari_sync_scissor (void);
	extern int atari_dcq_dirty;
	Canvas *t = mainc;
	short x, y, w, h, x0, y0, x1, y1;
	if (atari_rectslow || atari_probe || !t
			|| t->kind != CV_PLANAR || t->mask || arena_clear_pending
			|| mode.kind == DRAW_ALPHA || mode.kind == DRAW_ADDITIVE)
		return 0;
	atari_sync_scissor ();
	x = r->corner.x; y = r->corner.y;
	w = r->extent.width; h = r->extent.height;
	x0 = 0; y0 = 0; x1 = t->w; y1 = t->h;
	if (x == 0 && y == 0 && w == x1 && h == y1)
		return 0;	/* (a whole-canvas fill sets "solid") */
	if (t->has_clip)
	{
		short cx0 = t->clip.corner.x, cy0 = t->clip.corner.y;
		short cx1 = cx0 + t->clip.extent.width;
		short cy1 = cy0 + t->clip.extent.height;
		if (cx0 > x0) x0 = cx0;
		if (cy0 > y0) y0 = cy0;
		if (cx1 < x1) x1 = cx1;
		if (cy1 < y1) y1 = cy1;
	}
	if (band_y0 > y0) y0 = band_y0;
	if (band_y1 < y1) y1 = band_y1;
	atari_stat_rect++;
	atari_dcq_dirty = 1;
	if (x < x0) { w -= x0 - x; x = x0; }
	if (y < y0) { h -= y0 - y; y = y0; }
	if (x + w > x1) w = x1 - x;
	if (y + h > y1) h = y1 - y;
	if (w <= 0 || h <= 0)
		return 1;
	if (mark_rows)
		mark (x, y, w, h);
	t->solid = -1;
	{
		short g0 = x >> 4, g1 = (x + w - 1) >> 4;
		afill (t->pl + (MUL16 (y, t->wpl) + g0) * 4, h, g1 - g0 + 1,
				t->wpl * 8L, 0xffff >> (x & 15),
				(0xffff << (15 - ((x + w - 1) & 15))) & 0xffff, pen (color));
	}
	return 1;
}

void
TFB_DrawCanvas_Rect (RECT *rect, Color color, DrawMode mode, TFB_Canvas target)
{
	KD (target);
	OVL_TOUCH (target);
	atari_stat_rect++;
	atari_stat_rect_px += MUL16 (rect->extent.width, rect->extent.height);
	Canvas *t = target;
	int x = rect->corner.x, y = rect->corner.y;
	int w = rect->extent.width, h = rect->extent.height, sx = 0, sy = 0;
	if (mode_skips (mode))
		return;
	PROBE (t, 4, x, y, ((long) w << 16) | (h & 0xffff),
			((long) color.r << 16) | (color.g << 8) | color.b, y, y + h, return)
	if (t->kind != CV_PLANAR)
	{
		int i, j, x0, y0, x1, y1;
		get_clip (t, &x0, &y0, &x1, &y1);
		for (j = y; j < y + h; j++)
			for (i = x; i < x + w; i++)
				if (i >= x0 && j >= y0 && i < x1 && j < y1)
					put_any (t, i, j, color);
		return;
	}
	if (!clip_rect (t, &x, &y, &w, &h, &sx, &sy))
		return;
	if (t == mainc && arena_clear_pending)
	{	/* the arena's ClearDrawable: erase what this buffer last showed */
		arena_clear_pending = 0;
		if (arena_erase (x, y, w, h, pen (color)))
			return;
		/* the full clear itself must not be recorded */
		{
			unsigned long *mr = mark_rows;
			mark_rows = NULL;
			blit (t, x, y, NULL, 0, 0, w, h, 1, pen (color), NULL, 0);
			mark_rows = mr;
		}
		arena_snapshot (pen (color));
		return;
	}
	blit (t, x, y, NULL, 0, 0, w, h, 1, pen (color), NULL, 0);
	if (t == pkr_c && t->pkey == pen (color) + 1 && !x && !y && w == t->w
			&& h == t->h)
	{	/* (stage 47) all key pen now */
		pkr_known = 1;
		pkr_ky0 = pkr_ky1 = 0;
	}
}

/* astamp (astamp.s) against the generic C blit: random positions, clip
 * windows and both blit methods. Returns the mismatching cases. */
#define AST_BLIT_MIN 3
static int
astamp_selftest (int n)
{
	Canvas *a = new_planar (320, 40, 0), *b = new_planar (320, 40, 1);
	Canvas *bg = new_planar (320, 40, 0);
	static struct drect dr[RECT_MAX];
	int drn, t, i, bad = 0, k;
	unsigned long r = 4242;
	short keep_min = ast_blit_min;
#define RND() (r = r * 1103515245UL + 12345UL, (int) ((r >> 16) & 0x7fff))
	Canvas *sp[4];
	sp[0] = new_planar (37, 13, 1);
	sp[1] = new_planar (21, 9, 1);
	sp[2] = new_planar (5, 5, 1);
	sp[3] = new_planar (16, 11, 1);
	if (!a || !b || !bg || !sp[0] || !sp[1] || !sp[2] || !sp[3])
		return -1;
	for (i = 0; i < 320 / 16 * 4 * 40; i++)
		bg->pl[i] = RND () * 2 + (RND () & 1);
	for (k = 0; k < 4; k++)
	{
		unsigned short last = (sp[k]->w & 15)
				? 0xffff << (16 - (sp[k]->w & 15)) : 0xffff;
		for (i = 0; i < sp[k]->wpl * sp[k]->h; i++)
		{
			unsigned short m = (k & 1) ? 0xffff : RND () * 2 + (RND () & 1);
			int j;
			if (i % sp[k]->wpl == sp[k]->wpl - 1)
				m = (k & 1) ? last : m & last;
			sp[k]->mask[i] = m;
			for (j = 0; j < 4; j++)
				sp[k]->pl[i * 4 + j] = (RND () * 2 + (RND () & 1)) & m;
		}
		sp[k]->mask_full = k & 1;
		if (k >= 2)
			make_pre (sp[k]);
	}
	for (t = 0; t < n; t++)
	{
		Canvas *s = sp[(t >> 2) & 3];
		int x = RND () % 400 - 50, y = RND () % 70 - 20;
		int x0 = RND () % 100, x1 = 320 - RND () % 100;
		int y0 = RND () % 12, y1 = 40 - RND () % 12;
		int sx = 0, sy = 0, w = s->w, h = s->h, cx = x, cy = y;
		if (!(t & 7))
		{
			x0 = 0; y0 = 0; x1 = 320; y1 = 40;
		}
		memcpy (a->pl, bg->pl, 320 / 16 * 8 * 40);
		memcpy (b->pl, bg->pl, 320 / 16 * 8 * 40);
		ast_win[0] = x0; ast_win[1] = y0; ast_win[2] = x1; ast_win[3] = y1;
		ast_dst = a->pl;
		ast_dr = dr;
		ast_drn = &drn;
		drn = 0;
		ast_blit_min = (t & 2) ? 32767 : (atari_blitter ? 1 : 32767);
		if ((t & 32) && s->pre)
			drop_pre (s);
		else if (!(t & 32) && (s == sp[2] || s == sp[3]))
			make_pre (s);
		if (!astamp (s, x, y))
			bad++;
		if (cx < x0) { sx = x0 - cx; w -= sx; cx = x0; }
		if (cy < y0) { sy = y0 - cy; h -= sy; cy = y0; }
		if (cx + w > x1) w = x1 - cx;
		if (cy + h > y1) h = y1 - cy;
		if (w > 0 && h > 0)
		{	/* b has a mask: blit() takes its plain C loop */
			blit (b, cx, cy, s, sx, sy, w, h, 0, 0, NULL, 0);
			if (drn != 1 || dr[0].g0 != (cx >> 4) || dr[0].y != cy
					|| dr[0].h != h
					|| dr[0].ng != ((cx + w - 1) >> 4) - (cx >> 4) + 1)
				bad++;
		}
		else if (drn)
			bad++;
		if (memcmp (a->pl, b->pl, 320 / 16 * 8 * 40))
		{
			static int nl;
			bad++;
			if (nl++ < 8)
				log_add (log_Warning, "astamp: case %d differs (x %d y %d "
						"win %d,%d-%d,%d src %d min %d)", t, x, y, x0, y0, x1,
						y1, (t >> 2) & 3, ast_blit_min);
		}
	}
#undef RND
	ast_blit_min = keep_min;
	return bad;
}

/* ------------------------------------------------------------ arena API */
extern void * volatile hw_shown;
extern volatile unsigned char hw_lean;
unsigned char atari_lean_all;	/* (stage 77) amain.c */

long atari_flip_waits, atari_flip_n, atari_flip_bad;

void
atari_arena_begin (void)
{
	int i, y;
	void *pend, *shown;
	if (!dbuf_on)
	{
		/* buffers are fixed once made; buf[0] is the boot display */
		while (hw_flip_addr)
			;
		if (!buf[0])
			buf[0] = mainc->pl;
		for (i = 1; i < NBUF; i++)
			if (!buf[i])
			{
				unsigned char *m = calloc (160L * 290 + 256, 1);
				if (!m)
				{
					log_add (log_Warning, "arena: no memory for buffer %d", i);
					atari_heap_log ("arena");
					return;		/* no memory: stay single-buffered */
				}
				buf[i] = (unsigned short *) (((long) m + 255) & ~255L);
			}
		for (front = 0; front < NBUF; front++)
			if (buf[front] == mainc->pl)
				break;
		if (front == NBUF)
		{
			log_add (log_Warning, "arena: display %p not a buffer",
					(void *) mainc->pl);
			return;
		}
		for (i = 0; i < NBUF; i++)
			if (i != front)
				memcpy (buf[i], buf[front], 160L * 240);
		memset (sync_rows, 0, sizeof sync_rows);
		memset (acc_rows, 0, sizeof acc_rows);
		sync_lo = 240;
		sync_hi = 0;
		for (i = 0; i < NBUF; i++)
		{
			acc_lo[i] = 240;
			acc_hi[i] = 0;
		}
		set_full_clear ();
		dbuf_on = 1;
		atari_memo_valid = 0;
		arena_n0 = atari_flip_n;
		arena_f0 = atari_stat_full;
		arena_p0 = atari_stat_prist;
		hw_lean = !atari_test_flag ("NOLEAN.TST");
		arena_out_off = atari_test_flag ("NOARENAOUT.TST");
	}
	/* hand the front's recent non-arena draws to the other buffers */
	if (sync_hi > sync_lo)
	{
		for (i = 0; i < NBUF; i++)
		{
			if (i == front)
				continue;
			for (y = sync_lo; y < sync_hi; y++)
				acc_rows[i][y] |= sync_rows[y];
			if (sync_lo < acc_lo[i]) acc_lo[i] = sync_lo;
			if (sync_hi > acc_hi[i]) acc_hi[i] = sync_hi;
		}
		memset (sync_rows + sync_lo, 0, (sync_hi - sync_lo) * 4L);
		sync_lo = 240;
		sync_hi = 0;
	}
	/* a buffer neither on display nor waiting for its VBL */
	pend = hw_flip_addr;
	shown = hw_shown;
	for (i = 0; i < NBUF; i++)
		if (i != front && buf[i] != pend && buf[i] != shown)
			break;
	if (i == NBUF)
	{	/* (cannot happen with one pending flip) */
		while (hw_flip_addr)
			;
		for (i = 0; i < NBUF; i++)
			if (i != front && buf[i] != hw_shown)
				break;
	}
	back = i;
	{	/* check: the video counter must not be inside the new back buffer */
		unsigned long vc = ((unsigned long) *(volatile unsigned char *) 0xffff8205L << 16)
				| ((unsigned long) *(volatile unsigned char *) 0xffff8207L << 8)
				| *(volatile unsigned char *) 0xffff8209L;
		if (vc - (unsigned long) buf[back] < 160UL * 290)
			atari_flip_bad++;
	}
	if (acc_hi[back] > acc_lo[back])
		async_rows (buf[back] + acc_lo[back] * 80,
				buf[front] + acc_lo[back] * 80,
				acc_rows[back] + acc_lo[back], acc_hi[back] - acc_lo[back]);
	acc_lo[back] = 240;
	acc_hi[back] = 0;
	mainc->pl = buf[back];
	arena_rec = 1;
	arena_clear_pending = 1;
	mark_rows = dirty[back];
	/* stars plotted this frame are appended after the erase (see Rect) */
	pt_list = (void **) star_list[back];
	pt_lend = (void **) star_list[back] + STAR_MAX;
	ast_dst = buf[back];
	ast_dr = drects[back];
	ast_drn = &drect_n[back];
	ast_on = !mainc->mask && mainc->wpl == 20 && !atari_noastamp;
	mainc->solid = -1;
}


void
atari_arena_end (void)
{
	if (!arena_rec)
		return;
	arena_rec = 0;
	ast_on = 0;
	arena_clear_pending = 0;
	star_n[back] = (int) (pt_list - (void **) star_list[back]);
	atari_flip_n++;
	if (hw_flip_addr)
	{
		atari_flip_waits++;
		while (hw_flip_addr)	/* one pending flip at a time */
			;
	}
	if (atari_fliptst)
	{	/* FLIPTST.TST: every flip at the frame's very end, swept over
		 * the moment the counter's reload stops (hw.s hw_flip: the
		 * split base write; "flip: N base writes split" in UQM.LOG,
		 * and the border lines must still say 0 late) */
		static unsigned spin = 40;
		volatile unsigned char *v = (volatile unsigned char *) 0xffff8205L;
		long t0 = *(volatile long *) 0x4baL;
		unsigned i;
#define VCNT() (((long) v[0] << 16) | ((long) v[2] << 8) | v[4])
		extern volatile long hw_vofs;
		while (VCNT () == (long) hw_shown + hw_vofs && *(volatile long *) 0x4baL - t0 < 8)
			;
		while (VCNT () != (long) hw_shown + hw_vofs && *(volatile long *) 0x4baL - t0 < 8)
			;
#undef VCNT
		for (i = spin; i--; )
			__asm__ volatile ("nop");
		if (++spin > 140)
			spin = 40;
	}
	hw_flip (buf[back]);
	front = back;
	mainc->pl = buf[front];
	mark_rows = sync_rows;
	if (out_hi > out_lo)
	{	/* (stage 22) out-of-window draws: as if drawn on the front now */
		int y;
		for (y = out_lo; y < out_hi; y++)
			sync_rows[y] |= out_rows[y];
		memset (out_rows + out_lo, 0, (out_hi - out_lo) * 4L);
		if (out_lo < sync_lo) sync_lo = out_lo;
		if (out_hi > sync_hi) sync_hi = out_hi;
		out_lo = 240;
		out_hi = 0;
	}
}

/* The solar system view (stage 17): the arena over a picture. Starts an
 * arena frame for the window r (screen coordinates) and puts the back
 * buffer's window back to the picture:
 *   1  done (only what was drawn over it last time is copied back)
 *   0  the caller draws the whole picture now, then atari_arena_bg_done ()
 *  -1  no arena (no memory for the buffers): draw as without
 * RedrawQueue must not end the frame (atari_arena_hold): the caller does,
 * with atari_arena_end (), after the last thing drawn into the window. */
int atari_arena_hold;
int
atari_arena_bg (const RECT *r, long key)
{
	int x = r->corner.x, y = r->corner.y, w = r->extent.width,
			h = r->extent.height;
	arena_from_bg = 1;
	atari_arena_begin ();
	arena_from_bg = 0;
	arena_bg_mode = arena_rec;
	if (!arena_rec)
		return -1;
	arena_clear_pending = 0;
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > 320) w = 320 - x;
	if (y + h > 240) h = 240 - y;
	return arena_erase (x, y, w, h, 0x100 + key);
}

void
atari_arena_bg_done (long key)
{
	if (!arena_rec)
		return;
	/* (the picture's own draw was recorded like any other) */
	arena_lists_reset ();
	arena_snapshot (0x100 + key);
}

/* leave double buffering (battle over): keep drawing on the front */
void
atari_arena_stop (void)
{
	atari_cull.valid = 0;
	if (!dbuf_on)
		return;
	atari_arena_end ();
	while (hw_flip_addr)
		;
	dbuf_on = 0;
	/* (stage 42) an arena session ended: the pre-shifted copies made up
	 * to now (in it and in the loads before it) may make room for the
	 * next session's */
	pre_cur_gen++;
	pre_old_n = pre_n;
	hw_lean = atari_lean_all;	/* (stage 77: lean outside it too) */
	mark_rows = NULL;
	atari_memo_valid = 0;
	arena_bg_mode = 0;
	{
		extern long atari_heap_free (long *largest);
		long big, fr = atari_heap_free (&big);
		log_add (log_Info, "arena: %ld frames, %ld full, %ld from the copy, "
				"invalidated %ld (last %d,%d %dx%d), window %d,%d-%d,%d%s; "
				"heap %ld KB free, largest %ld KB (copy still held); "
				"pre-shifted %d (%ld KB), %ld older ones given up",
				atari_flip_n - arena_n0, atari_stat_full - arena_f0,
				atari_stat_prist - arena_p0, arena_inval, inv_x, inv_y, inv_w,
				inv_h, aw_x0, aw_y0, aw_x1, aw_y1, prist ? "" : " (no copy)",
				fr >> 10, big >> 10, pre_n, pre_bytes >> 10, pre_evicted);
		pre_evicted = 0;
	}
	arena_inval = 0;
	if (prist_mem)
		free (prist_mem);
	prist_mem = NULL;
	prist = NULL;
	prist_ok = 0;
	/* (the next arena's first clear sets its window) */
	aw_x0 = aw_y0 = aw_ax0 = 0;
	aw_x1 = aw_ax1 = SPACE_W;
	aw_y1 = 240;
}

/* (stage 22) A modal wait drawn in the middle of an arena frame - the
 * lander's discovery report (report.c), called from the collision check
 * between atari_arena_begin and atari_arena_end. The PC unbatches there
 * and the text goes straight to the screen; here every character went
 * into a back buffer that was never shown (David, Steem: Luna's moonbase,
 * no text, the game seemed stuck). Suspend: the frame so far is flipped
 * and drawing goes to the screen on display (marked for the other
 * buffers as any non-arena draw). Resume: a new back buffer made equal
 * to the screen, so the rest of the frame finishes over what is shown. */
int
atari_arena_suspend (void)
{
	static signed char off = -1;	/* NOREPFIX.TST: stage 21's way */
	if (off < 0)
		off = atari_test_flag ("NOREPFIX.TST");
	if (!arena_rec || off)
		return 0;
	atari_arena_end ();
	while (hw_flip_addr)
		;
	return 1;
}

void
atari_arena_resume (void)
{
	atari_arena_begin ();
	if (!arena_rec)
		return;
	memcpy (buf[back], buf[front], 160L * 240);
}

/* (stage 17) The solar system view's arena ends (the display buffers are
 * made at start-up, so there is nothing to give back; the snapshot goes
 * with the stop) */
void
atari_arena_release (void)
{
	atari_arena_stop ();
}

void
atari_arena_release_log (void)
{
	atari_arena_release ();
	atari_heap_log ("solar system arena released");
}

/* Fast star plotting for DrawBatch in the arena phase (see frame.c).
 * Returns 0 if the fast path cannot be used. */
struct atari_pt atari_pt;
struct atari_cull atari_cull;

int
atari_points_prepare (const RECT *clip, DrawMode mode)
{
	if (!arena_rec || mode.kind != DRAW_REPLACE || _CurFramePtr->Type
			!= SCREEN_DRAWABLE)
		return 0;
	atari_pt.x0 = 0; atari_pt.y0 = 0; atari_pt.x1 = 320; atari_pt.y1 = 240;
	if (clip && clip->extent.width)
	{
		atari_pt.x0 = clip->corner.x;
		atari_pt.y0 = clip->corner.y;
		atari_pt.x1 = clip->corner.x + clip->extent.width;
		atari_pt.y1 = clip->corner.y + clip->extent.height;
		if (atari_pt.x0 < 0) atari_pt.x0 = 0;
		if (atari_pt.y0 < 0) atari_pt.y0 = 0;
		if (atari_pt.x1 > 320) atari_pt.x1 = 320;
		if (atari_pt.y1 > 240) atari_pt.y1 = 240;
	}
	atari_pt.pl = mainc->pl;
	atari_pt.rows = mark_rows;
	atari_lut_complete ();	/* (stage 34) apoints reads it blind */
	atari_pt.lut = lut;
	ast_win[0] = atari_pt.x0;
	ast_win[1] = atari_pt.y0;
	ast_win[2] = atari_pt.x1;
	ast_win[3] = atari_pt.y1;
	return 1;
}

/* (stage 21) one point onto an off-screen planar frame: the solar
 * system's orbit ellipses (DrawOval: ~1000 points a view, drawn into
 * SolarSysFrame), each a 1 x 1 TFB_DrawCanvas_Rect through blit():
 * ~146 ms an ellipse. The same pixels (pset = blit's 1 x 1 fill, mask
 * included). 0: not handled here (the caller takes the old way). */
int atari_nocpoint;	/* NOCPOINT.TST */
int
atari_canvas_point (TFB_Canvas target, int x, int y, Color color,
		DrawMode mode)
{
	Canvas *t = target;
	int x0, y0, x1, y1;
	if (!t || t->kind != CV_PLANAR || t == mainc || atari_nocpoint)
		return 0;
	KD (t);
	if (mode_skips (mode))
		return 1;
	get_clip (t, &x0, &y0, &x1, &y1);
	if (x >= x0 && y >= y0 && x < x1 && y < y1)
		pset (t, x, y, pen (color));
	return 1;
}

/* (stage 30) a run of points of one colour into an off-screen planar
 * frame (DrawOval's orbits): atari_canvas_point's work once, then the
 * plots - the same pixels (NOCPOINT.TST / NOPTRUN.TST: one at a time) */
int atari_noptrun;
int
atari_canvas_points (TFB_Canvas target, const short *xy, int n, int ox,
		int oy, Color color, DrawMode mode)
{
	Canvas *t = target;
	int x0, y0, x1, y1, col, i;
	unsigned short *pl, *mk;
	int wpl;
	if (!t || t->kind != CV_PLANAR || t == mainc || atari_nocpoint
			|| atari_noptrun)
		return 0;
	KD (t);
	if (mode_skips (mode))
		return 1;
	get_clip (t, &x0, &y0, &x1, &y1);
	col = pen (color);
	pl = t->pl;
	mk = t->mask;
	wpl = t->wpl;
	{	/* (stage 43) the row's offset carried from the last point (an
		 * oval's points come in neighbouring rows: no muls.w a point),
		 * the pen's planes as masks (no test a plane) */
		unsigned short c0 = col & 1 ? 0xffff : 0, c1 = col & 2 ? 0xffff : 0,
				c2 = col & 4 ? 0xffff : 0, c3 = col & 8 ? 0xffff : 0;
		long ro = 0;
		int ly = -32768, any = 0;
		for (i = 0; i < n; i++, xy += 2)
		{
			int x = xy[0] + ox, y = xy[1] + oy;
			long o;
			unsigned short b, nb, *p;
			if (x < x0 || y < y0 || x >= x1 || y >= y1)
				continue;
			any = 1;
			if (y != ly)
			{
				if (y == ly + 1)
					ro += wpl;
				else if (y == ly - 1)
					ro -= wpl;
				else
					ro = MUL16 (y, wpl);
				ly = y;
			}
			o = ro + (x >> 4);
			p = pl + o * 4;
			b = 0x8000 >> (x & 15);
			nb = ~b;
			p[0] = (p[0] & nb) | (b & c0);
			p[1] = (p[1] & nb) | (b & c1);
			p[2] = (p[2] & nb) | (b & c2);
			p[3] = (p[3] & nb) | (b & c3);
			if (mk)
				mk[o] |= b;
		}
		if (any)
			t->solid = -1;
	}
	return 1;
}

/* battle stars: straight to the main screen, clipped to the context */
void
atari_point (int x, int y, Color c, DrawMode mode, const RECT *clip)
{
	unsigned short *p, b, nb;
	int col;
	if (mode.kind != DRAW_REPLACE && mode_skips (mode))
		return;
	if (clip && clip->extent.width)
	{
		if ((unsigned) (x - clip->corner.x) >= (unsigned) clip->extent.width
				|| (unsigned) (y - clip->corner.y)
				>= (unsigned) clip->extent.height)
			return;
	}
	if ((unsigned) x >= 320 || (unsigned) y >= 240)
		return;
	col = lutv (((c.r & 0xf0) << 4) | (c.g & 0xf0) | (c.b >> 4));
	p = mainc->pl + y * 80 + ((x >> 4) << 2);
	b = 0x8000 >> (x & 15);
	nb = ~b;
	if (col & 1) p[0] |= b; else p[0] &= nb;
	if (col & 2) p[1] |= b; else p[1] &= nb;
	if (col & 4) p[2] |= b; else p[2] &= nb;
	if (col & 8) p[3] |= b; else p[3] &= nb;
	if (mark_rows)
	{
		if (!arena_rec)
		{
			if (x < aw_ax1 && x >= aw_ax0 && y < aw_y1 && y >= aw_y0)
				set_full_clear ();
			if (atari_memo_valid && x < memo_x1 && x >= memo_x0
					&& y < memo_y1 && y >= memo_y0)
				memo_touch (x, y, 1, 1);
			if (y < sync_lo) sync_lo = y;
			if (y + 1 > sync_hi) sync_hi = y + 1;
		}
		else
		{
			if (y < dirty_lo[back]) dirty_lo[back] = y;
			if (y + 1 > dirty_hi[back]) dirty_hi[back] = y + 1;
		}
		mark_rows[y] |= 0x80000000UL >> (x >> 4);
	}
}

void
TFB_DrawCanvas_Line (int x1, int y1, int x2, int y2, Color color,
		DrawMode mode, TFB_Canvas target)
{
	KD (target);
	OVL_TOUCH (target);
	Canvas *t = target;
	int dx = abs (x2 - x1), dy = -abs (y2 - y1);
	int sxs = x1 < x2 ? 1 : -1, sys = y1 < y2 ? 1 : -1;
	int err = dx + dy, cx0, cy0, cx1, cy1, col = pen (color);
	if (mode_skips (mode))
		return;
	PROBE (t, 5, x1, y1, ((long) x2 << 16) | (y2 & 0xffff), col,
			(y1 < y2 ? y1 : y2), (y1 < y2 ? y2 : y1) + 1, return)
	get_clip (t, &cx0, &cy0, &cx1, &cy1);
	if (t == mainc && mark_rows)
	{
		int bx0 = x1 < x2 ? x1 : x2, bx1 = x1 < x2 ? x2 : x1;
		int by0 = y1 < y2 ? y1 : y2, by1 = y1 < y2 ? y2 : y1;
		if (bx0 < cx0) bx0 = cx0;
		if (by0 < cy0) by0 = cy0;
		if (bx1 >= cx1) bx1 = cx1 - 1;
		if (by1 >= cy1) by1 = cy1 - 1;
		mark (bx0, by0, bx1 - bx0 + 1, by1 - by0 + 1);
	}
	for (;;)
	{
		if (x1 >= cx0 && y1 >= cy0 && x1 < cx1 && y1 < cy1)
		{
			if (t->kind == CV_PLANAR)
				pset (t, x1, y1, col);
			else
				put_any (t, x1, y1, color);
		}
		if (x1 == x2 && y1 == y2)
			break;
		{
			int e2 = 2 * err;
			if (e2 >= dy) { err += dy; x1 += sxs; }
			if (e2 <= dx) { err += dx; y1 += sys; }
		}
	}
}

void
TFB_DrawCanvas_CopyRect (TFB_Canvas source, const RECT *srcRect,
		TFB_Canvas target, POINT dstPt)
{
	KD (target);
	Canvas *s = source, *t = target;
	int sx = srcRect->corner.x, sy = srcRect->corner.y;
	int w = srcRect->extent.width, h = srcRect->extent.height;
	int x = dstPt.x, y = dstPt.y;
	PROBE (t, 6, x, y, (long) s, ((long) sx << 16) | (sy & 0xffff), y, y + h,
			return)
	if (sx < 0) { x -= sx; w += sx; sx = 0; }
	if (sy < 0) { y -= sy; h += sy; sy = 0; }
	if (sx + w > s->w) w = s->w - sx;
	if (sy + h > s->h) h = s->h - sy;
	if (w <= 0 || h <= 0)
		return;
	if (t->kind != CV_PLANAR)
	{
		int i, j;
		for (j = 0; j < h; j++)
			for (i = 0; i < w; i++)
				if (x + i >= 0 && y + j >= 0 && x + i < t->w && y + j < t->h)
					put_any (t, x + i, y + j, get_any (s, sx + i, sy + j));
		return;
	}
	s = planar_of (s, NULL);
	{
		int ox = 0, oy = 0;
		if (!clip_rect (t, &x, &y, &w, &h, &ox, &oy))
			return;
		/* plain copy: ignore the source mask */
		{
			unsigned short *m = s->mask;
			s->mask = NULL;
			blit (t, x, y, s, sx + ox, sy + oy, w, h, 0, 0, NULL, 0);
			s->mask = m;
		}
	}
}

TFB_Canvas
TFB_DrawCanvas_New_TrueColor (int w, int h, BOOLEAN hasalpha)
{
	Canvas *c = new_rgb (w, h);
	int i;
	if (!c->rgb)
		return c;
	if (!hasalpha)
		for (i = 0; i < w * h; i++)
			c->rgb[i].a = 255;
	return c;
}

TFB_Canvas
TFB_DrawCanvas_New_ForScreen (int w, int h, BOOLEAN withalpha)
{
	return new_planar (w, h, withalpha);
}

TFB_Canvas
TFB_DrawCanvas_New_Paletted (int w, int h, Color palette[256], int ti)
{
	Canvas *c = new_idx (w, h);
	if (!c)
		return NULL;
	if (palette)
		set_pal (c, palette, 256);
	c->trans = ti;
	return c;
}

TFB_Canvas
TFB_DrawCanvas_New_ScaleTarget (TFB_Canvas canvas, TFB_Canvas old, int type,
		int last_type)
{
	Canvas *s = canvas;
	(void) type; (void) last_type;
	if (old)
		return old;
	return new_rgb (s->w + 1, s->h + 1);
}

TFB_Canvas
TFB_DrawCanvas_New_RotationTarget (TFB_Canvas src, int angle)
{
	EXTENT e;
	TFB_DrawCanvas_GetRotatedExtent (src, angle, &e);
	return new_rgb (e.width, e.height);
}

TFB_Canvas
TFB_DrawCanvas_ToScreenFormat (TFB_Canvas canvas)
{
	Canvas *c = canvas;
	if (c->kind == CV_RGB)
	{	/* keep RGB: drawn via the cache (palette changes stay exact) */
		return c;
	}
	return c;
}

BOOLEAN TFB_DrawCanvas_IsPaletted (TFB_Canvas c) { return ((Canvas *) c)->kind == CV_IDX; }

void
TFB_DrawCanvas_Delete (TFB_Canvas c)
{
	free_canvas (c);
}

void
TFB_DrawCanvas_GetExtent (TFB_Canvas canvas, EXTENT *size)
{
	Canvas *c = canvas;
	size->width = c->w;
	size->height = c->h;
}

void
TFB_DrawCanvas_SetClipRect (TFB_Canvas canvas, const RECT *r)
{
	Canvas *c = canvas;
	if (!c)
		return;
	if (r)
	{
		c->has_clip = 1;
		c->clip = *r;
	}
	else
		c->has_clip = 0;
}

static void
nearest_scale (Canvas *src, Canvas *dst, int w, int h)
{
	int x, y;
	long fx = w > 1 ? ((long) (src->w - 1) << 16) / (w - 1) : 0;
	long fy = h > 1 ? ((long) (src->h - 1) << 16) / (h - 1) : 0;
	for (y = 0; y < dst->h; y++)
		for (x = 0; x < dst->w; x++)
		{
			Color c = {0, 0, 0, 0};
			if (x < w && y < h)
				c = get_any (src, (int) ((x * fx + 0x8000) >> 16),
						(int) ((y * fy + 0x8000) >> 16));
			dst->rgb[MUL16 (y, dst->w) + x] = c;
		}
	invalidate (dst);
}

void
TFB_DrawCanvas_GetScaledExtent (TFB_Canvas src_canvas, HOT_SPOT *src_hs,
		TFB_Canvas src_mipmap, HOT_SPOT *mm_hs, int scale, int type,
		EXTENT *size, HOT_SPOT *hs)
{
	Canvas *src = src_canvas;
	(void) src_mipmap; (void) mm_hs; (void) type;
	size->width = (src->w * scale) / GSCALE_IDENTITY;
	size->height = (src->h * scale) / GSCALE_IDENTITY;
	hs->x = (src_hs->x * scale) / GSCALE_IDENTITY;
	hs->y = (src_hs->y * scale) / GSCALE_IDENTITY;
	if (!size->width && src->w)
		size->width = 1;
	if (!size->height && src->h)
		size->height = 1;
	if (size->width > src->w + 1)
		size->width = src->w + 1;
	if (size->height > src->h + 1)
		size->height = src->h + 1;
}

void
TFB_DrawCanvas_Rescale_Nearest (TFB_Canvas src, TFB_Canvas dst, int scale,
		HOT_SPOT *src_hs, EXTENT *size, HOT_SPOT *dst_hs)
{
	KD (dst);
	Canvas *s = src, *d = dst;
	int w, h;
	if (scale > 0)
	{
		TFB_DrawCanvas_GetScaledExtent (src, src_hs, NULL, NULL, scale,
				TFB_SCALE_NEAREST, size, dst_hs);
		w = size->width;
		h = size->height;
	}
	else
	{
		w = d->w;
		h = d->h;
	}
	if (d->kind != CV_RGB)
		return;
	if (w > d->w) w = d->w;
	if (h > d->h) h = d->h;
	nearest_scale (s, d, w, h);
}

void
TFB_DrawCanvas_Rescale_Bilinear (TFB_Canvas src, TFB_Canvas dst, int scale,
		HOT_SPOT *src_hs, EXTENT *size, HOT_SPOT *dst_hs)
{
	TFB_DrawCanvas_Rescale_Nearest (src, dst, scale, src_hs, size, dst_hs);
}

void
TFB_DrawCanvas_Rescale_Trilinear (TFB_Canvas src, TFB_Canvas mipmap,
		TFB_Canvas dst, int scale, HOT_SPOT *src_hs, HOT_SPOT *mm_hs,
		EXTENT *size, HOT_SPOT *dst_hs)
{
	(void) mipmap; (void) mm_hs;
	TFB_DrawCanvas_Rescale_Nearest (src, dst, scale, src_hs, size, dst_hs);
}

/* angles are in degrees? UQM passes "angle" in degrees for the starbase */
static const short sintab[91] = {
	0,286,572,857,1143,1428,1713,1997,2280,2563,2845,3126,3406,3686,3964,
	4240,4516,4790,5063,5334,5604,5872,6138,6402,6664,6924,7182,7438,7692,
	7943,8192,8438,8682,8923,9162,9397,9630,9860,10087,10311,10531,10749,
	10963,11174,11381,11585,11786,11982,12176,12365,12551,12733,12911,
	13085,13255,13421,13583,13741,13894,14044,14189,14330,14466,14598,
	14726,14849,14968,15082,15191,15296,15396,15491,15582,15668,15749,
	15826,15897,15964,16026,16083,16135,16182,16225,16262,16294,16322,
	16344,16362,16374,16382,16384 };

static int
isin (int a)
{
	a %= 360;
	if (a < 0) a += 360;
	if (a <= 90) return sintab[a];
	if (a <= 180) return sintab[180 - a];
	if (a <= 270) return -sintab[a - 180];
	return -sintab[360 - a];
}
static int icos (int a) { return isin (a + 90); }

void
TFB_DrawCanvas_GetRotatedExtent (TFB_Canvas src, int angle, EXTENT *size)
{
	Canvas *s = src;
	long c = labs ((long) icos (angle)), n = labs ((long) isin (angle));
	size->width = (int) ((s->w * c + s->h * n) >> 14) + 1;
	size->height = (int) ((s->w * n + s->h * c) >> 14) + 1;
}

void
TFB_DrawCanvas_Rotate (TFB_Canvas src, TFB_Canvas dst, int angle, EXTENT size)
{
	KD (dst);
	Canvas *s = src, *d = dst;
	long c = icos (angle), n = isin (angle);
	int x, y;
	long cx = s->w << 13, cy = s->h << 13;		/* centre << 14 / 2 */
	(void) size;
	if (d->kind != CV_RGB)
		return;
	for (y = 0; y < d->h; y++)
		for (x = 0; x < d->w; x++)
		{
			long rx = x - d->w / 2, ry = y - d->h / 2;
			long sx = (rx * c + ry * n + cx) >> 14;
			long sy = (-rx * n + ry * c + cy) >> 14;
			d->rgb[MUL16 (y, d->w) + x] = get_any (s, (int) sx, (int) sy);
		}
	invalidate (d);
}

BOOLEAN
TFB_DrawCanvas_GetFontCharData (TFB_Canvas canvas, BYTE *outData,
		unsigned dataPitch)
{
	Canvas *c = canvas;
	int x, y;
	if (c->kind == CV_IDX)
	{	/* (opaque_any per pixel was ~1.6 s for the fonts at start-up) */
		const unsigned char *s = c->idx;
		unsigned char t = (unsigned char) c->trans;
		int tr = c->trans >= 0 && c->trans < 256;
		for (y = 0; y < c->h; y++, outData += dataPitch, s += c->w)
			for (x = 0; x < c->w; x++)
				outData[x] = (tr && s[x] == t) ? 0 : 255;
		return TRUE;
	}
	for (y = 0; y < c->h; y++)
		for (x = 0; x < c->w; x++)
			outData[y * dataPitch + x] = opaque_any (c, x, y) ? 255 : 0;
	return TRUE;
}

Color *
TFB_DrawCanvas_ExtractPalette (TFB_Canvas canvas)
{
	Canvas *c = canvas;
	Color *p;
	if (c->kind != CV_IDX)
		return NULL;
	p = HCalloc (256 * sizeof (Color));
	memcpy (p, c->pal, c->ncolors * sizeof (Color));
	return p;
}

void
TFB_DrawCanvas_SetPalette (TFB_Canvas target, Color palette[256])
{
	Canvas *c = target;
	if (c->kind == CV_IDX)
	{
		set_pal (c, palette, 256);
		invalidate (c);
	}
}

int TFB_DrawCanvas_GetTransparentIndex (TFB_Canvas c) { return ((Canvas *) c)->trans; }

void
TFB_DrawCanvas_SetTransparentIndex (TFB_Canvas canvas, int i, BOOLEAN rle)
{
	Canvas *c = canvas;
	(void) rle;
	if (c->kind == CV_IDX && c->trans == i)
		return;		/* (the .ani loader's "no transparency" again) */
	if (c->kind == CV_IDX)
	{
		c->trans = i;
		free (c->used);
		c->used = NULL;
		invalidate (c);
	}
}

BOOLEAN
TFB_DrawCanvas_GetTransparentColor (TFB_Canvas canvas, Color *color)
{
	Canvas *c = canvas;
	if (c->kind == CV_IDX && c->trans >= 0)
	{
		*color = pal_get (c, c->trans);
		return TRUE;
	}
	if (c->kind == CV_RGB && c->rgbkey)
	{
		*color = c->key;
		return TRUE;
	}
	return FALSE;
}

void
TFB_DrawCanvas_SetTransparentColor (TFB_Canvas canvas, Color color,
		BOOLEAN rle)
{
	Canvas *c = canvas;
	long i;
	(void) rle;
	if (c->kind == CV_RGB)
	{
		for (i = 0; i < MUL16 (c->w, c->h); i++)
			if (c->rgb[i].r == color.r && c->rgb[i].g == color.g
					&& c->rgb[i].b == color.b)
				c->rgb[i].a = 0;
		c->rgbkey = 1;
		c->key = color;
		invalidate (c);
	}
	else if (c->kind == CV_PLANAR)
	{
		c->pkey = pen (color) + 1;
		c->kdirty = 1;
	}
	else if (c->kind == CV_IDX)
	{
		for (i = 0; i < 256; i++)
		{
			Color q = pal_get (c, i);
			if (q.r == color.r && q.g == color.g && q.b == color.b)
			{
				c->trans = i;
				break;
			}
		}
		invalidate (c);
	}
}

void
TFB_DrawCanvas_CopyTransparencyInfo (TFB_Canvas src, TFB_Canvas dst)
{
	((Canvas *) dst)->trans = ((Canvas *) src)->trans;
	((Canvas *) dst)->rgbkey = ((Canvas *) src)->rgbkey;
	((Canvas *) dst)->key = ((Canvas *) src)->key;
}

void TFB_DrawCanvas_Initialize (void) { }
void TFB_DrawCanvas_Lock (TFB_Canvas c) { (void) c; }
void TFB_DrawCanvas_Unlock (TFB_Canvas c) { (void) c; }

void
TFB_DrawCanvas_GetScreenFormat (TFB_PixelFormat *fmt)
{
	memset (fmt, 0, sizeof *fmt);
	fmt->BitsPerPixel = 32;
	fmt->BytesPerPixel = 4;
	fmt->Rmask = 0xff000000;
	fmt->Gmask = 0x00ff0000;
	fmt->Bmask = 0x0000ff00;
	fmt->Amask = 0x000000ff;
	fmt->Rshift = 24;
	fmt->Gshift = 16;
	fmt->Bshift = 8;
}

int TFB_DrawCanvas_GetStride (TFB_Canvas c) { return ((Canvas *) c)->w; }
void *TFB_DrawCanvas_GetLine (TFB_Canvas c, int line) { (void) c; (void) line; return NULL; }
Color TFB_DrawCanvas_GetPixel (TFB_Canvas c, int x, int y) { return get_any (c, x, y); }

/* 16 opacity bits of a planar canvas from pixel (x, y) on (bit 15 = x) */
static unsigned short
mask16 (Canvas *c, int x, int y)
{
	unsigned long t;
	int g, sh;
	unsigned short w0, w1;
	if (y < 0 || y >= c->h || x >= c->w || x <= -16)
		return 0;
	g = x >> 4;		/* floor, x may be negative */
	sh = x & 15;
	if (!c->mask)
	{	/* opaque: pixels [0, w) */
		int lo = x < 0 ? -x : 0, hi = c->w - x;
		if (hi > 16)
			hi = 16;
		if (hi <= lo)
			return 0;
		return (unsigned short) ((0xffffU >> lo) & (0xffffU << (16 - hi)));
	}
	else
	{
		const unsigned short *m = c->mask + MUL16 (y, c->wpl);
		w0 = (g >= 0) ? m[g] : 0;
		w1 = (g + 1 < c->wpl) ? m[g + 1] : 0;
	}
	t = ((unsigned long) w0 << 16) | w1;
	return (unsigned short) (t >> (16 - sh));
}

static Canvas *
mask_source (Canvas *c)
{
	if (c->kind == CV_PLANAR)
		return c;
	if (c->cache && c->cache_pal != -1)
		return c->cache;
	return NULL;
}

extern int aisect (const unsigned short *ra, const unsigned short *rb,
		int sha, int shb, int ng, int rows, long stra, long strb,
		unsigned last);
/* 0: assembler, 1: C (NOISECT.TST), 2: both compared (ISECTCHK.TST) */
static int isect_mode;
unsigned long isect_n, isect_bad;

BOOLEAN
TFB_DrawCanvas_Intersect (TFB_Canvas canvas1, POINT c1org,
		TFB_Canvas canvas2, POINT c2org, const RECT *r)
{
	Canvas *a = canvas1, *b = canvas2, *ma, *mb;
	int x, y;
	int ax = r->corner.x - c1org.x, ay = r->corner.y - c1org.y;
	int bx = r->corner.x - c2org.x, by = r->corner.y - c2org.y;
	int w = r->extent.width, h = r->extent.height;
	ma = mask_source (a);
	mb = mask_source (b);
	if (ma && mb && isect_mode != 1 && w > 0 && h > 0
			&& ax >= 0 && ay >= 0 && ax + w <= ma->w && ay + h <= ma->h
			&& bx >= 0 && by >= 0 && bx + w <= mb->w && by + h <= mb->h)
	{	/* the rectangle lies inside both sprites (it is the overlap of
		 * their boxes): the assembler loop, ~80 cycles a group */
		static const unsigned short ones[24] = {
			0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
			0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
			0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff };
		short ng = (w + 15) >> 4;
		int hit;
		if (ng <= 20)
		{
			hit = aisect (
				ma->mask ? ma->mask + MUL16 (ay, ma->wpl) + (ax >> 4) : ones,
				mb->mask ? mb->mask + MUL16 (by, mb->wpl) + (bx >> 4) : ones,
				ma->mask ? ax & 15 : 0, mb->mask ? bx & 15 : 0, ng, h,
				ma->mask ? ma->wpl * 2L : 0L, mb->mask ? mb->wpl * 2L : 0L,
				(0xffff << ((ng << 4) - w)) & 0xffff);
			if (isect_mode != 2)
				return hit;
			/* ISECTCHK.TST: against the C loop below */
			for (y = 0; y < h; y++)
				for (x = 0; x < w; x += 16)
				{
					unsigned short m = mask16 (ma, ax + x, ay + y)
							& mask16 (mb, bx + x, by + y);
					if (w - x < 16)
						m &= (unsigned short) (0xffff << (16 - (w - x)));
					if (m)
					{
						isect_n++;
						if (!hit)
							isect_bad++;
						return TRUE;
					}
				}
			isect_n++;
			if (hit)
				isect_bad++;
			return FALSE;
		}
	}
	if (ma && mb)
	{	/* 16 pixels at a time through the 1-bit masks */
		for (y = 0; y < h; y++)
			for (x = 0; x < w; x += 16)
			{
				unsigned short m = mask16 (ma, ax + x, ay + y)
						& mask16 (mb, bx + x, by + y);
				if (w - x < 16)
					m &= (unsigned short) (0xffff << (16 - (w - x)));
				if (m)
					return TRUE;
			}
		return FALSE;
	}
	if (ma) a = ma;
	if (mb) b = mb;
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++)
			if (opaque_any (a, ax + x, ay + y) && opaque_any (b, bx + x, by + y))
				return TRUE;
	return FALSE;
}

BOOLEAN
TFB_DrawCanvas_GetPixelColors (TFB_Canvas canvas, Color *pixels, int w, int h)
{
	Canvas *c = canvas;
	int x, y;
	for (y = 0; y < h && y < c->h; y++)
		for (x = 0; x < w && x < c->w; x++)
			pixels[y * w + x] = get_any (c, x, y);
	return TRUE;
}

BOOLEAN
TFB_DrawCanvas_SetPixelColors (TFB_Canvas canvas, const Color *pixels,
		int w, int h)
{
	KD (canvas);
	Canvas *c = canvas;
	int x, y;
	if (c->kind == CV_PLANAR && c->pl)
	{	/* (stage 52) put_any's planar cases a 16-pixel group at a time
		 * (the four plane words and the mask made in registers, written
		 * once), the last colour's pen remembered (the shield halo:
		 * 7921 pixels, ~1.4 s through put_any) */
		Color lc = { 0, 0, 0, 0 };
		int lp = -1, any = 0, clr = 0;
		int ww = w < c->w ? w : c->w, hh = h < c->h ? h : c->h;
		for (y = 0; y < hh; y++)
		{
			unsigned short *pp = c->pl + MUL16 (y, c->wpl) * 4;
			unsigned short *mp = c->mask ? c->mask + MUL16 (y, c->wpl)
					: NULL;
			const Color *px = pixels + MUL16 (y, w);
			for (x = 0; x < ww; x += 16, pp += 4, px += 16)
			{
				unsigned short a0 = 0, a1 = 0, a2 = 0, a3 = 0, mk = 0;
				unsigned short b = 0x8000, cm;
				int i, n = ww - x < 16 ? ww - x : 16;
				cm = (unsigned short) (0xffff0000UL >> n);
				for (i = 0; i < n; i++, b >>= 1)
				{
					Color q = px[i];
					if (q.a < 128 && mp)
					{
						clr = 1;
						continue;	/* (planes and mask 0) */
					}
					if (lp < 0 || q.r != lc.r || q.g != lc.g || q.b != lc.b)
					{
						lc = q;
						lp = pen (q);
					}
					if (lp & 1) a0 |= b;
					if (lp & 2) a1 |= b;
					if (lp & 4) a2 |= b;
					if (lp & 8) a3 |= b;
					mk |= b;
				}
				any = 1;
				pp[0] = (pp[0] & ~cm) | a0;
				pp[1] = (pp[1] & ~cm) | a1;
				pp[2] = (pp[2] & ~cm) | a2;
				pp[3] = (pp[3] & ~cm) | a3;
				if (mp)
					mp[x >> 4] = (mp[x >> 4] & ~cm) | mk;
			}
		}
		if (any)
			c->solid = -1;
		if (clr)
			c->mask_full = 0;
		invalidate (c);
		return TRUE;
	}
	for (y = 0; y < h && y < c->h; y++)
		for (x = 0; x < w && x < c->w; x++)
		{
			if (c->kind == CV_RGB)
				c->rgb[MUL16 (y, c->w) + x] = pixels[y * w + x];
			else
				put_any (c, x, y, pixels[y * w + x]);
		}
	invalidate (c);
	return TRUE;
}

BOOLEAN
TFB_DrawCanvas_GetPixelIndexes (TFB_Canvas canvas, BYTE *data, int w, int h)
{
	Canvas *c = canvas;
	int y;
	if (c->kind != CV_IDX)
		return FALSE;
	for (y = 0; y < h && y < c->h; y++)
		memcpy (data + y * w, c->idx + MUL16 (y, c->w), w < c->w ? w : c->w);
	return TRUE;
}

BOOLEAN
TFB_DrawCanvas_SetPixelIndexes (TFB_Canvas canvas, const BYTE *data, int w,
		int h)
{
	KD (canvas);
	Canvas *c = canvas;
	int y;
	if (c->kind != CV_IDX)
		return FALSE;
	for (y = 0; y < h && y < c->h; y++)
		memcpy (c->idx + MUL16 (y, c->w), data + y * w, w < c->w ? w : c->w);
	free (c->used);
	c->used = NULL;
	invalidate (c);
	return TRUE;
}

/* ------------------------------------------------------------ (stage 23)
 * The ending's flagship (intro.c DRAW SIS x y scale angle): the PC rotates
 * the ship's frame (RotateFrame: a new RGB frame per angle) and draws it
 * scaled. Here that was an RGB canvas of 4 bytes a pixel per angle (out of
 * memory at 132 x 254) and seconds of per-pixel C a frame. Now: the ship
 * once as bytes (pens, 16 = transparent), each frame rotated and scaled
 * in one pass into an IDX frame of pens (fixed point, nearest), which the
 * usual stamp path converts and draws. The last (angle, scale) is kept.
 * hot = the frame's hot spot stays the centre of rotation, as RotateFrame. */
static Canvas *frame_canvas (FRAME f);
BYTE *atari_frame_make_idx (FRAME f, const Color *pal, int n, int trans,
		int penidx);
void atari_frame_changed (FRAME f);
static struct { FRAME src; BYTE *px; short w, h; FRAME out; DRAWABLE outd;
		int angle, scale; } rz;

void
atari_rotozoom_free (void)
{
	if (rz.outd)
		DestroyDrawable (ReleaseDrawable (rz.out));
	free (rz.px);
	memset (&rz, 0, sizeof rz);
}

FRAME
atari_rotozoom (FRAME src, int angle_deg, int scale)
{
	extern double sin (double), cos (double);
	Canvas *c = frame_canvas (src);
	long cs, sn, ax, ay, bx, by;
	short x, y, w, h, minx, miny, maxx, maxy, i, dw, dh;
	short hx, hy, key;
	BYTE *d, *row;
	static Color pal16[17];
	if (!c || c->kind != CV_PLANAR || scale <= 0)
		return NULL;
	if (rz.src == src && rz.out && rz.angle == angle_deg
			&& rz.scale == scale)
		return rz.out;
	w = c->w; h = c->h;
	if (rz.src != src || !rz.px)
	{
		atari_rotozoom_free ();
		rz.px = malloc ((long) w * h);
		if (!rz.px)
			return NULL;
		key = c->pkey - 1;
		for (y = 0, d = rz.px; y < h; y++)
			for (x = 0; x < w; x++)
			{
				BYTE pn = (BYTE) pget (c, x, y);
				*d++ = (pn == key || (c->mask && !mget (c, x, y))) ? 16 : pn;
			}
		rz.src = src; rz.w = w; rz.h = h;
	}
	if (rz.outd)
	{
		DestroyDrawable (ReleaseDrawable (rz.out));
		rz.outd = 0; rz.out = NULL;
	}
	{	/* 16.16, a turn to the left on the screen for a positive angle */
		double a = angle_deg * 3.14159265358979 / 180.0;
		cs = (long) (cos (a) * 65536.0);
		sn = (long) (sin (a) * 65536.0);
	}
	hx = src->HotSpot.x; hy = src->HotSpot.y;
	minx = miny = 32767; maxx = maxy = -32767;
	for (i = 0; i < 4; i++)
	{	/* the corners, about the hot spot, turned and scaled */
		long px = ((i & 1) ? w - hx : -hx), py = ((i & 2) ? h - hy : -hy);
		long rx = (px * cs + py * sn) >> 8, ry = (py * cs - px * sn) >> 8;
		short qx = (short) ((rx * scale) >> 16), qy = (short) ((ry * scale) >> 16);
		if (qx < minx) minx = qx;
		if (qx > maxx) maxx = qx;
		if (qy < miny) miny = qy;
		if (qy > maxy) maxy = qy;
	}
	minx--; miny--; maxx++; maxy++;
	dw = maxx - minx + 1; dh = maxy - miny + 1;
	if (dw > 320) dw = 320;
	if (dh > 400) dh = 400;
	rz.outd = CreateDrawable (WANT_PIXMAP, dw, dh, 1);
	rz.out = rz.outd ? CaptureDrawable (rz.outd) : NULL;
	if (!rz.out)
	{
		rz.outd = 0;
		return NULL;
	}
	for (i = 0; i < 16; i++)
		pal16[i] = atari_pal[i];
	d = atari_frame_make_idx (rz.out, pal16, 17, 16, 1);
	if (!d)
	{
		atari_rotozoom_free ();
		return NULL;
	}
	/* source step per destination pixel: the inverse turn / scale */
	ax = (cs << 8) / scale;		/* d(src x) / d(dst x) */
	ay = (sn << 8) / scale;		/* d(src y) / d(dst x) */
	bx = -ay;			/* d(src x) / d(dst y) */
	by = ax;
	{	/* (stage 24) per row: the run of destination pixels whose source
		 * point lies inside the picture (four divides), the rest
		 * transparent; inside, no tests and no multiplies (row pointers) */
		long sx0 = ((long) hx << 16) + 32768L + ax * minx + bx * miny;
		long sy0 = ((long) hy << 16) + 32768L + ay * minx + by * miny;
		long wl = (long) w << 16, hl = (long) h << 16;
		BYTE **rp = malloc ((long) h * sizeof (BYTE *));
		if (!rp)
		{
			atari_rotozoom_free ();
			return NULL;
		}
		for (y = 0; y < h; y++)
			rp[y] = rz.px + MUL16 (y, w);
		for (y = 0; y < dh; y++, sx0 += bx, sy0 += by)
		{
			long sx = sx0, sy = sy0;
			long lo = 0, hi = dw - 1, t;
			short n;
			/* 0 <= sx + ax x < wl, 0 <= sy + ay x < hl */
			if (ax > 0)
			{
				if (sx < 0) { t = (-sx + ax - 1) / ax; if (t > lo) lo = t; }
				t = sx >= wl ? -1 : (wl - 1 - sx) / ax; if (t < hi) hi = t;
			}
			else if (ax < 0)
			{
				if (sx >= wl) { t = (sx - wl + 1 - ax - 1) / -ax; if (t > lo) lo = t; }
				t = sx < 0 ? -1 : sx / -ax; if (t < hi) hi = t;
			}
			else if (sx < 0 || sx >= wl)
				hi = -1;
			if (ay > 0)
			{
				if (sy < 0) { t = (-sy + ay - 1) / ay; if (t > lo) lo = t; }
				t = sy >= hl ? -1 : (hl - 1 - sy) / ay; if (t < hi) hi = t;
			}
			else if (ay < 0)
			{
				if (sy >= hl) { t = (sy - hl + 1 - ay - 1) / -ay; if (t > lo) lo = t; }
				t = sy < 0 ? -1 : sy / -ay; if (t < hi) hi = t;
			}
			else if (sy < 0 || sy >= hl)
				hi = -1;
			if (hi < lo)
			{
				memset (d, 16, dw);
				d += dw;
				continue;
			}
			if (lo > 0)
			{
				memset (d, 16, lo);
				d += lo;
				if (lo < 256)
					sx += MUL16 (lo, (short) (ax >> 16)) * 65536L
							+ (long) (unsigned short) lo * (unsigned short) ax,
					sy += MUL16 (lo, (short) (ay >> 16)) * 65536L
							+ (long) (unsigned short) lo * (unsigned short) ay;
				else
					sx += ax * lo, sy += ay * lo;
			}
			n = (short) (hi - lo + 1);
			do
			{
				*d++ = rp[(short) (sy >> 16)][(short) (sx >> 16)];
				sx += ax;
				sy += ay;
			}
			while (--n);
			if (hi < dw - 1)
			{
				memset (d, 16, dw - 1 - hi);
				d += dw - 1 - hi;
			}
		}
		free (rp);
	}
	(void) row;
	{
		HOT_SPOT hs2;
		hs2.x = -minx;
		hs2.y = -miny;
		SetFrameHot (rz.out, hs2);
	}
	atari_frame_changed (rz.out);
	rz.angle = angle_deg;
	rz.scale = scale;
	return rz.out;
}

const char *TFB_DrawCanvas_GetError (void) { return "atari canvas error"; }

/* ------------------------------------------------------------ loading
 * Pack image format (".png" names are kept; content is converted):
 *   "AIMG" u16 w u16 h s16 trans u16 ncolors  ncolors*3 RGB  w*h indices
 */
TFB_Canvas atari_canvas_from_aimg (const unsigned char *f, long size,
		const char *fileName);
static long aimg_stream_at = -1;	/* pack offset of the AIMG being read in
					 * parts (LoadFromFile), else -1 */
int atari_noistream;	/* NOISTRM.TST: whole-file image reads */
static const unsigned char *aimg_stream_tg;	/* (stage 47) streamed with
					 * a planar block: its tag (PLN1 / PLNP + palette) */
int atari_nostrpln;	/* NOSTRPLN.TST: such files read whole, as before */
int atari_nopeek;	/* (stage 50) NOPEEK.TST: small files copied out of
			 * the pack's window first, as before */
int atari_nopackpln;	/* NOPACKPLN.TST: a streamed bundle's frames too */
extern int atari_nopln1;

/* (stage 47) an AIMG with its planar version (PLN1 / PLNP: the
 * starbase's pictures, the rotating station's 33 frames), its header and
 * palette in hd: the indices, the planes and the mask read into their
 * places, not the file into a buffer and copied out (~10 KB a frame of
 * the station: ~1.5M cycles at each return to the starbase's menu).
 * NULL: not such a file (or it failed: the caller reads it whole) */
static TFB_Canvas
aimg_pln_stream (unsigned long off, long size, const unsigned char *hd,
		const char *fileName)
{
	extern long auio_pack_read (unsigned long, void *, long);
	static unsigned char tg[52];
	long n = (hd[10] << 8) | hd[11];
	long w = (hd[4] << 8) | hd[5], h = (hd[6] << 8) | hd[7];
	long body = 12 + n * 3 + MUL16 (w, h);
	long pb = MUL16 (h, (w + 15) >> 4) * 8L;
	long tl = size - body - pb - pb / 4;
	TFB_Canvas c;
	if (atari_nostrpln || atari_nopln1 || n > 256
			|| (short) ((hd[8] << 8) | hd[9]) == -2
			|| (tl != 4 && tl != 52)
			|| auio_pack_read (off + body, tg, tl) != tl
			|| memcmp (tg, tl == 4 ? "PLN1" : "PLNP", 4))
		return NULL;
	aimg_stream_at = (long) off;
	aimg_stream_tg = tg;
	c = atari_canvas_from_aimg (hd, size, fileName);
	aimg_stream_tg = NULL;
	aimg_stream_at = -1;
	return c;
}

TFB_Canvas
TFB_DrawCanvas_LoadFromFile (void *dir, const char *fileName)
{
	long size;
	unsigned char *f;
	TFB_Canvas c;
	{	/* (stage 23) a plain AIMG of 8 KB or more: header and palette
		 * from a small buffer, the indices read into the canvas */
		extern long auio_pack_locate (void *, const char *, unsigned long *);
		extern long auio_pack_read (unsigned long, void *, long);
		static unsigned char hd[12 + 768];
		unsigned long off;
		extern long auio_pack_read_raw (unsigned long, void *, long);
		int hok = 0;
		size = atari_noistream ? -1 : auio_pack_locate (dir, fileName, &off);
		/* (stage 47) the header not through the pack's window: the rest
		 * is read straight from the file into its places */
		extern int auio_pack_in_window (unsigned long, long);
		if (size >= 4096 && !atari_nostrpln
				&& !auio_pack_in_window (off, size)
				&& (size >= 8192 ? auio_pack_read (off, hd, sizeof hd)
				: auio_pack_read_raw (off, hd, sizeof hd)) == sizeof hd
				&& !memcmp (hd, "AIMG", 4))
			hok = 1;
		if (hok)	/* (stage 47: was 8 KB and more) */
		{
			long n = (hd[10] << 8) | hd[11];
			long body = 12 + n * 3 + MUL16 ((hd[4] << 8) | hd[5],
					(hd[6] << 8) | hd[7]);
			if (n <= 256 && body == size)
			{
				aimg_stream_at = (long) off;
				c = atari_canvas_from_aimg (hd, size, fileName);
				aimg_stream_at = -1;
				return c;
			}
		}
		else if (!hok && size >= 8192 && auio_pack_read (off, hd, sizeof hd) == sizeof hd
				&& !memcmp (hd, "AIMG", 4) && (hok = 1))
		{
			long n = (hd[10] << 8) | hd[11];
			long body = 12 + n * 3 + MUL16 ((hd[4] << 8) | hd[5],
					(hd[6] << 8) | hd[7]);
			if (n <= 256 && body == size)
			{
				aimg_stream_at = (long) off;
				c = atari_canvas_from_aimg (hd, size, fileName);
				aimg_stream_at = -1;
				return c;
			}
		}
		if (hok && (c = aimg_pln_stream (off, size, hd, fileName)) != NULL)
			return c;
		/* (stage 50: not read in place here - this buffer is held
		 * while the canvas is allocated, so it is part of the heap's
		 * layout: without it s03's largest free block was 590 -> 325
		 * KB from its third conversation on) */
		if (size >= 12 && size < 8192)
		{	/* (stage 29) small: read from where the lookup found it
			 * (auio_load would look it up again) */
			f = malloc (size);
			if (f && auio_pack_read (off, f, size) == size)
			{
				c = atari_canvas_from_aimg (f, size, fileName);
				free (f);
				return c;
			}
			free (f);
		}
	}
	f = auio_load (dir, fileName, &size);
	if (!f)
		return NULL;
	c = atari_canvas_from_aimg (f, size, fileName);
	free (f);
	return c;
}

/* (stage 29) an AIMG at a pack offset (a frame of a streamed .ani
 * bundle): large ones read into the canvas (as LoadFromFile), small ones
 * through a buffer; same_pal = the bundle says the palette is the
 * previous frame's */
extern int atari_aimg_same_pal;
TFB_Canvas
atari_canvas_from_pack (unsigned long off, long size, int same_pal,
		const char *fileName)
{
	extern long auio_pack_read (unsigned long, void *, long);
	static unsigned char hd[12 + 768];
	unsigned char *f;
	TFB_Canvas c = NULL;
	int hd_ok = 0;
	atari_aimg_same_pal = same_pal;
	if (size >= 4096 && auio_pack_read (off, hd, sizeof hd) == sizeof hd
			&& !memcmp (hd, "AIMG", 4))
		hd_ok = 1;
	if (size >= 8192 && hd_ok)
	{
		long n = (hd[10] << 8) | hd[11];
		long body = 12 + n * 3 + MUL16 ((hd[4] << 8) | hd[5],
				(hd[6] << 8) | hd[7]);
		if (n <= 256 && body == size)
		{
			aimg_stream_at = (long) off;
			c = atari_canvas_from_aimg (hd, size, fileName);
			aimg_stream_at = -1;
			atari_aimg_same_pal = 0;
			return c;
		}
	}
	if (hd_ok && !atari_nopackpln
			&& (c = aimg_pln_stream (off, size, hd, fileName)) != NULL)
	{
		atari_aimg_same_pal = 0;
		return c;
	}
	{	/* (stage 36) a small file into a buffer kept for it (a malloc
		 * and a free a file: ~12k cycles in a fragmented heap) */
		static unsigned char small[4096];
		extern const unsigned char *auio_pack_peek (unsigned long, long);
		const unsigned char *w;
		/* (stage 50) or read where it is in the pack's window (the copy
		 * into small was ~1/4 of a small frame's load); an even offset
		 * keeps the copies out of it word-aligned, as from small */
		if (!(off & 1) && !atari_nopeek
				&& (w = auio_pack_peek (off, size)) != NULL)
			c = atari_canvas_from_aimg (w, size, fileName);
		else
		{
			f = size <= (long) sizeof small ? small : malloc (size);
			if (f && auio_pack_read (off, f, size) == size)
				c = atari_canvas_from_aimg (f, size, fileName);
			if (f != small)
				free (f);
		}
	}
	atari_aimg_same_pal = 0;
	return c;
}

/* (stage 33) the next frame of an "AANP" bundle (mkpack.py: base/comm's
 * .ani, the palette left out where it is the previous frame's - bit 31 of
 * the length): the header and any palette into a small buffer, which
 * keeps the last palette for the frames without one, the indices read
 * straight into the canvas (no lookup, no file buffer, no 768-byte
 * palette copy and compare: ~25k cycles a frame of an alien's 50-170) */
TFB_Canvas
atari_canvas_from_aanp (long *at, long end, int prev_ok, const char *fileName)
{
	extern long auio_pack_read (unsigned long, void *, long);
	static unsigned char hd[12 + 768];
	static int hd_n = -1;	/* the colours in hd's palette, -1: none */
	unsigned char l16[16];
	long off = *at, len, n, w, h;
	int same;
	TFB_Canvas c;
	if (off < 0 || off + 16 > end
			|| auio_pack_read ((unsigned long) off, l16, 16) != 16
			|| memcmp (l16 + 4, "AIMG", 4))
		return NULL;
	len = ((long) (l16[0] & 0x7f) << 24) | ((long) l16[1] << 16)
			| ((long) l16[2] << 8) | l16[3];
	same = l16[0] >> 7;
	w = (l16[8] << 8) | l16[9];
	h = (l16[10] << 8) | l16[11];
	n = (l16[14] << 8) | l16[15];
	if (n > 256 || off + 4 + len > end
			|| len != 12 + (same ? 0 : n * 3) + MUL16 (w, h)
			|| (same && hd_n != n))
		return NULL;
	memcpy (hd, l16 + 4, 12);
	if (!same)
	{
		hd_n = -1;
		if (n && auio_pack_read ((unsigned long) off + 16, hd + 12, n * 3)
				!= n * 3)
			return NULL;
		hd_n = (int) n;
	}
	aimg_stream_at = off + 4 - (same ? n * 3 : 0);
	atari_aimg_same_pal = same && prev_ok;
	c = atari_canvas_from_aimg (hd, 12 + n * 3 + MUL16 (w, h), fileName);
	atari_aimg_same_pal = 0;
	aimg_stream_at = -1;
	*at = off + 4 + len + (len & 1);
	return c;
}

/* an AIMG in memory (a pack file, or a part of a font bundle) -> canvas */
int atari_aimg_same_pal;	/* (gfxload.c, .ani bundles) the palette is the
				 * previous image's: no compare */
int atari_nopln1;	/* NOPLN1.TST: ignore the pack's planar versions */
int atari_plnchk;	/* PLNCHK.TST: compare them with c2p */
int atari_memlog;	/* MEMMAP.TST: log each resource's heap use */
long atari_plnchk_n, atari_plnchk_bad;

TFB_Canvas
atari_canvas_from_aimg (const unsigned char *f, long size, const char *fileName)
{
	Canvas *c;
	int w, h, n, i;
	if (size < 12 || memcmp (f, "AIMG", 4))
	{
		log_add (log_Warning, "%s: not an AIMG", fileName);
		return NULL;
	}
	w = (f[4] << 8) | f[5];
	h = (f[6] << 8) | f[7];
	if (size < 12 + ((f[10] << 8) | f[11]) * 3L + MUL16 (w, h))
	{
		log_add (log_Warning, "%s: AIMG cut short", fileName);
		return NULL;
	}
	c = new_idx_z (w, h, 0);
	if (!c)
		return NULL;
	c->trans = (short) ((f[8] << 8) | f[9]);
	if (c->trans == -2)
	{	/* a picture with its own screen palette (pic_palette) */
		extern int atari_flag_present (const char *);
		c->trans = -1;
		c->spal = !atari_flag_present ("NOSPAL.TST");
	}
	n = (f[10] << 8) | f[11];
	{
		/* the frames of an animation share one palette: the same bytes as
		 * the last file's give the same interned table without expanding
		 * and hashing it again (~25k cycles a frame at a ship's load) */
		static unsigned char last_raw_b[770];	/* (stage 29: its parity is
						 * the file's: memcmp by longs) */
		static int last_par;
		int par = (int) (((long) f + 12) & 1);
		unsigned char *last_raw = last_raw_b + par;
		static int last_n = -1;
		/* (last_pal: file scope, atari_last_pal_drop) */
		static Color tmp[256];
		static int last_ok;	/* last_* hold the previous call's palette */
		int m = n ? (n < 256 ? n : 256) : 1, ok = 0;
		if (n > 0 && n <= 256 && n == last_n && last_pal
				&& ((atari_aimg_same_pal && last_ok)
				|| (par == last_par && !memcmp (f + 12, last_raw, n * 3))))
		{
			((Blob *) last_pal - 1)->refs++;
			c->pal = last_pal;
			c->ncolors = m;
			ok = 1;
		}
		else
		{
			memset (tmp, 0, sizeof tmp);
			for (i = 0; i < n && i < 256; i++)
			{
				tmp[i].r = f[12 + i * 3];
				tmp[i].g = f[13 + i * 3];
				tmp[i].b = f[14 + i * 3];
				tmp[i].a = 255;
			}
			set_pal (c, tmp, m);
			if (n > 0 && n <= 256 && c->pal && c->pal != (Color *) zero_pal)
			{	/* (the cache holds a reference of its own) */
				blob_release (last_pal);
				last_pal = c->pal;
				((Blob *) last_pal - 1)->refs++;
				last_n = n;
				memcpy (last_raw, f + 12, n * 3);
				last_par = par;
				ok = 1;
			}
		}
		last_ok = ok;
	}
	if (aimg_stream_at >= 0)
	{
		extern long auio_pack_read_in (unsigned long, void *, long);
		long len = MUL16 (w, h);
		if (auio_pack_read_in ((unsigned long) aimg_stream_at + 12 + n * 3,
				c->idx, len) != len)
			log_add (log_Warning, "%s: AIMG read failed", fileName);
		if (!aimg_stream_tg)
			return (TFB_Canvas) c;	/* (no planar blocks behind a
						 * plain one) */
	}
	else
		memcpy (c->idx, f + 12 + n * 3, MUL16 (w, h));
	{	/* a screen picture's planar version from the pack (mkpack.py
		 * planar16): no c2p of 320x240 (~0.45 s) when it is shown */
		long at = 12 + n * 3 + MUL16 (w, h);
		int wpl = (w + 15) >> 4;
		long pb = MUL16 (h, wpl) * 8L;
		/* (stage 47) streamed: the planar block's tag (and PLNP's
		 * palette) read by atari_canvas_from_pack, the planes and the
		 * mask read into their places below */
		const unsigned char *tg = aimg_stream_tg ? aimg_stream_tg : f + at;
		if (aimg_stream_tg)
			;	/* (PLN0 pictures are never streamed) */
		else if (c->spal && size >= at + 4 + pb && !memcmp (f + at, "PLN0", 4))
		{
			Canvas *p;
			new_planar_zero = 0;
			p = new_planar (w, h, 1);
			new_planar_zero = 1;
			if (p && p->pl && p->mask)
			{
				unsigned short last = (w & 15) ? (unsigned short)
						(0xffff << (16 - (w & 15))) : 0xffff;
				unsigned short *m = p->mask;
				int r, k;
				memcpy (p->pl, f + at + 4, pb);
				for (r = 0; r < h; r++)
				{
					for (k = 1; k < wpl; k++)
						*m++ = 0xffff;
					*m++ = last;
				}
				p->mask_full = 1;
				p->solid = -1;
				c->cache = p;
				c->cache_pal = atari_pal_version;
				c->cache_cmap = -1;
				c->cache_cmapidx = -1;
				c->preplanar = 1;
			}
			else if (p)
				free_canvas (p);
			{	/* stage 12: its bands (mkpack "BND0") */
				long ab = at + 4 + pb;
				if (size >= ab + 6 && !memcmp (f + ab, "BND0", 4))
				{
					int nb = (f[ab + 4] << 8) | f[ab + 5];
					long len = 2 + nb * 50L;
					if (nb > 1 && size >= ab + 4 + len
							&& (c->bands = malloc (len)) != NULL)
						memcpy (c->bands, f + ab + 4, len);
				}
			}
		}
		/* battle graphics' planar version for the default palette
		 * (mkpack.py planar_def): no c2p at a ship's load (~0.75 s) */
		if (!c->spal && !atari_nopln1 && ((pal_default
				&& size >= at + 4 + pb + pb / 4 && !memcmp (tg, "PLN1", 4))
				|| (size >= at + 52 + pb + pb / 4
				&& !memcmp (tg, "PLNP", 4) && pal_is (tg + 4))))
		{	/* (stage 36: "PLNP" = made for the palette stored with it,
			 * mkpack.py planar_pal: the outfit's and shipyard's pictures) */
			if (tg[3] == 'P')
				at += 48;
			new_planar_zero = 0;
			Canvas *p = new_planar (w, h, 1);
			new_planar_zero = 1;
			if (p && p->pl && p->mask)
			{
				unsigned short last = (w & 15) ? (unsigned short)
						(0xffff << (16 - (w & 15))) : 0xffff;
				const unsigned short *m;
				int r, k;
				if (aimg_stream_tg)
				{
					extern long auio_pack_read_in (unsigned long, void *,
							long);
					unsigned long o = (unsigned long) aimg_stream_at + at + 4;
					int bad;
					if ((char *) p->mask == (char *) p->pl + pb)
						bad = auio_pack_read_in (o, p->pl, pb + pb / 4)
								!= pb + pb / 4;
					else
						bad = auio_pack_read_in (o, p->pl, pb) != pb
								|| auio_pack_read_in (o + pb, p->mask, pb / 4)
								!= pb / 4;
					if (bad)
					{
						log_add (log_Warning, "%s: PLN read failed", fileName);
						free_canvas (p);
						return (TFB_Canvas) c;
					}
				}
				else
				{
					memcpy (p->pl, f + at + 4, pb);
					memcpy (p->mask, f + at + 4 + pb, pb / 4);
				}
				p->solid = -1;
				p->mask_full = 1;
				for (m = p->mask, r = 0; r < h && p->mask_full; r++)
				{
					for (k = 1; k < wpl; k++)
						if (*m++ != 0xffff)
							p->mask_full = 0;
					if (*m++ != last)
						p->mask_full = 0;
				}
				c->cache = p;
				c->cache_pal = atari_pal_version;
				c->cache_cmap = -1;
				c->cache_cmapidx = -1;
				{	/* the pens it was made with: drawn through a colormap
					 * (the ships are), planar_of keeps it when that gives
					 * the same pens for the indices used */
					static const Color *pp;	/* (both referenced here) */
					static const void *pt;
					static long pv;
					if (c->pal != pp || !pt || c->pal == (Color *) zero_pal
							|| pv != atari_pal_version)
					{
						pv = atari_pal_version;
						unsigned char pens[256];
						memset (pens, 0, 256);
						for (k = 0; k < c->ncolors; k++)
							pens[k] = pen (c->pal[k]);
						blob_release (pt);
						blob_release (pp);
						pt = blob_intern (pens, 256);
						pp = c->pal;
						if (pp != (Color *) zero_pal)
							((Blob *) pp - 1)->refs++;
						else
							pp = NULL;
					}
					if (pt)
						((Blob *) pt - 1)->refs++;
					c->cache_pens = pt;
				}
				if (atari_plnchk)
				{	/* PLNCHK.TST: the same as the run-time conversion? */
					Canvas *q;
					c->cache = NULL;
					q = planar_of (c, NULL);
					if (q && (memcmp (q->pl, p->pl, pb)
							|| memcmp (q->mask, p->mask, pb / 4)
							|| q->mask_full != p->mask_full))
					{
						atari_plnchk_bad++;
						log_add (log_Warning, "PLN1 differs: %s", fileName);
					}
					atari_plnchk_n++;
					if (q)
						free_canvas (q);
					c->cache = p;
					c->cache_pal = atari_pal_version;
					c->cache_cmap = -1;
					c->cache_cmapidx = -1;
				}
			}
			else if (p)
				free_canvas (p);
		}
	}
	return c;
}

/* ------------------------------------------------------------ screens */
static unsigned char *display_mem;

int GfxFlags;



TFB_Canvas TFB_GetScreenCanvas (SCREEN s) { return screens[s]; }

void TFB_PreInit (void) { }

int
TFB_InitGraphics (int driver, int flags, const char *renderer, int width,
		int height)
{
	int i;
	(void) driver; (void) renderer; (void) width; (void) height;
	GfxFlags = flags;
	ScreenWidth = 320;
	ScreenHeight = 240;
	/* display: 240 lines + zeroed lines below for the open border */
	display_mem = calloc (160L * 290 + 256, 1);
	{	/* (stage 45) the status panel's snapshots, next to it */
		extern void atari_snap_init (void);
		atari_snap_init ();
	}
	{
		unsigned char *d = (unsigned char *) (((long) display_mem + 255) & ~255L);
		Canvas *c = calloc (1, sizeof *c);
		c->kind = CV_PLANAR;
		c->w = 320;
		c->h = 240;
		c->wpl = 20;
		c->pl = (unsigned short *) d;
		c->trans = -1;
		screens[TFB_SCREEN_MAIN] = c;
		mainc = c;
		hw_set_screen (d);
		log_add (log_Info, "display at %p", d);
	{ extern void atari_startup (void);
	  log_add (log_Info, "ref atari_startup = %lx", (long) atari_startup); }
		/* the battle arena's two other buffers, while the heap is whole
		 * (made at the first battle they could fail: 10 fps battles) */
		buf[0] = c->pl;
		for (i = 1; i < NBUF; i++)
		{
			unsigned char *m = calloc (160L * 290 + 256, 1);
			if (m)
				buf[i] = (unsigned short *) (((long) m + 255) & ~255L);
		}
	}
	for (i = 1; i < TFB_GFX_NUMSCREENS; i++)
		screens[i] = new_planar (320, 240, 0);
	lut_nofree = atari_flag_present ("LUTFREE0.TST");
	atari_set_default_palette ();
	if (atari_test_flag ("LUTCHK.TST"))
	{	/* build_lut against the plain nearest () search, default + 20
		 * random palettes */
		Color keep[16];
		int k, n, bad = 0;
		unsigned short q = 777;
		memcpy (keep, atari_pal, sizeof keep);
		for (k = 0; k <= 20; k++)
		{
			if (k)
			{
				for (n = 0; n < 16; n++)
				{
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[n].r = q;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[n].g = q;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[n].b = (k & 1) ? q & 0xf0 : q;
				}
				build_lut ();
			}
			for (n = 0; n < 4096; n++)
				if (lut[n] != nearest ((n >> 8) * 17, ((n >> 4) & 15) * 17, (n & 15) * 17))
					bad++;
		}
		{	/* (stage 27) the default palette with up to 7 pens changed */
			int bad2 = 0;
			for (k = 0; k < 12; k++)
			{
				for (n = 0; n < 16; n++)
				{
					atari_pal[n].r = def_lut_pal[n * 3];
					atari_pal[n].g = def_lut_pal[n * 3 + 1];
					atari_pal[n].b = def_lut_pal[n * 3 + 2];
				}
				for (n = 0; n < 1 + k % 7; n++)
				{
					int pen;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; pen = q & 15;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[pen].r = q & 0xf0;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[pen].g = (k & 1) ? atari_pal[(pen + 1) & 15].g : q & 0xf0;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[pen].b = q & 0xf0;
				}
				if (!build_lut_near_default ())
					bad2 += 1000;
				for (n = 0; n < 4096; n++)
					if (lut[n] != nearest ((n >> 8) * 17, ((n >> 4) & 15) * 17, (n & 15) * 17))
						bad2++;
			}
			log_add (log_Info, "lut near-default self-test: %d bad", bad2);
		}
		{	/* (stage 28) build_lut_free: the free pens moved (STE
			 * colours), and refusals */
			int bad3 = 0;
			for (k = 0; k < 24; k++)
			{
				for (n = 0; n < 16; n++)
				{
					atari_pal[n].r = def_lut_pal[n * 3];
					atari_pal[n].g = def_lut_pal[n * 3 + 1];
					atari_pal[n].b = def_lut_pal[n * 3 + 2];
				}
				for (n = 0; n < 6; n++)
				{
					int pen = lut_free[n];
					if (k % 3 == 2 && (n & 1))
						continue;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[pen].r = (q & 15) * 17;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[pen].g = (k & 1) ? atari_pal[lut_free[(n + 1) % 6]].g : (q & 15) * 17;
					q ^= q << 7; q ^= q >> 9; q ^= q << 8; atari_pal[pen].b = (q & 15) * 17;
				}
				if (!build_lut_free ())
					bad3 += 1000;
				if (!(k & 2))
					atari_lut_complete ();	/* (stage 34) both ways */
				for (n = 0; n < 4096; n++)
					if (lutv (n) != nearest ((n >> 8) * 17, ((n >> 4) & 15) * 17, (n & 15) * 17))
						bad3++;
			}
			atari_pal[3].g ^= 0x11;	/* a fixed pen moved: refused */
			if (build_lut_free ())
				bad3 += 100000;
			atari_pal[3].g ^= 0x11;
			atari_pal[7].g ^= 0x01;	/* not an STE colour: refused */
			if (build_lut_free ())
				bad3 += 100000;
			log_add (log_Info, "lut free-pens self-test: %d bad", bad3);
		}
		memcpy (atari_pal, keep, sizeof keep);
		build_lut ();
		log_add (log_Info, "lut self-test: %d bad", bad);
	}
	long st_t0 = *(volatile long *) 0x4baL, st_t1, st_t2, st_t3, st_t4;
	extern int atari_dev_run (void);
	int dev = atari_dev_run ();	/* (stage 31: the CPU-only ones) */
	if (dev && c2p_selftest ())
		log_add (log_Warning, "c2p_row self-test FAILED");
	st_t1 = *(volatile long *) 0x4baL;
	if (dev)
	{	/* memcmp (ablit.s) against a byte loop: lengths, alignments,
		 * where the difference is, its sign */
		static unsigned char ma[80], mb[80];
		int k, bad = 0;
		unsigned short q = 4321;
		for (k = 0; k < (atari_selftest_full () ? 600 : 200); k++)
		{
			int oa, ob, n, j, d, ref = 0;
			q ^= q << 7; q ^= q >> 9; q ^= q << 8;
			oa = q & 1; ob = (k & 1) ? oa : (q >> 1) & 1;
			n = (q >> 2) % 70; d = (q >> 9) % 72;
			for (j = 0; j < 80; j++)
				ma[j] = mb[j] = j * 7 + k;
			if (d < n)
				mb[ob + d] += (q & 0x8000) ? 1 : 255;
			for (j = 0; j < n; j++)
				if (ma[oa + j] != mb[ob + j])
				{
					ref = ma[oa + j] - mb[ob + j];
					break;
				}
			j = memcmp (ma + oa, mb + ob, n);
			if ((j < 0) != (ref < 0) || (j > 0) != (ref > 0))
				bad++;
		}
		if (bad)
			log_add (log_Warning, "memcmp self-test FAILED (%d)", bad);
	}
	st_t2 = *(volatile long *) 0x4baL;
	if (dev)
	{	/* asm square_root against UQM's C one */
		extern COUNT square_root (DWORD), square_root_c (DWORD);
		unsigned long v = 1, bad = 0;
		int k, step = atari_selftest_full () ? 1 : 9;
		for (k = 0; k < 4000; k += step)
		{	/* random values of every size, and squares and their
			 * neighbours up to 65535 * 65535 */
			unsigned long q = (unsigned long) k * 16 + (k & 15);
			unsigned long w = (k & 1) ? v >> ((k >> 1) % 31)
					: q * q - (k & 2 ? 1 : 0) + (k & 4 ? 1 : 0);
			if (square_root (w) != square_root_c (w))
				bad++;
			v = v * 1103515245UL + 12345UL;
		}
		if (bad || square_root (0xffffffffUL) != square_root_c (0xffffffffUL))
			log_add (log_Warning, "square_root self-test FAILED (%lu)", bad);
	}
	if (dev)
	{
		int bad = ablit0_selftest (atari_selftest_full () ? 280 : 14);	/* (stage 24: 56 cases were 0.85 s of the start-up) */
		if (bad)
			log_add (log_Warning, "aligned blit self-test FAILED (%d)", bad);
		bad = aosh_selftest (atari_selftest_full () ? 960 : 120);
		log_add (bad ? log_Warning : log_Info, "opaque shifted blit self-test:"
				" %d bad", bad);
		bad = afill_selftest (atari_selftest_full () ? 800 : 200);
		log_add (bad ? log_Warning : log_Info, "fill self-test: %d bad", bad);
	}
	st_t3 = *(volatile long *) 0x4baL;
	{	/* STE BLiTTER: XBIOS Blitmode(-1) bit 1 = present. (Stage 31) its
		 * self-test runs later, while the sigil turns: atari_blitter_init,
		 * called by starcon.c; until then every blit is the CPU's */
		long bm = xbios_blitmode (-1);
		extern volatile char hw_blt_hw;
		hw_blt_hw = (bm & 2) != 0;	/* (hw.s halts it at the border) */
	}
	st_t4 = *(volatile long *) 0x4baL;
	if (dev)
		log_add (log_Info, "self-tests (5 ms ticks): c2p %ld, memcmp %ld,"
				" square_root %ld", st_t1 - st_t0, st_t2 - st_t1,
				st_t3 - st_t2);
	(void) st_t4;
	ast_blit_min = 32767;	/* (atari_blitter_init) */
	atari_noastamp = atari_test_flag ("NOASTAMP.TST");
	atari_nopre = atari_test_flag ("NOPRE.TST");
	atari_nopreevict = atari_test_flag ("NOPREEVICT.TST");
	atari_nopenmemo = atari_test_flag ("NOPENMEMO.TST");
	cv_noblk = atari_flag_present ("NOCVBLK.TST");
	atari_notext = atari_test_flag ("NOTEXT.TST");
	{ extern int atari_flag_present (const char *);
	  isect_mode = atari_flag_present ("NOISECT.TST") ? 1
			: atari_flag_present ("ISECTCHK.TST") ? 2 : 0; }
	{ extern int atari_flag_present (const char *); atari_rectslow = atari_flag_present ("RECTSLOW.TST"); }
	{ extern int atari_flag_present (const char *); extern short ablit_noosh; ablit_noosh = atari_flag_present ("NOOSH.TST"); }
	{ extern int atari_flag_present (const char *); extern short ablit_noal; ablit_noal = atari_flag_present ("NOALBLIT.TST"); }	/* (stage 76) */
	atari_nofillcvm = atari_flag_present ("NOFILCVM.TST");	/* (stage 76) */
	{ extern int atari_flag_present (const char *); extern short afill_no1; afill_no1 = atari_flag_present ("NOAFILL1.TST"); }
	dith_noasm = atari_flag_present ("NODITHASM.TST");
	atari_nostampinto = atari_flag_present ("NOSTAMPINTO.TST");
	dith_nomemo = atari_flag_present ("NODITHMEMO.TST");
	dith_allcols = atari_flag_present ("NODITHUSED.TST");
	{	/* (stage 44) ap_pair_n in C */
		extern int ap_pair_c;
		ap_pair_c = atari_flag_present ("PAIRC.TST");
	}
	atari_nopreconv = atari_test_flag ("NOPRECONV.TST");
	atari_nopln1 = atari_test_flag ("NOPLN1.TST");
	atari_nopeek = atari_test_flag ("NOPEEK.TST");
	atari_plnchk = atari_test_flag ("PLNCHK.TST");
	atari_memlog = atari_flag_present ("MEMMAP.TST");
	{ extern int atari_noanib; atari_noanib = atari_test_flag ("NOANIB.TST"); }
	{ extern int atari_flag_present (const char *); atari_c2plog = atari_flag_present ("C2PLOG.TST"); cb_convlog = atari_flag_present ("CBCONV.TST"); atari_notline = atari_flag_present ("NOTLINE.TST"); atari_noatr = atari_flag_present ("NOATR.TST"); atari_nocbpl = atari_flag_present ("NOCBPL.TST"); atari_cbplchk = atari_flag_present ("CBPLCHK.TST"); atari_nopark = atari_flag_present ("NOPARK.TST"); atari_park1 = atari_flag_present ("PARK1.TST"); c2p1_off = atari_flag_present ("NOC2P1.TST"); c2p1_chk = atari_flag_present ("C2P1CHK.TST"); }
	{	/* stage 12 test flags, read once (a GEMDOS call each) */
		extern int pb_noflag, cb_logflag, cb_bltflag;
		pb_noflag = atari_flag_present ("NOPBANDS.TST");
		cb_logflag = atari_flag_present ("CBLOG.TST");
		cb_bltflag = atari_flag_present ("CBBLT.TST");
		atari_nosparse = atari_flag_present ("NOSPARSE.TST");
		cb_noalign = atari_flag_present ("NOCBALN.TST");
		cb_c2pmask = atari_flag_present ("NOCBOP.TST");
		cb_nodirect = atari_flag_present ("NOCBDIRECT.TST");
		atari_notextoff = atari_flag_present ("NOTXTOFF.TST");
		atari_norowpen = atari_flag_present ("NOROWPEN.TST");
		atari_norowtxt = atari_flag_present ("NOROWTXT.TST");
		atari_cm_ste_off = atari_flag_present ("NOCMSTE.TST");
		atari_fliptst = atari_flag_present ("FLIPTST.TST");
		{
			extern volatile char hw_flip_nofix, hw_bh_off;
			hw_flip_nofix = atari_flag_present ("NOFLIPFX.TST");
			hw_bh_off = atari_flag_present ("NOBHALT.TST");
			{	/* (stage 38) hw.s: an early border Timer B counted again */
				extern volatile char hw_rearm_off;
				hw_rearm_off = atari_flag_present ("NOREARM.TST");
			}
			vis_blt = atari_flag_present ("VISBLT.TST");
		}
		{
			extern int lm_noslide;
			lm_noslide = atari_flag_present ("NOLMS.TST");
			atari_nocpoint = atari_flag_present ("NOCPOINT.TST");
			atari_noptrun = atari_flag_present ("NOPTRUN.TST");
		}
		{
			extern int ste_no_narrow;
			ste_no_narrow = atari_flag_present ("NOSUBNAR.TST");
		}
		{
			extern int atari_notrace;
			atari_notrace = atari_flag_present ("NOTRACE.TST");
			{
				extern int atari_notrmemo;
				atari_notrmemo = atari_flag_present ("NOTRMEMO.TST");
			}
			atari_notxtcon = atari_flag_present ("NOTXTCON.TST");
			atari_txtcon23 = atari_flag_present ("TXTCON23.TST");
			{
				extern int ste_norz;
				ste_norz = atari_flag_present ("NORZ.TST");
			}
			atari_noistream = atari_flag_present ("NOISTRM.TST");
			atari_nostrpln = atari_flag_present ("NOSTRPLN.TST");
			atari_nopackpln = atari_flag_present ("NOPACKPLN.TST");
			atari_nopnz = atari_flag_present ("NOPNZ.TST");
			atari_nopkasm = atari_flag_present ("NOPKASM.TST");
			atari_nopkrows = atari_flag_present ("NOPKROWS.TST");
			atari_notrasm = atari_flag_present ("NOTRASM.TST");
		}
		atari_noaddfast = atari_flag_present ("NOADDF.TST");
		atari_noaddgrp = atari_flag_present ("NOADDG.TST");
		atari_noadn = atari_flag_present ("NOADN.TST");
		atari_addgchk = atari_flag_present ("ADDGCHK.TST");
		{
			extern int atari_noscope;
			atari_noscope = atari_flag_present ("NOSCOPE.TST");
		}
	}
	if (atari_test_flag ("ASTCHK.TST"))
		log_add (log_Info, "astamp self-test: %d bad", astamp_selftest (240));
	hw_border (1);
	{	/* (stage 40) 60 Hz frames: UQM.CFG atari_hz60 (the setup menu's
		 * Display option) or 60HZ.TST; atari_view60 = the buffer lines
		 * left out above the 224 shown (0-16, default 8) */
		extern BOOLEAN res_IsBoolean (const char *), res_GetBoolean (const char *);
		extern BOOLEAN res_IsInteger (const char *);
		extern int res_GetInteger (const char *);
		extern volatile unsigned char hw_old_sync;
		extern int atari_safe_display;
		extern int atari_dev_run (void);
		if (res_IsInteger ("config.atari_view60"))
			atari_view60 = res_GetInteger ("config.atari_view60");
		/* (stage 57) no choice saved yet: the desktop's rate (a 60 Hz
		 * desktop is a 60 Hz monitor or TV - a US machine's often cannot
		 * take 50 Hz at all) */
		atari_hz60 = !(hw_old_sync & 2) && !atari_dev_run ();
		if (res_IsBoolean ("config.atari_hz60"))
			atari_hz60 = res_GetBoolean ("config.atari_hz60");
		if (res_IsBoolean ("config.atari_lines200"))
			atari_lines200 = res_GetBoolean ("config.atari_lines200");
		if (atari_flag_present ("60HZ.TST"))
			atari_hz60 = 1;
		if (atari_flag_present ("L200.TST"))
			atari_lines200 = 1;
		if (atari_safe_display)
		{	/* (stage 57) Alternate held at start: 200 lines at the
			 * desktop's rate, for this run (Setup saves a choice) */
			atari_lines200 = 1;
			atari_hz60 = !(hw_old_sync & 2);
		}
		if (res_IsInteger ("config.atari_border_shift"))
		{	/* (stage 57) the border switch's position for a real
			 * machine whose picture jitters: 2 cycles a step (in
			 * effect 4 on the ST's bus - use even values), -8 to 6 */
			extern volatile short hw_bsh, hw_bhold;
			int k = res_GetInteger ("config.atari_border_shift");
			k = k < -8 ? -8 : k > 6 ? 6 : k;
			hw_bsh = (short) k;
			hw_bhold = (short) (6 - k);
		}
		atari_set_display (atari_hz60 | atari_lines200 << 1);
		{ extern void atari_video_start (void); atari_video_start (); }
	}
	TFB_DrawCanvas_Initialize ();
	return 0;
}

/* (stage 40) 50 Hz: 240 lines. 60 Hz: the GLUE's 60 Hz frame (263 lines,
 * display from line 34, vertical blank from 258) has room for 224 lines
 * with the bottom border open (hw.s) - atari_view60 of the buffer's 240
 * lines are left out above them, 16 - atari_view60 below. */
extern void hw_set_hz (int), hw_set_vofs (long), hw_set_lines (int);

static int v60_cur = V60_FULL;	/* the screen's choice */
static int v60_log = 1;		/* (stage 40) log each change of view (60 Hz) */
static signed char v60_stack[8];
static int v60_sp;

static void
atari_set_view60 (int lines)
{
	extern volatile unsigned char hw_hz60;
	extern volatile long hw_vofs;
	if (atari_view60 >= 0)
		lines = atari_view60;	/* UQM.CFG: one for every screen */
	if (lines < 0)
		lines = 0;
	if (lines > 16)
		lines = 16;
	if (atari_layout200)
		lines = 0;	/* (stage 94) nothing is left out */
	else if (atari_lines200)
	{	/* (stage 57) 200 lines: 40 of the 240 left out, by screen as
		 * at 60 Hz - the SIS screens their title bar (the status panel's
		 * menu still ends at line 223), conversations and pictures 20
		 * off each end, orbit and the lander keep the bottom. (Stage 58:
		 * the SIS screens from line 27, not 24 - a real STE's tester
		 * found the edges imprecise: line 24 showed the lower half of
		 * the ship's name (lines 21-26) and the menu's box touched the
		 * bottom edge; from 27 the name is not shown at all, "FUEL"
		 * (31-35) whole, and 3 lines of the panel's grey under the box) */
		lines = lines == V60_SIS ? 27 : lines == V60_ORBIT ? 40
				: lines == V60_FULL || lines == V60_COMM ? 20
				: lines * 5 / 2;
	}
	else if (!hw_hz60)
		lines = 0;
	if ((long) lines * 160 == hw_vofs)
		return;
	while (hw_flip_addr)	/* (a flip in flight: let it land first) */
		;
	if (v60_log)
		log_add (log_Info, "display: view from line %d (stack %d)",
				lines, v60_sp);
	atari_vofs_lines = lines;
	hw_set_vofs ((long) lines * 160);
	if (hw_shown)
		hw_flip ((void *) hw_shown);	/* the same buffer, the new line 0 */
}

/* (stage 57) mode: bit 0 = 60 Hz, bit 1 = 200 lines (no overscan: the
 * bottom border is never opened, the rate never switched in a frame) */
/* (stage 94) 200 lines: the screens are laid out in 320 x 200 (units.h) and
 * drawn at the top of the buffers, whose 40 lines below are not used.
 * CROP200.TST: 200 of the 240-line screens' lines, as stages 57-93. */
void (*atari_layout_hook) (void);	/* setup.c: its contexts' rectangles */

void
atari_set_display (int mode)
{
	static int logged = -1;
	static signed char crop = -1;
	if (crop < 0)
		crop = atari_flag_present ("CROP200.TST");
	atari_hz60 = mode & 1;
	atari_lines200 = (mode >> 1) & 1;
	atari_layout200 = atari_lines200 && !crop;
	ScreenHeight = atari_layout200 ? 200 : 240;
	{ extern void atari_fsnap_drop (void); atari_fsnap_drop (); }
	if (atari_layout_hook)
		(*atari_layout_hook) ();
	hw_set_hz (atari_hz60);
	hw_set_lines (atari_lines200);
	{ extern void atari_gap_set (int); atari_gap_set (atari_hz60); }	/* 88 */
	atari_set_view60 (v60_cur);
	mode = atari_hz60 | atari_lines200 << 1;
	if (logged != mode)
		log_add (log_Info, "display: %d Hz, %d lines%s", atari_hz60 ? 60 : 50,
				atari_lines200 ? 200 : atari_hz60 ? 224 : 240,
				atari_layout200 ? " (the 320 x 200 layout, no overscan)" :
				atari_lines200 ? " (no overscan: 40 of the 240 not shown)"
				: atari_hz60 ? " (60 Hz: 16 of the 240 not shown)" : "");
	logged = mode;
}

void
atari_set_hz60 (int on)
{
	atari_set_display ((on != 0) | atari_lines200 << 1);
}

/* (stage 40) Which 224 of the 240 lines a 60 Hz frame shows, by screen
 * (agfx.h V60_*): the SIS screens keep their title bar and the status
 * panel's menu (it ends at line 223), conversations their subtitles and
 * the responses' area, orbit and the lander the scan readouts and lander
 * icons at the bottom; full-screen pictures, menus and melee lose 8 lines
 * at each end. A screen pushes its choice and pops it when it is left;
 * DrawSISFrame sets the SIS one when nothing is pushed. */
void
atari_view60_base (int lines)
{
	v60_sp = 0;
	v60_cur = lines;
	atari_set_view60 (lines);
}

void
atari_view60_push (int lines)
{
	if (v60_sp < (int) sizeof v60_stack)
		v60_stack[v60_sp] = (signed char) v60_cur;
	v60_sp++;
	v60_cur = lines;
	atari_set_view60 (lines);
}

void
atari_view60_pop (void)
{
	if (!v60_sp)
		return;
	if (--v60_sp < (int) sizeof v60_stack)
		v60_cur = v60_stack[v60_sp];
	atari_set_view60 (v60_cur);
}

void
atari_view60_sis (void)
{
	if (!v60_sp && v60_cur != V60_SIS)
	{
		v60_cur = V60_SIS;
		atari_set_view60 (V60_SIS);
	}
}

/* (stage 31) the BLiTTER's self-test and switch-on, called by starcon.c
 * right after atari_sigil_start: the ~0.8 s test runs while the sigil turns
 * (the kernel loads in less than the sigil's 4.6 s) instead of before it.
 * Until then atari_blitter = 0: the CPU draws (the same pixels). */
void
atari_blitter_init (void)
{
	static int done;
	long t0 = *(volatile long *) 0x4baL;
	if (done)
		return;
	done = 1;
	{
		extern volatile char hw_blt_hw;
		long bm = hw_blt_hw ? 2 : 0;
		if ((bm & 2) && !atari_test_flag ("NOBLIT.TST"))
		{
			int bad = blt_selftest (atari_selftest_full () ? 160 : 48);
			if (atari_test_flag ("BLTTIME.TST"))
			{	/* blitter vs CPU timing for sprite sizes (200 Hz ticks) */
				Canvas *a = new_planar (320, 64, 0), *sp = new_planar (64, 48, 1);
				static const short sz[][2] = { {8,9}, {16,16}, {24,9}, {32,32}, {48,40},
						{9,4}, {9,9}, {12,16}, {16,24}, {24,16}, {40,8}, {9,32} };
				int k, n;
				for (k = 0; k < 12; k++)
				{
					long t0, t1, t2;
					t0 = *(volatile long *) 0x4baL;
					for (n = 0; n < 500; n++)
						blt_masked (a, 3 + (n & 7), 4, sp, 0, 0, sz[k][0], sz[k][1]);
					t1 = *(volatile long *) 0x4baL;
					atari_blitter = 0;
					for (n = 0; n < 500; n++)
						blit (a, 3 + (n & 7), 4, sp, 0, 0, sz[k][0], sz[k][1], 0, 0, NULL, 0);
					atari_blitter = 1;
					t2 = *(volatile long *) 0x4baL;
					log_add (log_Info, "BLTTIME %dx%d: blitter %ld cpu %ld (x500, 5 ms ticks)",
							sz[k][0], sz[k][1], t1 - t0, t2 - t1);
				}
			}
			atari_blitter = bad == 0;
			blt_core_min = BLT_CORE_MIN;
			log_add (log_Info, "blitter: %s (self-test %d bad)",
					atari_blitter ? "on" : "OFF", bad);
		}
		else
			log_add (log_Info, "blitter: not used");
	}
	log_add (log_Info, "blitter self-test: %ld ticks (5 ms)",
			*(volatile long *) 0x4baL - t0);
	ast_blit_min = atari_blitter ? AST_BLIT_MIN : 32767;
}

void TFB_UninitGraphics (void) { hw_border (0); }
int TFB_ReInitGraphics (int driver, int flags, int width, int height)
{ (void) driver; (void) width; (void) height; GfxFlags = flags; return 0; }
bool TFB_SetGamma (float gamma) { (void) gamma; return false; }
int TFB_SupportsHardwareScaling (void) { return 0; }
void TFB_UploadTransitionScreen (void) { }
void SetSystemRect (const RECT *r) { (void) r; }
void ClearSystemRect (void) { }

void
TFB_SwapBuffers (int force_full_redraw)
{
	int fade = GetFadeAmount ();
	(void) force_full_redraw;
	if (fade != fade_last)
	{
		fade_last = fade;
		push_palette (fade);
	}
	TFB_BBox_Reset ();
}

/* ------------------------------------------------------------ cmap glue */
struct NativePalette { Color colors[256]; };
NativePalette *AllocNativePalette (void) { return calloc (1, sizeof (NativePalette)); }
void FreeNativePalette (NativePalette *p) { free (p); }
void SetNativePaletteColor (NativePalette *p, int i, Color c) { p->colors[i] = c; }
Color GetNativePaletteColor (NativePalette *p, int i) { return p->colors[i]; }
const Color *atari_native_colors (NativePalette *p) { return p->colors; }
Color *atari_native_colors_w (NativePalette *p) { return p->colors; }

/* (stage 19) cmap.c: do two palettes look the same on the STE (the top
 * four bits of every gun)? Then the new colormap keeps the old one's
 * ste_serial and nothing that depends on STE colours is made again. */
long atari_cm_ste_next;
int atari_cm_ste_off;	/* NOCMSTE.TST: every version is a new serial */
extern long acm_same (const Color *a, const Color *b);
int
atari_cm_ste_same (NativePalette *a, NativePalette *b)
{
	_Static_assert (sizeof (Color) == 4 && offsetof (Color, r) == 0
			&& offsetof (Color, g) == 1 && offsetof (Color, b) == 2,
			"Color layout (acm_same)");
	if (atari_cm_ste_off)
		return 0;
	return (int) acm_same (a->colors, b->colors);
}


/* ------------------------------------------------------------ indexed
 * frames for the planet views (plangen.c, aplanet.c): the topography map,
 * its scan tints and the rotating sphere are palette images here, their
 * pixels written directly (RGB frames would be 4 bytes a pixel and every
 * change a per-pixel colour search). */
static Canvas *
frame_canvas (FRAME f)
{
	if (!f || !f->image)
		return NULL;
	return (Canvas *) f->image->NormalImg;
}

/* (stage 83) the main menu's flash frames from UQM.PAK (_mflash/all,
 * tools/mkmflash.py): the selected item's 9 frames (the picture under it
 * with its text added at -3/16 .. +3/16) made offline with draw_additive's
 * arithmetic. flash.c calls this after the frame's canvas got the picture
 * under the item (the REPLACE stamp of the original): if the canvas holds
 * the pens the pack expects there, the frame is copied in and the additive
 * stamp is not needed. Else (another picture, a pack without it, the 60 Hz
 * view if it ever moved the picture) 0: made at run time as before.
 * NOMFLASH.TST: never; MFCHK.TST: made at run time and compared. */
extern void auio_pack_hot (int on);
static unsigned char *mf_data;
static long mf_size;
static char mf_tried;
long atari_mf_used, atari_mf_miss, atari_mf_chk, atari_mf_diff;
static unsigned short *mf_want;	/* MFCHK: the pack's frame, for the check */
static long mf_wn;
static Canvas *mf_wc;
extern long amf_put (unsigned short *t, const unsigned short *chk,
		const unsigned short *src, long h, long ng, long lastm);

void
atari_mflash_free (void)
{
	auio_pack_hot (0);
	free (mf_data);
	mf_data = NULL;
	mf_tried = 0;
	free (mf_want);
	mf_want = NULL;
	mf_wc = NULL;
}

int
atari_mflash_frame (FRAME dest, int x, int y, int w, int h, int numer,
		int denom)
{
	extern uio_DirHandle *contentDir;
	extern long auio_pack_locate (void *, const char *, unsigned long *);
	extern long auio_pack_read (unsigned long, void *, long);
	Canvas *t = frame_canvas (dest);
	const unsigned char *p, *end;
	int n, k;
	if (denom != 8 || numer < 0 || numer > 8 || !t || t->kind != CV_PLANAR
			|| atari_flag_present ("NOMFLASH.TST"))
		return 0;
	if (!mf_tried)
	{
		unsigned long off;
		mf_tried = 1;
		mf_size = auio_pack_locate (contentDir, "_mflash/all", &off);
		if (mf_size > 6 && (mf_data = malloc (mf_size)) != NULL
				&& (auio_pack_read (off, mf_data, mf_size) != mf_size
				|| memcmp (mf_data, "NBMF", 4)))
		{
			free (mf_data);
			mf_data = NULL;
		}
		auio_pack_hot (0);	/* (stage 92: the menu has all it needs) */
	}
	if (!mf_data)
		return 0;
	if (atari_layout200)
		y += 20;	/* (stage 94) the picture sits that much higher */
	p = mf_data + 6;
	end = mf_data + mf_size;
	n = rd16 (mf_data + 4);
	for (k = 0; k < n && p + 10 <= end; k++)
	{
		int ix = rd16 (p), iy = rd16 (p + 2), iw = rd16 (p + 4),
				ih = rd16 (p + 6), ng = rd16 (p + 8);
		long blk = MUL16 (ih, ng) << 3;	/* bytes */
		p += 10;
		if (p + blk * 10 > end)
			break;
		if (ix == x && iy == y && iw == w && ih == h)
		{
			const unsigned short *chk = (const unsigned short *) p;
			const unsigned short *src = (const unsigned short *)
					(p + blk * (1 + numer));
			unsigned short *q = t->pl;
			unsigned short lastm = (w & 15) ? (unsigned short)
					(0xffff << (16 - (w & 15))) : 0xffff;
			int j, g, c;
			if (t->w != w || t->h != h || t->wpl != ng)
				break;
			if (!atari_flag_present ("MFCHK.TST"))
			{	/* the canvas must hold the picture's pens under the
				 * item: then the frame over it (amisc.s) */
				if (!amf_put (t->pl, chk, src, h, ng, lastm))
				{
					atari_mf_miss++;
					return 0;
				}
				if (atari_flag_present ("MFPUTCHK.TST"))
				{	/* amf_put's copy against the pack's frame */
					long d = 0;
					for (j = 0; j < h; j++)
						for (g = 0; g < ng; g++)
						{
							unsigned short m = g == ng - 1 ? lastm : 0xffff;
							for (c = 0; c < 4; c++, q++, src++)
								d += ((*q ^ *src) & m) != 0;
						}
					atari_mf_chk++;
					if (d)
						atari_mf_diff++;
				}
				t->solid = -1;
				invalidate (t);
				atari_mf_used++;
				return 1;
			}
			/* MFCHK: the same check in C, the frame made at run time and
			 * compared with this one in atari_mflash_check */
			for (j = 0; j < h; j++)
				for (g = 0; g < ng; g++)
				{
					unsigned short m = g == ng - 1 ? lastm : 0xffff;
					for (c = 0; c < 4; c++, q++, chk++)
						if ((*q ^ *chk) & m)
						{
							atari_mf_miss++;
							return 0;
						}
				}
			free (mf_want);
			mf_wn = MUL16 (h, ng) << 2;
			mf_want = malloc (mf_wn * 2);
			if (mf_want)
				memcpy (mf_want, src, mf_wn * 2);
			mf_wc = t;
			return 0;
		}
		p += blk * 10;
	}
	atari_mf_miss++;
	return 0;
}

/* MFCHK.TST: the frame made at run time against the pack's */
void
atari_mflash_check (FRAME dest)
{
	Canvas *t = frame_canvas (dest);
	long i, d = 0;
	if (!mf_want || t != mf_wc)
		return;
	{
		int ng = t->wpl, g, j, c;
		unsigned short lastm = (t->w & 15) ? (unsigned short)
				(0xffff << (16 - (t->w & 15))) : 0xffff;
		const unsigned short *q = t->pl, *w = mf_want;
		for (j = 0; j < t->h; j++)
			for (g = 0; g < ng; g++)
			{
				unsigned short m = g == ng - 1 ? lastm : 0xffff;
				for (c = 0; c < 4; c++, q++, w++)
					d += ((*q ^ *w) & m) != 0;
			}
	}
	(void) i;
	atari_mf_chk++;
	if (d)
		atari_mf_diff++;
	free (mf_want);
	mf_want = NULL;
	mf_wc = NULL;
}

/* (stage 47) see pkr_c: f = NULL forgets it */
static struct { const struct Canvas *c; int v[5]; } pkr2;	/* (stage 86) the other of two */
void
atari_pkey_rows (FRAME f)
{
	pkr2.c = NULL;
	pkr_c = frame_canvas (f);
	pkr_known = 0;
	pkr_oy0 = 0;
	pkr_oy1 = pkr_c ? pkr_c->h : 0;
}

/* (stage 86) comm.c draws the next subtitle page into a second cache frame
 * ahead of its time: pkr_c's rows are kept for two canvases. f becomes the
 * one followed (known for it from before, or new: nothing known). */
void
atari_pkey_swap (FRAME f)
{
	const struct Canvas *c = frame_canvas (f);
	int v[5];
	if (c == pkr_c)
		return;
	v[0] = pkr_known, v[1] = pkr_ky0, v[2] = pkr_ky1, v[3] = pkr_oy0;
	v[4] = pkr_oy1;
	if (pkr2.c == c)
	{
		const struct Canvas *o = pkr_c;
		pkr_c = c;
		pkr_known = pkr2.v[0], pkr_ky0 = pkr2.v[1], pkr_ky1 = pkr2.v[2];
		pkr_oy0 = pkr2.v[3], pkr_oy1 = pkr2.v[4];
		pkr2.c = o;
	}
	else
	{
		const struct Canvas *o = pkr_c;
		atari_pkey_rows (f);
		pkr2.c = o;
	}
	memcpy (pkr2.v, v, sizeof v);
}

/* (stage 86) f's masked version made now, not at its first stamp */
void
atari_pkey_make (FRAME f)
{
	Canvas *c = (Canvas *) frame_canvas (f);
	if (c && c->pkey)
		pkey_canvas (c);
}

/* turn frame f into an IDX canvas of its size with palette pal[n]; trans =
 * transparent index (-1 none); penidx: pens = indices (pal unused).
 * Returns the pixels (w per row) or NULL. */
BYTE *
atari_frame_make_idx (FRAME f, const Color *pal, int n, int trans,
		int penidx)
{
	Canvas *c = frame_canvas (f);
	if (!c)
		return NULL;
	if (c->kind != CV_IDX)
	{
		if (c->own_mem && !(c->blk & BLK_PL))
			free (c->pl);
		c->pl = NULL;
		if (!(c->blk & BLK_MASK))
			free (c->mask);
		c->mask = NULL;
		c->blk = 0;	/* (an index array in the block stays unused) */
		free (c->rgb);
		c->rgb = NULL;
		c->own_mem = 0;
		c->rgbkey = 0;
		c->pkey = 0;
		c->kind = CV_IDX;
		c->idx = calloc (MUL16 (c->w, c->h), 1);
		c->pal = (Color *) zero_pal;
		c->ncolors = 256;
		if (!c->idx)
		{
			log_add (log_Fatal, "out of memory: idx %dx%d", c->w, c->h);
			return NULL;
		}
	}
	if (pal && n > 0)
		set_pal (c, pal, n);
	c->trans = trans;
	c->penidx = penidx;
	free (c->used);
	c->used = NULL;
	if (c->idx == atari_dith_hint_idx)
		atari_dith_hint_idx = NULL;	/* (stage 44) */
	invalidate (c);
	f->image->dirty = TRUE;
	return c->idx;
}

/* an IDX frame's pixels and palette (NULL when it is not IDX) */
BYTE *
atari_frame_idx (FRAME f, const Color **pal, int *n)
{
	Canvas *c = frame_canvas (f);
	if (!c || c->kind != CV_IDX)
		return NULL;
	if (pal)
		*pal = c->pal;
	if (n)
		*n = c->ncolors;
	return c->idx;
}

/* the pixels of an IDX (or planar) frame were written */
void
atari_frame_changed (FRAME f)
{
	Canvas *c = frame_canvas (f);
	if (!c)
		return;
	if (c->kind == CV_PLANAR)
	{
		c->solid = -1;
		KD (c);
		f->image->dirty = TRUE;
		return;
	}
	free (c->used);
	c->used = NULL;
	invalidate (c);
	f->image->dirty = TRUE;
}

/* new palette for an IDX frame */
void
atari_frame_set_pal (FRAME f, const Color *pal, int n)
{
	Canvas *c = frame_canvas (f);
	if (!c || c->kind != CV_IDX)
		return;
	set_pal (c, pal, n);
	invalidate (c);
	f->image->dirty = TRUE;
}

/* pen of a colour (default palette LUT), and a pen's colour */
int
atari_pen_of (int r, int g, int b)
{
	return lutv (((r & 0xf0) << 4) | (g & 0xf0) | (b >> 4));
}

/* (stage 29) the LUT itself (aplan.s ap_shade_row: atari_pen_of inline) */
const unsigned char *
atari_lut_ptr (void)
{
	return lut;
}

/* turn frame f into a planar canvas with a mask (written directly: the
 * planet sphere, aplan.s); returns the planes, *mask the mask */
unsigned short *
atari_frame_make_planar (FRAME f, unsigned short **mask)
{
	Canvas *c = frame_canvas (f);
	if (!c)
		return NULL;
	if (c->kind != CV_PLANAR)
	{
		if (!(c->blk & BLK_IDX))
			free (c->idx);
		c->idx = NULL;
		c->blk = 0;
		free (c->rgb);
		c->rgb = NULL;
		blob_release (c->pal);
		c->pal = NULL;
		c->ncolors = 0;
		free (c->used);
		c->used = NULL;
		free_canvas (c->cache);
		c->cache = NULL;
		c->rgbkey = 0;
		c->kind = CV_PLANAR;
		c->wpl = (c->w + 15) >> 4;
		c->pl = calloc (MUL16 (c->h, c->wpl) * 4, 2);
		c->mask = calloc (MUL16 (c->h, c->wpl), 2);
		c->own_mem = 1;
		c->trans = -1;
		c->solid = -1;
		c->mask_full = 0;
		if (!c->pl || !c->mask)
		{
			log_add (log_Fatal, "out of memory: planar %dx%d", c->w, c->h);
			return NULL;
		}
	}
	if (mask)
		*mask = c->mask;
	f->image->dirty = TRUE;
	return c->pl;
}

/* palette frame f is drawn with an ordered dither (planet maps) */
void
atari_frame_dither (FRAME f, int on)
{
	Canvas *c = frame_canvas (f);
	if (!c || c->dither == on)
		return;
	c->dither = on;
	invalidate (c);
}

/* ------------------------------------------------------------ surface
 * The lander's planet surface (the PC's TopoZoomFrame, 968x300 RGB: 1.16
 * MB): planar, opaque, in bands of 4 rows (one per row of the map, so a
 * fragmented heap holds it: ~2.5 KB each), with the first SURF_WRAP
 * columns repeated after the last so any window of the wrapping surface
 * is one blit per band. Rows come in as palette indices (plangen.c's
 * TopoScale4x + the map's colours) and are dithered as the map. */
#define SURF_WRAP 256
typedef struct
{
	int w, h, nb;
	Canvas *band;		/* nb canvases, 4 rows each */
	Canvas whole;		/* (stage 17) when one block holds them all: the
				 * bands are views into it, drawn in one blit */
	unsigned char dp1[256], dp2[256], dk[256];
	unsigned long ptab[256];
} Surf;

void *
atari_surf_new (int w, int h, const Color *pal, int n)
{
	static const unsigned long pen4[16] = {
		0, 0x01000000UL, 0x10000UL, 0x01010000UL,
		0x100UL, 0x01000100UL, 0x10100UL, 0x01010100UL,
		1UL, 0x01000001UL, 0x10001UL, 0x01010001UL,
		0x101UL, 0x01000101UL, 0x10101UL, 0x01010101UL };
	Surf *s = calloc (1, sizeof *s);
	int i, W = w + SURF_WRAP;
	if (!s)
		return NULL;
	s->w = w;
	s->h = h;
	s->nb = (h + 3) >> 2;
	s->band = calloc (s->nb, sizeof (Canvas));
	if (!s->band)
	{
		free (s);
		return NULL;
	}
	{	/* one block if the heap has it (~185 KB for 968 x 300; a 45-blit
		 * draw becomes one: ~240k cycles a lander frame), else bands */
		Canvas *c = &s->whole;
		c->kind = CV_PLANAR;
		c->w = W;
		c->h = h;
		c->wpl = (W + 15) >> 4;
		long need = (long) h * c->wpl * 8, big;
		extern long atari_heap_free (long *largest);
		atari_heap_free (&big);
		/* (only when it leaves 96 KB in other blocks: a failed malloc
		 * would squeeze - drop the kept surface, the sprite copies) */
		c->pl = big >= need + 4096 && atari_heap_free (&big) - need
				>= 96 * 1024L ? malloc (need) : NULL;
		c->own_mem = 0;
		c->trans = -1;
		c->solid = -1;
		c->mask_full = 1;
	}
	for (i = 0; i < s->nb; i++)
	{
		Canvas *c = &s->band[i];
		c->kind = CV_PLANAR;
		c->w = W;
		c->h = (i == s->nb - 1 && (h & 3)) ? (h & 3) : 4;
		c->wpl = (W + 15) >> 4;
		c->pl = s->whole.pl ? s->whole.pl + (long) i * 4 * c->wpl * 4
				: malloc (MUL16 (c->h, c->wpl) * 8);
		c->own_mem = 1;
		c->trans = -1;
		c->solid = -1;
		c->mask_full = 1;
		if (!c->pl)
		{
			log_add (log_Warning, "surface: out of memory (band %d)", i);
			while (--i >= 0)
				free (s->band[i].pl);	/* (never with whole) */
			free (s->band);
			free (s);
			return NULL;
		}
	}
	for (i = 0; i < 256; i++)
		s->ptab[i] = pen4[i & 15];
	{	/* (stage 36) the same pairs as ap_pair, with one pair table
		 * (~12k cycles a colour, was ~20k: ~0.13 s of the surface's
		 * set-up in the orbit menu's first frame) */
		extern void ap_pair_n (const Color *, int, int (*) (int, int, int),
				const Color *, unsigned char *, unsigned char *,
				unsigned char *);
		ap_pair_n (pal, n < 256 ? n : 256, atari_pen_of, atari_pal, s->dk,
				s->dp1, s->dp2);
	}
	return s;
}

/* rows y.. y+n-1 as palette indices, w each */
void
atari_surf_rows (void *surf, int y, const unsigned char *idx, int n)
{
	static const unsigned char bay[4][4] = { {0, 8, 2, 10},
			{12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5} };
	Surf *s = surf;
	unsigned char *tmp;
	int W, x;
	if (!s)
		return;
	W = s->w + SURF_WRAP;
	tmp = malloc ((W + 15) & ~15);
	if (!tmp)
		return;
	memset (tmp, 0, (W + 15) & ~15);
	for (; n > 0 && y < s->h; n--, y++, idx += s->w)
	{
		Canvas *c = &s->band[y >> 2];
		const unsigned char *by = bay[y & 3];
		for (x = 0; x < s->w; x++)
		{
			int v = idx[x];
			tmp[x] = by[x & 3] < s->dk[v] ? s->dp2[v] : s->dp1[v];
		}
		memcpy (tmp + s->w, tmp, SURF_WRAP);
		c2p_row_op (tmp, c->pl + MUL16 (y & 3, c->wpl) * 4, c->wpl, s->ptab);
	}
	free (tmp);
}

/* the surface with its top left at screen (x, y) (wrapping across: x
 * taken modulo w), clipped to clip (screen coordinates) */
void
atari_surf_draw (void *surf, int x, int y, const RECT *clip)
{
	Surf *s = surf;
	int x0 = 0, y0 = 0, x1 = 320, y1 = 240, k;
	if (!s)
		return;
	if (clip && clip->extent.width)
	{
		x0 = clip->corner.x;
		y0 = clip->corner.y;
		x1 = x0 + clip->extent.width;
		y1 = y0 + clip->extent.height;
	}
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > 320) x1 = 320;
	if (y1 > 240) y1 = 240;
	if (x1 <= x0 || y1 <= y0)
		return;
	{	/* source column of screen column x0, in 0..w-1 */
		int sx = (x0 - x) % s->w, w = x1 - x0;
		if (sx < 0)
			sx += s->w;
		if (w > SURF_WRAP)
			w = SURF_WRAP;	/* (the window is 242 wide) */
		if (s->whole.pl)
		{
			int by = y, sy = 0, h = s->h;
			if (by < y0)
			{
				sy = y0 - by;
				h -= sy;
				by = y0;
			}
			if (by + h > y1)
				h = y1 - by;
			if (h > 0)
				blit (mainc, x0, by, &s->whole, sx, sy, w, h, 0, 0, NULL, 0);
			return;
		}
		for (k = 0; k < s->nb; k++)
		{
			Canvas *c = &s->band[k];
			int by = y + (k << 2), sy = 0, h = c->h;
			if (by + h <= y0 || by >= y1)
				continue;
			if (by < y0)
			{
				sy = y0 - by;
				h -= sy;
				by = y0;
			}
			if (by + h > y1)
				h = y1 - by;
			blit (mainc, x0, by, c, sx, sy, w, h, 0, 0, NULL, 0);
		}
	}
}

/* rows y.. y+n-1 already as pens (0..15), w each */
void
atari_surf_pens (void *surf, int y, const unsigned char *pens, int n)
{
	Surf *s = surf;
	static unsigned char tmp[(1224 + 15) & ~15];
	int W;
	if (!s)
		return;
	W = s->w + SURF_WRAP;
	if (W > (int) sizeof tmp)
		return;
	for (; n > 0 && y < s->h; n--, y++, pens += s->w)
	{
		Canvas *c = &s->band[y >> 2];
		memcpy (tmp, pens, s->w);
		memcpy (tmp + s->w, pens, SURF_WRAP);
		c2p_row_op (tmp, c->pl + MUL16 (y & 3, c->wpl) * 4, c->wpl, s->ptab);
	}
}

/* palette entry i's dither: pens p1, p2 and the mix k (of 16) */
void
atari_surf_pair (void *surf, int i, int *p1, int *p2, int *k)
{
	Surf *s = surf;
	*p1 = s->dp1[i & 255];
	*p2 = s->dp2[i & 255];
	*k = s->dk[i & 255];
}

void
atari_surf_free (void *surf)
{
	Surf *s = surf;
	int i;
	if (!s)
		return;
	if (s->whole.pl)
		free (s->whole.pl);
	else
		for (i = 0; i < s->nb; i++)
			free (s->band[i].pl);
	free (s->band);
	free (s);
}


/* band k's planes (row 0) as bytes, its row stride in bytes (stage 13:
 * plangen.c writes the lander surface straight into them) */
unsigned char *
atari_surf_band (void *surf, int band, int *stride)
{
	Surf *s = surf;
	if (!s || band < 0 || band >= s->nb)
		return NULL;
	if (stride)
		*stride = s->band[band].wpl * 8;
	return (unsigned char *) s->band[band].pl;
}

/* rows y.. y+n-1 against pens (as atari_surf_pens would write them, wrap
 * included): the number of rows that differ */
int
atari_surf_cmp (void *surf, int y, const unsigned char *pens, int n)
{
	Surf *s = surf;
	static unsigned char tmp[(1224 + 15) & ~15];
	unsigned short *pl;
	int W, bad = 0;
	if (!s)
		return n;
	W = s->w + SURF_WRAP;
	pl = malloc (s->band[0].wpl * 8);
	if (!pl || W > (int) sizeof tmp)
	{
		free (pl);
		return n;
	}
	for (; n > 0 && y < s->h; n--, y++, pens += s->w)
	{
		Canvas *c = &s->band[y >> 2];
		memset (tmp, 0, sizeof tmp);
		memcpy (tmp, pens, s->w);
		memcpy (tmp + s->w, pens, SURF_WRAP);
		c2p_row_op (tmp, pl, c->wpl, s->ptab);
		if (memcmp (pl, c->pl + MUL16 (y & 3, c->wpl) * 4, c->wpl * 8))
			bad++;
	}
	free (pl);
	return bad;
}

/* autoplay (stage 14): the pixels TFB_DrawCanvas_Intersect counts as
 * collidable in a frame's image */
long
atari_canvas_solid (TFB_Canvas canvas)
{
	Canvas *c = canvas, *m = mask_source (c);
	long n = 0;
	int x, y;
	if (!c)
		return -1;
	if (m)
	{
		for (y = 0; y < m->h; y++)
			for (x = 0; x < m->w; x += 16)
			{
				unsigned short v = mask16 (m, x, y);
				if (m->w - x < 16)
					v &= (unsigned short) (0xffff << (16 - (m->w - x)));
				while (v)
				{
					n += v & 1;
					v >>= 1;
				}
			}
		return n;
	}
	for (y = 0; y < c->h; y++)
		for (x = 0; x < c->w; x++)
			n += opaque_any (c, x, y) != 0;
	return n;
}

/* ------------------------------------------------------------ comm scope
 * (stage 18) The oscilloscope while speech plays, ~30 updates a second:
 * the PC draws the scope's picture and ~60 lines into an offscreen frame
 * and stamps it (here ~200k cycles a stamp while the comm bands show).
 * Instead the blank scope as it is on the screen is kept (planar, its
 * 16-pixel groups), and an update puts it back and sets the trace's
 * pixels in the pen the screen shows at the picture's middle (the colour
 * oscill.c takes for the lines). If the screen there is not what the
 * last update left, it was drawn again: what is there now is the blank. */
int atari_noscope;	/* NOSCOPE.TST: the PC's way (offscreen + stamp) */
static struct
{
	short x, y, w, h, g0, ng, pen, ok;
	short lo, hi;		/* the rows (from y) the trace on screen covers */
	unsigned short *bg, *last;
} scp;

/* rows lo..hi-1 of the scope rectangle: screen <- buf or buf <- screen */
static void
scope_rows (unsigned short *buf, int lo, int hi, int toscr)
{
	int j, n = scp.ng * 4;
	unsigned short *q = mainc->pl + MUL16 (scp.y + lo, 80) + scp.g0 * 4;
	buf += MUL16 (lo, n);
	for (j = lo; j < hi; j++, q += 80, buf += n)
		if (toscr)
			memcpy (q, buf, n * 2);
		else
			memcpy (buf, q, n * 2);
}

static int
scope_pen_at (int x, int y)
{
	const unsigned short *q = mainc->pl + MUL16 (y, 80) + ((x >> 4) << 2);
	unsigned short b = 0x8000 >> (x & 15);
	return ((q[0] & b) ? 1 : 0) | ((q[1] & b) ? 2 : 0) | ((q[2] & b) ? 4 : 0)
			| ((q[3] & b) ? 8 : 0);
}

/* the blank scope (w x h at x,y on the screen) has just been drawn */
void
atari_scope_capture (int x, int y, int w, int h)
{
	long n;
	if (!mainc || mainc->kind != CV_PLANAR || mainc->wpl != 20 || x < 0
			|| y < 0 || w <= 2 || h <= 2 || h > 128
			|| x + w > mainc->w || y + h > mainc->h)
	{
		scp.ok = 0;
		return;
	}
	if (scp.x != x || scp.y != y || scp.w != w || scp.h != h || !scp.bg)
	{
		free (scp.bg);
		scp.x = x; scp.y = y; scp.w = w; scp.h = h;
		scp.g0 = x >> 4;
		scp.ng = ((x + w + 15) >> 4) - scp.g0;
		n = MUL16 (scp.ng * 4, h);
		scp.bg = malloc (n * 4);	/* bg, then last */
		scp.last = scp.bg ? scp.bg + n : NULL;
		if (!scp.bg)
		{
			scp.ok = 0;
			return;
		}
	}
	scope_rows (scp.bg, 0, h, 0);
	scp.lo = scp.hi = 0;
	scp.pen = scope_pen_at (x + w / 2, y + h / 2);
	scp.ok = 1;
}

/* one update: the trace data[0..n-1] (0..h-3), lines from column i + 1 to
 * i + 2 as oscill.c draws them (each a run down one column, then the
 * next). 0 = no blank kept for this place: the caller draws it and calls
 * atari_scope_capture. Only the rows the old and the new trace cover are
 * touched (a speech wave: ~half the scope; a pause: one row). */
int
atari_scope_fast (const unsigned char *data, int n, int x, int y, int w,
		int h)
{
	int i, lo, hi, nw;
	unsigned short *rowp[128];
	if (atari_noscope || !scp.ok || scp.x != x || scp.y != y || scp.w != w
			|| scp.h != h || mainc->kind != CV_PLANAR || mainc->wpl != 20)
		return 0;
	nw = scp.ng * 4;
	if (scp.hi > scp.lo)
	{	/* the screen drawn again under us (the old trace is not there)?
		 * then what is there is the blank */
		const unsigned short *a = scp.last + MUL16 (scp.lo, nw);
		const unsigned short *q = mainc->pl + MUL16 (y + scp.lo, 80)
				+ scp.g0 * 4;
		int j, same = 1;
		for (j = scp.lo; j < scp.hi && same; j++, q += 80, a += nw)
			if (memcmp (q, a, nw * 2))
				same = 0;
		if (!same)
		{
			scope_rows (scp.bg, 0, h, 0);
			scp.pen = scope_pen_at (x + w / 2, y + h / 2);
		}
		else
			scope_rows (scp.bg, scp.lo, scp.hi, 1);	/* old trace off */
	}
	lo = h;
	hi = 0;
	for (i = 0; i < n && i + 2 < w; i++)
	{
		int v = data[i] + 1;
		if (v < lo) lo = v;
		if (v + 1 > hi) hi = v + 1;
	}
	if (hi > h)
		hi = h;
	if (lo >= hi)
	{
		scp.lo = scp.hi = 0;
		return 1;
	}
	{
		unsigned short *q = mainc->pl + MUL16 (y, 80);
		for (i = lo; i < hi; i++)
			rowp[i] = q + MUL16 (i, 80);
	}
	{	/* column c (x + c + 1): one run - half the line from it, the
		 * rest of the line into it (both end at its row): amisc.s */
		extern void ascope (unsigned short **rowp, const unsigned char *ext,
				long ncols, long bit, long off, long pen);
		unsigned char ext[132];
		int ns = n - 1, col = x + 1;
		if (ns > w - 2)
			ns = w - 2;	/* lines 0..ns-1: columns 0..ns */
		if (ns > 0)
		{
			for (i = 0; i <= ns; i++)
				ext[i + 1] = data[i] + 1;
			ext[0] = ext[1];
			ext[ns + 2] = ext[ns + 1];
			ascope (rowp, ext, ns + 1, 0x8000 >> (col & 15),
					(long) ((col >> 4) << 3), scp.pen);
		}
	}
	scope_rows (scp.last, lo, hi, 0);
	scp.lo = lo;
	scp.hi = hi;
	mainc->solid = -1;
	if (mark_rows)
		mark (x, y + lo, w, hi - lo);
	return 1;
}

/* the comm screen goes: the next one keeps its own */
void
atari_scope_forget (void)
{
	scp.ok = 0;
}

/* ---- (stage 45) the status panel's full redraw as a snapshot
 * sis.c DeltaSISGauges (UNDEFINED x 3) - the flagship picture, modules,
 * ships, names, landers, bays: ~0.75M cycles of its ~1.1M, at every
 * DrawSISFrame (a system entry, a conversation's start and end, the
 * starbase screens) - is first run as a probe: its draws to the screen
 * are hashed, not carried out (the partial menu redraws' machinery: what
 * is drawn, where, in which colour, which picture - its birth number -
 * with which colormap version, which strings, the context's place), then
 * the hash with the palette version and the panel's clip rectangle is
 * compared with those of the last two such redraws: one the same, and the
 * screen gets its pixels back (inside the clip rectangle, the rows the
 * draws reach); else it is drawn and its pixels kept. The two gauges'
 * numbers and the status message (the date moves) are drawn over it as
 * always. A probe is ~0.28M cycles. Only on the plain screen (no comm
 * bands, picture palette, hardware bands, arena frame or partial-redraw
 * band). The two snapshots (11.5 KB) are allocated at start, next to the
 * display memory (one allocated mid-game halved the largest free block).
 * NOSISSNAP.TST: drawn every time; SISCHK.TST: drawn every time, and
 * every snapshot that would have been put back compared with it ("sis
 * snapshot: N put back, M taken, K checked, J differ" at exit). */
extern int atari_dcq_dirty;
extern void atari_sync_scissor (void);
extern int atari_flag_present (const char *);
#define SNAP_GROUPS 5	/* 64 columns over up to 5 groups */
#define SNAP_ROWS 144
#define SNAP_N 2	/* two kept: the comm screen's palette and the IP's */
/* (allocated at start, at the heap's end: one allocated mid-game halved
 * the largest free block) */
static unsigned short (*snap_mem)[SNAP_GROUPS * 4 * SNAP_ROWS];	/* at start */
static struct { long key, age; short x0, y0, x1, y1, ok; } snap[SNAP_N];
static unsigned short *snap_buf;
static long snap_pkey, snap_age;
static short snap_x0, snap_y0, snap_x1, snap_y1, snap_pend, snap_slot;
static short snap_rx0, snap_ry0, snap_rx1, snap_ry1;
static int snap_off = -1, snap_chk, snap_chkpend;
long atari_snap_hits, atari_snap_checked, atari_snap_bad, atari_snap_takes;

extern void atari_sync_scissor (void);
/* (stage 82) The setup pages' band cache. A key press redraws only the
 * row bands of the widgets that look different (widgets.c, stage 21):
 * the background, the title and every widget reaching into the band,
 * clipped to it - each a function of the page and the widgets' probe
 * signatures. The rows such a redraw makes are kept under that key, and
 * the same band with the same key later (the highlight moved back, a
 * choice put back) is copied in instead of drawn: no text, no stamp.
 * Up to MB_MAX bands / MB_BYTES, all dropped when full and when Setup
 * ends (atari_mb_flush); kept only with MB_KEEP of the heap's largest
 * block to spare. NOMBC.TST: off; MBCHK.TST: drawn anyway and
 * compared with the kept rows (UQM.LOG at the end of Setup). */
#define MB_MAX 64
#define MB_BYTES (48L * 1024)
#define MB_KEEP (128L * 1024)
struct mb_ent
{
	unsigned long key;
	void *menu;
	long pal;
	short y0, y1;
	unsigned short *rows;
};
static struct mb_ent mb_tab[MB_MAX];
static int mb_n;
static long mb_bytes;
static signed char mb_off = -1, mb_chk;
long atari_mb_hits, atari_mb_puts, atari_mb_bad, atari_mb_flushes, atari_mb_chk;

static int
mb_usable (int y0, int y1)
{
	if (mb_off < 0)
	{
		mb_off = atari_flag_present ("NOMBC.TST");
		mb_chk = atari_flag_present ("MBCHK.TST");
	}
	return !mb_off && mainc && mainc->kind == CV_PLANAR && !mainc->mask
			&& mainc->wpl == 20 && mainc->h == 240 && !atari_probe
			&& !arena_rec && !spal_on && !cb.draw && y0 >= 0 && y1 <= 240
			&& y0 < y1;
}

static struct mb_ent *
mb_find (void *menu, unsigned long key, int y0, int y1)
{
	int i;
	for (i = 0; i < mb_n; i++)
	{
		struct mb_ent *e = &mb_tab[i];
		if (e->key == key && e->menu == menu && e->y0 == y0 && e->y1 == y1
				&& e->pal == atari_pal_version)
			return e;
	}
	return NULL;
}

void
atari_mb_flush (void)
{
	int i;
	for (i = 0; i < mb_n; i++)
		free (mb_tab[i].rows);
	if (mb_n)
		atari_mb_flushes++;
	mb_n = 0;
	mb_bytes = 0;
}

/* 1: the band's rows put back (the caller draws nothing) */
int
atari_mb_get (void *menu, unsigned long key, int y0, int y1)
{
	extern int atari_dcq_dirty;
	struct mb_ent *e;
	if (!mb_usable (y0, y1) || !(e = mb_find (menu, key, y0, y1)))
		return 0;
	if (mb_chk)
		return 0;	/* (drawn; atari_mb_put compares) */
	atari_sync_scissor ();
	memcpy ((char *) mainc->pl + y0 * 160L, e->rows, (y1 - y0) * 160L);
	if (mark_rows)
		mark (0, y0, 320, y1 - y0);
	mainc->solid = -1;
	atari_dcq_dirty = 1;
	atari_mb_hits++;
	return 1;
}

/* after the band was drawn: keep its rows (MBCHK: compare) */
void
atari_mb_put (void *menu, unsigned long key, int y0, int y1)
{
	struct mb_ent *e;
	long n = (y1 - y0) * 160L;
	if (!mb_usable (y0, y1))
		return;
	if ((e = mb_find (menu, key, y0, y1)))
	{
		if (mb_chk)
		{
			atari_mb_chk++;
			if (memcmp (e->rows, (char *) mainc->pl + y0 * 160L, n))
				atari_mb_bad++;
		}
		return;
	}
	if (mb_n == MB_MAX || mb_bytes + n > MB_BYTES)
		atari_mb_flush ();
	{	/* never at the cost of anything kept (a failed malloc squeezes
		 * the lander surface and the pre-shifted sprites): only with
		 * MB_KEEP of the largest block left */
		extern long atari_heap_free (long *largest);
		long big;
		atari_heap_free (&big);
		if (big < n + MB_KEEP)
			return;
	}
	e = &mb_tab[mb_n];
	if (!(e->rows = malloc (n)))
		return;
	memcpy (e->rows, (char *) mainc->pl + y0 * 160L, n);
	e->key = key;
	e->menu = menu;
	e->pal = atari_pal_version;
	e->y0 = y0;
	e->y1 = y1;
	mb_n++;
	mb_bytes += n;
	atari_mb_puts++;
}

static int
snap_usable (void)
{
	Canvas *t = mainc;
	return t && t->kind == CV_PLANAR && !t->mask && !atari_probe
			&& !arena_rec && !arena_clear_pending && band_y0 <= 0
			&& band_y1 >= 240 && !spal_on && !hwb_owner_on () && !cb.draw;
}

/* 1: probing (the caller runs the redraw, then atari_snap_hit) */
int
atari_snap_begin (const RECT *clip)
{
	if (snap_off < 0)
	{
		snap_off = atari_flag_present ("NOSISSNAP.TST");
		snap_chk = atari_flag_present ("SISCHK.TST");
	}
	if (snap_off || !snap_mem || !clip || !snap_usable ()
			|| clip->extent.width <= 0 || clip->extent.height <= 0)
		return 0;
	snap_rx0 = clip->corner.x;
	snap_ry0 = clip->corner.y;
	snap_rx1 = clip->corner.x + clip->extent.width;
	snap_ry1 = clip->corner.y + clip->extent.height;
	if (snap_rx0 < 0) snap_rx0 = 0;
	if (snap_ry0 < 0) snap_ry0 = 0;
	if (snap_rx1 > mainc->w) snap_rx1 = mainc->w;
	if (snap_ry1 > mainc->h) snap_ry1 = mainc->h;
	if (snap_rx1 <= snap_rx0 || snap_ry1 <= snap_ry0
			|| (snap_rx1 - 1 >> 4) - (snap_rx0 >> 4) + 1 > SNAP_GROUPS)
		return 0;
	atari_probe_begin ();
	return 1;
}

static void
snap_copy (int restore, int chk)
{
	Canvas *t = mainc;
	int g0 = snap_x0 >> 4, g1 = (snap_x1 - 1) >> 4, ng = g1 - g0 + 1, y, k;
	unsigned short lm = 0xffff >> (snap_x0 & 15);
	unsigned short rm = (unsigned short) (0xffff << (15 - ((snap_x1 - 1) & 15)));
	unsigned short *b = snap_buf;
	long rs = t->wpl * 8L;
	unsigned short *d = t->pl + (MUL16 (snap_y0, t->wpl) + g0) * 4;
	if (ng == 1)
		lm &= rm;
	for (y = snap_y1 - snap_y0; --y >= 0;
			d = (unsigned short *) ((char *) d + rs), b += ng * 4)
	{
		if (chk)
		{
			for (k = 0; k < ng * 4; k++)
			{
				unsigned short m = k < 4 ? lm : k >= (ng - 1) * 4 ? rm
						: 0xffff;
				if ((d[k] ^ b[k]) & m)
					snap_chkpend = 2;
			}
		}
		else if (!restore)
			memcpy (b, d, ng * 8);	/* (whole groups) */
		else
		{	/* the edge groups through their masks */
			unsigned short *q = d;
			const unsigned short *r = b;
			for (k = 0; k < 4; k++, q++, r++)
				*q = (unsigned short) ((*q & ~lm) | (*r & lm));
			if (ng > 1)
			{
				if (ng > 2)
				{
					memcpy (q, r, (ng - 2) * 8);
					q += (ng - 2) * 4;
					r += (ng - 2) * 4;
				}
				for (k = 0; k < 4; k++, q++, r++)
					*q = (unsigned short) ((*q & ~rm) | (*r & rm));
			}
		}
	}
}

/* after the probe pass: 1 = the snapshot was put back (the caller is
 * done), 0 = draw it (then atari_snap_take) */
int
atari_snap_hit (void)
{
	short iv[3][2];
	char n;
	int i, y0 = 32767, y1 = -1;
	unsigned long h = atari_probe_end (&iv[0][0], &n);
	snap_pend = 0;
	snap_chkpend = 0;
	for (i = 0; i < n; i++)
	{
		if (iv[i][0] < y0) y0 = iv[i][0];
		if (iv[i][1] > y1) y1 = iv[i][1];
	}
	if (y0 < snap_ry0) y0 = snap_ry0;
	if (y1 > snap_ry1) y1 = snap_ry1;
	if (y1 <= y0 || !snap_usable ())
		return 0;
	h = (((h << 5) | (h >> 27)) ^ (unsigned long) atari_pal_version) + 1;
	h = (((h << 5) | (h >> 27)) ^ (((unsigned long) snap_rx0 << 16) | snap_rx1)) + 1;
	h = (((h << 5) | (h >> 27)) ^ (((unsigned long) y0 << 16) | y1)) + 1;
	if (y1 - y0 > SNAP_ROWS)
		return 0;
	for (i = 0; i < SNAP_N; i++)
		if (snap[i].ok && (long) h == snap[i].key && snap[i].x0 == snap_rx0
				&& snap[i].x1 == snap_rx1 && snap[i].y0 == y0
				&& snap[i].y1 == y1)
			break;
	{	/* (stage 50) SNAPLOG.TST: each probe's key and outcome */
		static int lg = -1;
		if (lg < 0)
			lg = atari_flag_present ("SNAPLOG.TST");
		if (lg)
			log_add (log_Info, "sis snap: key %08lx pal %ld rows %d-%d"
					" slots %08lx %08lx: %s", h, atari_pal_version, y0, y1,
					snap[0].key, snap[1].key, i < SNAP_N ? "hit" : "miss");
	}
	if (i < SNAP_N)
	{
		snap_buf = snap_mem[i];
		snap_x0 = snap[i].x0;
		snap_x1 = snap[i].x1;
		snap_y0 = snap[i].y0;
		snap_y1 = snap[i].y1;
		snap[i].age = ++snap_age;
		if (snap_chk)
			snap_chkpend = 1;	/* drawn, then compared */
		else
		{
			atari_sync_scissor ();
			snap_copy (1, 0);
			if (mark_rows)
				mark (snap_x0, snap_y0, snap_x1 - snap_x0, snap_y1 - snap_y0);
			mainc->solid = -1;
			atari_dcq_dirty = 1;
			atari_snap_hits++;
			return 1;
		}
	}
	else
	{	/* the older slot takes it */
		i = snap[0].age <= snap[1].age ? 0 : 1;
		snap_buf = snap_mem[i];
	}
	snap_slot = i;
	snap_pkey = (long) h;
	snap_x0 = snap_rx0;
	snap_x1 = snap_rx1;
	snap_y0 = y0;
	snap_y1 = y1;
	snap_pend = 1;
	return 0;
}

void
atari_snap_take (void)
{
	int i = snap_slot;
	if (!snap_pend || !snap_usable ())
	{
		if (snap_pend)
			snap[i].ok = 0;
		snap_pend = 0;
		return;
	}
	snap_pend = 0;
	if (snap_chkpend)
	{	/* SISCHK.TST: what was drawn against the snapshot */
		snap_copy (0, 1);
		atari_snap_checked++;
		if (snap_chkpend == 2)
		{
			atari_snap_bad++;
			log_add (log_Warning, "sis snapshot: DIFFERS from the drawing"
					" (%d,%d)-(%d,%d)", snap_x0, snap_y0, snap_x1, snap_y1);
		}
		snap_chkpend = 0;
	}
	snap_copy (0, 0);
	snap[i].key = snap_pkey;
	snap[i].x0 = snap_x0;
	snap[i].x1 = snap_x1;
	snap[i].y0 = snap_y0;
	snap[i].y1 = snap_y1;
	snap[i].ok = 1;
	snap[i].age = ++snap_age;
	atari_snap_takes++;
}

/* (stage 53) DrawSISFrame's frame (border.c sis_frame_part) draws the
 * same full screen at every big transition (a conversation, a system,
 * hyperspace, an orbit's exit, the starbase's screens): ~0.6M cycles of
 * fills and boxes over 7 distinct rows. Its rows are kept (FS_MAXU of 160
 * bytes, allocated at start) and put back (arows_put, ~0.17M) when what
 * the drawing depends on is as it was: the palette version (its colours'
 * pens), the canvas, ScreenContext's clip rectangle and draw mode. Only
 * on the plain screen (snap_usable). Stage 45's probe was too dear here
 * (~0.38M for the frame's ~45 primitives): FSCHK.TST draws every time and
 * compares with what would have been put back ("frame snapshot: ...
 * checked, N differ" at exit); NOFSNAP.TST: drawn every time. */
#define FS_MAXU 16
static unsigned short *fs_mem;
static unsigned short fs_sum[FS_MAXU];
static unsigned char fs_idx[240];
static long fs_key[6], fs_pkey[6];
static short fs_ok, fs_pend, fs_chkpend, fs_nu;
static int fs_off = -1, fs_chk;
long atari_fs_hits, atari_fs_takes, atari_fs_bad, atari_fs_checked;

int
atari_fsnap_try (const RECT *cr, int kind, int factor)
{
	extern void arows_put (unsigned short *, const unsigned short *,
			const unsigned char *, long);
	if (fs_off < 0)
	{
		fs_off = atari_flag_present ("NOFSNAP.TST");
		fs_chk = atari_flag_present ("FSCHK.TST");
	}
	fs_pend = fs_chkpend = 0;
	if (fs_off || !fs_mem || !snap_usable () || mainc->wpl != 20
			|| mainc->h != 240)
		return 0;
	fs_pkey[0] = atari_pal_version;
	fs_pkey[1] = (long) mainc;
	fs_pkey[2] = ((long) cr->corner.x << 16) | (cr->corner.y & 0xffff);
	fs_pkey[3] = ((long) cr->extent.width << 16) | (cr->extent.height & 0xffff);
	fs_pkey[4] = ((long) kind << 16) | (factor & 0xffff);
	fs_pkey[5] = 0;	/* (the canvas's scissor: synced from the context's
			 * clip - in the key - at each draw) */
	fs_pend = 1;
	{
		static signed char lg = -1;
		if (lg < 0)
			lg = atari_flag_present ("FSLOG.TST");
		if (lg)
			log_add (log_Info, "fsnap key %ld %lx %lx %lx %lx %ld",
					fs_pkey[0], fs_pkey[1], fs_pkey[2], fs_pkey[3], fs_pkey[4],
					fs_pkey[5]);
	}
	if (!fs_ok || memcmp (fs_key, fs_pkey, sizeof fs_key))
		return 0;	/* drawn, then taken */
	if (fs_chk)
	{	/* drawn, then compared (atari_fsnap_take) */
		fs_chkpend = 1;
		return 0;
	}
	fs_pend = 0;
	atari_sync_scissor ();
	arows_put (mainc->pl, fs_mem, fs_idx, 240);
	if (mark_rows)
		mark (0, 0, 320, 240);
	mainc->solid = -1;
	atari_dcq_dirty = 1;
	atari_fs_hits++;
	return 1;
}

static unsigned short
fs_rowsum (const unsigned short *r)
{
	unsigned short h = 0;
	int k;
	for (k = 0; k < 80; k++)
		h = (unsigned short) (((h << 3) | (h >> 13)) ^ r[k]);
	return h;
}

void
atari_fsnap_take (void)
{
	int y, k, nu = 0;
	if (!fs_pend || !snap_usable ())
	{
		fs_pend = fs_chkpend = 0;
		return;
	}
	fs_pend = 0;
	if (fs_chkpend)
	{	/* FSCHK.TST: the drawing against the copy */
		int bad = 0;
		fs_chkpend = 0;
		for (y = 0; y < 240; y++)
			if (memcmp (mainc->pl + MUL16 (y, 80),
					fs_mem + MUL16 (fs_idx[y], 80), 160))
				bad++;
		atari_fs_checked++;
		{	/* (stage 54) and arows_put's own result against the drawing */
			extern void arows_put (unsigned short *,
					const unsigned short *, const unsigned char *, long);
			unsigned short *t = malloc (240L * 160);
			if (t)
			{
				arows_put (t, fs_mem, fs_idx, 240);
				if (memcmp (t, mainc->pl, 240L * 160))
					bad++;
				free (t);
			}
		}
		if (bad)
		{
			atari_fs_bad++;
			log_add (log_Warning, "frame snapshot: DIFFERS in %d rows", bad);
		}
		return;
	}
	fs_ok = 0;
	for (y = 0; y < 240; y++)
	{
		const unsigned short *r = mainc->pl + MUL16 (y, 80);
		unsigned short h = fs_rowsum (r);
		for (k = 0; k < nu; k++)
			if (fs_sum[k] == h && !memcmp (fs_mem + MUL16 (k, 80), r, 160))
				break;
		if (k == nu)
		{
			if (nu == FS_MAXU)
				return;	/* (too many distinct rows: not kept) */
			memcpy (fs_mem + MUL16 (nu, 80), r, 160);
			fs_sum[nu++] = h;
		}
		fs_idx[y] = (unsigned char) k;
	}
	fs_nu = nu;
	memcpy (fs_key, fs_pkey, sizeof fs_key);
	fs_ok = 1;
	atari_fs_takes++;
}

void
atari_fsnap_drop (void)
{	/* (stage 94: another layout) */
	fs_ok = fs_pend = fs_chkpend = 0;
}

int
atari_fs_rows (void)
{
	return fs_nu;
}

void
atari_snap_init (void)
{
	if (!snap_mem)
		snap_mem = malloc (sizeof *snap_mem * SNAP_N);
	if (!fs_mem)	/* (stage 53) */
		fs_mem = malloc (FS_MAXU * 160L);
}

#ifdef STE_TALKCHK
/* (stage 94b, comm.c's test build) the box of a colour-keyed canvas's
 * drawn pixels (x0, y0, x1, y1: the canvas's; -1: none) and their checksum */
unsigned long
atari_tchk_ink (FRAME f, int box[4])
{
	Canvas *c = frame_canvas (f);
	unsigned long s = 0;
	int x, y, i;
	box[0] = box[1] = 9999;
	box[2] = box[3] = -1;
	if (!c || !c->pl)
		return 0;
	for (y = 0; y < c->h; y++)
		for (x = 0; x < c->wpl; x++)
		{
			const unsigned short *p = c->pl + ((long) y * c->wpl + x) * 4;
			unsigned short d = 0;
			for (i = 0; i < 4; i++)
				d |= p[i] ^ (((c->pkey - 1) >> i) & 1 ? 0xffff : 0);
			if (x * 16 + 16 > c->w)	/* (the last group's padding) */
				d &= 0xffff << (x * 16 + 16 - c->w);
			if (!d)
				continue;
			for (i = 0; i < 4; i++)
				s = ((s << 5) | (s >> 27)) + p[i];
			s = ((s << 5) | (s >> 27)) + y * 32 + x;
			for (i = 0; i < 16; i++)
				if (d & (0x8000 >> i))
				{
					if (x * 16 + i < box[0]) box[0] = x * 16 + i;
					if (x * 16 + i > box[2]) box[2] = x * 16 + i;
				}
			if (y < box[1]) box[1] = y;
			box[3] = y;
		}
	return s;
}

/* the screen's rows 0 .. rows - 1, x 0 - 255 */
unsigned long
atari_tchk_win (int rows)
{
	unsigned long s = 0;
	int x, y;
	for (y = 0; y < rows; y++)
	{
		const unsigned long *p = (const unsigned long *)
				(mainc->pl + (long) y * mainc->wpl * 4);
		for (x = 0; x < 32; x++)
			s = ((s << 1) | (s >> 31)) + *p++;
	}
	return s;
}
#endif
