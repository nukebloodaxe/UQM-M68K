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

#include "../units.h"
#include "libs/gfxlib.h"
#include "libs/graphics/context.h"
#include "libs/graphics/drawable.h"

#include "planets.h"
#ifdef __ATARI__
#include "libs/graphics/tfb_prim.h"
#include "libs/graphics/gfx_common.h"
/* (stage 21) an ellipse into an off-screen frame (the solar system's
 * orbits, SolarSysFrame): the points straight to TFB_Prim_Point as
 * DrawBatch would hand them over (same origin, colour, mode, order),
 * without DrawBatch's set-up for every 4 points (~8k cycles: 87 ms an
 * orbit). The screen keeps DrawBatch (its arena / memo bookkeeping). */
static int oval_direct;
static POINT oval_origin;
static Color oval_color;
static DrawMode oval_mode;
#define NUM_QUADS_MAX 4

/* (stage 43) the points of a whole DrawOval in one atari_canvas_points
 * call (it was one call a 4-point run: ~2k cycles of set-up for 1-4
 * points), flushed when the buffer fills and at DrawOval's end; the
 * same points in the same order. NOOVALBUF.TST: a call a run. */
#define OVAL_BUF 256
static short oval_xy[2 * OVAL_BUF];
static int oval_n;
static int oval_nobuf = -1;
extern int atari_canvas_points (TFB_Canvas target, const short *xy,
		int n, int ox, int oy, Color c, DrawMode mode);

static void
oval_flush (void)
{
	TFB_Image *img = _CurFramePtr->image;
	int k;
	if (!oval_n)
		return;
	if (img && atari_canvas_points (img->NormalImg, oval_xy, oval_n,
			oval_origin.x, oval_origin.y, oval_color, oval_mode))
		img->dirty = TRUE;
	else
		for (k = 0; k < oval_n; k++)
		{
			POINT pt;
			pt.x = oval_xy[2 * k];
			pt.y = oval_xy[2 * k + 1];
			TFB_Prim_Point (&pt, oval_color, oval_mode, oval_origin);
		}
	oval_n = 0;
}

static void
oval_emit (PRIMITIVE *prim, COUNT start)
{
	COUNT i;
	if (!oval_direct)
	{
		DrawBatch (prim, start, 0);
		return;
	}
	if (oval_nobuf < 0)
	{
		extern int atari_flag_present (const char *);
		oval_nobuf = atari_flag_present ("NOOVALBUF.TST");
	}
	if (!oval_nobuf)
	{
		if (oval_n > OVAL_BUF - NUM_QUADS_MAX)
			oval_flush ();
		for (i = start; i != END_OF_LIST;
				i = GetSuccLink (GetPrimLinks (&prim[i])))
		{
			oval_xy[2 * oval_n] = prim[i].Object.Point.x;
			oval_xy[2 * oval_n + 1] = prim[i].Object.Point.y;
			oval_n++;
		}
		return;
	}
	{	/* (stage 30) the run in one call (agfx.c atari_canvas_points) */
		short xy[2 * NUM_QUADS_MAX];
		int n = 0;
		TFB_Image *img = _CurFramePtr->image;
		for (i = start; i != END_OF_LIST && n < NUM_QUADS_MAX;
				i = GetSuccLink (GetPrimLinks (&prim[i])))
		{
			xy[2 * n] = prim[i].Object.Point.x;
			xy[2 * n + 1] = prim[i].Object.Point.y;
			n++;
		}
		if (i == END_OF_LIST && img && atari_canvas_points (img->NormalImg,
				xy, n, oval_origin.x, oval_origin.y, oval_color, oval_mode))
		{
			img->dirty = TRUE;
			return;
		}
	}
	for (i = start; i != END_OF_LIST; i = GetSuccLink (GetPrimLinks (&prim[i])))
		TFB_Prim_Point (&prim[i].Object.Point, oval_color, oval_mode,
				oval_origin);
}
#	define OVAL_BATCH(p, s) oval_emit (p, s)
#else
#	define OVAL_BATCH(p, s) DrawBatch (p, s, 0)
#endif

#define NUM_QUADS 4

void
DrawOval (RECT *pRect, BYTE num_off_pixels)
{
#define FIRST_QUAD (1 << 0)
#define SECOND_QUAD (1 << 1)
#define THIRD_QUAD (1 << 2)
#define FOURTH_QUAD (1 << 3)
	COUNT off;
	COORD x, y;
	SIZE A, B;
	long Asquared, TwoAsquared,
						Bsquared, TwoBsquared;
	long d, dx, dy;
	BYTE quad_visible;
	LINE corners;
	POINT mp;
	PRIMITIVE prim[NUM_QUADS];
	COUNT StartPrim;
	RECT ClipRect;
	BRESENHAM_LINE ClipLine;

	ClipRect.corner.x = ClipRect.corner.y = 0;

	corners.first.x = pRect->corner.x - ClipRect.corner.x;
	corners.first.y = pRect->corner.y - ClipRect.corner.y;
	corners.second.x = corners.first.x + pRect->extent.width - 1;
	corners.second.y = corners.first.y + pRect->extent.height - 1;
	if (corners.second.x <= corners.first.x
			|| corners.second.y <= corners.first.y)
	{
		if (corners.second.x < corners.first.x)
			corners.second.x = corners.first.x;
		if (corners.second.y < corners.first.y)
			corners.second.y = corners.first.y;

		DrawLine (&corners);
		return;
	}

	ClipRect.extent.width = SIS_SCREEN_WIDTH;
	ClipRect.extent.height = SIS_SCREEN_HEIGHT;

	quad_visible = 0;
	mp.x = (corners.first.x + corners.second.x) >> 1;
	mp.y = (corners.first.y + corners.second.y) >> 1;
	ClipRect.corner.x = ClipRect.corner.y = 0;

	if (corners.first.y >= 0 && corners.first.y < ClipRect.extent.height
			&& corners.second.x >= 0 && corners.second.x < ClipRect.extent.width)
		quad_visible |= FIRST_QUAD;
	else
	{
		ClipLine.first.x = mp.x;
		ClipLine.first.y = corners.first.y;
		ClipLine.second.x = corners.second.x;
		ClipLine.second.y = mp.y;
		if (_clip_line (&ClipRect, &ClipLine))
			quad_visible |= FIRST_QUAD;
	}

	if (corners.first.y >= 0 && corners.first.y < ClipRect.extent.height
			&& corners.first.x >= 0 && corners.first.x < ClipRect.extent.width)
		quad_visible |= SECOND_QUAD;
	else
	{
		ClipLine.first.x = mp.x;
		ClipLine.first.y = corners.first.y;
		ClipLine.second.x = corners.first.x;
		ClipLine.second.y = mp.y;
		if (_clip_line (&ClipRect, &ClipLine))
			quad_visible |= SECOND_QUAD;
	}

	if (corners.second.y >= 0 && corners.second.y < ClipRect.extent.height
			&& corners.first.x >= 0 && corners.first.x < ClipRect.extent.width)
		quad_visible |= THIRD_QUAD;
	else
	{
		ClipLine.first.x = mp.x;
		ClipLine.first.y = corners.second.y;
		ClipLine.second.x = corners.first.x;
		ClipLine.second.y = mp.y;
		if (_clip_line (&ClipRect, &ClipLine))
			quad_visible |= THIRD_QUAD;
	}

	if (corners.second.y >= 0 && corners.second.y < ClipRect.extent.height
			&& corners.second.x >= 0 && corners.second.x < ClipRect.extent.width)
		quad_visible |= FOURTH_QUAD;
	else
	{
		ClipLine.first.x = mp.x;
		ClipLine.first.y = corners.second.y;
		ClipLine.second.x = corners.second.x;
		ClipLine.second.y = mp.y;
		if (_clip_line (&ClipRect, &ClipLine))
			quad_visible |= FOURTH_QUAD;
	}

	if (!quad_visible)
		return;

	StartPrim = END_OF_LIST;
	for (x = 0; x < NUM_QUADS; ++x)
	{
		if (quad_visible & (1 << x))
		{
			SetPrimNextLink (&prim[x], StartPrim);
			SetPrimType (&prim[x], POINT_PRIM);
			SetPrimColor (&prim[x], _get_context_fg_color ());

			StartPrim = x;
		}
	}

#ifdef __ATARI__
	{
		extern int atari_nocpoint;
		RECT vr;
		oval_direct = !atari_nocpoint && _CurFramePtr
				&& _CurFramePtr->Type != SCREEN_DRAWABLE
				&& GraphicsSystemActive ()
				&& GetContextValidRect (&vr, &oval_origin);
		if (oval_direct)
		{
			oval_color = _get_context_fg_color ();
			oval_mode = _get_context_draw_mode ();
			BatchGraphics ();
		}
	}
#endif
	A = pRect->extent.width >> 1;
	B = pRect->extent.height >> 1;

	x = 0;
	y = B;

	Asquared = ((long)A * A) << 1;
	Bsquared = ((long)B * B) << 1;
	do
	{
		Asquared >>= 1;
		Bsquared >>= 1;
		TwoAsquared = Asquared << 1;
		dy = TwoAsquared * B;
	} while (dy / B != TwoAsquared);
	TwoBsquared = Bsquared << 1;

	dx = 0;
	d = Bsquared - (dy >> 1) + (Asquared >> 2);

	off = 0;
	A += pRect->corner.x;
	B += pRect->corner.y;
	while (dx < dy)
	{
		if (off-- == 0)
		{
			prim[0].Object.Point.x = prim[3].Object.Point.x = A + x;
			prim[0].Object.Point.y = prim[1].Object.Point.y = B - y;
			prim[1].Object.Point.x = prim[2].Object.Point.x = A - x;
			prim[2].Object.Point.y = prim[3].Object.Point.y = B + y;

			OVAL_BATCH (prim, StartPrim);
			off = num_off_pixels;
		}

		if (d > 0)
		{
			--y;
			dy -= TwoAsquared;
			d -= dy;
		}

		++x;
		dx += TwoBsquared;
		d += Bsquared + dx;
	}

	d += ((((Asquared - Bsquared) * 3) >> 1) - (dx + dy)) >> 1;

	while (y >= 0)
	{
		if (off-- == 0)
		{
			prim[0].Object.Point.x = prim[3].Object.Point.x = A + x;
			prim[0].Object.Point.y = prim[1].Object.Point.y = B - y;
			prim[1].Object.Point.x = prim[2].Object.Point.x = A - x;
			prim[2].Object.Point.y = prim[3].Object.Point.y = B + y;

			OVAL_BATCH (prim, StartPrim);
			off = num_off_pixels;
		}

		if (d < 0)
		{
			++x;
			dx += TwoBsquared;
			d += dx;
		}

		--y;
		dy -= TwoAsquared;
		d += Asquared - dy;
	}
#ifdef __ATARI__
	if (oval_direct)
	{
		oval_flush ();
		UnbatchGraphics ();
	}
	oval_direct = 0;
#endif
}

#ifdef __ATARI__
/* (stage 37) a filled oval's two rows, without those wholly outside the
 * context's clip (the Starmap's fuel range: most of a big circle's rows,
 * each a DrawBatch, ~0.4 s at 16000 fuel). NOOVALCLIP.TST: all drawn. */
static int
ste_row_visible (const PRIMITIVE *p, const RECT *cr)
{
	const RECT *r = &p->Object.Rect;
	return r->corner.y >= 0 && r->corner.y < cr->extent.height
			&& r->corner.x < cr->extent.width
			&& r->corner.x + r->extent.width > 0;
}

static void
ste_oval_rows (PRIMITIVE *prim, COUNT start)
{
	static signed char off = -1;
	RECT cr;
	int v0, v1;
	if (off < 0)
	{
		extern int atari_test_flag (const char *name);
		off = atari_test_flag ("NOOVALCLIP.TST");
	}
	GetContextClipRect (&cr);
	if (off || start != 1 || !cr.extent.width || !cr.extent.height)
	{
		DrawBatch (prim, start, 0);
		return;
	}
	v0 = ste_row_visible (&prim[0], &cr);
	v1 = ste_row_visible (&prim[1], &cr);
	if (v0 && v1)
		DrawBatch (prim, 1, 0);
	else if (v1)
	{
		SetPrimNextLink (&prim[1], END_OF_LIST);
		DrawBatch (prim, 1, 0);
		SetPrimNextLink (&prim[1], 0);
	}
	else if (v0)
		DrawBatch (prim, 0, 0);
}
#	define FOVAL_BATCH(p, s) ste_oval_rows (p, s)
#else
#	define FOVAL_BATCH(p, s) DrawBatch (p, s, 0)
#endif

void
DrawFilledOval (RECT *pRect)
{
	COORD x, y;
	SIZE A, B;
	long Asquared, TwoAsquared,
						Bsquared, TwoBsquared;
	long d, dx, dy;
	LINE corners;
	PRIMITIVE prim[NUM_QUADS >> 1];
	COUNT StartPrim;

	corners.first.x = pRect->corner.x;
	corners.first.y = pRect->corner.y;
	corners.second.x = corners.first.x + pRect->extent.width - 1;
	corners.second.y = corners.first.y + pRect->extent.height - 1;
	if (corners.second.x <= corners.first.x
			|| corners.second.y <= corners.first.y)
	{
		if (corners.second.x < corners.first.x)
			corners.second.x = corners.first.x;
		if (corners.second.y < corners.first.y)
			corners.second.y = corners.first.y;

		DrawLine (&corners);
		return;
	}

	StartPrim = END_OF_LIST;
	for (x = 0; x < (NUM_QUADS >> 1); ++x)
	{
		SetPrimNextLink (&prim[x], StartPrim);
		SetPrimType (&prim[x], RECTFILL_PRIM);
		SetPrimColor (&prim[x], _get_context_fg_color ());
		prim[x].Object.Rect.extent.height = 1;

		StartPrim = x;
	}

	A = pRect->extent.width >> 1;
	B = pRect->extent.height >> 1;

	x = 0;
	y = B;

	Asquared = ((long)A * A) << 1;
	Bsquared = ((long)B * B) << 1;
	do
	{
		Asquared >>= 1;
		Bsquared >>= 1;
		TwoAsquared = Asquared << 1;
		dy = TwoAsquared * B;
	} while (dy / B != TwoAsquared);
	TwoBsquared = Bsquared << 1;

	dx = 0;
	d = Bsquared - (dy >> 1) + (Asquared >> 2);

	A += pRect->corner.x;
	B += pRect->corner.y;
	while (dx < dy)
	{
		if (d > 0)
		{
			prim[0].Object.Rect.corner.x =
					prim[1].Object.Rect.corner.x = A - x;
			prim[0].Object.Rect.extent.width =
					prim[1].Object.Rect.extent.width = (x << 1) + 1;
			prim[0].Object.Rect.corner.y = B - y;
			prim[1].Object.Rect.corner.y = B + y;

			FOVAL_BATCH (prim, StartPrim);

			--y;
			dy -= TwoAsquared;
			d -= dy;
		}

		++x;
		dx += TwoBsquared;
		d += Bsquared + dx;
	}

	d += ((((Asquared - Bsquared) * 3) >> 1) - (dx + dy)) >> 1;

	while (y >= 0)
	{
		prim[0].Object.Rect.corner.x =
				prim[1].Object.Rect.corner.x = A - x;
		prim[0].Object.Rect.extent.width =
				prim[1].Object.Rect.extent.width = (x << 1) + 1;
		prim[0].Object.Rect.corner.y = B - y;
		prim[1].Object.Rect.corner.y = B + y;

		FOVAL_BATCH (prim, StartPrim);

		if (d < 0)
		{
			++x;
			dx += TwoBsquared;
			d += dx;
		}

		--y;
		dy -= TwoAsquared;
		d += Asquared - dy;
	}
}


