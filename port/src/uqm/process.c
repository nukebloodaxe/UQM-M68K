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

#include "process.h"
#ifdef __ATARI__
#include "atari/atari.h"
#endif
#include "autoplay.h"

#include "races.h"
#include "collide.h"
#include "options.h"
#include "settings.h"
#include "setup.h"
#include "sounds.h"
#include "hyper.h"
#include "element.h"
#include "battle.h"
#include "weapon.h"
#include "libs/graphics/drawable.h"
#include "libs/graphics/drawcmd.h"
#include "libs/graphics/gfx_common.h"
#include "libs/log.h"
#include "libs/misc.h"


//#define DEBUG_PROCESS

#ifdef __ATARI__
/* SetEquFrameIndex without the call and (nearly always) without the
 * modulo: the same frame when it is already one of dst's drawable, else
 * that drawable's frame of the same index */
static inline FRAME
equ_frame (FRAME dst, FRAME src)
{
	DRAWABLE_DESC *d;
	UWORD i;
	if (!dst || !src)
		return 0;
	d = dst->parent;
	i = src->Index;
	if (i > d->MaxIndex)
		i = (UWORD) (i % (UWORD) (d->MaxIndex + 1));
	else if (src->parent == d)
		return src;
	return &d->Frame[i];
}
#define SetEquFrameIndex(d, s) equ_frame (d, s)
#ifndef VELOCITY_REMAINDER
#define VELOCITY_REMAINDER(v) ((v)&(VELOCITY_SCALE-1))
#endif

/* InsertPrim (&DisplayLinks, index, END_OF_LIST): append to the list */
extern PRIM_LINKS DisplayLinks;
static inline void
append_prim (PRIMITIVE *prim, COUNT index)
{
	COUNT tail = GetSuccLink (DisplayLinks);
	if (tail == END_OF_LIST)
		DisplayLinks = MakeLinks (index, index);
	else
	{
		PRIMITIVE *t = &DisplayArray[tail];
		DisplayLinks = MakeLinks (GetPredLink (DisplayLinks), index);
		SetPrimLinks (t, GetPredLink (GetPrimLinks (t)), index);
	}
	SetPrimLinks (prim, tail, END_OF_LIST);
}
extern void atari_cull_note (unsigned short index);

/* alogic.s: the loop body of PostProcessQueue for ordinary elements */
struct apost_job
{
	SIZE scroll_x, scroll_y, view, reduction, zoom, org_x, org_y, w, h,
			cull, cx0, cy0, cx1, cy1;
};
extern ELEMENT *apost (ELEMENT *e, const struct apost_job *j);
extern ELEMENT *apreq (ELEMENT *e, HELEMENT *pnext);
void PreProcess (ELEMENT *ElementPtr);
ELEMENT_FLAGS ProcessCollisions (HELEMENT hSuccElement, ELEMENT *ElementPtr,
		TIME_VALUE min_time, ELEMENT_FLAGS process_flags);
_Static_assert (offsetof (ELEMENT, preprocess_func) == 8
		&& offsetof (ELEMENT, velocity.vector) == 38
		&& offsetof (ELEMENT, velocity.fract) == 42
		&& offsetof (ELEMENT, velocity.error) == 46
		&& offsetof (ELEMENT, velocity.incr) == 50
		&& VELOCITY_SHIFT == 5 && MAX_TIME_VALUE == 0x101
		&& PLAYER_SHIP == 4 && IGNORE_VELOCITY == 0x2000
		&& CHANGING == 0x20 && sizeof (TIME_VALUE) <= 4
		&& NUM_PRIMS == 7 && LINE_PRIM == 3 && STAMPFILL_PRIM == 2,
		"layouts (apreq, alogic.s)");
extern int atari_flag_present (const char *name);
_Static_assert (offsetof (ELEMENT, postprocess_func) == 12
		&& offsetof (ELEMENT, PrimIndex) == 68
		&& offsetof (ELEMENT, current) == 70
		&& offsetof (ELEMENT, next) == 82
		&& offsetof (ELEMENT, next.image.frame) == 86
		&& offsetof (ELEMENT, next.image.farray) == 90
		&& sizeof (STATE) == 12 && sizeof (FRAME_DESC) == 20
		&& offsetof (FRAME_DESC, Index) == 2
		&& offsetof (FRAME_DESC, parent) == 16
		&& offsetof (DRAWABLE_DESC, MaxIndex) == 2
		&& offsetof (DRAWABLE_DESC, Frame) == 4
		&& sizeof (PRIMITIVE) == 24 && STAMP_PRIM == 1
		&& offsetof (PRIMITIVE, Object.Stamp.frame) == 14
		&& PRE_PROCESS == 0x800 && POST_PROCESS == 0x1000
		&& DISAPPEARING == 0x10 && (APPEARING | CHANGING) == 0x28
		&& DEFY_PHYSICS == 0x200 && VIEW_STABLE == 0 && VIEW_CHANGE == 2
		&& ONE_SHIFT == 2 && sizeof (DisplayLinks) == 4,
		"layouts (apost, alogic.s)");
#endif

COUNT DisplayFreeList;
PRIMITIVE DisplayArray[MAX_DISPLAY_PRIMS];
extern POINT SpaceOrg;

SIZE zoom_out = 1 << ZOOM_SHIFT;
static SIZE opt_max_zoom_out;

#if 0
static inline void
CALC_ZOOM_STUFF (COUNT* idx, COUNT* sc)
{
	int i, z;

	z = 1 << ZOOM_SHIFT;
	for (i = 0; (z <<= 1) <= zoom_out; i++)
		;
	*idx = i;
	*sc = ((1 << i) << (ZOOM_SHIFT + 8)) / zoom_out;
}
#else
static inline void
CALC_ZOOM_STUFF (COUNT* idx, COUNT* sc)
{
	int i;

	if (zoom_out < 2 << ZOOM_SHIFT)
		i = 0;
	else if (zoom_out < 4 << ZOOM_SHIFT)
		i = 1;
	else
		i = 2;
	*idx = i;
	*sc = (1 << (i + ZOOM_SHIFT + 8)) / zoom_out;
}
#endif

HELEMENT
AllocElement (void)
{
	HELEMENT hElement;

	hElement = AllocLink (&disp_q);
	if (hElement)
	{
		ELEMENT *ElementPtr;

		LockElement (hElement, &ElementPtr);
		memset (ElementPtr, 0, sizeof (*ElementPtr));
		ElementPtr->PrimIndex = AllocDisplayPrim ();
		if (ElementPtr->PrimIndex == END_OF_LIST)
		{
			log_add (log_Error, "AllocElement: Out of display prims!");
			explode ();
		}
		SetPrimType (&DisplayArray[ElementPtr->PrimIndex], NO_PRIM);
		UnlockElement (hElement);
	}

	return (hElement);
}

void
FreeElement (HELEMENT hElement)
{
	if (hElement)
	{
		ELEMENT *ElementPtr;

		LockElement (hElement, &ElementPtr);
		if (autoplay_on)
			autoplay_freeprim (ElementPtr, __builtin_return_address (0));
		FreeDisplayPrim (ElementPtr->PrimIndex);
		UnlockElement (hElement);

		FreeLink (&disp_q, hElement);
	}
}

void
SetUpElement (ELEMENT *ElementPtr)
{
	ElementPtr->next = ElementPtr->current;
	if (CollidingElement (ElementPtr))
	{
		InitIntersectStartPoint (ElementPtr);
		InitIntersectEndPoint (ElementPtr);
		InitIntersectFrame (ElementPtr);
	}
}

#ifndef __ATARI__
static
#endif
void	/* (apreq, alogic.s, calls it for the unusual cases) */
PreProcess (ELEMENT *ElementPtr)
{
	ELEMENT_FLAGS state_flags;
#ifdef __ATARI__
	{	/* (stage 81) anything may change: bp_build again */
		extern long atari_bp_gen;
		atari_bp_gen++;
	}
#endif

	if (ElementPtr->life_span == 0)
	{
		if (ElementPtr->pParent) /* untarget this dead element */
			Untarget (ElementPtr);

		ElementPtr->state_flags |= DISAPPEARING;
		if (ElementPtr->death_func)
			(*ElementPtr->death_func) (ElementPtr);
	}

	state_flags = ElementPtr->state_flags;
	if (!(state_flags & DISAPPEARING))
	{
		if (state_flags & APPEARING)
		{
			SetUpElement (ElementPtr);

			if (state_flags & PLAYER_SHIP)
				state_flags &= ~APPEARING; /* want to preprocess ship */
		}

		if (ElementPtr->preprocess_func && !(state_flags & APPEARING))
		{
			(*ElementPtr->preprocess_func) (ElementPtr);

			state_flags = ElementPtr->state_flags;
			if ((state_flags & CHANGING) && CollidingElement (ElementPtr))
				InitIntersectFrame (ElementPtr);
		}

		if (!(state_flags & IGNORE_VELOCITY))
		{
			SIZE delta_x, delta_y;

#ifdef __ATARI__
			{	/* GetNextVelocityComponents (.., 1), in line */
				VELOCITY_DESC *v = &ElementPtr->velocity;
				COUNT e = (COUNT) v->error.width + (COUNT) v->fract.width;
				delta_x = v->vector.width;
				if (e >> VELOCITY_SHIFT)
					delta_x += (SIZE) (SBYTE) LOBYTE (v->incr.width);
				v->error.width = VELOCITY_REMAINDER (e);
				e = (COUNT) v->error.height + (COUNT) v->fract.height;
				delta_y = v->vector.height;
				if (e >> VELOCITY_SHIFT)
					delta_y += (SIZE) (SBYTE) LOBYTE (v->incr.height);
				v->error.height = VELOCITY_REMAINDER (e);
			}
#else
			GetNextVelocityComponents (&ElementPtr->velocity,
					&delta_x, &delta_y, 1);
#endif
			if (delta_x != 0 || delta_y != 0)
			{
				state_flags |= CHANGING;
				ElementPtr->next.location.x += delta_x;
				ElementPtr->next.location.y += delta_y;
			}
		}

		if (CollidingElement (ElementPtr))
			InitIntersectEndPoint (ElementPtr);

		if (state_flags & FINITE_LIFE)
			--ElementPtr->life_span;
	}

	ElementPtr->state_flags = (state_flags & ~(POST_PROCESS | COLLISION))
			| PRE_PROCESS;
}

static void
PostProcess (ELEMENT *ElementPtr)
{
	if (ElementPtr->postprocess_func)
		(*ElementPtr->postprocess_func) (ElementPtr);
	ElementPtr->current = ElementPtr->next;

	if (CollidingElement (ElementPtr))
	{
		InitIntersectStartPoint (ElementPtr);
		InitIntersectEndPoint (ElementPtr);
	}

	ElementPtr->state_flags = (ElementPtr->state_flags
			& ~(PRE_PROCESS | CHANGING | APPEARING))
			| POST_PROCESS;
}

PRIM_LINKS DisplayLinks;

static COUNT
CalcReduction (SIZE dx, SIZE dy)
{
	COUNT next_reduction;

#ifdef KDEBUG
	log_add (log_Debug, "CalcReduction:");
#endif

	if (optMeleeScale == TFB_SCALE_STEP)
	{
		SIZE sdx, sdy;

		if (LOBYTE (GLOBAL (CurrentActivity)) > IN_ENCOUNTER)
			return (0);

		sdx = dx;
		sdy = dy;
		for (next_reduction = MAX_VIS_REDUCTION;
				(dx <<= REDUCTION_SHIFT) <= TRANSITION_WIDTH
				&& (dy <<= REDUCTION_SHIFT) <= TRANSITION_HEIGHT
				&& next_reduction > 0;
				next_reduction -= REDUCTION_SHIFT)
			;

				/* check for "real" zoom in */
		if (next_reduction < zoom_out
				&& zoom_out <= MAX_VIS_REDUCTION)
		{
#define HYSTERESIS_X DISPLAY_TO_WORLD(24)
#define HYSTERESIS_Y DISPLAY_TO_WORLD(20)
		if (((sdx + HYSTERESIS_X)
				<< (MAX_VIS_REDUCTION - next_reduction)) > TRANSITION_WIDTH
				|| ((sdy + HYSTERESIS_Y)
				<< (MAX_VIS_REDUCTION - next_reduction)) > TRANSITION_HEIGHT)
		   /* if we don't zoom in, we want to stay at next+1 */
		   next_reduction += REDUCTION_SHIFT;
		}

		if (next_reduction == 0
				&& LOBYTE (GLOBAL (CurrentActivity)) == IN_LAST_BATTLE)
			next_reduction += REDUCTION_SHIFT;
	}
	else
	{
		if (LOBYTE (GLOBAL (CurrentActivity)) > IN_ENCOUNTER)
			return (1 << ZOOM_SHIFT);
			
		dx = (dx * MAX_ZOOM_OUT) / (LOG_SPACE_WIDTH >> 2);
		if (dx < (1 << ZOOM_SHIFT))
			dx = 1 << ZOOM_SHIFT;
		else if (dx > MAX_ZOOM_OUT)
			dx = MAX_ZOOM_OUT;
			
		dy = (dy * MAX_ZOOM_OUT) / (LOG_SPACE_HEIGHT >> 2);
		if (dy < (1 << ZOOM_SHIFT))
			dy = 1 << ZOOM_SHIFT;
		else if (dy > MAX_ZOOM_OUT)
			dy = MAX_ZOOM_OUT;
			
		if (dy > dx)
			next_reduction = dy;
		else
			next_reduction = dx;

		if (next_reduction < (2 << ZOOM_SHIFT)
				&& LOBYTE (GLOBAL (CurrentActivity)) == IN_LAST_BATTLE)
			next_reduction = (2 << ZOOM_SHIFT);
	}

#ifdef KDEBUG
	log_add (log_Debug, "CalcReduction: exit");
#endif

	return (next_reduction);
}

#ifdef __ATARI__
/* (stage 94) The 200-line layout's view. Hyperspace and a battle at its two
 * near zooms show 200 of the 240 lines, the battle zooming out as soon as
 * a ship would leave them (TRANSITION_HEIGHT). At the far zoom two ships
 * can be the 240 lines apart, and interplanetary space is what it is: both
 * are drawn with their lines squeezed into the window's, just before the
 * display list is drawn - the list keeps its own coordinates (a still
 * view's are not made again), so they are put back after it. */
static BOOLEAN
ste_fit_on (SIZE zoom)
{
	BYTE act = LOBYTE (GLOBAL (CurrentActivity));
	return STE_L200 && (act == IN_INTERPLANETARY
			|| (act <= IN_ENCOUNTER && zoom == MAX_VIS_REDUCTION));
}

static COORD ste_fit_sv[MAX_DISPLAY_PRIMS * 2];
extern void afit (PRIMITIVE *base, long first, COORD *save, long mul,
		long pivot, long centre);	/* (agame.s) */
extern void afit_back (PRIMITIVE *base, long first, const COORD *save);
_Static_assert (offsetof (PRIMITIVE, Object.Point.y) == 12
		&& offsetof (PRIMITIVE, Object.Line.second.y) == 16
		&& LINE_PRIM == 3, "afit (agame.s)");

static void
ste_fit_prims (BOOLEAN back)
{	/* not the stars - the list's first 240 or so (galaxy.c): they are
	 * drawn from their layers, and a star needs no place of its own */
	extern const COUNT ste_star_last;
	COUNT i = GetPredLink (DisplayLinks);
	if (i == ste_star_last
			&& LOBYTE (GLOBAL (CurrentActivity)) != IN_INTERPLANETARY)
		i = GetSuccLink (GetPrimLinks (&DisplayArray[0]));
	if (back)
		afit_back (DisplayArray, i, ste_fit_sv);
	else if (LOBYTE (GLOBAL (CurrentActivity)) == IN_INTERPLANETARY)
		afit (DisplayArray, i, ste_fit_sv, 211, 113, 93);	/* ste_ip_y */
	else
		afit (DisplayArray, i, ste_fit_sv, 213, 0, 0);	/* 240 -> 200 */
}
#endif

static VIEW_STATE
CalcView (POINT *pNewScrollPt, SIZE next_reduction,
		SIZE *pdx, SIZE *pdy, COUNT ships_alive)
{
	SIZE dx, dy;
	VIEW_STATE view_state;

#ifdef KDEBUG
	log_add (log_Debug, "CalcView:");
#endif
	dx = ((COORD)(LOG_SPACE_WIDTH >> 1) - pNewScrollPt->x);
	dy = ((COORD)(LOG_SPACE_HEIGHT >> 1) - pNewScrollPt->y);
	dx = WRAP_DELTA_X (dx);
	dy = WRAP_DELTA_Y (dy);
	if (ships_alive == 1)
	{
#define ORG_JUMP_X ((SIZE)DISPLAY_ALIGN(LOG_SPACE_WIDTH / 75))
#define ORG_JUMP_Y ((SIZE)DISPLAY_ALIGN(LOG_SPACE_HEIGHT / 75))
		if (dx > ORG_JUMP_X)
			dx = ORG_JUMP_X;
		else if (dx < -ORG_JUMP_X)
			dx = -ORG_JUMP_X;
		if (dy > ORG_JUMP_Y)
			dy = ORG_JUMP_Y;
		else if (dy < -ORG_JUMP_Y)
			dy = -ORG_JUMP_Y;
	}

	if ((dx || dy) && inHQSpace ())
		MoveSIS (&dx, &dy);

	if (zoom_out == next_reduction)
		view_state = dx == 0 && dy == 0 && !inHQSpace ()
				? VIEW_STABLE : VIEW_SCROLL;
	else
	{
		if (optMeleeScale == TFB_SCALE_STEP)
		{
			SpaceOrg.x = (COORD)(LOG_SPACE_WIDTH >> 1)
					- (LOG_SPACE_WIDTH >> ((MAX_REDUCTION + 1)
					- next_reduction));
#ifdef __ATARI__
			/* (stage 94) half the view's lines; where the 200-line layout
			 * draws the 240 lines' view squeezed (ste_fit_on), theirs */
			SpaceOrg.y = (COORD)(LOG_SPACE_HEIGHT >> 1)
					- (((ste_fit_on (next_reduction) ? LOGIC_SPACE_HEIGHT
					: SPACE_HEIGHT) >> 1) << (ONE_SHIFT + next_reduction));
#else
			SpaceOrg.y = (COORD)(LOG_SPACE_HEIGHT >> 1)
					- (LOG_SPACE_HEIGHT >> ((MAX_REDUCTION + 1)
					- next_reduction));
#endif
		}
		else
		{
#define ZOOM_JUMP ((1 << ZOOM_SHIFT) >> 3)
			if (ships_alive == 1
					&& zoom_out > next_reduction
					&& zoom_out <= MAX_ZOOM_OUT
					&& zoom_out - next_reduction > ZOOM_JUMP)
				next_reduction = zoom_out - ZOOM_JUMP;
				
			// Always align the origin on a whole pixel to reduce the
			// amount of object positioning jitter
			SpaceOrg.x = DISPLAY_ALIGN((int)(LOG_SPACE_WIDTH >> 1) -
					(LOG_SPACE_WIDTH * next_reduction / (MAX_ZOOM_OUT << 2)));
			SpaceOrg.y = DISPLAY_ALIGN((int)(LOG_SPACE_HEIGHT >> 1) -
					(LOG_SPACE_HEIGHT * next_reduction / (MAX_ZOOM_OUT << 2)));
		}
		zoom_out = next_reduction;
		view_state = VIEW_CHANGE;
	}

	if (LOBYTE (GLOBAL (CurrentActivity)) <= IN_HYPERSPACE)
		MoveGalaxy (view_state, dx, dy);

	*pdx = dx;
	*pdy = dy;

#ifdef KDEBUG
	log_add (log_Debug, "CalcView: exit");
#endif
	return (view_state);
}


#ifdef __ATARI__
#include <stddef.h>
/* alogic.s */
extern ELEMENT *acoll_skip (const ELEMENT *e, ELEMENT *t, long process_flags);
_Static_assert (offsetof (ELEMENT, succ) == 4
		&& offsetof (ELEMENT, state_flags) == 26
		&& offsetof (ELEMENT, life_span) == 28
		&& offsetof (ELEMENT, mass_points) == 32
		&& offsetof (ELEMENT, IntersectControl.EndPoint) == 56
		&& offsetof (ELEMENT, IntersectControl.IntersectStamp.origin) == 60
		&& offsetof (ELEMENT, IntersectControl.IntersectStamp.frame) == 64
		&& offsetof (ELEMENT, pParent) == 94
		&& offsetof (FRAME_DESC, HotSpot) == 4
		&& offsetof (FRAME_DESC, Bounds) == 8
		&& sizeof (HELEMENT) == 4
		&& (NONSOLID | DISAPPEARING) == 0x50 && COLLISION == 0x80
		&& IGNORE_SIMILAR == 0x100 && FINITE_LIFE == 0x400 && APPEARING == 8,
		"ELEMENT layout (alogic.s)");
int atari_noswept;	/* test hook: NOSWEPT.TST */

/* (stage 81) the collision scans' broad phase: PreProcessQueue scans
 * every colliding element against all elements after it (O(n^2)), and
 * acoll_skip walked the whole queue each time - most of it non-solid
 * (ion trails, explosions: the last battle's queue). Once every element
 * is pre-processed (after the first colliding element's scan), the
 * queue's solid elements in their order (bp_v) and, for every element,
 * where in bp_v the solid ones at or after it begin (bp_from, keyed by
 * its slot in the queue's table) let acoll_vec test only those - the
 * same first element acoll_skip finds. Valid until anything may have
 * changed a flag, a box or the queue: atari_bp_gen moves at every
 * PreProcess (C and apre1), at the start of PreProcessQueue, and in
 * ProcessCollisions wherever a pair really touches (the boxes and the
 * collision functions). Only for PreProcessQueue's scans (process_flags
 * PRE_PROCESS). NOBP.TST: acoll_skip as before. */
long atari_bp_gen;
static long bp_built = -1;
static int bp_ok, bp_n, bp_off = -1;
struct bp_ent { ELEMENT *e; short x0, x1; };
static struct bp_ent bp_v[MAX_DISPLAY_ELEMENTS + 1];
static unsigned char bp_from[256];
extern ELEMENT *acoll_vec (const ELEMENT *e, const struct bp_ent *v, long n);
extern long abp_build (ELEMENT *head, const BYTE *tab, unsigned char *from,
		struct bp_ent *v);
_Static_assert (sizeof (ELEMENT) == 102 && MAX_DISPLAY_ELEMENTS <= 255
		&& sizeof (struct bp_ent) == 8 && PRE_PROCESS == (1 << 11),
		"bp_from: a slot's key ((offset >> 1) & 255) is its own while the "
		"element's size / 2 is odd; abp_build");
#define BP_KEY(e) ((unsigned char) (((const BYTE *) (e) - disp_q.pq_tab) >> 1))

/* (a short queue - Super Melee's ~20-30 elements, mostly solid - gains
 * less than the lists cost to make after every collision: there it is
 * left to acoll_skip, the queue's length looked at again a second later) */
#define BP_MIN 32
static int bp_small;

static void
bp_build (void)
{
	long n = abp_build ((ELEMENT *) GetHeadElement (), disp_q.pq_tab,
			bp_from, bp_v);
	bp_built = atari_bp_gen;
	bp_ok = n >= 0;
	bp_n = (int) (n & 0xffff);
	if (bp_ok && (n >> 16) < BP_MIN)
	{
		bp_ok = 0;
		bp_small = 24;	/* (frames) */
	}
}
/* TRUE if the boxes the two objects sweep this frame cannot touch (then
 * DrawablesIntersect would return 0 too); saves its call on a 68000 */
static inline BOOLEAN
swept_apart (const INTERSECT_CONTROL *a, const INTERSECT_CONTROL *b)
{
	FRAME fa = a->IntersectStamp.frame, fb = b->IntersectStamp.frame;
	int s, e, a0, a1, b0, b1;
	if (!fa || !fb)
		return FALSE;
	s = a->IntersectStamp.origin.x; e = a->EndPoint.x;
	if (s > e) { int t = s; s = e; e = t; }
	a0 = s - fa->HotSpot.x; a1 = e - fa->HotSpot.x + fa->Bounds.width;
	s = b->IntersectStamp.origin.x; e = b->EndPoint.x;
	if (s > e) { int t = s; s = e; e = t; }
	b0 = s - fb->HotSpot.x; b1 = e - fb->HotSpot.x + fb->Bounds.width;
	if (a1 < b0 || b1 < a0)		/* one pixel of margin */
		return TRUE;
	s = a->IntersectStamp.origin.y; e = a->EndPoint.y;
	if (s > e) { int t = s; s = e; e = t; }
	a0 = s - fa->HotSpot.y; a1 = e - fa->HotSpot.y + fa->Bounds.height;
	s = b->IntersectStamp.origin.y; e = b->EndPoint.y;
	if (s > e) { int t = s; s = e; e = t; }
	b0 = s - fb->HotSpot.y; b1 = e - fb->HotSpot.y + fb->Bounds.height;
	return a1 < b0 || b1 < a0;
}
#endif

#ifndef __ATARI__
static
#endif
ELEMENT_FLAGS
ProcessCollisions (HELEMENT hSuccElement, ELEMENT *ElementPtr,
		TIME_VALUE min_time, ELEMENT_FLAGS process_flags)
{
	HELEMENT hTestElement;

	while ((hTestElement = hSuccElement) != 0)
	{
		ELEMENT *TestElementPtr;

#ifdef __ATARI__
		/* the elements this loop would do nothing for, in assembler */
		if (!atari_noswept)
		{
			if (bp_off < 0)
				bp_off = atari_flag_present ("NOBP.TST");
			if (!bp_off && !bp_small && process_flags == PRE_PROCESS
					&& ElementPtr->IntersectControl.IntersectStamp.frame)
			{
				if (bp_built != atari_bp_gen)
					bp_build ();
				if (bp_ok && bp_built == atari_bp_gen)
				{
					int k = bp_from[BP_KEY (hTestElement)];
					hTestElement = (HELEMENT) acoll_vec (ElementPtr,
							bp_v + k, bp_n - k);
					if (!hTestElement)
						break;
					goto bp_have;
				}
			}
			hTestElement = (HELEMENT) acoll_skip (ElementPtr,
					(ELEMENT *) hTestElement, process_flags);
			if (!hTestElement)
				break;
		}
bp_have:
#endif
		LockElement (hTestElement, &TestElementPtr);
		if (!(TestElementPtr->state_flags & process_flags))
			PreProcess (TestElementPtr);
		hSuccElement = GetSuccElement (TestElementPtr);

		if (TestElementPtr == ElementPtr)
		{
			UnlockElement (hTestElement);
			continue;
		}

		if (CollisionPossible (TestElementPtr, ElementPtr))
		{
			ELEMENT_FLAGS state_flags, test_state_flags;
			TIME_VALUE time_val;

			state_flags = ElementPtr->state_flags;
			test_state_flags = TestElementPtr->state_flags;
			if (((state_flags | test_state_flags) & FINITE_LIFE)
					&& (((state_flags & APPEARING)
					&& ElementPtr->life_span > 1)
					|| ((test_state_flags & APPEARING)
					&& TestElementPtr->life_span > 1)))
				time_val = 0;
#ifdef __ATARI__
			else if (!atari_noswept && swept_apart (&ElementPtr->IntersectControl,
					&TestElementPtr->IntersectControl))
				time_val = 0;
#endif
			else
			{
				while ((time_val = DrawablesIntersect (&ElementPtr->IntersectControl,
						&TestElementPtr->IntersectControl, min_time)) == 1
						&& !((state_flags | test_state_flags) & FINITE_LIFE))
				{
#ifdef __ATARI__
					atari_bp_gen++;	/* (the boxes change) */
#endif
#ifdef DEBUG_PROCESS
					log_add (log_Debug, "BAD NEWS 0x%x <--> 0x%x", ElementPtr,
							TestElementPtr);
#endif /* DEBUG_PROCESS */
					if (state_flags & COLLISION)
					{
						InitIntersectEndPoint (TestElementPtr);
						TestElementPtr->IntersectControl.IntersectStamp.origin =
								TestElementPtr->IntersectControl.EndPoint;
						time_val = DrawablesIntersect (&ElementPtr->IntersectControl,
								&TestElementPtr->IntersectControl, 1);
						InitIntersectStartPoint (TestElementPtr);
					}

					if (time_val == 1)
					{
						FRAME CurFrame, NextFrame,
								TestCurFrame, TestNextFrame;

						CurFrame = ElementPtr->current.image.frame;
						NextFrame = ElementPtr->next.image.frame;
						TestCurFrame = TestElementPtr->current.image.frame;
						TestNextFrame = TestElementPtr->next.image.frame;
						if (NextFrame == CurFrame
								&& TestNextFrame == TestCurFrame)
						{
							if (test_state_flags & APPEARING)
							{
								do_damage (TestElementPtr, TestElementPtr->hit_points);
								if (TestElementPtr->pParent) /* untarget this dead element */
									Untarget (TestElementPtr);

								TestElementPtr->state_flags |= (COLLISION | DISAPPEARING);
								if (TestElementPtr->death_func)
									(*TestElementPtr->death_func) (TestElementPtr);
							}
							if (state_flags & APPEARING)
							{
								do_damage (ElementPtr, ElementPtr->hit_points);
								if (ElementPtr->pParent) /* untarget this dead element */
									Untarget (ElementPtr);

								ElementPtr->state_flags |= (COLLISION | DISAPPEARING);
								if (ElementPtr->death_func)
									(*ElementPtr->death_func) (ElementPtr);

								UnlockElement (hTestElement);
								{
#ifdef __ATARI__
						atari_bp_gen++;	/* (flags changed) */
#endif
						return (COLLISION); }
							}

							time_val = 0;
						}
						else
						{
							if (GetFrameIndex (CurFrame) !=
									GetFrameIndex (NextFrame))
								ElementPtr->next.image.frame =
										SetEquFrameIndex (NextFrame,
										CurFrame);
							else if (NextFrame != CurFrame)
							{
								ElementPtr->next.image =
										ElementPtr->current.image;
								if (ElementPtr->life_span > NORMAL_LIFE)
									ElementPtr->life_span = NORMAL_LIFE;
							}

							if (GetFrameIndex (TestCurFrame) !=
									GetFrameIndex (TestNextFrame))
								TestElementPtr->next.image.frame =
										SetEquFrameIndex (TestNextFrame,
										TestCurFrame);
							else if (TestNextFrame != TestCurFrame)
							{
								TestElementPtr->next.image =
										TestElementPtr->current.image;
								if (TestElementPtr->life_span > NORMAL_LIFE)
									TestElementPtr->life_span = NORMAL_LIFE;
							}

							InitIntersectStartPoint (ElementPtr);
							InitIntersectEndPoint (ElementPtr);
							InitIntersectFrame (ElementPtr);
							if (state_flags & PLAYER_SHIP)
							{
								STARSHIP *StarShipPtr;

								GetElementStarShip (ElementPtr, &StarShipPtr);
								StarShipPtr->ShipFacing =
										GetFrameIndex (
										ElementPtr->next.image.frame);
							}

							InitIntersectStartPoint (TestElementPtr);
							InitIntersectEndPoint (TestElementPtr);
							InitIntersectFrame (TestElementPtr);
							if (test_state_flags & PLAYER_SHIP)
							{
								STARSHIP *StarShipPtr;

								GetElementStarShip (TestElementPtr, &StarShipPtr);
								StarShipPtr->ShipFacing =
										GetFrameIndex (
										TestElementPtr->next.image.frame);
							}
						}
					}

					if (time_val == 0)
					{
						InitIntersectEndPoint (ElementPtr);
						InitIntersectEndPoint (TestElementPtr);

						break;
					}
				}
			}

			if (time_val > 0)
			{
				POINT SavePt, TestSavePt;
#ifdef __ATARI__
				atari_bp_gen++;	/* (a collision: anything may change) */
#endif

#ifdef DEBUG_PROCESS
				log_add (log_Debug, "0x%x <--> 0x%x at %u", ElementPtr,
						TestElementPtr, time_val);
#endif /* DEBUG_PROCESS */
				SavePt = ElementPtr->IntersectControl.EndPoint;
				TestSavePt = TestElementPtr->IntersectControl.EndPoint;
				InitIntersectEndPoint (ElementPtr);
				InitIntersectEndPoint (TestElementPtr);
				if (time_val == 1
						|| (((state_flags & COLLISION)
						|| !ProcessCollisions (hSuccElement, ElementPtr,
						time_val - 1, process_flags))
						&& ((test_state_flags & COLLISION)
						|| !ProcessCollisions (
						!(TestElementPtr->state_flags & APPEARING) ?
						GetSuccElement (ElementPtr) :
						GetHeadElement (), TestElementPtr,
						time_val - 1, process_flags))))
				{
					state_flags = ElementPtr->state_flags;
					test_state_flags = TestElementPtr->state_flags;

#ifdef DEBUG_PROCESS
					log_add (log_Debug, "PROCESSING 0x%x <--> 0x%x at %u",
							ElementPtr, TestElementPtr, time_val);
#endif /* DEBUG_PROCESS */
					if (test_state_flags & PLAYER_SHIP)
					{
						(*TestElementPtr->collision_func) (
								TestElementPtr, &TestSavePt,
								ElementPtr, &SavePt
								);
						(*ElementPtr->collision_func) (
								ElementPtr, &SavePt,
								TestElementPtr, &TestSavePt
								);
					}
					else
					{
						(*ElementPtr->collision_func) (
								ElementPtr, &SavePt,
								TestElementPtr, &TestSavePt
								);
						(*TestElementPtr->collision_func) (
								TestElementPtr, &TestSavePt,
								ElementPtr, &SavePt
								);
					}

#ifdef __ATARI__
					/* (stage 81) the collision functions may change any
					 * element's flags, spawn or remove elements */
					atari_bp_gen++;
#endif
					if (TestElementPtr->state_flags & COLLISION)
					{
						if (!(test_state_flags & COLLISION))
						{
							TestElementPtr->IntersectControl.IntersectStamp.origin =
									TestSavePt;
							TestElementPtr->next.location.x =
									DISPLAY_TO_WORLD (TestSavePt.x);
							TestElementPtr->next.location.y =
									DISPLAY_TO_WORLD (TestSavePt.y);
							InitIntersectEndPoint (TestElementPtr);
						}
					}

					if (ElementPtr->state_flags & COLLISION)
					{
						if (!(state_flags & COLLISION))
						{
							ElementPtr->IntersectControl.IntersectStamp.origin =
									SavePt;
							ElementPtr->next.location.x =
									DISPLAY_TO_WORLD (SavePt.x);
							ElementPtr->next.location.y =
									DISPLAY_TO_WORLD (SavePt.y);
							InitIntersectEndPoint (ElementPtr);

							if (!(state_flags & FINITE_LIFE) &&
									!(test_state_flags & FINITE_LIFE))
							{
								collide (ElementPtr, TestElementPtr);

								ProcessCollisions (GetHeadElement (), ElementPtr,
										MAX_TIME_VALUE, process_flags);
								ProcessCollisions (GetHeadElement (), TestElementPtr,
										MAX_TIME_VALUE, process_flags);
							}
						}
						UnlockElement (hTestElement);
						{
#ifdef __ATARI__
						atari_bp_gen++;	/* (flags changed) */
#endif
						return (COLLISION); }
					}

					if (!CollidingElement (ElementPtr))
					{
						ElementPtr->state_flags |= COLLISION;
						UnlockElement (hTestElement);
						{
#ifdef __ATARI__
						atari_bp_gen++;	/* (flags changed) */
#endif
						return (COLLISION); }
					}
				}
			}
		}

		UnlockElement (hTestElement);
	}

	return (ElementPtr->state_flags & COLLISION);
}

static VIEW_STATE
PreProcessQueue (SIZE *pscroll_x, SIZE *pscroll_y)
{
	SIZE min_reduction, max_reduction;
	COUNT sides_active;
	POINT Origin;
	HELEMENT hElement;
	COUNT ships_alive;

#ifdef KDEBUG
	log_add (log_Debug, "PreProcess:");
#endif
	sides_active = (battle_counter[0] ? 1 : 0)
			+ (battle_counter[1] ? 1 : 0);

	if (optMeleeScale == TFB_SCALE_STEP)
		min_reduction = max_reduction = MAX_VIS_REDUCTION + 1;
	else
		min_reduction = max_reduction = MAX_ZOOM_OUT + (1 << ZOOM_SHIFT);

	Origin.x = (COORD)(LOG_SPACE_WIDTH >> 1);
	Origin.y = (COORD)(LOG_SPACE_HEIGHT >> 1);

#ifdef __ATARI__
	atari_bp_gen++;	/* (stage 81) a new frame's queue */
	if (bp_small)
		bp_small--;
	static int apreq_on = -1;
	if (apreq_on < 0)
		apreq_on = !atari_flag_present ("NOAPREQ.TST");
#endif
	hElement = GetHeadElement ();
	ships_alive = 0;
	while (hElement != 0)
	{
		ELEMENT *ElementPtr;
		HELEMENT hNextElement;

#ifdef __ATARI__
		if (apreq_on)
		{	/* everything up to and including the next ship */
			ElementPtr = apreq ((ELEMENT *) hElement, &hNextElement);
			if (!ElementPtr)
				break;
			hElement = (HELEMENT) ElementPtr;
		}
		else
		{
#endif
		LockElement (hElement, &ElementPtr);

		if (!(ElementPtr->state_flags & PRE_PROCESS))
			PreProcess (ElementPtr);
		hNextElement = GetSuccElement (ElementPtr);

		if (CollidingElement (ElementPtr)
				&& !(ElementPtr->state_flags & COLLISION))
			ProcessCollisions (hNextElement, ElementPtr,
					MAX_TIME_VALUE, PRE_PROCESS);
#ifdef __ATARI__
		}
#endif

		if (ElementPtr->state_flags & PLAYER_SHIP)
		{
			SIZE dx, dy;

			ships_alive++;
			if (max_reduction > opt_max_zoom_out
					&& min_reduction > opt_max_zoom_out)
			{
				Origin.x = DISPLAY_ALIGN (ElementPtr->next.location.x);
				Origin.y = DISPLAY_ALIGN (ElementPtr->next.location.y);
			}

			dx = DISPLAY_ALIGN (ElementPtr->next.location.x) - Origin.x;
			dx = WRAP_DELTA_X (dx);
			dy = DISPLAY_ALIGN (ElementPtr->next.location.y) - Origin.y;
			dy = WRAP_DELTA_Y (dy);

			if (sides_active <= 2 || ElementPtr->playerNr == 0)
			{
				Origin.x = DISPLAY_ALIGN (Origin.x + (dx >> 1));
				Origin.y = DISPLAY_ALIGN (Origin.y + (dy >> 1));

				if (dx < 0)
					dx = -dx;
				if (dy < 0)
					dy = -dy;
				max_reduction = CalcReduction (dx, dy);
			}
			else if (max_reduction > opt_max_zoom_out
					&& min_reduction <= opt_max_zoom_out)
			{
				Origin.x = DISPLAY_ALIGN (Origin.x + (dx >> 1));
				Origin.y = DISPLAY_ALIGN (Origin.y + (dy >> 1));

				if (dx < 0)
					dx = -dx;
				if (dy < 0)
					dy = -dy;
				min_reduction = CalcReduction (dx, dy);
			}
			else
			{
				SIZE reduction;

				if (dx < 0)
					dx = -dx;
				if (dy < 0)
					dy = -dy;
				reduction = CalcReduction (dx << 1, dy << 1);

				if (min_reduction > opt_max_zoom_out
						|| reduction < min_reduction)
					min_reduction = reduction;
			}
//			log_add (log_Debug, "dx = %d dy = %d min_red = %d max_red = %d",
//					dx, dy, min_reduction, max_reduction);
		}

		UnlockElement (hElement);
		hElement = hNextElement;
	}

	if ((min_reduction > opt_max_zoom_out || min_reduction <= max_reduction)
			&& (min_reduction = max_reduction) > opt_max_zoom_out
			&& (min_reduction = zoom_out) > opt_max_zoom_out)
	{
		if (optMeleeScale == TFB_SCALE_STEP)
			min_reduction = 0;
		else
			min_reduction = 1 << ZOOM_SHIFT;
	}

#ifdef KDEBUG
	log_add (log_Debug, "PreProcess: exit");
#endif
	return (CalcView (&Origin, min_reduction, pscroll_x, pscroll_y, ships_alive));
}

void
InsertPrim (PRIM_LINKS *pLinks, COUNT primIndex, COUNT iPI)
{
	COUNT Link;
	PRIM_LINKS PL;

	if (iPI == END_OF_LIST)
	{
		Link = GetSuccLink (*pLinks); /* get tail */
		if (Link == END_OF_LIST)
			*pLinks = MakeLinks (primIndex, primIndex);
		else
			*pLinks = MakeLinks (GetPredLink (*pLinks), primIndex);
	}
	else
	{
		PL = GetPrimLinks (&DisplayArray[iPI]);
		if (iPI != GetPredLink (*pLinks)) /* if not the head */
			Link = GetPredLink (PL);
		else
		{
			Link = END_OF_LIST;
			*pLinks = MakeLinks (primIndex, GetSuccLink (*pLinks));
		}
		SetPrimLinks (&DisplayArray[iPI], primIndex, GetSuccLink (PL));
	}

	if (Link != END_OF_LIST)
	{
		PL = GetPrimLinks (&DisplayArray[Link]);
		SetPrimLinks (&DisplayArray[Link], GetPredLink (PL), primIndex);
	}
	SetPrimLinks (&DisplayArray[primIndex], Link, iPI);
}

static inline COORD
CalcDisplayCoord (COORD c, COORD orgc, SIZE reduction)
{
	if (optMeleeScale == TFB_SCALE_STEP)
	{	/* old fixed-step zoom style */
		return (c - orgc) >> reduction;
	}
	else
	{	/* new continuous zoom style */
		return ((c - orgc) << ZOOM_SHIFT) / reduction;
	}
}

static void
PostProcessQueue (VIEW_STATE view_state, SIZE scroll_x,
		SIZE scroll_y)
{
	POINT delta;
	SIZE reduction;
	HELEMENT hElement;

#ifdef KDEBUG
	log_add (log_Debug, "PostProcess:");
#endif
	if (optMeleeScale == TFB_SCALE_STEP)
		reduction = zoom_out + ONE_SHIFT;
	else
		reduction = zoom_out << ONE_SHIFT;
#ifdef __ATARI__
	const BOOLEAN cull_on = atari_cull.valid;
	/* (stage 94: a squeezed view's stamps have the 240 lines' places) */
	const BOOLEAN cull_fit = ste_fit_on (zoom_out);
	const SIZE cull_x0 = atari_cull.x0,
			cull_y0 = atari_cull.y0 - (cull_fit ? 32 : 0),
			cull_x1 = atari_cull.x1,
			cull_y1 = atari_cull.y1 + (cull_fit ? 72 : 0);
#endif

#ifdef __ATARI__
	static int apost_on = -1;
	struct apost_job job;
	if (apost_on < 0)
		apost_on = !atari_flag_present ("NOAPOST.TST")
				&& !atari_flag_present ("CULLCHK.TST");
	job.view = view_state;
	job.reduction = reduction;
	job.zoom = zoom_out;
	job.org_x = SpaceOrg.x;
	job.org_y = SpaceOrg.y;
	job.w = LOG_SPACE_WIDTH;
	job.h = LOG_SPACE_HEIGHT;
	job.cull = cull_on;
	job.cx0 = cull_x0; job.cy0 = cull_y0;
	job.cx1 = cull_x1; job.cy1 = cull_y1;
#endif

	hElement = GetHeadElement ();
	while (hElement != 0)
	{
		ELEMENT_FLAGS state_flags;
		ELEMENT *ElementPtr;
		HELEMENT hNextElement;

#ifdef __ATARI__
		if (apost_on && optMeleeScale == TFB_SCALE_STEP)
		{	/* the ordinary elements in assembler; this loop does the
			 * one it stops at */
			job.scroll_x = scroll_x;
			job.scroll_y = scroll_y;
			hElement = (HELEMENT) apost ((ELEMENT *) hElement, &job);
			if (!hElement)
				break;
		}
#endif
		LockElement (hElement, &ElementPtr);

		state_flags = ElementPtr->state_flags;
		if (state_flags & PRE_PROCESS)
		{
			if (!(state_flags & COLLISION))
				ElementPtr->state_flags &= ~DEFY_PHYSICS;
			else
				ElementPtr->state_flags &= ~COLLISION;

			if (state_flags & POST_PROCESS)
			{
				delta.x = 0;
				delta.y = 0;
			}
			else
			{
				delta.x = scroll_x;
				delta.y = scroll_y;
			}
		}
		else
		{
			HELEMENT hPostElement;

			hPostElement = hElement;
			do
			{
				ELEMENT *PostElementPtr;

				LockElement (hPostElement, &PostElementPtr);
				if (!(PostElementPtr->state_flags & PRE_PROCESS))
					PreProcess (PostElementPtr);
				hNextElement = GetSuccElement (PostElementPtr);

				if (CollidingElement (PostElementPtr)
						&& !(PostElementPtr->state_flags & COLLISION))
					ProcessCollisions (GetHeadElement (), PostElementPtr,
							MAX_TIME_VALUE, PRE_PROCESS | POST_PROCESS);
				UnlockElement (hPostElement);
				hPostElement = hNextElement;
			} while (hPostElement != 0);

			scroll_x = 0;
			scroll_y = 0;
			delta.x = 0;
			delta.y = 0;
					/* because these are newly added elements that are
					 * already in adjusted coordinates */
			state_flags = ElementPtr->state_flags;
		}

		if (state_flags & DISAPPEARING)
		{
			hNextElement = GetSuccElement (ElementPtr);
			UnlockElement (hElement);
			RemoveElement (hElement);
			FreeElement (hElement);
		}
		else
		{
			GRAPHICS_PRIM ObjType;
			PRIMITIVE *pPrim = &DisplayArray[ElementPtr->PrimIndex];

			ObjType = GetPrimType (pPrim);
			if (view_state != VIEW_STABLE
					|| (state_flags & (APPEARING | CHANGING)))
			{
				POINT next;

				if (ObjType == LINE_PRIM)
				{
					SIZE dx, dy;

					dx = ElementPtr->next.location.x
							- ElementPtr->current.location.x;
					dy = ElementPtr->next.location.y
							- ElementPtr->current.location.y;

					next.x = WRAP_X (ElementPtr->current.location.x + delta.x);
					next.y = WRAP_Y (ElementPtr->current.location.y + delta.y);
					pPrim->Object.Line.first.x =
							CalcDisplayCoord (next.x, SpaceOrg.x, reduction);
					pPrim->Object.Line.first.y =
							CalcDisplayCoord (next.y, SpaceOrg.y, reduction);

					next.x += dx;
					next.y += dy;
					pPrim->Object.Line.second.x =
							CalcDisplayCoord (next.x, SpaceOrg.x, reduction);
					pPrim->Object.Line.second.y =
							CalcDisplayCoord (next.y, SpaceOrg.y, reduction);
				}
				else
				{
					next.x = WRAP_X (ElementPtr->next.location.x + delta.x);
					next.y = WRAP_Y (ElementPtr->next.location.y + delta.y);
					pPrim->Object.Point.x =
							CalcDisplayCoord (next.x, SpaceOrg.x, reduction);
					pPrim->Object.Point.y =
							CalcDisplayCoord (next.y, SpaceOrg.y, reduction);

					if (ObjType == STAMP_PRIM || ObjType == STAMPFILL_PRIM)
					{
						if (view_state == VIEW_CHANGE
								|| (state_flags & (APPEARING | CHANGING)))
						{
							COUNT index, scale = GSCALE_IDENTITY;
						
							if (optMeleeScale == TFB_SCALE_STEP)
								index = zoom_out;
							else
								CALC_ZOOM_STUFF (&index, &scale);

							ElementPtr->next.image.frame = SetEquFrameIndex (
									ElementPtr->next.image.farray[index],
									ElementPtr->next.image.frame);

							if (optMeleeScale == TFB_SCALE_TRILINEAR &&
									index < 2 && scale != GSCALE_IDENTITY)
							{
								// enqueues drawcommand to assign next
								// (smaller) zoom level image as mipmap,
								// needed for trilinear scaling

								FRAME frame = ElementPtr->next.image.frame;
								FRAME mmframe = SetEquFrameIndex (
										ElementPtr->next.image.farray[
										index + 1], frame);

								// TODO: This is currently hacky, this code
								//   really should not dereference FRAME.
								//   Perhaps make mipmap part of STAMP prim?
								if (frame && mmframe)
								{
									HOT_SPOT mmhs = GetFrameHot (mmframe);
									TFB_DrawScreen_SetMipmap (frame->image,
											mmframe->image, mmhs.x, mmhs.y);
								}
							}
						}
						pPrim->Object.Stamp.frame =
								ElementPtr->next.image.frame;
					}
				}

				ElementPtr->next.location = next;
			}

			PostProcess (ElementPtr);

#ifdef __ATARI__
			/* battle: stamps outside the arena never reach DrawBatch
			 * (the test of atari_stamp_offscreen, frame.c) */
			if (ObjType == STAMP_PRIM && cull_on)
			{
				FRAME f = pPrim->Object.Stamp.frame;
				if (f)
				{
					SIZE l = pPrim->Object.Stamp.origin.x - f->HotSpot.x;
					SIZE t = pPrim->Object.Stamp.origin.y - f->HotSpot.y;
					if (l >= cull_x1 || t >= cull_y1
							|| (SIZE) (l + f->Bounds.width) <= cull_x0
							|| (SIZE) (t + f->Bounds.height) <= cull_y0)
					{
						atari_cull_note (ElementPtr->PrimIndex);
						goto culled;
					}
				}
			}
			if (ObjType < NUM_PRIMS)
				append_prim (pPrim, ElementPtr->PrimIndex);
culled:
#else
			if (ObjType < NUM_PRIMS)
				InsertPrim (&DisplayLinks, ElementPtr->PrimIndex, END_OF_LIST);
#endif

			hNextElement = GetSuccElement (ElementPtr);
			UnlockElement (hElement);
		}

		hElement = hNextElement;
	}
#ifdef KDEBUG
	log_add (log_Debug, "PostProcess: exit");
#endif
}

void
InitDisplayList (void)
{
	COUNT i;

	if (optMeleeScale == TFB_SCALE_STEP)
	{
		zoom_out = MAX_VIS_REDUCTION + 1;
		opt_max_zoom_out = MAX_VIS_REDUCTION;
	}
	else
	{
		zoom_out = MAX_ZOOM_OUT + (1 << ZOOM_SHIFT);
		opt_max_zoom_out = MAX_ZOOM_OUT;
	}

	ReinitQueue (&disp_q);

	for (i = 0; i < MAX_DISPLAY_PRIMS; ++i)
		SetPrimLinks (&DisplayArray[i], END_OF_LIST, i + 1);
	SetPrimLinks (&DisplayArray[i - 1], END_OF_LIST, END_OF_LIST);
	DisplayFreeList = 0;
	DisplayLinks = MakeLinks (END_OF_LIST, END_OF_LIST);
}

UWORD nth_frame = 0;

void
RedrawQueue (BOOLEAN clear)
{
	SIZE scroll_x, scroll_y;
	VIEW_STATE view_state;

	SetContext (StatusContext);

	view_state = PreProcessQueue (&scroll_x, &scroll_y);
	PostProcessQueue (view_state, scroll_x, scroll_y);

	if (optStereoSFX)
		UpdateSoundPositions ();

	SetContext (SpaceContext);
	if (LOBYTE (GLOBAL (CurrentActivity)) == SUPER_MELEE
		|| !(GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD)))
	{
		BYTE skip_frames;

		skip_frames = HIBYTE (nth_frame);
#ifdef __ATARI__
		extern int atari_norender;
		if (atari_norender)
			;	/* real-time mode is behind: logic only */
		else
#endif
		if (skip_frames != (BYTE)~0
			&& (skip_frames == 0 || (--nth_frame & 0x00FF) == 0))
		{
			nth_frame += skip_frames;
#ifdef __ATARI__
			/* double-buffered arena with dirty-row erase (agfx.c) */
			if (clear && (GLOBAL (CurrentActivity) & IN_BATTLE))
			{
				atari_arena_begin ();
				atari_cull.arm = optMeleeScale == TFB_SCALE_STEP
						&& !inHQSpace ();
			}
#endif
			if (clear)
				ClearDrawable (); // this is for BATCH_BUILD_PAGE effect, but not scaled by SetGraphicScale

			if (optMeleeScale != TFB_SCALE_STEP)
			{
				COUNT index, scale;

				CALC_ZOOM_STUFF (&index, &scale);
				SetGraphicScale (scale);
			}

			if (autoplay_on)
				autoplay_displist ();
#ifdef __ATARI__
			{
			BOOLEAN fit = ste_fit_on (zoom_out);
			if (fit)
				ste_fit_prims (FALSE);
			DrawBatch (DisplayArray, DisplayLinks, 0);
			if (fit)
				ste_fit_prims (TRUE);
			}
#else
			DrawBatch (DisplayArray, DisplayLinks, 0);//BATCH_BUILD_PAGE);
#endif
			SetGraphicScale (0);
#ifdef __ATARI__
			if (!atari_arena_hold)
				atari_arena_end ();
#endif
		}

		FlushSounds ();
	}
	else
	{	// sfx queue needs to be flushed when aborting
		ProcessSound ((SOUND)~0, NULL);
		FlushSounds ();
	}

	DisplayLinks = MakeLinks (END_OF_LIST, END_OF_LIST);
}

// Set the hTarget field to 0 for all elements in the display list that
// have hTarget set to ElementPtr.
#ifdef __ATARI__
/* (stage 25) the walk in assembler (alogic.s): it runs for every dying
 * element with a parent - ~300 elements a frame in the last battle */
extern void auntarget (ELEMENT *e, ELEMENT *head);
_Static_assert (offsetof (ELEMENT, hTarget) == 98, "auntarget");
#endif
void
Untarget (ELEMENT *ElementPtr)
{
	HELEMENT hElement, hNextElement;
#ifdef __ATARI__
	static int on = -1;
	if (on < 0)
		on = !atari_flag_present ("NOAUNTGT.TST");
	if (on)
	{
		auntarget (ElementPtr, (ELEMENT *) GetHeadElement ());
		return;
	}
#endif

	for (hElement = GetHeadElement (); hElement; hElement = hNextElement)
	{
		HELEMENT hTarget;
		ELEMENT *ListPtr;

		LockElement (hElement, &ListPtr);
		hNextElement = GetSuccElement (ListPtr);

		hTarget = ListPtr->hTarget;
		if (hTarget)
		{
			ELEMENT *TargetElementPtr;

			LockElement (hTarget, &TargetElementPtr);
			if (TargetElementPtr == ElementPtr)
				ListPtr->hTarget = 0;
			UnlockElement (hTarget);
		}

		UnlockElement (hElement);
	}
}

void
RemoveElement (HLINK hLink)
{
	if (optStereoSFX)
	{
		ELEMENT *ElementPtr;

		LockElement (hLink, &ElementPtr);
		if (ElementPtr != NULL)
			RemoveSoundsForObject(ElementPtr);
		UnlockElement (hLink);
	}
	RemoveQueue (&disp_q, hLink);
}


