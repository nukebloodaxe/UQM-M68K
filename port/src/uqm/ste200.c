/*
 * UQM-M68K - The Ur-Quan Masters for the Atari STE
 * Copyright (C) 2026 Nuke Bloodaxe
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version. See the file COPYING.
 */
/* ste200.c - (stage 94) the 200-line layout's helpers, see ste200.h */
#include "ste200.h"
#include "libs/graphics/context.h"

COORD
ste_cut_y (const unsigned char *cut, COORD y)
{
	COORD n = 0;
	if (!STE_L200)
		return y;
	while (*cut != CUT_END && *cut++ < y)
		n++;
	return y - n;
}

void
ste_cut_stamp (STAMP *s, const unsigned char *cut)
{
	RECT all, r;
	POINT org;
	COORD y = 0, dst = 0, h;
	if (!STE_L200)
	{
		DrawStamp (s);
		return;
	}
	GetContextClipRect (&all);
	org = SetContextOrigin (MAKE_POINT (0, 0));
	SetContextOrigin (org);
	r = all;
	h = all.extent.height;
	while (dst + org.y < h)
	{	/* the rows y .. the next one left out go to dst; k .. e of the
		 * clip rectangle */
		COORD n = *cut == CUT_END ? 32000 - dst : *cut - y;
		COORD k = dst + org.y, e = k + n;
		if (n > 0)
		{
			if (k < 0)
				k = 0;
			if (e > h)
				e = h;
			if (e > k)
			{
				STAMP t = *s;
				r.corner.y = all.corner.y + k;
				r.extent.height = e - k;
				SetContextClipRect (&r);
				t.origin.y += dst - y - k;
				DrawStamp (&t);
			}
			dst += n;
		}
		if (*cut == CUT_END)
			break;
		y = *cut++ + 1;
	}
	SetContextClipRect (&all);
}

/* (stage 96) the same for a picture that comes again and again with other
 * colours: by agfx.c's list of its pixels once that can be made (the 240
 * lines' way), as strips until then */
void
ste_cut_cycle (STAMP *s, const unsigned char *cut)
{
#ifdef __ATARI__
	extern const unsigned char *atari_sparse_cut;
	extern int atari_sparse_did;
	if (STE_L200)
	{
		atari_sparse_did = 0;
		atari_sparse_cut = cut;
		DrawStamp (s);
		atari_sparse_cut = NULL;
		if (atari_sparse_did)
			return;
	}
#endif
	ste_cut_stamp (s, cut);
}

/* s with only the part of it that lands in dst, moved dy lines down (dst:
 * the context's, after the move) */
void
ste_part_stamp (STAMP *s, const RECT *dst, COORD dy)
{
	RECT all, r;
	POINT org;
	STAMP t = *s;
	COORD x0, y0, x1, y1;
	GetContextClipRect (&all);
	org = SetContextOrigin (MAKE_POINT (0, 0));
	SetContextOrigin (org);
	x0 = dst->corner.x + org.x;
	y0 = dst->corner.y + org.y;
	x1 = x0 + dst->extent.width;
	y1 = y0 + dst->extent.height;
	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > (COORD) all.extent.width)
		x1 = all.extent.width;
	if (y1 > (COORD) all.extent.height)
		y1 = all.extent.height;
	if (x1 <= x0 || y1 <= y0)
		return;
	r.corner.x = all.corner.x + x0;
	r.corner.y = all.corner.y + y0;
	r.extent.width = x1 - x0;
	r.extent.height = y1 - y0;
	SetContextClipRect (&r);
	t.origin.x -= x0;
	t.origin.y += dy - y0;
	DrawStamp (&t);
	SetContextClipRect (&all);
}

void
ste_radar_stamp (STAMP *s)
{
	RECT r;
	if (!STE_L200)
	{
		DrawStamp (s);
		return;
	}
	r.corner.x = s->origin.x - 1;
	r.corner.y = s->origin.y - RADAR_GAP;
	r.extent.width = RADAR_WIDTH + 2;
	r.extent.height = RADAR_HEIGHT + RADAR_GAP;
	{	/* (stage 96) the name's 11 rows in grey: only the upper
		 * RADAR_GAP of them are above the radar's place, where the
		 * callers clear; the name is letters with holes between, so the
		 * second line of the last one stayed under the next */
		RECT g = r;
		Color old;
		g.extent.height = RADAR_GAP + RADAR_NAME_ROWS;
		old = SetContextForeGroundColor (
				BUILD_COLOR (MAKE_RGB15 (0x0A, 0x0A, 0x0A), 0x08));
		DrawFilledRectangle (&g);
		SetContextForeGroundColor (old);
	}
	ste_part_stamp (s, &r, RADAR_NAME_ROWS);
}

/* the struts' rows every other one, the gaps round the landers' row (28);
 * below the hull the picture is black where the figures go */
STE_CUT ste_cut_outfit = {
	41, 43, 45, 47, 61, 62, 63, 64, 81, 82, 83, 84,
	101, 103, 105, 107, 109, 111, 113, 115,
	151, 153, 155, 157, 159, 161, 163, 165, CUT_END };

STE_CUT ste_cut_samatra = { 15, 20, 25, 31, 37, 43, 49, 55, 61, 67, 73, 79,
	85, 91, 97, 102, 106, 110, 113, 115, CUT_END };
