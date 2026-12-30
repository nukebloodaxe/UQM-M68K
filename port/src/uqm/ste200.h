/*
 * UQM-M68K - The Ur-Quan Masters for the Atari STE
 * Copyright (C) 2026 Nuke Bloodaxe
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version. See the file COPYING.
 */
/* ste200.h - (stage 94) the 200-line layout: full-height pictures made for
 * the 240-line one, drawn without some of their rows */
#ifndef UQM_STE200_H_
#define UQM_STE200_H_

#include "units.h"
#include "libs/gfxlib.h"

/* a table of the rows left out: ascending, ended by CUT_END; rows are the
 * context's as in the 240-line layout */
#define CUT_END 255
typedef const unsigned char STE_CUT[];

/* where row y goes (at 240 lines: y) */
extern COORD ste_cut_y (const unsigned char *cut, COORD y);
/* DrawStamp without the rows (at 240 lines: DrawStamp) */
extern void ste_cut_stamp (STAMP *s, const unsigned char *cut);

/* (stage 96) the same, for one drawn again and again in new colours */
extern void ste_cut_cycle (STAMP *s, const unsigned char *cut);

/* DrawStamp of the part that lands in dst, dy lines lower */
extern void ste_part_stamp (STAMP *s, const RECT *dst, COORD dy);

/* DrawStamp of a picture for the radar's place, whose name is in the 11
 * lines above it: at 200 lines 6 lines lower (the date's box is there) and
 * its last 6 left out */
extern void ste_radar_stamp (STAMP *s);
/* (stage 96) the rows of the radar's place under the name, not the picture:
 * grey, and out of the selection's flash */
#define RADAR_NAME_ROWS (STE_L200 ? 6 : 0)

extern STE_CUT ste_cut_samatra;	/* its panel in the last battle, the
			 * upper half of the status window: every sixth row */
extern STE_CUT ste_cut_outfit;	/* the outfit's flagship, both views */
#define OUTFIT_Y(y) ste_cut_y (ste_cut_outfit, y)

#endif
