/* Atari STE port (UQM-M68K): changed 2026 by Nuke Bloodaxe; see the git history. */
//Copyright Paul Reiche, Fred Ford. 1992-2002

/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#include "gfxintrn.h"
#ifdef __ATARI__
#include "atari/agfx.h"
#include "atari/atari.h"
#include "libs/log.h"
#include <stddef.h>
#include <string.h>
/* apoints (ablit.s) walks PRIMITIVEs directly */
_Static_assert (sizeof (PRIMITIVE) == 24, "PRIMITIVE size");
_Static_assert (offsetof (PRIMITIVE, Type) == 4, "PRIMITIVE.Type");
_Static_assert (offsetof (PRIMITIVE, color) == 6, "PRIMITIVE.color");
_Static_assert (offsetof (PRIMITIVE, Object) == 10, "PRIMITIVE.Object");
_Static_assert (POINT_PRIM == 0 && sizeof (GRAPHICS_PRIM) == 1, "POINT_PRIM");

/* Off-screen stamps are not put in the battle display list at all
 * (process.c): the same test DrawBatch would make, one frame earlier.
 * CULLCHK.TST re-tests them in DrawBatch and warns if one was visible. */
static int cull_chk = -1;
static int atari_nofaststamp;		/* NOFSTAMP.TST: always TFB_Prim_Stamp */
static int atari_noabatch;		/* NOABATCH.TST: the C loop per stamp */
extern int ast_on;
extern long abatch (void *base, long index, long ox, long oy, long stop);
_Static_assert (STAMP_PRIM == 1 && offsetof (PRIMITIVE, Object.Stamp.origin) == 10
		&& offsetof (PRIMITIVE, Object.Stamp.frame) == 14
		&& offsetof (FRAME_DESC, HotSpot) == 4
		&& offsetof (FRAME_DESC, image) == 12
		&& offsetof (PRIMITIVE, Links) == 0, "abatch (astamp.s)");
static unsigned short culled[64];
static int nculled;
static int nlate; static unsigned short late[16];

/* ------------------------------------------------------------ stars
 * Battle stars (galaxy.c keeps each layer sorted by u = x & xmask and the
 * projection last applied to it). A star's primitive position is
 *   px = (short) ((((u + offx) & xmask) - dx) >> r)
 *   py = (short) ((wrap (y + offy) - dy) >> r)    (star_project2)
 * and DrawBatch draws it if it falls in the arena window; px grows with
 * the wrapped x, so the visible stars are one or two runs of the sorted
 * layer, found by binary search. Same pixels as walking the primitives:
 * stamps are drawn through TFB_Prim_Stamp in primitive order, points of a
 * layer share one pen (order does not matter). */
extern void astars_plot (const short *xy, long n, unsigned short *screen,
		unsigned long *rows, long pen);
static int star_chk = -1;		/* STARCHK.TST: compare with a full walk */

struct star_hit { unsigned short prim; short px, py; };
_Static_assert (sizeof (struct star_hit) == 6, "star_hit (astars_run)");
_Static_assert (sizeof (struct atari_star) == 8, "atari_star (astars_run)");

static int
star_slow (const struct atari_star_layer *L, long xlo, long xhi, long ylo,
		long yhi, struct star_hit *out)
{	/* reference: every star of the layer, in primitive order */
	int i, n = 0;
	for (i = 0; i < L->n; i++)
	{
		unsigned short vx = (unsigned short) (L->raw[i * 2] + L->offx) & L->xmask;
		unsigned short vy = (unsigned short) (L->raw[i * 2 + 1] + L->offy);
		short px, py;
		if (vy >= (unsigned short) L->h)
			vy -= L->h;
		px = (short) (((long) (short) vx - L->dx) >> L->r);
		py = (short) (((long) (short) vy - L->dy) >> L->r);
		if (px >= xlo && px < xhi && py >= ylo && py < yhi)
		{
			out[n].prim = L->prim0 + i;
			out[n].px = px;
			out[n].py = py;
			n++;
		}
	}
	return n;
}

struct star_job {
	long dx, dy;
	short offx, xmask, offy, h, r, ya, yw, yinv, b, plot, ox, oy;
	unsigned short *screen;
	unsigned long *rows;
	short pen;
};
_Static_assert (offsetof (struct star_job, screen) == 32
		&& offsetof (struct star_job, pen) == 40, "star_job (astars_layer)");
extern long astars_layer (const struct atari_star *s,
		const struct star_job *j, struct star_hit *out);

/* the plot case in fewer steps (ablit.s astars_fplot), when the visible
 * rows are one interval: screen x = (u + kx) >> r, y = (d + cy) >> r */
struct star_fjob {
	short b, ya, yw, r, kx, cy, pen, pad;
	const unsigned long *xt, *yt;
};
_Static_assert (offsetof (struct star_fjob, xt) == 16
		&& offsetof (struct star_fjob, yt) == 20, "star_fjob (astars_fplot)");
extern long astars_fplot (const struct atari_star *s,
		const struct star_fjob *j);
extern void **pt_list, **pt_lend;
static int star_nofplot = -1;		/* NOFPLOT.TST: astars_layer only */
static unsigned long star_xt[ATARI_SCREEN_W];	/* x -> group << 16 | bit */
static struct { const void *pl; unsigned long t[ATARI_SCREEN_H]; } star_yt[4];

static const unsigned long *
star_ytab (unsigned short *pl)
{	/* y -> row address, one table per display buffer */
	static int next;
	int i, y;
	for (i = 0; i < 4; i++)
		if (star_yt[i].pl == pl)
			return star_yt[i].t;
	i = next++ & 3;
	star_yt[i].pl = pl;
	for (y = 0; y < ATARI_SCREEN_H; y++)
		star_yt[i].t[y] = (unsigned long) pl + y * 160L;
	if (!star_xt[1])
		for (y = 0; y < ATARI_SCREEN_W; y++)
			star_xt[y] = ((unsigned long) ((y >> 4) << 3) << 16)
					| (0x8000U >> (y & 15));
	return star_yt[i].t;
}

/* the visible stars of a layer: plot != 0 plots them (points of one pen),
 * else lists them in out. Returns the count, or -1 when the layer needs
 * the full walk (projection near 16-bit limits, odd raw values) */
static int
star_fast (const struct atari_star_layer *L, long xlo, long xhi, long ylo,
		long yhi, struct star_hit *out, int plot, POINT origin, int pen)
{
	long W = (long) L->xmask + 1, h = L->h, vlo, vhi, ulo, uhi, run[4];
	long vylo = 0;
	int r = L->r, k, nrun, n = 0, shifted = 0;
	struct star_job J;
	if (!L->yok || W > 32768 || (unsigned short) L->offx >= W
			|| (unsigned short) L->offy >= h
			|| ((0 - L->dx) >> r) < -16000 || ((W - 1 - L->dx) >> r) > 16000
			|| ((0 - L->dy) >> r) < -16000 || ((h - 1 - L->dy) >> r) > 16000
			|| xlo < -16000 || xhi > 16000 || ylo < -16000 || yhi > 16000)
		return -1;
	{	/* rows: wrap (y + offy) in [dy + (ylo << r), dy + (yhi << r)) */
		long vyhi = L->dy + (yhi << r), ya, yb;
		vylo = L->dy + (ylo << r);
		if (vylo < 0) vylo = 0;
		if (vyhi > h) vyhi = h;
		if (vylo >= vyhi)
			return 0;
		ya = vylo - L->offy;
		if (ya < 0)
			ya += h;
		yb = ya + (vyhi - vylo);
		if (yb <= h)
		{
			J.ya = ya;
			J.yw = yb - ya;
			J.yinv = 0;
		}
		else
		{	/* [ya, h) and [0, yb - h): not in [yb - h, ya) */
			J.ya = yb - h;
			J.yw = ya - (yb - h);
			J.yinv = 1;
		}
	}
	/* columns: ((u + offx) & xmask) in [dx + (xlo << r), dx + (xhi << r)) */
	vlo = L->dx + (xlo << r);
	vhi = L->dx + (xhi << r);
	if (vlo < 0) vlo = 0;
	if (vhi > W) vhi = W;
	if (vlo >= vhi)
		return 0;
	ulo = vlo - L->offx;
	uhi = vhi - L->offx;
	if (ulo < 0)
	{
		ulo += W;
		uhi += W;
		shifted = 1;	/* run [ulo, W): v = u + offx - W */
	}
	run[0] = ulo;
	if (uhi <= W)
	{
		run[1] = uhi;
		nrun = 1;
	}
	else
	{
		run[1] = W;
		run[2] = 0;
		run[3] = uhi - W;
		nrun = 2;
	}
	J.dx = L->dx;
	J.dy = L->dy;
	J.offx = L->offx;
	J.xmask = L->xmask;
	J.offy = L->offy;
	J.h = L->h;
	J.r = r;
	J.plot = plot;
	J.ox = origin.x;
	J.oy = origin.y;
	J.screen = atari_pt.pl;
	J.rows = atari_pt.rows;
	J.pen = pen;
	if (star_nofplot < 0)
		star_nofplot = atari_test_flag ("NOFPLOT.TST");
	if (plot && !J.yinv && r <= 6 && !star_nofplot
			&& pt_lend - pt_list >= L->n)
	{	/* every pixel of the window stays below 16 bits << r */
		struct star_fjob F;
		F.ya = J.ya;
		F.yw = J.yw;
		F.r = r;
		F.cy = (short) (vylo - L->dy + ((long) origin.y << r));
		F.pen = pen;
		F.xt = star_xt;
		F.yt = star_ytab (atari_pt.pl);
		for (k = 0; k < nrun; k++)
		{
			long a = run[k * 2], cx = (k == 0 && shifted) ? L->offx - W
					: L->offx;
			int i = L->bucket[a >> L->bshift];
			while (L->s[i].u < a)
				i++;
			F.b = run[k * 2 + 1];
			F.kx = (short) (cx - L->dx + ((long) origin.x << r));
			n += astars_fplot (L->s + i, &F);
		}
		return n;
	}
	for (k = 0; k < nrun; k++)
	{
		long a = run[k * 2];
		int i = L->bucket[a >> L->bshift];
		while (L->s[i].u < a)	/* (the sentinel stops it) */
			i++;
		J.b = run[k * 2 + 1];
		n += astars_layer (L->s + i, &J, out + n);
	}
	return n;
}

/* every frame of a drawable to its screen form now (battle graphics at
 * load time, see init.c) */
extern void atari_preconvert_image (TFB_Image *img);

void
atari_preconvert_frames (FRAME f)
{
	COUNT i, n;
	if (!f || !f->parent)
		return;
	n = f->parent->MaxIndex + 1;
	for (i = 0; i < n; i++)
		if (f->parent->Frame[i].Type != SCREEN_DRAWABLE
				&& f->parent->Frame[i].image)
		{
			extern void asnd_poll (void);
			atari_preconvert_image (f->parent->Frame[i].image);
			asnd_poll ();	/* (music read-ahead during loads) */
		}
}

/* TFB_Prim_Stamp for DrawBatch's arena fast path (screen, unscaled,
 * already culled against the window) */
extern int atari_stamp_fast (TFB_Image *img, int x, int y, const RECT *clip);
extern void *atari_stamp_canvas (TFB_Image *img);
extern long astamp (const void *p, long x, long y);

static inline void
prim_stamp (STAMP *stmp, DrawMode mode, POINT origin)
{
	FRAME f = stmp->frame;
	TFB_Image *img = f ? f->image : NULL;
	if (img && !atari_nofaststamp)
	{
		img->NormalHs = f->HotSpot;
		if (atari_stamp_fast (img, stmp->origin.x + origin.x,
				stmp->origin.y + origin.y,
				_pCurContext ? &_pCurContext->ClipRect : NULL))
			return;
	}
	TFB_Prim_Stamp (stmp, mode, origin);
}

/* (stage 78) the hyperspace stars' stamping loop (astamp.s) */
extern long astars_mix (const struct star_hit *hit, const unsigned char *at,
		long j, PRIMITIVE *base, long ox, long oy);
static signed char amix_off = -1;	/* NOAMIX.TST */

static void	/* descending: the display list runs from the last star */
hits_sort (struct star_hit *h, int n)
{
	int i, j;
	for (i = 1; i < n; i++)
	{
		struct star_hit t = h[i];
		for (j = i; j > 0 && h[j - 1].prim < t.prim; j--)
			h[j] = h[j - 1];
		h[j] = t;
	}
}

/* draws the star primitives; returns the index after the last star, or
 * END_OF_LIST - 1 if the primitives must be walked the usual way */
static COUNT
atari_stars_draw (PRIMITIVE *base, POINT origin, DrawMode mode)
{
	int k;
	struct star_hit hit[90], ref[90];
	short xy[180];
	if (star_chk < 0)
		star_chk = atari_test_flag ("STARCHK.TST");
	if (star_chk)
	{	/* the list must run last, last - 1, ..., 0 */
		COUNT i = atari_stars.last, j;
		for (j = atari_stars.last; j > 0; j--)
		{
			i = GetSuccLink (GetPrimLinks (&base[i]));
			if (i != j - 1)
			{
				log_add (log_Warning, "stars: list broken at %d", j);
				break;
			}
		}
	}
	/* InitGalaxy put each star at the head: the list runs from the last
	 * (small) star down to the first (big) one */
	for (k = 3; --k >= 0; )
	{
		const struct atari_star_layer *L = &atari_stars.l[k];
		PRIMITIVE *p0 = &base[L->prim0];
		GRAPHICS_PRIM type = GetPrimType (p0);
		long xlo, xhi, ylo, yhi;
		int n, i, pen = 0;
		FRAME f = NULL;
		if (type == POINT_PRIM)
		{
			xlo = atari_pt.x0 - origin.x;
			xhi = atari_pt.x1 - origin.x;
			ylo = atari_pt.y0 - origin.y;
			yhi = atari_pt.y1 - origin.y;
		}
		else if (type == STAMP_PRIM)
		{
			f = p0->Object.Stamp.frame;
			if (atari_stars.mixed)
			{	/* (stage 42) hyperspace: a frame of its own each; any
				 * star whose frame could reach into the window */
				long m = atari_stars.margin[k];
				xlo = atari_pt.x0 - origin.x - m;
				xhi = atari_pt.x1 - origin.x + m;
				ylo = atari_pt.y0 - origin.y - m;
				yhi = atari_pt.y1 - origin.y + m;
			}
			else
			{
			if (!f)
				continue;	/* (TFB_Prim_Stamp would draw nothing) */
			xlo = atari_pt.x0 - origin.x + f->HotSpot.x - f->Bounds.width + 1;
			xhi = atari_pt.x1 - origin.x + f->HotSpot.x;
			ylo = atari_pt.y0 - origin.y + f->HotSpot.y - f->Bounds.height + 1;
			yhi = atari_pt.y1 - origin.y + f->HotSpot.y;
			}
		}
		else
		{
			atari_stars_flush ();
			return END_OF_LIST - 1;
		}
		if (type == POINT_PRIM)
		{
			Color c = GetPrimColor (p0);
			pen = atari_pt.lut[((c.r & 0xf0) << 4) | (c.g & 0xf0) | (c.b >> 4)];
		}
		n = star_fast (L, xlo, xhi, ylo, yhi, hit,
				type == POINT_PRIM && !star_chk, origin, pen);
		if (n < 0)
			n = star_slow (L, xlo, xhi, ylo, yhi, hit);
		else if (type == POINT_PRIM && !star_chk)
			continue;	/* plotted */
		if (star_chk)
		{
			int m = star_slow (L, xlo, xhi, ylo, yhi, ref);
			hits_sort (hit, n);
			hits_sort (ref, m);
			if (m != n || memcmp (hit, ref, n * sizeof *hit))
			{
				static int nw;
				if (nw++ < 20)
				{
					log_add (log_Warning, "stars: layer %d fast %d slow %d"
							" (offx %d offy %d dx %ld dy %ld r %d h %d mask %d"
							" win %ld..%ld x %ld..%ld)", k, n, m, L->offx,
							L->offy, L->dx, L->dy, L->r, L->h, L->xmask,
							xlo, xhi, ylo, yhi);
					for (i = 0; i < n && i < 3; i++)
						log_add (log_Warning, "  fast %d: %d,%d", hit[i].prim,
								hit[i].px, hit[i].py);
					for (i = 0; i < m && i < 3; i++)
						log_add (log_Warning, "  slow %d: %d,%d", ref[i].prim,
								ref[i].px, ref[i].py);
				}
			}
			else
			{
				static int c;
				if (!(c++ & 127))
					log_add (log_Info, "stars ok: layer %d, %d", k, n);
			}
		}
		if (!n)
			continue;
		if (type == POINT_PRIM)
		{
			for (i = 0; i < n; i++)
			{
				xy[i * 2] = hit[i].px + origin.x;
				xy[i * 2 + 1] = hit[i].py + origin.y;
			}
			astars_plot (xy, n, atari_pt.pl, atari_pt.rows, pen);
		}
		else if (atari_stars.mixed)
		{	/* each with its own frame, in the list's order (a slot a
			 * star of the layer instead of sorting the hits) */
			unsigned char at[90];
			int j;
			memset (at, 0xff, L->n);
			for (i = 0; i < n; i++)
				at[hit[i].prim - L->prim0] = i;
			if (amix_off < 0)
				amix_off = atari_test_flag ("NOAMIX.TST");
			for (j = L->n; --j >= 0; )
			{
				if (!amix_off && !atari_nofaststamp)
				{	/* (stage 78) astamp.s: all it can, from j down */
					j = astars_mix (hit, at, j, base, origin.x, origin.y);
					if (j < 0)
						break;
				}
				const struct star_hit *h;
				PRIMITIVE *q;
				FRAME fq;
				void *cv;
				if (at[j] == 0xff)
					continue;
				h = &hit[at[j]];
				q = &base[h->prim];
				fq = q->Object.Stamp.frame;
				if (!fq)
					continue;
				cv = atari_nofaststamp || !fq->image ? NULL
						: atari_stamp_canvas (fq->image);
				if (cv && astamp (cv, h->px + origin.x - fq->HotSpot.x,
						h->py + origin.y - fq->HotSpot.y))
				{
					fq->image->NormalHs = fq->HotSpot;	/* (as abatch) */
					continue;
				}
				q->Object.Stamp.origin.x = h->px;
				q->Object.Stamp.origin.y = h->py;
				prim_stamp (&q->Object.Stamp, mode, origin);
			}
		}
		else
		{
			void *cv = atari_nofaststamp ? NULL : atari_stamp_canvas (f->image);
			int ox = origin.x - f->HotSpot.x, oy = origin.y - f->HotSpot.y;
			if (!star_chk)
				hits_sort (hit, n);
			for (i = 0; i < n; i++)
			{
				PRIMITIVE *q = &base[hit[i].prim];
				if (cv && q->Object.Stamp.frame == f
						&& astamp (cv, hit[i].px + ox, hit[i].py + oy))
					continue;
				q->Object.Stamp.origin.x = hit[i].px;
				q->Object.Stamp.origin.y = hit[i].py;
				prim_stamp (&q->Object.Stamp, mode, origin);
			}
		}
	}
	return GetSuccLink (GetPrimLinks (&base[0]));
}

void
atari_cull_note (unsigned short index)
{	/* process.c left this stamp out (CULLCHK.TST re-tests it) */
	if (cull_chk && nculled < 64)
		culled[nculled++] = index;
}

int
atari_stamp_offscreen (const void *prim, unsigned short index)
{
	const PRIMITIVE *p = prim;
	FRAME f = p->Object.Stamp.frame;
	int l, t;
	if (!f)
		return 0;
	l = p->Object.Stamp.origin.x - f->HotSpot.x;
	t = p->Object.Stamp.origin.y - f->HotSpot.y;
	if (l >= atari_cull.x1 || t >= atari_cull.y1
			|| l + f->Bounds.width <= atari_cull.x0
			|| t + f->Bounds.height <= atari_cull.y0)
	{
		if (cull_chk && nculled < 64)
			culled[nculled++] = index;
		return 1;
	}
	return 0;
}
#endif
#include "gfx_common.h"
#include "tfb_draw.h"
#include "tfb_prim.h"

HOT_SPOT
MAKE_HOT_SPOT (COORD x, COORD y)
{
	HOT_SPOT hs;
	hs.x = x;
	hs.y = y;
	return hs;
}

// XXX: INTERNAL_PRIMITIVE and INTERNAL_PRIM_DESC are not used
typedef union
{
	POINT Point;
	STAMP Stamp;
	BRESENHAM_LINE Line;
	TEXT Text;
	RECT Rect;
} INTERNAL_PRIM_DESC;

typedef struct
{
	PRIM_LINKS Links;
	GRAPHICS_PRIM Type;
	Color Color;
	INTERNAL_PRIM_DESC Object;
} INTERNAL_PRIMITIVE;


// pValidRect or origin may be NULL
BOOLEAN
GetContextValidRect (RECT *pValidRect, POINT *origin)
{
	RECT tempRect;
	POINT tempPt;

	if (!pValidRect)
		pValidRect = &tempRect;
	if (!origin)
		origin = &tempPt;

	// Start with a rect the size of foreground frame
	pValidRect->corner.x = 0;
	pValidRect->corner.y = 0;
	pValidRect->extent = GetFrameBounds (_CurFramePtr);
	*origin = _CurFramePtr->HotSpot;

	if (_pCurContext->ClipRect.extent.width)
	{
		// If the cliprect is completely outside of the valid frame
		// bounds we have nothing to draw
		if (!BoxIntersect (&_pCurContext->ClipRect,
				pValidRect, pValidRect))
			return (FALSE);

		// Foreground frame hotspot defines a drawing position offset
		// WRT the context cliprect
		origin->x += _pCurContext->ClipRect.corner.x;
		origin->y += _pCurContext->ClipRect.corner.y;
	}

	return (TRUE);
}

static void
ClearBackGround (RECT *pClipRect)
{
	RECT clearRect;
	Color color = _get_context_bg_color ();
	clearRect.corner.x = 0;
	clearRect.corner.y = 0;
	clearRect.extent = pClipRect->extent;
	TFB_Prim_FillRect (&clearRect, color, DRAW_REPLACE_MODE,
			pClipRect->corner);
}

void
DrawBatch (PRIMITIVE *lpBasePrim, PRIM_LINKS PrimLinks, 
		BATCH_FLAGS BatchFlags)
{
	RECT ValidRect;
	POINT origin;

	if (GraphicsSystemActive () && GetContextValidRect (&ValidRect, &origin))
	{
		COUNT CurIndex;
		PRIMITIVE *lpPrim;
		DrawMode mode = _get_context_draw_mode ();

		BatchGraphics ();
#ifdef __ATARI__
		static int nofast = -1;
		int fastpt;
		if (nofast < 0)
			nofast = atari_test_flag ("NOFAST.TST");
		fastpt = !nofast && atari_points_prepare (
				_pCurContext ? &_pCurContext->ClipRect : NULL, mode);
		int noscale = GetGraphicScale () == 0
				|| GetGraphicScale () == GSCALE_IDENTITY;
		if (cull_chk < 0)
		{
			cull_chk = atari_test_flag ("CULLCHK.TST");
			atari_nofaststamp = atari_test_flag ("NOFSTAMP.TST");
			atari_noabatch = atari_test_flag ("NOABATCH.TST");
		}
		int use_abatch = fastpt && noscale && ast_on && !cull_chk
				&& !atari_nofaststamp && !atari_noabatch;
		if (atari_cull.arm)
		{	/* the arena window, for the next frame's display list */
			atari_cull.arm = 0;
			if (fastpt && noscale)
			{
				int k;
				atari_cull.x0 = atari_pt.x0 - origin.x;
				atari_cull.y0 = atari_pt.y0 - origin.y;
				atari_cull.x1 = atari_pt.x1 - origin.x;
				atari_cull.y1 = atari_pt.y1 - origin.y;
				for (k = 0; cull_chk && atari_cull.valid && k < nculled; k++)
				{	/* would DrawBatch have drawn a culled stamp? */
					PRIMITIVE *q = &lpBasePrim[culled[k]];
					FRAME f = q->Object.Stamp.frame;
					int l = q->Object.Stamp.origin.x + origin.x - f->HotSpot.x;
					int t = q->Object.Stamp.origin.y + origin.y - f->HotSpot.y;
					if (GetPrimType (q) == STAMP_PRIM
							&& !(l >= atari_pt.x1 || t >= atari_pt.y1
							|| l + f->Bounds.width <= atari_pt.x0
							|| t + f->Bounds.height <= atari_pt.y0))
						log_add (log_Warning, "cull: stamp %d was visible",
								culled[k]);
				}
				if (cull_chk && atari_cull.valid && nculled)
				{
					static int n;
					if (!(n++ & 63))
					{
						int j;
						log_add (log_Info, "cull ok: %d, late %d", nculled, nlate);
						for (j = 0; j < nlate && j < 6; j++)
						{
							PRIMITIVE *q = &lpBasePrim[late[j]];
							log_add (log_Info, "  late %d: org %d,%d hot %d,%d size %d,%d win %d,%d-%d,%d",
								late[j], q->Object.Stamp.origin.x, q->Object.Stamp.origin.y,
								q->Object.Stamp.frame->HotSpot.x, q->Object.Stamp.frame->HotSpot.y,
								q->Object.Stamp.frame->Bounds.width, q->Object.Stamp.frame->Bounds.height,
								atari_cull.x0, atari_cull.y0, atari_cull.x1, atari_cull.y1);
						}
					}
					nlate = 0;
				}
				nculled = 0;
				atari_cull.valid = 1;
			}
			else
				atari_cull.valid = 0;
		}
#endif

		if (BatchFlags & BATCH_BUILD_PAGE)
		{
			ClearBackGround (&ValidRect);
		}

		CurIndex = GetPredLink (PrimLinks);

		for (; CurIndex != END_OF_LIST;
				CurIndex = GetSuccLink (GetPrimLinks (lpPrim)))
		{
			GRAPHICS_PRIM PrimType;
			PRIMITIVE *lpWorkPrim;
			RECT ClipRect;
			Color color;

#ifdef __ATARI__
atari_again:
			if (CurIndex == atari_stars.last && atari_stars.valid
					&& lpBasePrim == atari_stars.base)
			{	/* the battle stars head the display list */
				COUNT next = END_OF_LIST - 1;
				if (fastpt && noscale)
					next = atari_stars_draw (lpBasePrim, origin, mode);
				else
					atari_stars_flush ();
				if (next == END_OF_LIST)
					goto atari_done;
				if (next != END_OF_LIST - 1)
					CurIndex = next;
			}
#endif
			lpPrim = &lpBasePrim[CurIndex];
			PrimType = GetPrimType (lpPrim);
			if (!ValidPrimType (PrimType))
				continue;

			lpWorkPrim = lpPrim;

			switch (PrimType)
			{
				case POINT_PRIM:
					color = GetPrimColor (lpWorkPrim);
#ifdef __ATARI__
					if (fastpt)
					{	/* the whole run of points in assembler */
						static int chk = -1;
						extern long pt_count;
						long want = 0;
						if (chk < 0)
							chk = atari_test_flag ("CHKPT.TST");
						if (chk)
						{
							COUNT i = CurIndex;
							pt_count = 0;
							while (i != END_OF_LIST
									&& GetPrimType (&lpBasePrim[i]) == POINT_PRIM)
							{
								PRIMITIVE *q = &lpBasePrim[i];
								int px = q->Object.Point.x + origin.x;
								int py = q->Object.Point.y + origin.y;
								if (px >= atari_pt.x0 && px < atari_pt.x1
										&& py >= atari_pt.y0 && py < atari_pt.y1)
									want++;
								i = GetSuccLink (GetPrimLinks (q));
							}
						}
						CurIndex = (COUNT) apoints (lpBasePrim, CurIndex,
								atari_pt.pl, atari_pt.rows, atari_pt.lut,
								origin.x, origin.y, atari_pt.x0, atari_pt.y0,
								atari_pt.x1, atari_pt.y1);
						if (chk && want != pt_count)
							log_add (log_Warning, "apoints: %ld plotted, %ld expected",
									pt_count, want);
						else if (chk)
						{
							static int n;
							if (!(n++ & 63))
								log_add (log_Info, "apoints ok: %ld", want);
						}
						if (CurIndex == END_OF_LIST)
							goto atari_done;
						goto atari_again;
					}
#endif
					TFB_Prim_Point (&lpWorkPrim->Object.Point, color,
							mode, origin);
					break;
				case STAMP_PRIM:
#ifdef __ATARI__
					if (use_abatch)
					{	/* runs of battle sprites: the list walk, the
						 * canvas look-up and the blit set-up in
						 * assembler (astamp.s) */
						COUNT next = (COUNT) abatch (lpBasePrim, CurIndex,
								origin.x, origin.y, atari_stars.valid
								&& lpBasePrim == atari_stars.base
								? atari_stars.last : END_OF_LIST);
						if (next == END_OF_LIST)
							goto atari_done;
						if (next != CurIndex)
						{
							CurIndex = next;
							goto atari_again;
						}
					}
					if (fastpt && noscale)
					{	/* cull off-screen stamps without a call */
						FRAME f = lpWorkPrim->Object.Stamp.frame;
						if (f)
						{
							int l = lpWorkPrim->Object.Stamp.origin.x + origin.x
									- f->HotSpot.x;
							int t = lpWorkPrim->Object.Stamp.origin.y + origin.y
									- f->HotSpot.y;
							if (l >= atari_pt.x1 || t >= atari_pt.y1
									|| l + f->Bounds.width <= atari_pt.x0
									|| t + f->Bounds.height <= atari_pt.y0)
							{
								if (cull_chk && nlate < 16)
									late[nlate++] = CurIndex - 0;
								break;
							}
						}
					}
#endif
#ifdef __ATARI__
					if (fastpt && noscale)
						prim_stamp (&lpWorkPrim->Object.Stamp, mode, origin);
					else
#endif
					TFB_Prim_Stamp (&lpWorkPrim->Object.Stamp, mode, origin);
					break;
				case STAMPFILL_PRIM:
					color = GetPrimColor (lpWorkPrim);
					TFB_Prim_StampFill (&lpWorkPrim->Object.Stamp, color,
							mode, origin);
					break;
				case LINE_PRIM:
					color = GetPrimColor (lpWorkPrim);
					TFB_Prim_Line (&lpWorkPrim->Object.Line, color,
							mode, origin);
					break;
				case TEXT_PRIM:
					if (!TextRect (&lpWorkPrim->Object.Text, &ClipRect, NULL))
						continue;
					// ClipRect is relative to origin
					_text_blt (&ClipRect, &lpWorkPrim->Object.Text, origin);
					break;
				case RECT_PRIM:
					color = GetPrimColor (lpWorkPrim);
					TFB_Prim_Rect (&lpWorkPrim->Object.Rect, color,
							mode, origin);
					break;
				case RECTFILL_PRIM:
					color = GetPrimColor (lpWorkPrim);
					TFB_Prim_FillRect (&lpWorkPrim->Object.Rect, color,
							mode, origin);
					break;
			}
		}

#ifdef __ATARI__
atari_done:
#endif
		UnbatchGraphics ();
	}
}

#ifdef __ATARI__
/* Draw memo (stage 17): a panel that is drawn again every frame with the
 * same calls (hyperspace's radar: a clear, ~10 grid rectangles, ~10
 * blips - 190k cycles a frame) is captured between atari_memo_begin and
 * atari_memo_end instead of drawn; _end draws the list only when it
 * differs from the last one drawn or something else has drawn over the
 * panel since (agfx.c watches its rectangle). ClearDrawable, DrawPoint,
 * DrawFilledRectangle and DrawStamp in one screen context with its
 * default draw mode; more than MEMO_MAX calls: drawn directly from there
 * on (no skip that time). */
struct memo_ent { short type, x, y, w, h; Color c; FRAME f; };
#define MEMO_MAX 48
static struct memo_ent memo_last[MEMO_MAX], memo_cur[MEMO_MAX];
static int memo_n_last = -1, memo_n, memo_on, memo_ovf;
extern int atari_memo_valid;
extern void atari_memo_watch (const RECT *r);
long atari_memo_skips, atari_memo_draws, atari_memo_parts;

/* (dx, dy): subtracted from every position (a replay clipped to a part
 * of the panel: the clip's corner is the drawing origin) */
/* an entry's box in the context (empty: w = 0) */
static void
memo_box (const struct memo_ent *e, RECT *b)
{
	b->corner.x = e->x;
	b->corner.y = e->y;
	b->extent.width = 1;
	b->extent.height = 1;
	if (e->type == 1)
	{
		b->extent.width = e->w;
		b->extent.height = e->h;
	}
	else if (e->type == 2)
	{
		RECT fr;
		if (!e->f)
		{
			b->extent.width = 0;
			return;
		}
		GetFrameRect (e->f, &fr);
		b->corner.x += fr.corner.x;
		b->corner.y += fr.corner.y;
		b->extent = fr.extent;
	}
}

/* (stage 22) the current list's boxes, made once for a frame's replays */
static RECT memo_bx[MEMO_MAX];
static int memo_bx_ok;

static int memo_noskip = -1;	/* NOMEMOSKIP.TST: stage 21's replay */
static void
memo_play_at (int dx, int dy)
{
	int i, on = memo_on;
	POINT origin;
	RECT cr;
	DrawMode mode = _get_context_draw_mode ();
	memo_on = 0;
	if (memo_noskip < 0)
	{
		extern int atari_test_flag (const char *name);
		memo_noskip = atari_test_flag ("NOMEMOSKIP.TST");
	}
	GetContextClipRect (&cr);
	if (GraphicsSystemActive () && GetContextValidRect (NULL, &origin))
	for (i = 0; i < memo_n; i++)
	{
		struct memo_ent *e = &memo_cur[i];
		if (!memo_noskip && e->type != 3 && cr.extent.width)
		{	/* (stage 22) an entry wholly outside the clip draws nothing:
			 * skip it. A replay clipped to the lander cursor's small box
			 * went through every stamp of the scan map (~10k cycles each,
			 * ~270k a replay, most lander frames). The clip is in the
			 * context's coordinates, (0, 0) at its corner. */
			int x0, y0, w, h;
			if (memo_bx_ok)
			{
				x0 = memo_bx[i].corner.x - dx;
				y0 = memo_bx[i].corner.y - dy;
				w = memo_bx[i].extent.width;
				h = memo_bx[i].extent.height;
			}
			else
			{
				RECT b;
				memo_box (e, &b);
				x0 = b.corner.x - dx;
				y0 = b.corner.y - dy;
				w = b.extent.width;
				h = b.extent.height;
			}
			if (!w || x0 >= cr.extent.width || y0 >= cr.extent.height
					|| x0 + w <= 0 || y0 + h <= 0)
				continue;
		}
		if (e->type == 0)
		{
			POINT p;
			p.x = e->x - dx; p.y = e->y - dy;
			TFB_Prim_Point (&p, e->c, mode, origin);
		}
		else if (e->type == 1)
		{
			RECT r;
			r.corner.x = e->x - dx; r.corner.y = e->y - dy;
			r.extent.width = e->w; r.extent.height = e->h;
			TFB_Prim_FillRect (&r, e->c, mode, origin);
		}
		else if (e->type == 2)
		{
			STAMP st;
			st.origin.x = e->x - dx; st.origin.y = e->y - dy;
			st.frame = e->f;
			TFB_Prim_Stamp (&st, mode, origin);
		}
		else
			ClearDrawable ();
	}
	memo_on = on;
}

static void
memo_play (void)
{
	memo_play_at (0, 0);
}

/* 1 = captured (the caller returns) */
static int
memo_add (int type, int x, int y, int w, int h, Color c, FRAME f)
{
	struct memo_ent *e;
	if (memo_ovf || memo_n == MEMO_MAX)
	{	/* full: what is in the list first, then direct from here */
		if (!memo_ovf)
		{
			memo_play ();
			memo_n = 0;
		}
		memo_ovf = 1;
		return 0;
	}
	e = &memo_cur[memo_n++];
	e->type = type;
	e->x = x; e->y = y; e->w = w; e->h = h;
	e->c = c;
	e->f = f;
	return 1;
}

/* (stage 37) what the last atari_memo_end drew, in the context's
 * coordinates ((0, 0) at its clip's corner): one box round all of it
 * (w = 0: nothing; the whole panel after a full draw) */
static RECT memo_drew;
static void
memo_drew_add (int x, int y, int w, int h)
{
	int x1, y1;
	if (w <= 0 || h <= 0)
		return;
	if (!memo_drew.extent.width)
	{
		memo_drew.corner.x = x; memo_drew.corner.y = y;
		memo_drew.extent.width = w; memo_drew.extent.height = h;
		return;
	}
	x1 = memo_drew.corner.x + memo_drew.extent.width;
	y1 = memo_drew.corner.y + memo_drew.extent.height;
	if (x + w > x1) x1 = x + w;
	if (y + h > y1) y1 = y + h;
	if (x < memo_drew.corner.x) memo_drew.corner.x = x;
	if (y < memo_drew.corner.y) memo_drew.corner.y = y;
	memo_drew.extent.width = x1 - memo_drew.corner.x;
	memo_drew.extent.height = y1 - memo_drew.corner.y;
}

/* 1 = the last atari_memo_end drew over (a part of) r (context coords) */
int
atari_memo_drew_over (const RECT *r)
{
	const RECT *d = &memo_drew;
	if (!d->extent.width)
		return 0;
	return r->corner.x < d->corner.x + d->extent.width
			&& d->corner.x < r->corner.x + r->extent.width
			&& r->corner.y < d->corner.y + d->extent.height
			&& d->corner.y < r->corner.y + r->extent.height;
}

/* (stage 22) The list has its old length but some entries moved (the
 * lander's scan map: creatures crawl a pixel at a time - every such frame
 * drew the whole map and every blip again, ~220k cycles): when the list
 * starts with something that covers the whole panel (a clear, or a stamp
 * or rectangle over all of it), each changed entry's old and new boxes
 * (and the dirty box) are replayed clipped, the rest is as it was.
 * 0 = not done (the caller draws all). NOMEMOBOX.TST: always all. */
#define MEMO_BOXES 12
static int memo_box_off = -1;
long atari_memo_moves;
static int
memo_boxes (const RECT *r)
{
	RECT box[MEMO_BOXES * 2 + 1], save, b;
	int nb = 0, i;
	if (memo_box_off < 0)
	{
		extern int atari_test_flag (const char *name);
		memo_box_off = atari_test_flag ("NOMEMOBOX.TST");
	}
	if (memo_box_off || memo_n < 1 || memo_noskip)
		return 0;
	GetContextClipRect (&save);
	if (!save.extent.width || !save.extent.height)
		return 0;
	if (memo_cur[0].type != 3)
	{	/* the first entry must cover the panel */
		if (memcmp (&memo_cur[0], &memo_last[0], sizeof memo_cur[0]))
			return 0;
		memo_box (&memo_cur[0], &b);
		if (memo_cur[0].type == 0 || b.corner.x > 0 || b.corner.y > 0
				|| b.corner.x + b.extent.width < save.extent.width
				|| b.corner.y + b.extent.height < save.extent.height)
			return 0;
	}
	for (i = 1; i < memo_n; i++)
	{
		if (!memcmp (&memo_cur[i], &memo_last[i], sizeof memo_cur[0]))
			continue;
		if (memo_cur[i].type == 3 || memo_last[i].type == 3
				|| nb >= MEMO_BOXES * 2)
			return 0;
		memo_box (&memo_last[i], &box[nb]);
		memo_box (&memo_cur[i], &b);
		if (box[nb].extent.width && b.extent.width
				&& b.corner.x <= box[nb].corner.x + box[nb].extent.width
				&& box[nb].corner.x <= b.corner.x + b.extent.width
				&& b.corner.y <= box[nb].corner.y + box[nb].extent.height
				&& box[nb].corner.y <= b.corner.y + b.extent.height)
		{	/* touching (a blip moved a pixel): one box round both */
			RECT *u = &box[nb];
			int x1 = u->corner.x + u->extent.width,
					y1 = u->corner.y + u->extent.height;
			if (b.corner.x + b.extent.width > x1)
				x1 = b.corner.x + b.extent.width;
			if (b.corner.y + b.extent.height > y1)
				y1 = b.corner.y + b.extent.height;
			if (b.corner.x < u->corner.x) u->corner.x = b.corner.x;
			if (b.corner.y < u->corner.y) u->corner.y = b.corner.y;
			u->extent.width = x1 - u->corner.x;
			u->extent.height = y1 - u->corner.y;
			nb++;
			continue;
		}
		if (box[nb].extent.width)
			nb++;
		if (b.extent.width)
			box[nb++] = b;
	}
	{	/* what else drew over the panel (screen -> context) */
		extern int atari_memo_dirty (RECT *r);
		if (atari_memo_dirty (&b))
		{
			b.corner.x -= save.corner.x;
			b.corner.y -= save.corner.y;
			box[nb++] = b;
		}
	}
	for (i = 0; i < memo_n; i++)
		memo_box (&memo_cur[i], &memo_bx[i]);
	memo_bx_ok = 1;
	for (i = 0; i < nb; i++)
	{
		RECT c = box[i];
		if (c.corner.x < 0) { c.extent.width += c.corner.x; c.corner.x = 0; }
		if (c.corner.y < 0) { c.extent.height += c.corner.y; c.corner.y = 0; }
		if (c.corner.x + c.extent.width > save.extent.width)
			c.extent.width = save.extent.width - c.corner.x;
		if (c.corner.y + c.extent.height > save.extent.height)
			c.extent.height = save.extent.height - c.corner.y;
		if (c.extent.width <= 0 || c.extent.height <= 0)
			continue;
		{
			RECT sc = c;
			sc.corner.x += save.corner.x;
			sc.corner.y += save.corner.y;
			SetContextClipRect (&sc);
			memo_play_at (c.corner.x, c.corner.y);
			memo_drew_add (c.corner.x, c.corner.y, c.extent.width,
					c.extent.height);
		}
	}
	SetContextClipRect (&save);
	memo_bx_ok = 0;
	(void) r;
	return 1;
}

static int memo_whole;	/* (stage 51) this capture: no changed-box replays */
void
atari_memo_begin (void)
{
	memo_on = 1;
	memo_n = 0;
	memo_ovf = 0;
	memo_whole = 0;
}

/* (stage 51) a capture whose changes are redrawn whole, not box by box:
 * hyperspace's radar - its grid moves with the ship, so most frames
 * changed several boxes, each replayed clipped with its own clear (a
 * frame 61.3 -> 58.5 ms of work in t_hyper: NOMEMOBOX.TST's result).
 * The lander's scan map keeps the boxes (its stamps are what a whole
 * replay would cost). */
void
atari_memo_begin_whole (void)
{
	static int boxes = -1;	/* RADARBOX.TST: the boxes as before */
	if (boxes < 0)
	{
		extern int atari_flag_present (const char *);
		boxes = atari_flag_present ("RADARBOX.TST");
	}
	atari_memo_begin ();
	memo_whole = !boxes;
}

/* (stage 51) the capture ended without drawing: a frame that is not shown
 * (hyperspace in Real Time pacing, behind its schedule). The list last
 * drawn stays the one compared with at the next atari_memo_end - what the
 * screen still shows. */
void
atari_memo_abandon (void)
{
	if (!memo_on)
		return;
	memo_on = 0;
	memo_drew.extent.width = 0;
	if (memo_ovf)
		memo_n_last = -1;	/* (drawn directly past the list: all next time) */
}

/* r: the panel's rectangle on the screen. 1 = nothing had to be drawn */
int
atari_memo_end (const RECT *r)
{
	if (!memo_on)
		return 0;
	memo_on = 0;
	memo_drew.extent.width = 0;
	if (memo_ovf)
	{
		memo_n_last = -1;
		memo_drew_add (-16384, -16384, 32767, 32767);
		return 0;
	}
	if (atari_memo_valid && memo_n == memo_n_last
			&& !memcmp (memo_cur, memo_last, memo_n * sizeof memo_cur[0]))
	{
		RECT d;
		extern int atari_memo_dirty (RECT *r);
		if (atari_memo_dirty (&d))
		{	/* the same, but something drew over a part: that part */
			RECT save, c;
			GetContextClipRect (&save);
			c = d;
			if (c.corner.x < save.corner.x || c.corner.y < save.corner.y)
			{	/* (cannot happen: the box is clipped to r = save) */
				memo_play ();
				memo_drew_add (-16384, -16384, 32767, 32767);
				atari_memo_watch (r);
				atari_memo_draws++;
				return 0;
			}
			SetContextClipRect (&c);
			{	/* (stage 37) the boxes once, not per entry */
				int i;
				for (i = 0; i < memo_n; i++)
					memo_box (&memo_cur[i], &memo_bx[i]);
				memo_bx_ok = 1;
			}
			memo_play_at (c.corner.x - save.corner.x,
					c.corner.y - save.corner.y);
			memo_bx_ok = 0;
			memo_drew_add (c.corner.x - save.corner.x,
					c.corner.y - save.corner.y, c.extent.width,
					c.extent.height);
			SetContextClipRect (&save);
			atari_memo_watch (r);
			atari_memo_parts++;
			return 1;
		}
		atari_memo_skips++;
		return 1;
	}
	if (atari_memo_valid && memo_n == memo_n_last && !memo_whole
			&& memo_boxes (r))
	{
		memcpy (memo_last, memo_cur, memo_n * sizeof memo_cur[0]);
		atari_memo_watch (r);
		atari_memo_moves++;
		return 1;
	}
	memo_play ();
	memo_drew_add (-16384, -16384, 32767, 32767);
	memcpy (memo_last, memo_cur, memo_n * sizeof memo_cur[0]);
	memo_n_last = memo_n;
	atari_memo_watch (r);
	atari_memo_draws++;
	return 0;
}
_Static_assert (sizeof (struct memo_ent) == 18, "memo_ent has no padding");
#endif

void
ClearDrawable (void)
{
	RECT ValidRect;
#ifdef __ATARI__
	if (memo_on && memo_add (3, 0, 0, 0, 0, _get_context_bg_color (), NULL))
		return;
#endif

	if (GraphicsSystemActive () && GetContextValidRect (&ValidRect, NULL))
	{
		ClearBackGround (&ValidRect);
	}
}

void
DrawPoint (POINT *lpPoint)
{
	POINT origin;
#ifdef __ATARI__
	if (memo_on && memo_add (0, lpPoint->x, lpPoint->y, 0, 0,
			_get_context_fg_color (), NULL))
		return;
#endif

	if (GraphicsSystemActive () && GetContextValidRect (NULL, &origin))
	{
		Color color = GetPrimColor (&_locPrim);
		DrawMode mode = _get_context_draw_mode ();
		TFB_Prim_Point (lpPoint, color, mode, origin);
	}
}

void
DrawRectangle (RECT *lpRect)
{
	POINT origin;

	if (GraphicsSystemActive () && GetContextValidRect (NULL, &origin))
	{
		Color color = GetPrimColor (&_locPrim);
		DrawMode mode = _get_context_draw_mode ();
		TFB_Prim_Rect (lpRect, color, mode, origin);
	}
}

void
DrawFilledRectangle (RECT *lpRect)
{
	POINT origin;
#ifdef __ATARI__
	if (memo_on && memo_add (1, lpRect->corner.x, lpRect->corner.y,
			lpRect->extent.width, lpRect->extent.height,
			_get_context_fg_color (), NULL))
		return;
#endif

	if (GraphicsSystemActive () && GetContextValidRect (NULL, &origin))
	{
		Color color = GetPrimColor (&_locPrim);
		DrawMode mode = _get_context_draw_mode ();
		TFB_Prim_FillRect (lpRect, color, mode, origin);
	}
}

void
DrawLine (LINE *lpLine)
{
	POINT origin;

	if (GraphicsSystemActive () && GetContextValidRect (NULL, &origin))
	{
		Color color = GetPrimColor (&_locPrim);
		DrawMode mode = _get_context_draw_mode ();
		TFB_Prim_Line (lpLine, color, mode, origin);
	}
}

void
DrawStamp (STAMP *stmp)
{
	POINT origin;
#ifdef __ATARI__
	if (memo_on && memo_add (2, stmp->origin.x, stmp->origin.y, 0, 0,
			_get_context_bg_color (), stmp->frame))
		return;
#endif

	if (GraphicsSystemActive () && GetContextValidRect (NULL, &origin))
	{
		DrawMode mode = _get_context_draw_mode ();
		TFB_Prim_Stamp (stmp, mode, origin);
	}
}

#ifdef __ATARI__
/* (stage 33) DrawStamp into an off-screen frame (the solar system's star
 * background: 280 small stamps, ~15k cycles each through the general
 * path): straight to agfx.c when the draw is a plain unscaled replace,
 * else DrawStamp */
void
atari_draw_stamp_off (STAMP *stmp)
{
	POINT origin;
	extern int atari_stamp_into (TFB_Image *target, FRAME f, int x, int y);
	DrawMode mode;
	int sc = GetGraphicScale ();
	if (memo_on || !GraphicsSystemActive ()
			|| !GetContextValidRect (NULL, &origin))
	{
		DrawStamp (stmp);
		return;
	}
	mode = _get_context_draw_mode ();
	if (mode.kind != DRAW_REPLACE || (sc != 0 && sc != GSCALE_IDENTITY)
			|| _CurFramePtr->Type == SCREEN_DRAWABLE || !_CurFramePtr->image
			|| !stmp->frame
			|| !atari_stamp_into (_CurFramePtr->image, stmp->frame,
			stmp->origin.x + origin.x, stmp->origin.y + origin.y))
		DrawStamp (stmp);
}
#endif

void
DrawFilledStamp (STAMP *stmp)
{
	POINT origin;

	if (GraphicsSystemActive () && GetContextValidRect (NULL, &origin))
	{
		Color color = GetPrimColor (&_locPrim);
		DrawMode mode = _get_context_draw_mode ();
		TFB_Prim_StampFill (stmp, color, mode, origin);
	}
}

