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
/* apoints (ablit.s) walks PRIMITIVEs directly */
_Static_assert (sizeof (PRIMITIVE) == 24, "PRIMITIVE size");
_Static_assert (offsetof (PRIMITIVE, Type) == 4, "PRIMITIVE.Type");
_Static_assert (offsetof (PRIMITIVE, color) == 6, "PRIMITIVE.color");
_Static_assert (offsetof (PRIMITIVE, Object) == 10, "PRIMITIVE.Object");
_Static_assert (POINT_PRIM == 0 && sizeof (GRAPHICS_PRIM) == 1, "POINT_PRIM");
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
								break;
						}
					}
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

