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

struct star_prm { long dx, dy; short offx, xmask, offy, h, r, ylo, yhi; };
_Static_assert (offsetof (struct star_prm, yhi) == 20, "star_prm (astars_run)");
extern long astars_run (const struct atari_star *s,
		const struct atari_star *end, long b, const struct star_prm *p,
		struct star_hit *out);

static int
star_fast (const struct atari_star_layer *L, long xlo, long xhi, long ylo,
		long yhi, struct star_hit *out)
{
	long W = (long) L->xmask + 1, vlo, vhi, ulo, uhi, run[4];
	int r = L->r, k, nrun, n = 0;
	struct star_prm prm;
	/* exact only while the projection cannot wrap 16 bits */
	if (((0 - L->dx) >> r) < -16000 || ((W - 1 - L->dx) >> r) > 16000
			|| xlo < -16000 || xhi > 16000 || ylo < -16000 || yhi > 16000)
		return star_slow (L, xlo, xhi, ylo, yhi, out);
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
	prm.dx = L->dx;
	prm.dy = L->dy;
	prm.offx = L->offx;
	prm.xmask = L->xmask;
	prm.offy = L->offy;
	prm.h = L->h;
	prm.r = r;
	prm.ylo = (short) ylo;
	prm.yhi = (short) yhi;
	for (k = 0; k < nrun; k++)
	{
		const struct atari_star *s = L->s;
		int lo = 0, hi = L->n;
		long a = run[k * 2], b = run[k * 2 + 1];
		while (lo < hi)
		{	/* first star with u >= a */
			int m = (lo + hi) >> 1;
			if (s[m].u < a)
				lo = m + 1;
			else
				hi = m;
		}
		n += astars_run (s + lo, s + L->n, b, &prm, out + n);
	}
	return n;
}

/* TFB_Prim_Stamp for DrawBatch's arena fast path (screen, unscaled,
 * already culled against the window) */
extern int atari_stamp_fast (TFB_Image *img, int x, int y, const RECT *clip);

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
		int n, i;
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
			if (!f)
				continue;	/* (TFB_Prim_Stamp would draw nothing) */
			xlo = atari_pt.x0 - origin.x + f->HotSpot.x - f->Bounds.width + 1;
			xhi = atari_pt.x1 - origin.x + f->HotSpot.x;
			ylo = atari_pt.y0 - origin.y + f->HotSpot.y - f->Bounds.height + 1;
			yhi = atari_pt.y1 - origin.y + f->HotSpot.y;
		}
		else
		{
			atari_stars_flush ();
			return END_OF_LIST - 1;
		}
		n = star_fast (L, xlo, xhi, ylo, yhi, hit);
		if (star_chk)
		{
			int m = star_slow (L, xlo, xhi, ylo, yhi, ref);
			hits_sort (hit, n);
			hits_sort (ref, m);
			if (m != n || memcmp (hit, ref, n * sizeof *hit))
				log_add (log_Warning, "stars: layer %d fast %d slow %d", k, n, m);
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
			Color c = GetPrimColor (p0);
			for (i = 0; i < n; i++)
			{
				xy[i * 2] = hit[i].px + origin.x;
				xy[i * 2 + 1] = hit[i].py + origin.y;
			}
			astars_plot (xy, n, atari_pt.pl, atari_pt.rows,
					atari_pt.lut[((c.r & 0xf0) << 4) | (c.g & 0xf0) | (c.b >> 4)]);
		}
		else
		{
			if (!star_chk)
				hits_sort (hit, n);
			for (i = 0; i < n; i++)
			{
				PRIMITIVE *q = &base[hit[i].prim];
				q->Object.Stamp.origin.x = hit[i].px;
				q->Object.Stamp.origin.y = hit[i].py;
				prim_stamp (&q->Object.Stamp, mode, origin);
			}
		}
	}
	return GetSuccLink (GetPrimLinks (&base[0]));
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
		}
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

void
ClearDrawable (void)
{
	RECT ValidRect;

	if (GraphicsSystemActive () && GetContextValidRect (&ValidRect, NULL))
	{
		ClearBackGround (&ValidRect);
	}
}

void
DrawPoint (POINT *lpPoint)
{
	POINT origin;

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

	if (GraphicsSystemActive () && GetContextValidRect (NULL, &origin))
	{
		DrawMode mode = _get_context_draw_mode ();
		TFB_Prim_Stamp (stmp, mode, origin);
	}
}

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

