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

/* background starfield - used to generate agalaxy.asm */

#include "element.h"
#include "globdata.h"
#include "init.h"
#include "process.h"
#include "units.h"
#include "options.h"
#include "libs/compiler.h"
#include "libs/gfxlib.h"
#include "libs/graphics/gfx_common.h"
#include "libs/graphics/drawable.h"
#include "libs/mathlib.h"
#include "libs/log.h"
#ifdef __ATARI__
#include "atari/atari.h"
#endif

extern COUNT zoom_out;
extern PRIM_LINKS DisplayLinks;


#define BIG_STAR_COUNT 30
#define MED_STAR_COUNT 60
#define SML_STAR_COUNT 90
#define NUM_STARS (BIG_STAR_COUNT \
			+ MED_STAR_COUNT \
			+ SML_STAR_COUNT)

POINT SpaceOrg;
static POINT log_star_array[NUM_STARS];
const COUNT ste_star_last = NUM_STARS - 1;
		/* (stage 94) the stars are the display list's first primitives, this
		 * one to 0 (process.c ste_fit_prims) */



#define NUM_STAR_PLANES 3

typedef struct
{
	COUNT min_star_index;
	COUNT num_stars;
	POINT *star_array;
	POINT *pmin_star;
	POINT *plast_star;
} STAR_BLOCK;

STAR_BLOCK StarBlock[NUM_STAR_PLANES] =
{
	{
		0, BIG_STAR_COUNT,
		&log_star_array[0],
		NULL, NULL,
	},
	{
		0, MED_STAR_COUNT,
		&log_star_array[BIG_STAR_COUNT],
		NULL, NULL,
	},
	{
		0, SML_STAR_COUNT,
		&log_star_array[BIG_STAR_COUNT + MED_STAR_COUNT],
		NULL, NULL,
	},
};

#ifdef __ATARI__
/* Battle (stepped zoom): stars stay put, each layer keeps a scroll offset
 * (O(1) per frame instead of moving 180 stars); star_project2 applies it.
 * The results are the same positions WrapStarBlock + WRAP_VAL give. */
static SIZE star_offx[3], star_offy[3];
static BOOLEAN stars_lazy;

static const POINT *
star_eff (const POINT *pt, int plane)
{	/* a star's position with its layer's offset */
	static POINT e;
	if (!stars_lazy)
		return pt;
	e.x = (pt->x + star_offx[plane]) & ((LOG_SPACE_WIDTH << plane) - 1);
	e.y = (COUNT) pt->y + (COUNT) star_offy[plane];
	if ((COUNT) e.y >= (COUNT) (LOG_SPACE_HEIGHT << plane))
		e.y -= LOG_SPACE_HEIGHT << plane;
	return &e;
}

static void SortStarBlock (STAR_BLOCK *pStarBlock);

/* (stage 42) hyperspace keeps the layer offsets too (stage 41: only the
 * battle did; WrapStarBlock and star_project moved all 180 stars, ~11 %
 * of a hyperspace frame). NOHQSTARS.TST: stage 41's way. */
static int hq_lazy = -1;
static int ste_noframeptr;	/* NOFRAMEPTR.TST: GetFrameIndex a star */
static int ste_tw_pending, ste_tw_defer = -1;	/* (stage 51) twinkles not yet made */
extern int atari_norender;

/* (stage 51) the big and medium stars' twinkle, k frames on (k single
 * steps of hyperspace's twinkle: the next of a star's 32 frames) */
static void
ste_tw_steps (int k)
{
	FRAME f0 = stars_in_space - GetFrameIndex (stars_in_space);
	FRAME f25 = f0 + 25, f57 = f0 + 57, f89 = f0 + 89;
	PRIMITIVE *pprim = DisplayArray;
	COUNT i;
	/* (stage 78) k steps at once (agame.s atw_steps): a big star's frame
	 * is one of the 32 from 58, a medium one's of those from 26, and k
	 * steps of the cycle are frame + k, less 32 when past its end (k <=
	 * 32). A star outside its 32 (never in practice), and the rest after
	 * it: the steps one by one below. NOTWJUMP.TST: all one by one */
	static signed char tw_nojump = -1;
	extern long atw_steps (PRIMITIVE *p, long n, const void *b,
			const void *e, long kb);
	if (tw_nojump < 0)
		tw_nojump = atari_test_flag ("NOTWJUMP.TST");
	if (!tw_nojump && k > 0 && k <= 32)
	{
		long kb = (const char *) (f0 + k) - (const char *) f0, d;
		d = atw_steps (pprim, BIG_STAR_COUNT, f0 + 58, f0 + 90, kb);
		if (d == BIG_STAR_COUNT)
		{
			pprim += d;
			d = atw_steps (pprim, MED_STAR_COUNT, f0 + 26, f0 + 58, kb);
			if (d == MED_STAR_COUNT)
				return;
			pprim += d;
			i = MED_STAR_COUNT - d;
		}
		else
		{
			pprim += d;
			i = BIG_STAR_COUNT + MED_STAR_COUNT - d;
		}
	}
	else
		i = BIG_STAR_COUNT + MED_STAR_COUNT;
	for (; i > 0; --i, ++pprim)
	{
		FRAME f = pprim->Object.Stamp.frame;
		int j;
		for (j = k; j > 0; j--)
			if (f != f25 && f != f57 && f != f89)
				f++;
			else
				f -= 31;
		pprim->Object.Stamp.frame = f;
	}
}
static FRAME hq_known;	/* the drawable the margins are for */

static void
hq_margins (const COUNT *frame_ofs)
{	/* the big and medium stars' frames: 32 from frame_ofs[k] each */
	int k, i;
	if (hq_known == stars_in_space)
		return;
	hq_known = stars_in_space;
	for (k = 0; k < 3; k++)
		atari_stars.margin[k] = 0;
	for (k = 0; k < 2; k++)
		for (i = 0; i < 32; i++)
		{
			FRAME f = SetAbsFrameIndex (stars_in_space, frame_ofs[k] + i);
			short m = 0, v;
			if (!f)
				continue;
			v = f->HotSpot.x; if (v > m) m = v;
			v = f->Bounds.width - 1 - f->HotSpot.x; if (v > m) m = v;
			v = f->HotSpot.y; if (v > m) m = v;
			v = f->Bounds.height - 1 - f->HotSpot.y; if (v > m) m = v;
			if (m > atari_stars.margin[k])
				atari_stars.margin[k] = m;
		}
}

/* Fast battle stars (see atari.h): the layers sorted by x, rebuilt when
 * the star positions themselves change (InitGalaxy, stars_bake). */
struct atari_starfield atari_stars;
static struct atari_star star_sorted[NUM_STARS + 3];
static unsigned char star_bucket[3][257];
static BOOLEAN star_sort_dirty = TRUE;
static int fast_stars = -1;		/* off with NOSTARS.TST */
static int star_known;			/* layers with a recorded projection */
extern void star_project2 (POINT *, PRIMITIVE *, long, long,
		long, long, long, long, long, long);

static void
stars_sort (void)
{
	int pl, i, j, k, base = 0;
	static const COUNT cnt[3] = { BIG_STAR_COUNT, MED_STAR_COUNT,
			SML_STAR_COUNT };
	for (pl = 0; pl < 3; base += cnt[pl], pl++)
	{
		struct atari_star *a = &star_sorted[base + pl];
		struct atari_star_layer *L = &atari_stars.l[pl];
		const POINT *p = &log_star_array[base];
		long W = (long) LOG_SPACE_WIDTH << pl;
		unsigned short mask = W - 1, h = LOG_SPACE_HEIGHT << pl;
		int sh = 0;
		L->yok = 1;
		for (i = 0; i < cnt[pl]; i++)
		{	/* insertion sort by u (stable) */
			struct atari_star t;
			t.u = p[i].x & mask;
			t.y = p[i].y;
			t.prim = base + i;
			t.pad = 0;
			if ((unsigned short) t.y >= h)
				L->yok = 0;
			for (j = i; j > 0 && a[j - 1].u > t.u; j--)
				a[j] = a[j - 1];
			a[j] = t;
		}
		a[cnt[pl]].u = 0xffff;	/* sentinel for astars_layer */
		while ((W >> sh) > 256)
			sh++;
		for (k = 0, i = 0; k <= 256; k++)
		{
			while (i < cnt[pl] && a[i].u < ((long) k << sh))
				i++;
			star_bucket[pl][k] = i;
		}
		L->s = a;
		L->raw = (const short *) p;
		L->bucket = star_bucket[pl];
		L->bshift = sh;
		L->n = cnt[pl];
		L->xmask = mask;
		L->h = h;
		L->prim0 = base;
	}
	atari_stars.base = DisplayArray;
	atari_stars.last = NUM_STARS - 1;
	star_sort_dirty = FALSE;
}

/* put every star primitive where the last projection says (they are only
 * kept current for the fast DrawBatch path otherwise) */
void
atari_stars_flush (void)
{
	int pl;
	if (!atari_stars.valid)
		return;
	for (pl = 0; pl < 3; pl++)
	{
		struct atari_star_layer *L = &atari_stars.l[pl];
		star_project2 ((POINT *) L->raw, &DisplayArray[L->prim0], L->n,
				L->xmask, L->h, (COUNT) L->offx, (COUNT) L->offy,
				L->dx, L->dy, L->r);
	}
}

static void
stars_bake (void)
{	/* fold the offsets into the stars again (for WrapStarBlock) */
	int pl, i;
	atari_stars_flush ();
	atari_stars.valid = 0;
	star_known = 0;
	star_sort_dirty = TRUE;
	if (!stars_lazy)
		return;
	for (pl = 0; pl < 3; pl++)
	{
		POINT *p = StarBlock[pl].star_array;
		for (i = 0; i < StarBlock[pl].num_stars; i++, p++)
			*p = *star_eff (p, pl);
		star_offx[pl] = star_offy[pl] = 0;
	}
	stars_lazy = FALSE;
	for (pl = 0; pl < 3; pl++)
		SortStarBlock (&StarBlock[pl]);
}
#endif

static void
SortStarBlock (STAR_BLOCK *pStarBlock)
{
	COUNT i;

	for (i = 0; i < pStarBlock->num_stars; ++i)
	{
		COUNT j;

		for (j = pStarBlock->num_stars - 1; j > i; --j)
		{
			if (pStarBlock->star_array[i].y > pStarBlock->star_array[j].y)
			{
				POINT temp;

				temp = pStarBlock->star_array[i];
				pStarBlock->star_array[i] = pStarBlock->star_array[j];
				pStarBlock->star_array[j] = temp;
			}
		}
	}

	pStarBlock->min_star_index = 0;
	pStarBlock->pmin_star = &pStarBlock->star_array[0];
	pStarBlock->plast_star =
			&pStarBlock->star_array[pStarBlock->num_stars - 1];
}

static void
WrapStarBlock (SIZE plane, SIZE dx, SIZE dy)
{
	COUNT i;
	POINT *ppt;
	SIZE offs_y;
	COUNT num_stars;
	STAR_BLOCK *pStarBlock;

	pStarBlock = &StarBlock[plane];

	i = pStarBlock->min_star_index;
	ppt = pStarBlock->pmin_star;
	num_stars = pStarBlock->num_stars;
	if (dy < 0)
	{
		COUNT first;

		first = i;

		dy = -dy;
		offs_y = (LOG_SPACE_HEIGHT << plane) - dy;

		while (ppt->y < dy)
		{
			ppt->y += offs_y;
			ppt->x += dx;
			if (++i < num_stars)
				++ppt;
			else
			{
				i = 0;
				ppt = &pStarBlock->star_array[0];
			}

			if (i == first)
				return;
		}
		pStarBlock->min_star_index = i;
		pStarBlock->pmin_star = ppt;

		if (first <= i)
		{
			i = num_stars - i;
			do
			{
				ppt->y -= dy;
				ppt->x += dx;
				++ppt;
			} while (--i);
			ppt = &pStarBlock->star_array[0];
		}

		if (first > i)
		{
			i = first - i;
			do
			{
				ppt->y -= dy;
				ppt->x += dx;
				++ppt;
			} while (--i);
		}
	}
	else
	{
		COUNT last;

		--ppt;
		if (i-- == 0)
		{
			i = num_stars - 1;
			ppt = pStarBlock->plast_star;
		}

		last = i;

		if (dy > 0)
		{
			offs_y = (LOG_SPACE_HEIGHT << plane) - dy;

			while (ppt->y >= offs_y)
			{
				ppt->y -= offs_y;
				ppt->x += dx;
				if (i-- > 0)
					--ppt;
				else
				{
					i = num_stars - 1;
					ppt = pStarBlock->plast_star;
				}

				if (i == last)
					return;
			}

			pStarBlock->pmin_star = ppt + 1;
			if ((pStarBlock->min_star_index = i + 1) == num_stars)
			{
				pStarBlock->min_star_index = 0;
				pStarBlock->pmin_star = &pStarBlock->star_array[0];
			}
		}

		if (last >= i)
		{
			++i;
			do
			{
				ppt->y += dy;
				ppt->x += dx;
				--ppt;
			} while (--i);
			i = num_stars - 1;
			ppt = pStarBlock->plast_star;
		}

		if (last < i)
		{
			i = i - last;
			do
			{
				ppt->y += dy;
				ppt->x += dx;
				--ppt;
			} while (--i);
		}
	}
}

void
InitGalaxy (void)
{
	COUNT i, factor;
	POINT *ppt;
	PRIM_LINKS Links;

	log_add (log_Debug, "InitGalaxy(): transition_width = %d, "
			"transition_height = %d",
			TRANSITION_WIDTH, TRANSITION_HEIGHT);

	Links = MakeLinks (END_OF_LIST, END_OF_LIST);
	factor = ONE_SHIFT + MAX_REDUCTION + (BACKGROUND_SHIFT - 3);
	for (i = 0, ppt = log_star_array; i < NUM_STARS; ++i, ++ppt)
	{
		COUNT p;

		p = AllocDisplayPrim ();

		if (i == BIG_STAR_COUNT || i == BIG_STAR_COUNT + MED_STAR_COUNT)
			++factor;

		ppt->x = (COORD)((UWORD)TFB_Random () % SPACE_WIDTH) << factor;
		ppt->y = (COORD)((UWORD)TFB_Random () % LOGIC_SPACE_HEIGHT) << factor;

		if (i < BIG_STAR_COUNT + MED_STAR_COUNT)
		{
			SetPrimType (&DisplayArray[p], STAMP_PRIM);
			SetPrimColor (&DisplayArray[p],
					BUILD_COLOR (MAKE_RGB15 (0x0B, 0x0B, 0x1F), 0x09));
			DisplayArray[p].Object.Stamp.frame = stars_in_space;
		}
		else
		{
			SetPrimType (&DisplayArray[p], POINT_PRIM);
			if (!inHQSpace ())
				SetPrimColor (&DisplayArray[p],
						BUILD_COLOR (MAKE_RGB15 (0x15, 0x15, 0x15), 0x07));
			else if (GET_GAME_STATE (ARILOU_SPACE_SIDE) <= 1)
				SetPrimColor (&DisplayArray[p],
						BUILD_COLOR (MAKE_RGB15 (0x14, 0x00, 0x00), 0x8C));
			else
				SetPrimColor (&DisplayArray[p],
						BUILD_COLOR (MAKE_RGB15 (0x00, 0x0E, 0x00), 0x8C));
		}

		InsertPrim (&Links, p, GetPredLink (Links));
	}

	SortStarBlock (&StarBlock[0]);
	SortStarBlock (&StarBlock[1]);
	SortStarBlock (&StarBlock[2]);
#ifdef __ATARI__
	star_offx[0] = star_offx[1] = star_offx[2] = 0;
	star_offy[0] = star_offy[1] = star_offy[2] = 0;
	stars_lazy = FALSE;
	atari_stars.valid = 0;
	atari_stars.mixed = 0;
	hq_known = NULL;
	star_known = 0;
	star_sort_dirty = TRUE;
#endif
}

static BOOLEAN
CmpMovePoints (const POINT *pt1, const POINT *pt2, SIZE dx, SIZE dy,
			   SIZE reduction)
{
	if (optMeleeScale == TFB_SCALE_STEP)
	{
		return (int)pt1->x != (int)((pt2->x - dx) >> reduction)
			|| (int)pt1->y != (int)((pt2->y - dy) >> reduction);
	}
	else
	{
		return (int)pt1->x != (int)(((pt2->x - dx) << ZOOM_SHIFT) / reduction)
			|| (int)pt1->y != (int)(((pt2->y - dy) << ZOOM_SHIFT) / reduction);
	}
}

void
MoveGalaxy (VIEW_STATE view_state, SIZE dx, SIZE dy)
{
	PRIMITIVE *pprim;
	static const COUNT star_counts[] =
	{
		BIG_STAR_COUNT,
		MED_STAR_COUNT,
		SML_STAR_COUNT
	};
	static const COUNT star_frame_ofs[] = { 32 + 26, 26, 0 };

#ifdef __ATARI__
	if (view_state == VIEW_STABLE && ste_tw_pending && !atari_norender
			&& inHQSpace ())
	{	/* (stage 51) a drawn frame that moves nothing: the twinkles of the
		 * frames not shown before it */
		ste_tw_steps (ste_tw_pending);
		ste_tw_pending = 0;
	}
#endif
	if (view_state != VIEW_STABLE)
	{
		COUNT reduction;
		COUNT i;
		COUNT iss;
		POINT *ppt;
		int wrap_around;

		reduction = zoom_out;

#ifdef __ATARI__
		if (view_state == VIEW_CHANGE)
			ste_tw_pending = 0;	/* (stage 51: the frames are set anew) */
#endif
		if (view_state == VIEW_CHANGE)
		{
			if (inHQSpace ())
			{
				for (iss = 0, pprim = DisplayArray; iss < 2; ++iss)
				{
					for (i = star_counts[iss]; i > 0; --i, ++pprim)
					{
						pprim->Object.Stamp.frame =	SetAbsFrameIndex (
								stars_in_space,
									(COUNT)(TFB_Random () & 31)
									+ star_frame_ofs[iss]);
					}
				}
			}
			else
			{
				GRAPHICS_PRIM star_object[2];
				FRAME star_frame[2];

				star_frame[0] = IncFrameIndex (stars_in_space);
				star_frame[1] = stars_in_space;
			
				if (optMeleeScale == TFB_SCALE_STEP)
				{	/* on PC, the closest stars are images when zoomed out */
					star_object[0] = STAMP_PRIM;
					if (reduction > 0)
					{
						star_object[1] = POINT_PRIM;
						star_frame[0] = star_frame[1];
					}
					else
					{
						star_object[1] = STAMP_PRIM;
					}
				}
				else
				{	/* on 3DO, the closest stars are pixels when zoomed out */
					star_object[1] = POINT_PRIM;
					if (reduction > (1 << ZOOM_SHIFT))
					{
						star_object[0] = POINT_PRIM;
					}
					else
					{
						star_object[0] = STAMP_PRIM;
					}
				}

				for (iss = 0, pprim = DisplayArray; iss < 2; ++iss)
				{
					for (i = star_counts[iss]; i > 0; --i, ++pprim)
					{
						SetPrimType (pprim, star_object[iss]);
						pprim->Object.Stamp.frame = star_frame[iss];
					}
				}
			}
		}

		if (inHQSpace ())
		{
#ifdef __ATARI__
			/* (stage 42) the next frame of its 32 by the frame pointer
			 * alone: (index - 26) & 31 == 31 only for frames 25, 57, 89
			 * (frames of a drawable are consecutive; GetFrameIndex was a
			 * call a star) */
			/* (stage 51) a frame that will not be shown (Real Time
			 * pacing behind its schedule): the twinkles are counted and
			 * made at the next drawn frame, each star k frames on (the
			 * same frames as k single steps; ~10k cycles a frame not
			 * shown). NOTWDEFER.TST: every frame. */
			if (ste_tw_defer < 0)
			{
				extern int atari_flag_present (const char *);
				ste_tw_defer = !atari_flag_present ("NOTWDEFER.TST");
			}
			if (!ste_noframeptr && atari_norender && ste_tw_defer
					&& ste_tw_pending < 31)
				ste_tw_pending++;
			else if (!ste_noframeptr)
			{
				int k = ste_tw_pending + 1;
				ste_tw_pending = 0;
				ste_tw_steps (k);
			}
			else
#endif
			for (i = BIG_STAR_COUNT + MED_STAR_COUNT, pprim = DisplayArray;
					i > 0; --i, ++pprim)
			{
				COUNT base_index;

				base_index = GetFrameIndex (pprim->Object.Stamp.frame) - 26;
#ifdef __ATARI__
				/* the next frame of its 32, without SetAbsFrameIndex's
				 * divide (frames of a drawable are consecutive) */
				if ((base_index & 31) != 31)
					pprim->Object.Stamp.frame++;
				else
					pprim->Object.Stamp.frame -= 31;
#else
				pprim->Object.Stamp.frame =
						SetAbsFrameIndex (pprim->Object.Stamp.frame,
						((base_index & ~31) + ((base_index + 1) & 31)) + 26);
#endif
			}

			dx <<= 3;
			dy <<= 3;
		}

#ifdef __ATARI__
		if (hq_lazy < 0)
		{
			hq_lazy = !atari_test_flag ("NOHQSTARS.TST");
			ste_noframeptr = atari_test_flag ("NOFRAMEPTR.TST");
		}
		if (optMeleeScale == TFB_SCALE_STEP && (hq_lazy || !inHQSpace ()))
		{
			if (inHQSpace ())
				hq_margins (star_frame_ofs);
			atari_stars.mixed = inHQSpace ();
			int pl;
			for (pl = 0; pl < 3; pl++)
			{
				int h = LOG_SPACE_HEIGHT << pl, oy;
				star_offx[pl] = (star_offx[pl] + dx)
						& ((LOG_SPACE_WIDTH << pl) - 1);
				oy = star_offy[pl] + dy;
				while (oy < 0)
					oy += h;
				while (oy >= h)
					oy -= h;
				star_offy[pl] = oy;
			}
			stars_lazy = TRUE;
		}
		else
		{
			stars_bake ();
#endif
		WrapStarBlock (2, dx, dy);
		WrapStarBlock (1, dx, dy);
		WrapStarBlock (0, dx, dy);
#ifdef __ATARI__
		}
#endif

		if (!inHQSpace ())
		{
			dx = SpaceOrg.x;
			dy = SpaceOrg.y;
			if (optMeleeScale == TFB_SCALE_STEP)
				reduction += ONE_SHIFT;
			else
				reduction <<= ONE_SHIFT;
		}
		else
		{
			dx = (COORD)(LOG_SPACE_WIDTH >> 1)
					- (LOG_SPACE_WIDTH >> ((MAX_REDUCTION + 1)
					- MAX_VIS_REDUCTION));
			dy = (COORD)(LOG_SPACE_HEIGHT >> 1)
					- ((SPACE_HEIGHT >> 1) << (ONE_SHIFT
					+ MAX_VIS_REDUCTION));
			if (optMeleeScale == TFB_SCALE_STEP)
				reduction = MAX_VIS_REDUCTION + ONE_SHIFT;
			else
				reduction = MAX_ZOOM_OUT << ONE_SHIFT;
		}

		ppt = log_star_array;
#ifdef __ATARI__
		{	/* Real Time mode, frame not drawn: no need to place the stars;
			 * the next drawn frame places all of them */
			extern int atari_norender;
			static BOOLEAN stars_unplaced;
			if (stars_lazy && atari_norender)
			{
				stars_unplaced = TRUE;
				goto stars_done;
			}
			if (stars_unplaced)
			{
				stars_unplaced = FALSE;
				view_state = VIEW_CHANGE;	/* (the loop below only) */
			}
		}
#endif
		for (iss = 0, pprim = DisplayArray, wrap_around = LOG_SPACE_WIDTH;
				iss < 3 && 
				(view_state == VIEW_CHANGE || CmpMovePoints (
#ifdef __ATARI__
					&pprim->Object.Point, star_eff (ppt, iss), dx, dy, reduction));
#else
					&pprim->Object.Point, ppt, dx, dy, reduction));
#endif
				++iss, wrap_around <<= 1, dx <<= 1, dy <<= 1)
		{
#ifdef __ATARI__
			if (stars_lazy)
			{
				if (fast_stars < 0)
					fast_stars = !atari_test_flag ("NOSTARS.TST");
				if (fast_stars)
				{	/* record the layer's projection; once all three are
					 * known, only the first star (MoveGalaxy compares it)
					 * is placed here and DrawBatch places the visible ones */
					struct atari_star_layer *L = &atari_stars.l[iss];
					if (star_sort_dirty)
						stars_sort ();
					L->offx = star_offx[iss];
					L->offy = star_offy[iss];
					L->dx = dx;
					L->dy = dy;
					L->r = reduction;
					star_known |= 1 << iss;
				}
				star_project2 (ppt, pprim,
						atari_stars.valid ? 1 : star_counts[iss],
						(LOG_SPACE_WIDTH << iss) - 1, LOG_SPACE_HEIGHT << iss,
						(COUNT) star_offx[iss], (COUNT) star_offy[iss],
						dx, dy, reduction);
				if (star_known == 7)
					atari_stars.valid = 1;
				pprim += star_counts[iss];
				ppt += star_counts[iss];
			}
			else if (optMeleeScale == TFB_SCALE_STEP)
			{	/* the same loop in assembler (atari/ablit.s) */
				extern void star_project (POINT *, PRIMITIVE *, long, long,
						long, long, long);
				static int chk = -1;
				POINT cpt[SML_STAR_COUNT], cpr[SML_STAR_COUNT];
				if (chk < 0)
					chk = atari_test_flag ("CHKPT.TST");
				if (chk)
				{	/* reference: the C loop on copies */
					for (i = 0; i < star_counts[iss]; i++)
					{
						cpt[i] = ppt[i];
						cpt[i].x = WRAP_VAL (cpt[i].x, wrap_around);
						cpr[i].x = (cpt[i].x - dx) >> reduction;
						cpr[i].y = (cpt[i].y - dy) >> reduction;
					}
				}
				star_project (ppt, pprim, star_counts[iss], wrap_around,
						dx, dy, reduction);
				if (chk)
					for (i = 0; i < star_counts[iss]; i++)
						if (cpt[i].x != ppt[i].x
								|| cpr[i].x != pprim[i].Object.Point.x
								|| cpr[i].y != pprim[i].Object.Point.y)
						{
							log_add (log_Warning, "star_project mismatch %d", i);
							break;
						}
				pprim += star_counts[iss];
				ppt += star_counts[iss];
			}
			else
#endif
			for (i = star_counts[iss]; i > 0; --i, ++pprim, ++ppt)
			{
				// ppt->x &= (LOG_SPACE_WIDTH - 1);
				ppt->x = WRAP_VAL (ppt->x, wrap_around);
				if (optMeleeScale == TFB_SCALE_STEP)
				{
					pprim->Object.Point.x = (ppt->x - dx) >> reduction;
					pprim->Object.Point.y = (ppt->y - dy) >> reduction;
				}
				else
				{
					pprim->Object.Point.x = ((ppt->x - dx) << ZOOM_SHIFT)
							/ reduction;
					pprim->Object.Point.y = ((ppt->y - dy) << ZOOM_SHIFT)
							/ reduction;
				}
			}
			if (optMeleeScale == TFB_SCALE_STEP)
				++reduction;
			else
				reduction <<= 1;
		}
	}

#ifdef __ATARI__
stars_done:
#endif
	DisplayLinks = MakeLinks (NUM_STARS - 1, 0);
#ifdef __ATARI__
	/* stage 14: the list ends at star 0 until an element is appended.
	 * UQM left star 0's succ as last frame's first element: a frame that
	 * appends no element (s02_melee frame 15389, as on the PC) drew the
	 * old chain - primitives freed since, one with a freed ship's frame
	 * (bus error). The PC survives it by luck. */
	SetPrimLinks (&DisplayArray[0], GetPredLink (GetPrimLinks (
			&DisplayArray[0])), END_OF_LIST);
#endif
}
