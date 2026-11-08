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
#include "libs/graphics/gfx_common.h"
#include "libs/graphics/tfb_draw.h"
#include "libs/graphics/drawcmd.h"
#include "libs/graphics/cmap.h"
#include "libs/graphics/bbox.h"
#include "libs/log.h"
#include "libs/memlib.h"
#include "libs/uio.h"
#include "atari/atari.h"
#include "atari/agfx.h"

enum { CV_PLANAR = 1, CV_IDX, CV_RGB };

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
} Canvas;

static struct Canvas *screens[TFB_GFX_NUMSCREENS];
long atari_stat_rect, atari_stat_rect_px, atari_stat_img, atari_stat_rebuild;

/* ------------------------------------------------------------ palette */
Color atari_pal[16];
static unsigned char lut[4096];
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

static void
build_lut (void)
{
	int r, g, b;
	for (r = 0; r < 16; r++)
		for (g = 0; g < 16; g++)
			for (b = 0; b < 16; b++)
				lut[(r << 8) | (g << 4) | b] = nearest (r * 17, g * 17, b * 17);
}

static inline int
pen (Color c)
{
	return lut[((c.r & 0xf0) << 4) | (c.g & 0xf0) | (c.b >> 4)];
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

static void
push_palette (int fade)
{
	int i;
	for (i = 0; i < 16; i++)
	{
		int r = atari_pal[i].r, g = atari_pal[i].g, b = atari_pal[i].b;
		if (fade < 255)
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
}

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
	build_lut ();
	atari_pal_version++;
	push_palette (fade_last < 0 ? 255 : fade_last);
}

/* ------------------------------------------------------------ canvases */
static Canvas *
new_planar (int w, int h, int withmask)
{
	Canvas *c = calloc (1, sizeof *c);
	if (!c)
		return NULL;
	c->kind = CV_PLANAR;
	c->w = w;
	c->h = h;
	c->wpl = (w + 15) >> 4;
	c->pl = calloc ((long) h * c->wpl * 4, 2);
	if (withmask)
		c->mask = calloc ((long) h * c->wpl, 2);
	if (!c->pl || (withmask && !c->mask))
		log_add (log_Fatal, "out of memory: planar %dx%d", w, h);
	c->own_mem = 1;
	c->trans = -1;
	return c;
}

static Canvas *
new_rgb (int w, int h)
{
	Canvas *c = calloc (1, sizeof *c);
	c->kind = CV_RGB;
	c->w = w;
	c->h = h;
	c->rgb = calloc ((long) w * h, sizeof (Color));
	if (!c->rgb)
		log_add (log_Fatal, "out of memory: rgb %dx%d", w, h);
	c->trans = -1;
	return c;
}

static Canvas *
new_idx (int w, int h)
{
	Canvas *c = calloc (1, sizeof *c);
	c->kind = CV_IDX;
	c->w = w;
	c->h = h;
	c->idx = calloc ((long) w * h, 1);
	c->pal = calloc (256, sizeof (Color));
	c->ncolors = 256;
	c->trans = -1;
	return c;
}

static void
free_canvas (Canvas *c)
{
	if (!c)
		return;
	if (c->own_mem)
		free (c->pl);
	free (c->mask);
	free (c->idx);
	free (c->pal);
	free (c->rgb);
	free (c->cache_pens);
	free_canvas (c->cache);
	free (c);
}

/* planar pixel access */
static inline int
pget (Canvas *c, int x, int y)
{
	unsigned short *p = c->pl + ((long) y * c->wpl + (x >> 4)) * 4;
	unsigned short b = 0x8000 >> (x & 15);
	return ((p[0] & b) ? 1 : 0) | ((p[1] & b) ? 2 : 0) | ((p[2] & b) ? 4 : 0)
			| ((p[3] & b) ? 8 : 0);
}

static inline void
pset (Canvas *c, int x, int y, int col)
{
	unsigned short *p = c->pl + ((long) y * c->wpl + (x >> 4)) * 4;
	unsigned short b = 0x8000 >> (x & 15), nb = ~b;
	p[0] = (col & 1) ? (p[0] | b) : (p[0] & nb);
	p[1] = (col & 2) ? (p[1] | b) : (p[1] & nb);
	p[2] = (col & 4) ? (p[2] | b) : (p[2] & nb);
	p[3] = (col & 8) ? (p[3] | b) : (p[3] & nb);
	if (c->mask)
		c->mask[(long) y * c->wpl + (x >> 4)] |= b;
}

static inline int
mget (Canvas *c, int x, int y)
{
	if (!c->mask)
		return 1;
	return (c->mask[(long) y * c->wpl + (x >> 4)] >> (15 - (x & 15))) & 1;
}

/* effective clip of a target canvas */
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
}

/* pens of a colormap, cached per (index, version, palette) */
static struct { long ver, palver; unsigned char pens[256]; } cmp_cache[256];

static const unsigned char *
cmap_pens (TFB_ColorMap *cmap)
{
	int i, k = cmap->index & 255;
	if (cmp_cache[k].ver != cmap->version
			|| cmp_cache[k].palver != atari_pal_version)
	{
		Color cols[256];
		GetColorMapColors (cols, cmap);
		for (i = 0; i < 256; i++)
			cmp_cache[k].pens[i] = pen (cols[i]);
		cmp_cache[k].ver = cmap->version;
		cmp_cache[k].palver = atari_pal_version;
	}
	return cmp_cache[k].pens;
}

/* Build/refresh the planar cache of an IDX or RGB canvas. cmap may be
 * NULL. Returns the planar canvas to draw. */
static Canvas *
planar_of (Canvas *c, TFB_ColorMap *cmap)
{
	Canvas *p;
	long cmv = cmap ? cmap->version : -1;
	int x, y;

	if (c->kind == CV_PLANAR)
		return c;
	p = c->cache;
	if (p && c->cache_pal == atari_pal_version && c->cache_cmap == cmv
			&& (!cmap || c->cache_cmapidx == cmap->index))
		return p;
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
		if (pens)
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
			return p;
		}
	}
	atari_stat_rebuild++;
	memset (p->pl, 0, (long) p->h * p->wpl * 8);
	memset (p->mask, 0, (long) p->h * p->wpl * 2);
	if (c->kind == CV_IDX)
	{
		unsigned char pens[256];
		int i;
		if (cmap)
			memcpy (pens, cmap_pens (cmap), 256);
		else
			for (i = 0; i < c->ncolors; i++)
				pens[i] = pen (c->pal[i]);
		if (!c->cache_pens)
			c->cache_pens = malloc (256);
		if (c->cache_pens)
			memcpy (c->cache_pens, pens, 256);
		for (y = 0; y < c->h; y++)
		{
			const unsigned char *s = c->idx + (long) y * c->w;
			unsigned short *d = p->pl + (long) y * p->wpl * 4;
			unsigned short *m = p->mask + (long) y * p->wpl;
			for (x = 0; x < c->w; x++)
			{
				int v = s[x];
				unsigned short b;
				int col;
				if (v == c->trans)
					continue;
				b = 0x8000 >> (x & 15);
				col = pens[v];
				if (col & 1) d[(x >> 4) * 4] |= b;
				if (col & 2) d[(x >> 4) * 4 + 1] |= b;
				if (col & 4) d[(x >> 4) * 4 + 2] |= b;
				if (col & 8) d[(x >> 4) * 4 + 3] |= b;
				m[x >> 4] |= b;
			}
		}
	}
	else
	{
		for (y = 0; y < c->h; y++)
		{
			const Color *s = c->rgb + (long) y * c->w;
			for (x = 0; x < c->w; x++)
			{
				if (s[x].a < 128)
					continue;
				pset (p, x, y, pen (s[x]));
			}
		}
	}
	c->cache_pal = atari_pal_version;
	c->cache_cmap = cmv;
	c->cache_cmapidx = cmap ? cmap->index : -1;
	return p;
}

static void
invalidate (Canvas *c)
{
	if (c->cache)
		c->cache_pal = -1;
}

/* ------------------------------------------------------------ blitter
 * Generic planar blit: copy src rect (sx,sy,w,h) to dst at (dx,dy).
 * mode 0 = masked copy (src->mask or opaque), 1 = fill mask with colour
 * 'col', 2 = copy using an external mask. Clipped by the caller. */
extern void afill (unsigned short *d, long h, long ng, long dstride,
		long lmask, long rmask, long col);
extern void ablit_mask (unsigned short *d, const unsigned short *s,
		const unsigned short *m, long h, long ngroups, long sh, long dstride,
		long sstride, long mstride, long lmask, long rmask);

static void
blit (Canvas *dst, int dx, int dy, Canvas *src, int sx, int sy, int w, int h,
		int mode, int col, unsigned short *xmask, int xwpl)
{
	int y;
	if (mode == 1 && !dst->mask)
	{	/* fast path: assembler solid fill */
		int dg0 = dx >> 4, dg1 = (dx + w - 1) >> 4;
		afill (dst->pl + ((long) dy * dst->wpl + dg0) * 4, h, dg1 - dg0 + 1,
				dst->wpl * 8L, 0xffff >> (dx & 15),
				(0xffff << (15 - ((dx + w - 1) & 15))) & 0xffff, col);
		return;
	}
	if (mode == 0 && src && !dst->mask)
	{	/* fast path: assembler masked copy */
		int dg0 = dx >> 4, dg1 = (dx + w - 1) >> 4;
		long sbit0 = ((long) dg0 << 4) - dx + sx;
		int sg0 = (int) (sbit0 >> 4), sh = (int) (sbit0 & 15);
		ablit_mask (dst->pl + ((long) dy * dst->wpl + dg0) * 4,
				src->pl + ((long) sy * src->wpl + sg0) * 4,
				src->mask ? src->mask + (long) sy * src->wpl + sg0 : NULL,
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
		unsigned short *drow = dst->pl + ((long) (dy + y) * dst->wpl) * 4;
		unsigned short *dmrow = dst->mask ? dst->mask + (long) (dy + y) * dst->wpl : NULL;
		unsigned short *srow = src ? src->pl + ((long) (sy + y) * src->wpl) * 4 : NULL;
		unsigned short *mrow = NULL;
		int g;
		if (mode == 2)
			mrow = xmask + (long) (sy + y) * xwpl;
		else if (src && src->mask)
			mrow = src->mask + (long) (sy + y) * src->wpl;

		for (g = dg0; g <= dg1; g++)
		{
			/* source bit position of the first pixel of dst group g */
			long sbit = ((long) g << 4) - dx + sx;
			unsigned short m, s0, s1, s2, s3, edge;
			int sg = (int) (sbit >> 4);	/* may be -1 */
			int sh = (int) (sbit & 15);
			unsigned long t;

#define FETCH(row, stride, off, out) do { \
	unsigned long a_ = (sg >= 0 && sg < src_wpl) ? (row)[(long) sg * (stride) + (off)] : 0; \
	unsigned long b_ = (sg + 1 >= 0 && sg + 1 < src_wpl) ? (row)[(long) (sg + 1) * (stride) + (off)] : 0; \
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
		pset (t, x, y, pen (c));
	else if (t->kind == CV_RGB)
		t->rgb[(long) y * t->w + x] = c;
	else
	{	/* IDX target: nearest palette entry (rare) */
		int i, best = 0;
		long bd = 0x7fffffffL;
		for (i = 0; i < 256; i++)
		{
			long dr = c.r - t->pal[i].r, dg = c.g - t->pal[i].g,
					db = c.b - t->pal[i].b;
			long d = dr * dr + dg * dg + db * db;
			if (i != t->trans && d < bd) { bd = d; best = i; }
		}
		t->idx[(long) y * t->w + x] = best;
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
		return c->rgb[(long) y * c->w + x];
	if (c->kind == CV_IDX)
	{
		int v = c->idx[(long) y * c->w + x];
		z = c->pal[v];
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
		return c->rgb[(long) y * c->w + x].a >= 128;
	if (c->kind == CV_IDX)
		return c->idx[(long) y * c->w + x] != c->trans;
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

void
TFB_DrawCanvas_Image (TFB_Image *img, int x, int y, int scale,
		int scaleMode, TFB_ColorMap *cmap, DrawMode mode, TFB_Canvas target)
{
	Canvas *src;
	Color none = {0, 0, 0, 0};
	if (!img)
		return;
	atari_stat_img++;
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
	draw_canvas (src, cmap, x, y, target, 0, none);
out:
	if (cmap)
		TFB_ReturnColorMap (cmap);
	(void) scaleMode;
}

void
TFB_DrawCanvas_FilledImage (TFB_Image *img, int x, int y, int scale,
		int scaleMode, Color color, DrawMode mode, TFB_Canvas target)
{
	Canvas *src;
	if (!img || mode_skips (mode))
		return;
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

void
TFB_DrawCanvas_FontChar (TFB_Char *fc, TFB_Image *backing, int x, int y,
		DrawMode mode, TFB_Canvas target)
{
	Canvas *t = target, *bk;
	int w, h, sx = 0, sy = 0, i, j, wpl;
	static unsigned short *mbuf;
	static long mbuf_size;
	if (!fc || !backing || mode_skips (mode))
		return;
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
	/* build a 1-bit mask of the glyph */
	wpl = (w + 15) >> 4;
	if ((long) wpl * h > mbuf_size)
	{
		free (mbuf);
		mbuf_size = (long) wpl * h;
		mbuf = malloc (mbuf_size * 2);
	}
	memset (mbuf, 0, (long) wpl * h * 2);
	for (j = 0; j < h; j++)
	{
		const BYTE *s = fc->data + j * fc->pitch;
		for (i = 0; i < w; i++)
			if (s[i] >= 128)
				mbuf[j * wpl + (i >> 4)] |= 0x8000 >> (i & 15);
	}
	if (w > bk->w)
		w = bk->w;
	if (h > bk->h)
		h = bk->h;
	if (!clip_rect (t, &x, &y, &w, &h, &sx, &sy))
		return;
	blit (t, x, y, bk, sx, sy, w, h, 2, 0, mbuf, wpl);
}

void
TFB_DrawCanvas_Rect (RECT *rect, Color color, DrawMode mode, TFB_Canvas target)
{
	atari_stat_rect++;
	atari_stat_rect_px += (long) rect->extent.width * rect->extent.height;
	Canvas *t = target;
	int x = rect->corner.x, y = rect->corner.y;
	int w = rect->extent.width, h = rect->extent.height, sx = 0, sy = 0;
	if (mode_skips (mode))
		return;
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
	blit (t, x, y, NULL, 0, 0, w, h, 1, pen (color), NULL, 0);
}

void
atari_point (int x, int y, Color c, DrawMode mode)
{
	Canvas *t = screens[TFB_SCREEN_MAIN];
	if (mode_skips (mode))
		return;
	if (x < 0 || y < 0 || x >= t->w || y >= t->h)
		return;
	if (t->has_clip && (x < t->clip.corner.x || y < t->clip.corner.y
			|| x >= t->clip.corner.x + t->clip.extent.width
			|| y >= t->clip.corner.y + t->clip.extent.height))
		return;
	pset (t, x, y, pen (c));
}

void
TFB_DrawCanvas_Line (int x1, int y1, int x2, int y2, Color color,
		DrawMode mode, TFB_Canvas target)
{
	Canvas *t = target;
	int dx = abs (x2 - x1), dy = -abs (y2 - y1);
	int sxs = x1 < x2 ? 1 : -1, sys = y1 < y2 ? 1 : -1;
	int err = dx + dy, cx0, cy0, cx1, cy1, col = pen (color);
	if (mode_skips (mode))
		return;
	get_clip (t, &cx0, &cy0, &cx1, &cy1);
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
	Canvas *s = source, *t = target;
	int sx = srcRect->corner.x, sy = srcRect->corner.y;
	int w = srcRect->extent.width, h = srcRect->extent.height;
	int x = dstPt.x, y = dstPt.y;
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
	if (palette)
		memcpy (c->pal, palette, 256 * sizeof (Color));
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
			dst->rgb[(long) y * dst->w + x] = c;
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
			d->rgb[(long) y * d->w + x] = get_any (s, (int) sx, (int) sy);
		}
	invalidate (d);
}

BOOLEAN
TFB_DrawCanvas_GetFontCharData (TFB_Canvas canvas, BYTE *outData,
		unsigned dataPitch)
{
	Canvas *c = canvas;
	int x, y;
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
	p = HMalloc (256 * sizeof (Color));
	memcpy (p, c->pal, 256 * sizeof (Color));
	return p;
}

void
TFB_DrawCanvas_SetPalette (TFB_Canvas target, Color palette[256])
{
	Canvas *c = target;
	if (c->kind == CV_IDX)
	{
		memcpy (c->pal, palette, 256 * sizeof (Color));
		invalidate (c);
	}
}

int TFB_DrawCanvas_GetTransparentIndex (TFB_Canvas c) { return ((Canvas *) c)->trans; }

void
TFB_DrawCanvas_SetTransparentIndex (TFB_Canvas canvas, int i, BOOLEAN rle)
{
	Canvas *c = canvas;
	(void) rle;
	if (c->kind == CV_IDX)
	{
		c->trans = i;
		invalidate (c);
	}
}

BOOLEAN
TFB_DrawCanvas_GetTransparentColor (TFB_Canvas canvas, Color *color)
{
	Canvas *c = canvas;
	if (c->kind == CV_IDX && c->trans >= 0)
	{
		*color = c->pal[c->trans];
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
		for (i = 0; i < (long) c->w * c->h; i++)
			if (c->rgb[i].r == color.r && c->rgb[i].g == color.g
					&& c->rgb[i].b == color.b)
				c->rgb[i].a = 0;
		invalidate (c);
	}
	else if (c->kind == CV_IDX)
	{
		for (i = 0; i < 256; i++)
			if (c->pal[i].r == color.r && c->pal[i].g == color.g
					&& c->pal[i].b == color.b)
			{
				c->trans = i;
				break;
			}
		invalidate (c);
	}
}

void
TFB_DrawCanvas_CopyTransparencyInfo (TFB_Canvas src, TFB_Canvas dst)
{
	((Canvas *) dst)->trans = ((Canvas *) src)->trans;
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

BOOLEAN
TFB_DrawCanvas_Intersect (TFB_Canvas canvas1, POINT c1org,
		TFB_Canvas canvas2, POINT c2org, const RECT *r)
{
	Canvas *a = canvas1, *b = canvas2;
	int x, y;
	int ax = r->corner.x - c1org.x, ay = r->corner.y - c1org.y;
	int bx = r->corner.x - c2org.x, by = r->corner.y - c2org.y;
	/* use planar masks where available: fast enough for small overlaps */
	if (a->kind != CV_PLANAR && a->cache && a->cache_pal != -1)
		a = a->cache;
	if (b->kind != CV_PLANAR && b->cache && b->cache_pal != -1)
		b = b->cache;
	for (y = 0; y < r->extent.height; y++)
		for (x = 0; x < r->extent.width; x++)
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
	Canvas *c = canvas;
	int x, y;
	for (y = 0; y < h && y < c->h; y++)
		for (x = 0; x < w && x < c->w; x++)
		{
			if (c->kind == CV_RGB)
				c->rgb[(long) y * c->w + x] = pixels[y * w + x];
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
		memcpy (data + y * w, c->idx + (long) y * c->w, w < c->w ? w : c->w);
	return TRUE;
}

BOOLEAN
TFB_DrawCanvas_SetPixelIndexes (TFB_Canvas canvas, const BYTE *data, int w,
		int h)
{
	Canvas *c = canvas;
	int y;
	if (c->kind != CV_IDX)
		return FALSE;
	for (y = 0; y < h && y < c->h; y++)
		memcpy (c->idx + (long) y * c->w, data + y * w, w < c->w ? w : c->w);
	invalidate (c);
	return TRUE;
}

const char *TFB_DrawCanvas_GetError (void) { return "atari canvas error"; }

/* ------------------------------------------------------------ loading
 * Pack image format (".png" names are kept; content is converted):
 *   "AIMG" u16 w u16 h s16 trans u16 ncolors  ncolors*3 RGB  w*h indices
 */
TFB_Canvas
TFB_DrawCanvas_LoadFromFile (void *dir, const char *fileName)
{
	long size;
	unsigned char *f = auio_load (dir, fileName, &size);
	Canvas *c;
	int w, h, n, i;
	if (!f)
		return NULL;
	if (size < 12 || memcmp (f, "AIMG", 4))
	{
		log_add (log_Warning, "%s: not an AIMG", fileName);
		free (f);
		return NULL;
	}
	w = (f[4] << 8) | f[5];
	h = (f[6] << 8) | f[7];
	c = new_idx (w, h);
	c->trans = (short) ((f[8] << 8) | f[9]);
	n = (f[10] << 8) | f[11];
	c->ncolors = n ? n : 1;
	for (i = 0; i < n && i < 256; i++)
	{
		c->pal[i].r = f[12 + i * 3];
		c->pal[i].g = f[13 + i * 3];
		c->pal[i].b = f[14 + i * 3];
		c->pal[i].a = 255;
	}
	memcpy (c->idx, f + 12 + n * 3, (long) w * h);
	free (f);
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
		hw_set_screen (d);
		log_add (log_Info, "display at %p", d);
	}
	for (i = 1; i < TFB_GFX_NUMSCREENS; i++)
		screens[i] = new_planar (320, 240, 0);
	atari_set_default_palette ();
	hw_border (1);
	TFB_DrawCanvas_Initialize ();
	return 0;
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
