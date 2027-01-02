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
/* autoplay.c - scripted play for logic tests (Atari STE port + Linux oracle)
 *
 * Script: AUTOPLAY.TXT in the current folder on the STE, $UQM_AUTOPLAY on
 * Linux. Output: DUMPS.TXT (STE) / $UQM_AUTOPLAY_OUT (Linux, default
 * dumps.txt): log lines and state dumps, the same text on both builds when
 * the game behaves the same.
 *
 * One command a line, '#' comments. A "frame" is one UpdateInputState call
 * (once per DoInput iteration, once per battle frame...).
 *   seed N          SeedRandomNumbers () gives N from now on (New Game and
 *                   Super Melee seed from it)
 *   vtime           virtual time from now on: GetTimeCounter (game thread)
 *                   starts at AUTOPLAY_VCLOCK0 and only moves when the game
 *                   sleeps (to the wake-up time) or busy-waits (+1 a
 *                   million task switches); music "plays" by the virtual
 *                   clock
 *   wait N          N frames, no control down
 *   press K... [N]  menu keys K down for N frames (default 1), then 1 up
 *   fly K... N      player 1's flight keys down for N frames (no release
 *                   frame): up down left right weapon special escape
 *   fly2 K... N     the same for player 2
 *   until F [MAX]   no keys until input function F runs (e.g. DoIpFlight,
 *                   DoTalkSegue) - checked before each frame; fails after
 *                   MAX frames (default 30000)
 *   untilnot F [MAX] the same, until F is not the one running
 *   dump NAME       state dump (activity, clock, SIS, queues, game state
 *                   bits, random seed, display list hash)
 *   shot NAME       screenshot (platform; may do nothing)
 *   land KIND [N [MAX]] the lander fetches the nearest minerals / energy /
 *                   bio until N pick-ups (minerals), the hold is full or none
 *                   is left
 *   talk [N] [K]    at every response menu pick response K (default 0 =
 *                   the first; "last" = the last one, usually goodbye; or
 *                   a list K1,K2,... in order, its last entry repeating)
 *                   N times at most (default 60) until the conversation
 *                   is over
 *   log TEXT        a line in the output
 *   every N         a dump every N frames (named fFRAME; 0 = off)
 *   full [0|1]      dumps list every display element too
 *   trace [0|1]     log every change of the running input function
 *   ipgo N [MAX [direct]] steer the flagship in IP flight to body N of the
 *                   current view (outer: planet N, inner: moon N, -1 = the
 *                   planet, "ship" = the first ship group in view, "out" =
 *                   away from the middle: out of the
 *                   inner system / into hyperspace) until the view
 *                   changes or the flight stops ("direct": straight at
 *                   it, not around the other bodies - a moon close to
 *                   its planet)
 *   hsgo X Y [MAX]  hyperspace: fly to universe X Y (plandata.c units:
 *                   the starmap's coordinates x 10) until hyperspace is
 *                   left (a system entered, an encounter...)
 *   fight [MAX]     battle: player 1's ship kites the enemy ship (faces
 *                   it and fires, runs when it is close) until DoBattle
 *                   is left (ship picker, battle over) - MAX frames
 *                   (stage 38: "fight MAX soft" - at MAX the script goes
 *                   on, the battle with it)
 *   sleeplog [0|1]  every sleep (frame, virtual clock, wake time) in the
 *                   output: where the builds' clocks part
 *   cyborg [0|1]    the game's Cyborg option: the AI flies the flagship
 *                   side in adventure battles (normal speed)
 *   cheat WHAT ...  (stage 23) set game state directly: see ap_cheat
 *   quit            exit the game (exit status 0); a failed 'until' exits 3
 * Menu keys: up down left right select cancel special pageup pagedown home
 * end zoomin zoomout delete backspace editcancel search next pause exit.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#ifndef __ATARI__
#include <unistd.h>
#endif
#include "autoplay.h"
#include "controls.h"
#include "globdata.h"
#include "races.h"
#include "element.h"
#include "setup.h"
#include "save.h"
#include "build.h"
#include "battle.h"
#include "hyper.h"
#include "planets/planets.h"
#include "gameev.h"
#include "supermelee/melee.h"
#include "supermelee/meleesetup.h"
#include "libs/log.h"
#include "libs/mathlib.h"
#include "libs/gfxlib.h"

int autoplay_on;
int autoplay_real;	/* (stage 98) "real SECS": the player's controls, until */
static DWORD c_until;
int autoplay_vtime;
int autoplay_ip_direct;	/* (stage 31) ipgo ... direct: no steering around */
int autoplay_wanted = 1;

static int ap_inited;
static FILE *ap_in, *ap_out;
static unsigned long ap_frames;
static TimeCount vclock;
static long vswitches;	/* TaskSwitch calls since the last sleep */

/* the running command */
enum { C_NONE, C_REAL, C_KEYS, C_UNTIL, C_UNTILNOT, C_IPGO, C_TALK, C_LAND,
		C_FIGHT, C_HSGO, C_TYPE };
/* (stage 33) "type WORD...": characters for a text entry (the input
 * layer's character queue; '_' = a space), in one frame */
static char c_text[64];
extern void TFB_AutoplayChars (const char *s);
extern int autoplay_land_steer (int scan, unsigned *keys, int *level);
static int c_level;
extern int autoplay_ip_steer (int idx, unsigned *keys, int *view);
static int c_arg, c_view;
static int talk_pick;	/* talk: response to pick (-1: the last) */
#define MAX_PICKS 32
static int picks[MAX_PICKS], n_picks, i_pick;	/* talk K1,K2,... */
static int hs_tx, hs_ty;	/* hsgo: universe target */
static int c_type;
static long c_left;		/* frames left */
static int c_soft;		/* (stage 38) fight MAX soft: at MAX just stop */
static unsigned long c_menu;	/* menu keys down */
static unsigned c_fly[2];	/* flight keys down per player */
static int c_release;		/* a release frame follows */
static char c_func[48];

static int ap_trace;
static int ap_god;		/* cheat god: "fight" tops up the crew */
static int ap_sleeplog;	/* "sleeplog 1": every sleep in the output */
extern int autoplay_isect;
static int ap_full;	/* dumps list every element */
static unsigned long ap_every;	/* periodic dumps */
static void out (const char *fmt, ...);
static int ap_dirty;	/* output since the last flush (one per frame at most:
			 * a hang shows its last line) */
static int seed_set;
static DWORD seed_val;

static const char *cur_func = "-";
static int ap_doinput;	/* this input frame comes from DoInput (else a modal
			 * wait: AnyButtonPress loops, reports...) */
static unsigned long ap_modal;	/* modal frames seen by the running command */
static unsigned long c_mhold;	/* (stage 22) land: modal frames with no key
				 * down before selecting (a player reading) */
static char c_mshot[16];	/* land: shot taken at the hold's last frame */
static unsigned long cur_runs;	/* frames the current function has run */
#ifndef __ATARI__
unsigned long autoplay_game_thread;
extern unsigned long SDL_ThreadID (void);
#endif

/* names of input functions, registered where they are assigned */
#define MAX_NAMES 96
static struct { void *fn; const char *name; } names[MAX_NAMES];
static int n_names;

static void ap_init (void);

/* (stage 23) cheat WHAT [ARGS]: shortcuts so that a session can start
 * deep in the game (both builds: the same state changes).
 *   ru N / fuel N (1/100 units) / crew N / bio N / landers N
 *   gs NAME V      a game state from the table below
 *   pos X Y        the flagship's place in hyperspace (universe units)
 *   god 1          (stage 24) under "fight" player 1's ship never runs out
 *                  of crew (the Sa-Matra: see fight_steer)
 *   win            the next battle is won at once (battle.c instantVictory)
 *   victory        the game is won: the ending (from IP flight)
 *   nonpc          the fleet met loses all its ships (with win: beaten)
 *   ally RACE / escort RACE N   (race = races.h index)
 *   equip          thrusters, jets, lander upgrades, crew pods, fuel tanks
 */
extern BOOLEAN instantVictory;
static void
ap_cheat (int nw, char **w)
{
	long a = nw > 2 ? strtol (w[2], NULL, 0) : 0;
	long b = nw > 3 ? strtol (w[3], NULL, 0) : 0;
	int i;

	if (!strcmp (w[1], "ru"))
		GLOBAL_SIS (ResUnits) = (DWORD) a;
	else if (!strcmp (w[1], "fuel"))
		GLOBAL_SIS (FuelOnBoard) = (DWORD) a;
	else if (!strcmp (w[1], "crew"))
		GLOBAL_SIS (CrewEnlisted) = (COUNT) a;
	else if (!strcmp (w[1], "bio"))
		GLOBAL_SIS (TotalBioMass) = (COUNT) a;
	else if (!strcmp (w[1], "landers"))
		GLOBAL_SIS (NumLanders) = (BYTE) a;
	else if (!strcmp (w[1], "win"))
		instantVictory = TRUE;
	else if (!strcmp (w[1], "victory"))	/* as after the last battle */
		GLOBAL (CurrentActivity) = WON_LAST_BATTLE | (a ? CHECK_ABORT : 0);
	else if (!strcmp (w[1], "god"))	/* player 1's ship keeps its crew in battle */
		ap_god = (int) a;
	else if (!strcmp (w[1], "nonpc"))	/* the fleet met has no ship left */
		ReinitQueue (&GLOBAL (npc_built_ship_q));
	else if (!strcmp (w[1], "pos"))
	{
		GLOBAL_SIS (log_x) = UNIVERSE_TO_LOGX (a);
		GLOBAL_SIS (log_y) = UNIVERSE_TO_LOGY (b);
	}
	else if (!strcmp (w[1], "ally"))
		SetRaceAllied ((int) a, TRUE);
	else if (!strcmp (w[1], "escort"))
		AddEscortShips ((int) a, (int) b);
	else if (!strcmp (w[1], "equip"))
	{
		for (i = 0; i < NUM_DRIVE_SLOTS; i++)
			GLOBAL_SIS (DriveSlots[i]) = FUSION_THRUSTER;
		for (i = 0; i < NUM_JET_SLOTS; i++)
			GLOBAL_SIS (JetSlots[i]) = TURNING_JETS;
		SET_GAME_STATE (LANDER_SHIELDS, (1 << EARTHQUAKE_DISASTER)
				| (1 << BIOLOGICAL_DISASTER) | (1 << LIGHTNING_DISASTER)
				| (1 << LAVASPOT_DISASTER));
		SET_GAME_STATE (IMPROVED_LANDER_SPEED, 1);
		SET_GAME_STATE (IMPROVED_LANDER_CARGO, 1);
		SET_GAME_STATE (IMPROVED_LANDER_SHOT, 1);
		for (i = 0; i < NUM_MODULE_SLOTS; i++)
			GLOBAL_SIS (ModuleSlots[i]) = i < 4 ? CREW_POD
					: i < 8 ? FUEL_TANK : i < 10 ? STORAGE_BAY
					: i < 12 ? DYNAMO_UNIT : i < 15 ? CANNON_WEAPON
					: EMPTY_SLOT + 2;
		GLOBAL_SIS (NumLanders) = 4;
	}
	else if (!strcmp (w[1], "genocide"))
	{	/* (stage 25) the end by time: every race's fleet but the Kohr-Ah's
		 * gone, then their genocide event as the clock would fire it */
		HFLEETINFO hF, hNext;
		for (hF = GetHeadLink (&GLOBAL (avail_race_q)); hF; hF = hNext)
		{
			FLEET_INFO *F = LockFleetInfo (&GLOBAL (avail_race_q), hF);
			hNext = _GetSuccLink (F);
			if (GetIndexFromStarShip (&GLOBAL (avail_race_q), hF)
					!= BLACK_URQUAN_SHIP)
				F->actual_strength = 0;
			else
			{	/* ... and the Kohr-Ah at Sol, their last stop */
				F->loc.x = SOL_X;
				F->loc.y = SOL_Y;
			}
			UnlockFleetInfo (&GLOBAL (avail_race_q), hF);
		}
		EventHandler (KOHR_AH_GENOCIDE_EVENT);
	}
	else if (!strcmp (w[1], "gs") && nw > 3)
	{
#define CG(N) else if (!strcmp (w[2], #N)) SET_GAME_STATE (N, (BYTE) b);
		if (0)
			;
		CG (PORTAL_SPAWNER) CG (PORTAL_SPAWNER_ON_SHIP)
		CG (TALKING_PET_ON_SHIP) CG (UTWIG_BOMB_ON_SHIP)
		CG (CHMMR_BOMB_STATE) CG (URQUAN_MESSED_UP) CG (KOHR_AH_FRENZY)
		CG (STARBASE_AVAILABLE) CG (MELNORME_CREDIT0) CG (MELNORME_CREDIT1)
		CG (ARILOU_SPACE) CG (ARILOU_SPACE_SIDE) CG (SUN_DEVICE_ON_SHIP)
		CG (ROSY_SPHERE_ON_SHIP) CG (AQUA_HELIX_ON_SHIP)
		CG (CLEAR_SPINDLE_ON_SHIP) CG (ULTRON_CONDITION)
		CG (MOONBASE_ON_SHIP) CG (YEHAT_CIVIL_WAR) CG (AWARE_OF_SAMATRA)
		CG (KNOW_ABOUT_SHATTERED) CG (CHMMR_UNLEASHED)
		CG (ILWRATH_DECEIVED)	/* (stage 28: t_chmmr) */
		/* (stage 30: t_devices) */
		CG (ARTIFACT_2_ON_SHIP) CG (ARTIFACT_3_ON_SHIP) CG (MAIDENS_ON_SHIP)
		CG (UMGAH_BROADCASTERS_ON_SHIP) CG (TAALO_PROTECTOR_ON_SHIP)
		CG (EGG_CASE0_ON_SHIP) CG (EGG_CASE1_ON_SHIP) CG (EGG_CASE2_ON_SHIP)
		CG (SYREEN_SHUTTLE_ON_SHIP) CG (VUX_BEAST_ON_SHIP)
		CG (DESTRUCT_CODE_ON_SHIP) CG (PORTAL_KEY_ON_SHIP)
		CG (BURV_BROADCASTERS_ON_SHIP)
		/* (stage 31: t_pet) */
		CG (UMGAH_ZOMBIE_BLOBBIES)
		/* (stage 32: t_land_helix, t_land_maidens) */
		CG (HELIX_UNPROTECTED) CG (ZEX_IS_DEAD)
		else
			out ("## cheat gs: no such state %s\n", w[2]);
#undef CG
	}
	else
		out ("## cheat: unknown %s\n", w[1]);
}

void
autoplay_name (void *fn, const char *name)
{
	int i;
	if (!ap_inited)
		ap_init ();
	if (!autoplay_on)
		return;
	for (i = 0; i < n_names; i++)
		if (names[i].fn == fn)
			return;
	if (n_names < MAX_NAMES)
	{
		names[n_names].fn = fn;
		names[n_names].name = name;
		n_names++;
	}
}

void
autoplay_func (void *fn)
{
	int i;
	if (!autoplay_on)
		return;
	ap_doinput = 1;
	for (i = 0; i < n_names; i++)
		if (names[i].fn == fn)
		{
			if (cur_func != names[i].name)
			{
				cur_runs = 0;
				if (ap_trace)
					out ("## -> %s at frame %lu\n", names[i].name, ap_frames);
			}
			cur_func = names[i].name;
			cur_runs++;
			return;
		}
	cur_func = "?";
	cur_runs = 0;
}

void
autoplay_mark (const char *name)
{
	if (autoplay_on)
	{
		if (cur_func != name)
			cur_runs = 0;
		cur_func = name;
		cur_runs++;
	}
}

static const char *menu_names[NUM_MENU_KEYS] = {
	"pause", "exit", "abort", "debug", "fullscreen", "up", "down", "left",
	"right", "select", "cancel", "special", "pageup", "pagedown", "home",
	"end", "zoomin", "zoomout", "delete", "backspace", "editcancel",
	"search", "next", "any"
};
static const char *fly_names[NUM_KEYS] = {
	"up", "down", "left", "right", "weapon", "special", "escape"
};

#ifdef __ATARI__
/* (stage 62) libcmini's stdio writes a byte a GEMDOS call: 8954 Fwrites of
 * one byte in rt_commend - nothing on Hatari's GEMDOS drive, seconds of
 * frames through a real hard disk driver (ICD's in tools/icdrun.sh: the
 * music's ring ran dry). Formatted here, written a buffer at a time. */
#define AP_OB 4096
static char *ap_ob;	/* (malloc'd when a script runs: no BSS for players) */
static int ap_on;
static void
ap_owrite (void)
{
	if (ap_on && ap_out && ap_ob)
		fwrite (ap_ob, 1, ap_on, ap_out);
	ap_on = 0;
}
#endif

static void
out (const char *fmt, ...)
{
	va_list ap;
	if (!ap_out)
		return;
	ap_dirty = 1;
	va_start (ap, fmt);
#ifdef __ATARI__
	if (!ap_ob)
		vfprintf (ap_out, fmt, ap);
	else
	{
		int n;
		if (ap_on > AP_OB - 1024)
			ap_owrite ();
		n = vsnprintf (ap_ob + ap_on, AP_OB - ap_on, fmt, ap);
		if (n >= AP_OB - ap_on)
		{	/* (a line over 1 KB: as it was) */
			ap_owrite ();
			va_end (ap);
			va_start (ap, fmt);
			vfprintf (ap_out, fmt, ap);
		}
		else if (n > 0)
			ap_on += n;
	}
#else
	vfprintf (ap_out, fmt, ap);
#endif
	va_end (ap);
}

static void
out_flush (void)
{
#ifdef __ATARI__
	ap_owrite ();
#endif
	if (ap_out)
		fflush (ap_out);
}

static DWORD
peek_seed (void)
{
	DWORD s = TFB_SeedRandom (1);
	TFB_SeedRandom (s);
	return s;
}

static void
dump_queue_ships (const char *tag, QUEUE *q)
{
	HLINK h, hn;
	int n = 0;
	out ("%s:", tag);
	for (h = GetHeadLink (q); h; h = hn, n++)
	{
		SHIP_FRAGMENT *sf = (SHIP_FRAGMENT *) LockLink (q, h);
		hn = _GetSuccLink (sf);
		out (" %d/%d/%d", sf->race_id, sf->crew_level, sf->max_crew);
		UnlockLink (q, h);
	}
	out (" (%d)\n", n);
}

static void
dump_fleets (void)
{
	QUEUE *q = &GLOBAL (avail_race_q);
	HLINK h, hn;
	int n = 0;
	for (h = GetHeadLink (q); h; h = hn, n++)
	{
		FLEET_INFO *f = (FLEET_INFO *) LockLink (q, h);
		hn = _GetSuccLink (f);
		out ("fleet %d: ally %d str %d/%d loc %d,%d known %d,%d days %d"
				" growth %d crew %d fn %d", n, f->allied_state,
				f->actual_strength, f->known_strength, f->loc.x, f->loc.y,
				f->known_loc.x, f->known_loc.y, f->days_left, f->growth,
				f->crew_level, f->func_index);
		if (f->func_index != (BYTE) ~0)	/* else dest_loc is not set */
			out (" dest %d,%d", f->dest_loc.x, f->dest_loc.y);
		out ("\n");
		UnlockLink (q, h);
	}
}

static void
dump_events (void)
{
	QUEUE *q = &GLOBAL (GameClock.event_q);
	HLINK h, hn;
	out ("events:");
	for (h = GetHeadLink (q); h; h = hn)
	{
		EVENT *e = (EVENT *) LockLink (q, h);
		hn = _GetSuccLink (e);
		out (" %d.%d.%d:%d", e->year_index, e->month_index, e->day_index,
				e->func_index);
		UnlockLink (q, h);
	}
	out ("\n");
}

static void
dump_elements (void)
{
	HELEMENT h, hn;
	unsigned long hash = 5381;
	int n = 0;
	for (h = GetHeadElement (); h; h = hn)
	{
		ELEMENT *e;
		LockElement (h, &e);
		hn = GetSuccElement (e);
		hash = hash * 33 + (unsigned short) e->current.location.x;
		hash = hash * 33 + (unsigned short) e->current.location.y;
		hash = hash * 33 + e->crew_level + (e->life_span << 8);
		hash = hash * 33 + (e->state_flags & 0xffff);
		hash &= 0xffffffffUL;
		if (ap_full)
		{
			SIZE vx, vy;
			GetCurrentVelocityComponents (&e->velocity, &vx, &vy);
			out ("  e%d: prim %d/%d pl %d fl %04x at %d,%d next %d,%d v %d,%d"
					" crew %d life %d mass %d turn %d thrust %d frame %d\n", n,
					e->PrimIndex,
					GetPrimType (&DisplayArray[e->PrimIndex]),
					e->playerNr, (unsigned) (e->state_flags & 0xffff),
					e->current.location.x, e->current.location.y,
					e->next.location.x, e->next.location.y, vx, vy,
					e->crew_level, e->life_span, e->mass_points,
					e->turn_wait, e->thrust_wait,
					e->current.image.frame
					? GetFrameIndex (e->current.image.frame) : -1);
			/* (not for dying elements: a dead ship's frames may be freed
			 * already - new_ship) */
			if (e->current.image.farray && e->current.image.frame
					&& e->life_span && !(e->state_flags & DISAPPEARING)
					&& (e->pParent || !(e->state_flags & PLAYER_SHIP)))
			{	/* which of the zoom levels' arrays the frame is from */
				int z;
				DRAWABLE d = GetFrameParentDrawable (e->current.image.frame);
				for (z = 0; z < 3; z++)
					if (e->current.image.farray[z]
							&& GetFrameParentDrawable (
							e->current.image.farray[z]) == d)
						break;
				{
					RECT r;
					GetFrameRect (e->current.image.frame, &r);
					out ("      zoom-array %d rect %d,%d %dx%d solid %ld"
							" isect-solid %ld\n", z,
							r.corner.x, r.corner.y, r.extent.width,
							r.extent.height,
							autoplay_platform_solid (e->current.image.frame),
							autoplay_platform_solid (
							e->IntersectControl.IntersectStamp.frame));
				}
			}
		}
		n++;
		UnlockElement (h);
	}
	{
		extern SIZE zoom_out;
		out ("elements: %d hash %08lx zoom %d\n", n, hash, zoom_out);
	}
	if (ap_full)
	{	/* the display list (head -> succ) and how much of it is free */
		static unsigned char isfree[MAX_DISPLAY_PRIMS];
		extern PRIM_LINKS DisplayLinks;
		COUNT i, k = 0, nf = 0, nl = 0, first_free = END_OF_LIST;
		memset (isfree, 0, sizeof isfree);
		for (i = DisplayFreeList; i != END_OF_LIST && k < MAX_DISPLAY_PRIMS;
				i = GetSuccLink (GetPrimLinks (&DisplayArray[i])), k++)
			isfree[i] = 1;
		k = 0;
		for (i = GetPredLink (DisplayLinks); i != END_OF_LIST
				&& k < MAX_DISPLAY_PRIMS;
				i = GetSuccLink (GetPrimLinks (&DisplayArray[i])), k++)
		{
			nl++;
			if (isfree[i])
			{
				if (!nf)
					first_free = i;
				nf++;
			}
		}
		out ("display list: %d prims, %d of them free (first %d), free head"
				" %d\n", nl, nf, first_free == END_OF_LIST ? -1
				: (int) first_free, DisplayFreeList == END_OF_LIST ? -1
				: (int) DisplayFreeList);
	}
}

/* (stage 25) "meleedump": Super Melee's two teams (name, ships) and how
 * many entries the team load list has */
static void
melee_dump (void)
{
	extern MELEE_STATE *pMeleeState;
	int side;
	FleetShipIndex k;
	if (!pMeleeState || !pMeleeState->meleeSetup)
	{
		out ("melee none\n");
		return;
	}
	for (side = 0; side < 2; side++)
	{
		out ("melee %d [%s]:", side, MeleeSetup_getTeamName (
				pMeleeState->meleeSetup, side));
		for (k = 0; k < MELEE_FLEET_SIZE; k++)
			out (" %d", (int) MeleeSetup_getShip (pMeleeState->meleeSetup,
					side, k));
		out (" value %d\n", (int) MeleeSetup_getFleetValue (
				pMeleeState->meleeSetup, side));
	}
	out ("melee load list %d entries, top %d cur %d\n",
			(int) pMeleeState->load.numIndices, (int) pMeleeState->load.top,
			(int) pMeleeState->load.cur);
	out_flush ();
}

static void
dump (const char *name)
{
	int i;
	out ("== dump %s\n", name);
	out ("frame %lu func %s\n", ap_frames, cur_func);
	out ("activity %04x next %04x last %04x\n",
			(unsigned) GLOBAL (CurrentActivity) & 0xffff,
			(unsigned) NextActivity & 0xffff,
			(unsigned) LastActivity & 0xffff);
	out ("seed %08lx\n", (unsigned long) peek_seed ());
	out ("clock %d.%d.%d tick %d/%d\n", GLOBAL (GameClock.year_index),
			GLOBAL (GameClock.month_index), GLOBAL (GameClock.day_index),
			GLOBAL (GameClock.tick_count), GLOBAL (GameClock.day_in_ticks));
	out ("vclock %lu\n", (unsigned long) vclock);	/* Battle () seeds with it */
	out ("sis log %ld,%ld ru %lu fuel %lu crew %u mass %u/%u landers %d\n",
			(long) GLOBAL_SIS (log_x), (long) GLOBAL_SIS (log_y),
			(unsigned long) GLOBAL_SIS (ResUnits),
			(unsigned long) GLOBAL_SIS (FuelOnBoard),
			(unsigned) GLOBAL_SIS (CrewEnlisted),
			(unsigned) GLOBAL_SIS (TotalElementMass),
			(unsigned) GLOBAL_SIS (TotalBioMass),
			GLOBAL_SIS (NumLanders));
	out ("elements amounts:");
	for (i = 0; i < NUM_ELEMENT_CATEGORIES; i++)
		out (" %u", (unsigned) GLOBAL_SIS (ElementAmounts[i]));
	out ("\nmodules:");
	for (i = 0; i < NUM_MODULE_SLOTS; i++)
		out (" %d", GLOBAL_SIS (ModuleSlots[i]));
	out (" drives:");
	for (i = 0; i < NUM_DRIVE_SLOTS; i++)
		out (" %d", GLOBAL_SIS (DriveSlots[i]));
	out (" jets:");
	for (i = 0; i < NUM_JET_SLOTS; i++)
		out (" %d", GLOBAL_SIS (JetSlots[i]));
	out ("\nip %d,%d facing %d planet %d orbit %d autopilot %d,%d\n",
			GLOBAL (ip_location.x), GLOBAL (ip_location.y),
			GLOBAL (ShipFacing), GLOBAL (ip_planet), GLOBAL (in_orbit),
			GLOBAL (autopilot.x), GLOBAL (autopilot.y));
	dump_queue_ships ("escorts", &GLOBAL (built_ship_q));
	dump_queue_ships ("npc", &GLOBAL (npc_built_ship_q));
	dump_fleets ();
	dump_events ();
	dump_elements ();
	out ("state:");
	for (i = 0; i < (int) sizeof (GLOBAL (GameState)); i++)
	{
		if (!(i & 31))
			out ("\n ");
		out ("%02x", GLOBAL (GameState[i]));
	}
	out ("\n== end\n");
	out_flush ();
}

#ifdef __ATARI__
/* time per input function (real 200 Hz ticks between frames: under vtime
 * the sleeps cost nothing, so this is what a frame costs) -> UQM.LOG */
#define MAX_TPROF 72
static struct { const char *name; unsigned long frames, ticks, maxt,
		slow, slowt; } tprof[MAX_TPROF];
static int n_tprof;
static unsigned long tprof_last;
extern long hw_ticks (void);

static void
tprof_frame (void)
{
	unsigned long now = (unsigned long) hw_ticks (), d;
	int i;
	if (!tprof_last)
	{
		tprof_last = now;
		return;
	}
	d = now - tprof_last;
	tprof_last = now;
	for (i = 0; i < n_tprof; i++)
		if (tprof[i].name == cur_func)
			break;
	if (i == n_tprof)
	{
		if (n_tprof == MAX_TPROF)
			return;
		tprof[n_tprof++].name = cur_func;
	}
	tprof[i].frames++;
	tprof[i].ticks += d;
	if (d > tprof[i].maxt)
		tprof[i].maxt = d;
	if (d >= 40)
	{	/* 200 ms and more: loading, a transition */
		tprof[i].slow++;
		tprof[i].slowt += d;
	}
	{	/* (stage 46) TPROF200.TST: every frame of 200 ms and more */
		static int tp200 = -1;
		if (tp200 < 0)
		{
#ifdef __ATARI__
			extern int atari_flag_present (const char *);
			tp200 = atari_flag_present ("TPROF200.TST") ? 40 : 200;
#else
			tp200 = 200;
#endif
		}
		if (d >= tp200)
			log_add (log_Info, "tprof: %lu ms before frame %lu (%s)", d * 5,
					ap_frames, cur_func ? cur_func : "?");
	}
	if (0)	/* (stage 21) a second and more: which one */
		log_add (log_Info, "tprof: %lu ms before frame %lu (%s)", d * 5,
				ap_frames, cur_func ? cur_func : "?");
}

/* (stage 38) late raster band splits per input function */
static struct { const char *name; long n; } ap_band[16];
static void
ap_band_add (const char *f, long n)
{
	int i;
	for (i = 0; i < 16 && ap_band[i].name && ap_band[i].name != f; i++)
		;
	if (i == 16)
		return;
	ap_band[i].name = f;
	ap_band[i].n += n;
}

static void
tprof_log (void)
{
	{
		int k;
		for (k = 0; k < 16 && ap_band[k].name; k++)
			log_add (log_Info, "bands: %ld late in %s", ap_band[k].n,
					ap_band[k].name);
	}
	int i;
	for (i = 0; i < n_tprof; i++)
	{
		unsigned long n = tprof[i].frames - tprof[i].slow;
		unsigned long t = tprof[i].ticks - tprof[i].slowt;
		log_add (log_Info, "tprof: %-20s %6lu frames %7lu ms: %4lu.%lu ms"
				" a frame; %lu long ones (200 ms+) %lu ms, longest %lu ms",
				tprof[i].name, tprof[i].frames, tprof[i].ticks * 5,
				n ? t * 5 / n : 0, n ? t * 50 / n % 10 : 0, tprof[i].slow,
				tprof[i].slowt * 5, tprof[i].maxt * 5);
	}
}
#endif

static void
ap_quit (int status)
{
#ifdef __ATARI__
	tprof_log ();
#endif
	out ("== quit %d at frame %lu\n", status, ap_frames);
	out_flush ();
#ifdef __ATARI__
	ap_owrite ();
#endif
	if (ap_out)
		fclose (ap_out);
	ap_out = NULL;
#ifdef __ATARI__
	exit (status);
#else
	{	/* an ASan build (LSan): leaks now - _exit skips its check */
		extern void __lsan_do_leak_check (void) __attribute__ ((weak));
		if (__lsan_do_leak_check)
			__lsan_do_leak_check ();
	}
	_exit (status);	/* exit () from the game thread crashes SDL */
#endif
}

static int
find_key (const char **tab, int n, const char *w)
{
	int i;
	for (i = 0; i < n; i++)
		if (!strcmp (tab[i], w))
			return i;
	return -1;
}

/* read commands until one that takes frames (or the end) */
static void
next_command (void)
{
	char line[160];
	c_type = C_NONE;
	while (ap_in && fgets (line, sizeof line, ap_in))
	{
		char *w[12], *p = line, *e;
		int nw = 0, i;
		e = strchr (line, '\n');
		if (e)
			*e = 0;
		e = strchr (line, '\r');
		if (e)
			*e = 0;
		while (nw < 12)
		{
			while (*p == ' ' || *p == '\t')
				p++;
			if (!*p || *p == '#')
				break;
			w[nw++] = p;
			if (nw == 1 && !strncmp (w[0], "log", 3)
					&& (w[0][3] == ' ' || w[0][3] == '\t'))
			{	/* the rest is text */
				w[0][3] = 0;
				p = w[0] + 4;
				break;
			}
			while (*p && *p != ' ' && *p != '\t')
				p++;
			if (*p)
				*p++ = 0;
		}
		if (!nw)
			continue;
		if (!strcmp (w[0], "log"))
		{
			while (*p == ' ')
				p++;
			out ("## %s (frame %lu)\n", p, ap_frames);
			out_flush ();
		}
		else if (!strcmp (w[0], "sleeplog"))
			ap_sleeplog = nw > 1 ? atoi (w[1]) : 1;
		else if (!strcmp (w[0], "cyborg"))
		{	/* the game's own Cyborg option (Game -> Settings): the
			 * flagship's battles are fought by the AI, normal speed */
			if (nw > 1 && !atoi (w[1]))
				GLOBAL (glob_flags) &= ~CYBORG_ENABLED;
			else
				GLOBAL (glob_flags) = (GLOBAL (glob_flags)
						& ~COMBAT_SPEED_MASK) | CYBORG_ENABLED
						| (1 << COMBAT_SPEED_SHIFT);
			out ("## cyborg %s (frame %lu)\n", (GLOBAL (glob_flags)
					& CYBORG_ENABLED) ? "on" : "off", ap_frames);
		}
		else if (!strcmp (w[0], "cheat") && nw > 1)
		{	/* (stage 23) shortcuts to far parts of the game */
			ap_cheat (nw, w);
			out ("## cheat %s %s (frame %lu)\n", w[1], nw > 2 ? w[2] : "",
					ap_frames);
		}
		else if (!strcmp (w[0], "seed") && nw > 1)
		{
			seed_set = 1;
			seed_val = (DWORD) strtoul (w[1], NULL, 0);
		}
		else if (!strcmp (w[0], "every") && nw > 1)
			ap_every = strtoul (w[1], NULL, 0);
		else if (!strcmp (w[0], "isect"))
			autoplay_isect = nw < 2 || atoi (w[1]);
		else if (!strcmp (w[0], "full"))
			ap_full = nw < 2 || atoi (w[1]);
		else if (!strcmp (w[0], "trace"))
			ap_trace = nw < 2 || atoi (w[1]);
		else if (!strcmp (w[0], "vtime"))
		{
			/* a fixed start, the same on both builds: game code also uses
			 * absolute times (Battle () seeds the RNG with the clock).
			 * Ahead of any real start time (~20 min): no clock goes back */
			if (!autoplay_vtime)
				vclock = AUTOPLAY_VCLOCK0;
			autoplay_vtime = 1;
			ap_frames = 0;	/* frames count from here on both builds */
		}
#ifdef __ATARI__
		else if (!strcmp (w[0], "tunes"))
		{	/* (stage 93) tunes [MAXSECS [MINSECS]]: every module played once
			 * to its real end - vtime's sessions take a tune's length from
			 * VLEN.TXT and never ask the sound code */
			extern void asnd_tunes_test (long lo, long hi);
			asnd_tunes_test (nw > 2 ? atoi (w[2]) : 0, nw > 1 ? atoi (w[1])
					: 9999);
		}
#endif
		else if (!strcmp (w[0], "dump") && nw > 1)
			dump (w[1]);
		else if (!strcmp (w[0], "meleedump"))
			melee_dump ();
		else if (!strcmp (w[0], "shot") && nw > 1)
			autoplay_platform_shot (w[1]);
		else if (!strcmp (w[0], "quit"))
			ap_quit (0);
		else if (!strcmp (w[0], "hang"))
		{	/* (stage 98) for ever: Control + Alt + Undo held gets out */
			out ("## hanging\n");
#ifdef __ATARI__
			out_flush ();
#endif
			for (;;)
				;
		}
		else if (!strcmp (w[0], "real") && nw > 1)
		{	/* (stage 98) for so many seconds of the clock the real
			 * keyboard and sticks play (tests of the input itself) */
			c_type = C_REAL;
			c_until = GetTimeCounter () + atol (w[1]) * ONE_SECOND;
			autoplay_real = 1;
			out ("## real controls for %s s\n", w[1]);
#ifdef __ATARI__
			out_flush ();
#endif
			return;
		}
		else if (!strcmp (w[0], "wait") && nw > 1)
		{
			c_type = C_KEYS;
			c_left = atol (w[1]);
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_release = 0;
			return;
		}
		else if (!strcmp (w[0], "type") && nw > 1)
		{
			char *q;
			c_text[0] = 0;
			for (i = 1; i < nw; i++)
			{
				if (i > 1)
					strncat (c_text, "_", sizeof c_text - strlen (c_text) - 1);
				strncat (c_text, w[i], sizeof c_text - strlen (c_text) - 1);
			}
			for (q = c_text; *q; q++)
				if (*q == '_')
					*q = ' ';
			c_type = C_TYPE;
			return;
		}
		else if (!strcmp (w[0], "press") || !strcmp (w[0], "fly")
				|| !strcmp (w[0], "fly2"))
		{
			int fly = w[0][0] == 'f';
			int pl = (w[0][3] == '2');
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_left = fly ? -1 : 1;
			for (i = 1; i < nw; i++)
			{
				int k;
				if (w[i][0] >= '0' && w[i][0] <= '9')
				{
					c_left = atol (w[i]);
					continue;
				}
				k = fly ? find_key (fly_names, NUM_KEYS, w[i])
						: find_key (menu_names, NUM_MENU_KEYS, w[i]);
				if (k < 0)
				{
					out ("## bad key '%s'\n", w[i]);
					continue;
				}
				if (fly)
					c_fly[pl] |= 1u << k;
				else
					c_menu |= 1ul << k;
			}
			if (c_left < 0)
				c_left = 1;
			c_release = !fly;
			c_type = C_KEYS;
			return;
		}
		else if (!strcmp (w[0], "land") && nw > 1)
		{	/* lander: fetch objects of one kind (minerals, energy, bio)
			 * N times (pick-ups by hold level for minerals), MAX frames */
			c_type = C_LAND;
			c_arg = !strcmp (w[1], "energy") ? 1 : !strcmp (w[1], "bio")
					? 2 : 0;
			c_view = nw > 2 ? atoi (w[2]) : 1000;	/* pick-ups left */
			c_left = nw > 3 ? atol (w[3]) : 20000;
			c_level = -1;
			ap_modal = 0;
			/* (stage 22) land KIND N MAX HOLD [SHOT]: a modal wait (the
			 * discovery report) sees no key for HOLD frames - the text
			 * types out as for a player - and SHOT is taken at its end */
			c_mhold = nw > 4 ? atol (w[4]) : 0;
			c_mshot[0] = 0;
			if (nw > 5)
			{
				strncpy (c_mshot, w[5], sizeof c_mshot - 1);
				c_mshot[sizeof c_mshot - 1] = 0;
			}
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_release = 0;
			return;
		}
		else if (!strcmp (w[0], "hsgo") && nw > 2)
		{	/* hyperspace: fly to universe X Y (the starmap's numbers
			 * x 10, as in plandata.c) until hyperspace is left */
			c_type = C_HSGO;
			hs_tx = atoi (w[1]);
			hs_ty = atoi (w[2]);
			c_left = nw > 3 ? atol (w[3]) : 40000;
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_release = 0;
			return;
		}
		else if (!strcmp (w[0], "fight"))
		{	/* player 1 (the flagship's side) flies by fight_steer while
			 * DoBattle runs, MAX frames */
			c_type = C_FIGHT;
			c_left = nw > 1 ? atol (w[1]) : 40000;
			c_soft = nw > 2 && !strcmp (w[2], "soft");
			c_view = 0;
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_release = 0;
			return;
		}
		else if (!strcmp (w[0], "talk"))
		{	/* first response at every response menu, N times at most,
			 * until the conversation is over */
			c_type = C_TALK;
			c_arg = nw > 1 ? atoi (w[1]) : 60;
			n_picks = 0;
			if (nw > 2)
			{	/* K or K1,K2,... (the last one repeats) */
				char *q = w[2];
				while (*q && n_picks < MAX_PICKS)
				{
					picks[n_picks++] = !strncmp (q, "last", 4) ? -1
							: atoi (q);
					while (*q && *q != ',')
						q++;
					if (*q == ',')
						q++;
				}
			}
			i_pick = 0;
			talk_pick = n_picks ? picks[0] : 0;
			c_view = 0;	/* frames outside the comm functions */
			c_left = 0;	/* 1: the release frame is next */
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_release = 0;
			return;
		}
		else if (!strcmp (w[0], "ipgo") && nw > 1)
		{	/* steer to body N until the view changes (inner system
			 * entered / left) or IP flight ends (orbit) */
			c_type = C_IPGO;
			c_arg = !strcmp (w[1], "out") ? AUTOPLAY_IPGO_OUT
					: !strcmp (w[1], "ship") ? AUTOPLAY_IPGO_SHIP
					: atoi (w[1]);
			c_view = -1;
			c_left = nw > 2 ? atol (w[2]) : 20000;
			autoplay_ip_direct = nw > 3 && !strcmp (w[3], "direct");
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_release = 0;
			return;
		}
		else if ((!strcmp (w[0], "until") || !strcmp (w[0], "untilnot"))
				&& nw > 1)
		{
			c_type = w[0][5] ? C_UNTILNOT : C_UNTIL;
			strncpy (c_func, w[1], sizeof c_func - 1);
			c_func[sizeof c_func - 1] = 0;
			c_left = nw > 2 ? atol (w[2]) : 30000;
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_release = 0;
			return;
		}
		else
			out ("## unknown command '%s'\n", w[0]);
	}
	/* end of script: hand the controls back */
	if (ap_in)
	{
		out ("== end of script at frame %lu\n", ap_frames);
		out_flush ();
		fclose (ap_in);
		ap_in = NULL;
	}
}

static void
ap_init (void)
{
	const char *in, *o;
	ap_inited = 1;
#ifndef __ATARI__
	autoplay_game_thread = SDL_ThreadID ();
#endif
#ifdef __ATARI__
	in = "AUTOPLAY.TXT";
	o = "DUMPS.TXT";
#else
	in = getenv ("UQM_AUTOPLAY");
	o = getenv ("UQM_AUTOPLAY_OUT");
	if (!o)
		o = "dumps.txt";
#endif
	autoplay_wanted = 0;
	if (!in)
		return;
	ap_in = fopen (in, "r");
	if (!ap_in)
		return;
	autoplay_wanted = 1;
	ap_out = fopen (o, "w");
#ifdef __ATARI__
	ap_ob = malloc (AP_OB);
#endif
	autoplay_on = 1;
	out ("== autoplay\n");
	log_add (log_Info, "autoplay: script %s", in);
	next_command ();
}

static void
set_controls (void)
{
	int i, j, p;
	for (i = 0; i < NUM_MENU_KEYS; i++)
		ImmediateInputState.menu[i] = (c_menu >> i) & 1;
	for (i = 0; i < NUM_TEMPLATES; i++)
		for (j = 0; j < NUM_KEYS; j++)
			ImmediateInputState.key[i][j] = 0;
	for (p = 0; p < 2; p++)
		for (j = 0; j < NUM_KEYS; j++)
			if ((c_fly[p] >> j) & 1)
				ImmediateInputState.key[PlayerControls[p]][j] = 1;
}

/* "fight": player 1's ship in battle, flown as a player would kite: face
 * the enemy ship and fire when aligned, back off (and use the special)
 * when it is close, close in when it is far. Reads the elements only;
 * integer maths, so both builds press the same keys. */
static unsigned
fight_steer (void)
{
	HELEMENT h, hn;
	ELEMENT *me = NULL, *foe = NULL;
	STARSHIP *sp;
	long dx, dy, dist;
	COUNT want, d;
	unsigned k = 0;
	for (h = GetHeadElement (); h; h = hn)
	{
		ELEMENT *e;
		LockElement (h, &e);
		hn = GetSuccElement (e);
		if ((e->state_flags & PLAYER_SHIP) && e->crew_level
				&& !(e->state_flags & (DISAPPEARING | NONSOLID)))
		{
			if (e->playerNr == 0)
				me = e;
			else if (e->playerNr == 1)
				foe = e;
		}
		UnlockElement (h);
	}
	if (!me || !foe)
		return 0;
	GetElementStarShip (me, &sp);
	if (!sp)
		return 0;
	if (ap_god && me->crew_level < 40)
		me->crew_level = 40;
	if (LOBYTE (GLOBAL (CurrentActivity)) == IN_LAST_BATTLE)
	{	/* (stage 24) the Sa-Matra: shoot the nearest shield generator
		 * (the elements of mass MAX_SHIP_MASS * 10) from close by; when
		 * none is left fly into the Sa-Matra (its gate: the bomb). Use
		 * with "cheat god 1": no dodging of sentinels and comets here. */
		ELEMENT *gen = NULL;
		long best = 0x7fffffffL;
		for (h = GetHeadElement (); h; h = hn)
		{
			ELEMENT *e;
			LockElement (h, &e);
			hn = GetSuccElement (e);
			if (e->playerNr == 1 && !(e->state_flags & (PLAYER_SHIP
					| DISAPPEARING)) && e->mass_points == MAX_SHIP_MASS * 10
					&& e->hit_points > 0)
			{
				long gx = WRAP_DELTA_X ((long) e->current.location.x
						- me->current.location.x);
				long gy = WRAP_DELTA_Y ((long) e->current.location.y
						- me->current.location.y);
				long gd = gx * gx + gy * gy;
				if (gd < best)
				{
					best = gd;
					gen = e;
				}
			}
			UnlockElement (h);
		}
		if (gen)
			foe = gen;
		dx = (long) foe->current.location.x - me->current.location.x;
		dy = (long) foe->current.location.y - me->current.location.y;
		dx = WRAP_DELTA_X (dx);
		dy = WRAP_DELTA_Y (dy);
		dist = square_root (dx * dx + dy * dy);
		want = NORMALIZE_FACING (ANGLE_TO_FACING (ARCTAN ((SIZE) dx,
				(SIZE) dy)));
		d = NORMALIZE_FACING (want - sp->ShipFacing);
		if (d)
			k |= (d < 8) ? (1u << KEY_RIGHT) : (1u << KEY_LEFT);
		if (!gen)
		{	/* into the gate */
			if (d <= 1 || d >= 15)
				k |= 1u << KEY_UP;
			return k;
		}
		if ((d <= 1 || d >= 15) && dist > DISPLAY_TO_WORLD (120))
			k |= 1u << KEY_UP;
		if (d == 0 || (dist < DISPLAY_TO_WORLD (150) && (d <= 1 || d >= 15)))
			k |= 1u << KEY_WEAPON;
		return k;
	}
	dx = (long) foe->current.location.x - me->current.location.x;
	dy = (long) foe->current.location.y - me->current.location.y;
	dx = WRAP_DELTA_X (dx);
	dy = WRAP_DELTA_Y (dy);
	dist = square_root (dx * dx + dy * dy);
	want = NORMALIZE_FACING (ANGLE_TO_FACING (ARCTAN ((SIZE) dx, (SIZE) dy)));
	if (dist < DISPLAY_TO_WORLD (110))
	{	/* too close: turn away and run, special (point defence...) */
		want = NORMALIZE_FACING (want + ANGLE_TO_FACING (HALF_CIRCLE));
		k |= 1u << KEY_SPECIAL;
	}
	d = NORMALIZE_FACING (want - sp->ShipFacing);
	if (d)
		k |= (d < 8) ? (1u << KEY_RIGHT) : (1u << KEY_LEFT);
	if (dist < DISPLAY_TO_WORLD (110))
	{
		if (d <= 2 || d >= 14)
			k |= 1u << KEY_UP;
	}
	else
	{
		if ((d <= 1 || d >= 15) && dist > DISPLAY_TO_WORLD (260))
			k |= 1u << KEY_UP;
		if (d == 0 || (dist < DISPLAY_TO_WORLD (200) && (d <= 1 || d >= 15)))
			k |= 1u << KEY_WEAPON;
	}
	return k;
}

/* "hsgo": the flagship in hyperspace towards universe (hs_tx, hs_ty):
 * steer the velocity (inertial flight), thrust when the nose is right */

static unsigned
hs_steer (void)
{
	HELEMENT h, hn;
	ELEMENT *me = NULL;
	STARSHIP *sp;
	long dx, dy;
	SIZE vx, vy, ex, ey, m, inc;
	COUNT a, want, d;
	unsigned k = 0;
	for (h = GetHeadElement (); h; h = hn)
	{
		ELEMENT *e;
		LockElement (h, &e);
		hn = GetSuccElement (e);
		if ((e->state_flags & PLAYER_SHIP) && e->playerNr == 0)
			me = e;
		UnlockElement (h);
	}
	if (!me)
		return 0;
	GetElementStarShip (me, &sp);
	if (!sp || !sp->RaceDescPtr)
		return 0;
	dx = (long) UNIVERSE_TO_LOGX (hs_tx) - GLOBAL_SIS (log_x);
	dy = (long) UNIVERSE_TO_LOGY (hs_ty) - GLOBAL_SIS (log_y);
	while (dx > 16000 || dx < -16000 || dy > 16000 || dy < -16000)
	{
		dx /= 2;
		dy /= 2;
	}
	a = ARCTAN ((SIZE) dx, (SIZE) dy);
	m = WORLD_TO_VELOCITY (sp->RaceDescPtr->characteristics.max_thrust);
	inc = WORLD_TO_VELOCITY (
			sp->RaceDescPtr->characteristics.thrust_increment);
	GetCurrentVelocityComponents (&me->velocity, &vx, &vy);
	ex = COSINE (a, m) - vx;
	ey = SINE (a, m) - vy;
	if ((long) ex * ex + (long) ey * ey > (long) inc * inc)
		a = ARCTAN (ex, ey);
	want = NORMALIZE_FACING (ANGLE_TO_FACING (a));
	d = NORMALIZE_FACING (want - sp->ShipFacing);
	if (d)
		k |= (d < 8) ? (1u << KEY_RIGHT) : (1u << KEY_LEFT);
	if (d <= 1 || d >= 15)
		k |= 1u << KEY_UP;
	return k;
}

/* (stage 98) a menu's selection moved ("real" only) */
void
autoplay_sel (const char *menu, int state)
{
	if (autoplay_real)
		out ("## %s: %d at %lu ms\n", menu, state, (unsigned long)
				GetTimeCounter () * 1000 / ONE_SECOND);
}

void
autoplay_input (void)
{
	if (!ap_inited)
		ap_init ();
	if (!autoplay_on)
		return;
#ifdef __ATARI__
	tprof_frame ();
#endif
	if (!ap_in && c_type == C_NONE)
		return;		/* script over: real controls */
	for (;;)
	{
		if (c_type == C_NONE)
		{
			next_command ();
			if (c_type == C_NONE)
			{	/* the end: all up once */
				c_menu = 0;
				c_fly[0] = c_fly[1] = 0;
				set_controls ();
				return;
			}
		}
		if (c_type == C_REAL)
		{
			if (GetTimeCounter () < c_until)
				return;
			autoplay_real = 0;
			c_type = C_NONE;
			continue;
		}
		if (c_type == C_UNTIL || c_type == C_UNTILNOT)
		{
			/* reached once the function has run at least one frame (many
			 * initialise on their first call and ignore the controls) */
			int same = !strcmp (cur_func, c_func) && cur_runs >= 2;
			if (same == (c_type == C_UNTIL))
			{
				out ("## %s %s at frame %lu\n", c_type == C_UNTIL
						? "reached" : "left", c_func, ap_frames);
				c_type = C_NONE;
				continue;
			}
			if (c_left-- <= 0)
			{
				out ("== FAIL: %s %s not met (running: %s)\n",
						c_type == C_UNTIL ? "until" : "untilnot", c_func,
						cur_func);
				dump ("fail");
				ap_quit (3);
			}
			break;
		}
		if (c_type == C_IPGO)
		{
			unsigned k;
			int v = 0, r;
			r = autoplay_ip_steer (c_arg, &k, &v);
			if (!r || (c_view >= 0 && v != c_view))
			{
				out ("## ipgo %d done at frame %lu (%s)\n", c_arg, ap_frames,
						!r ? "flight over" : v == 2 ? "inner system"
						: "outer system");
				c_type = C_NONE;
				c_fly[0] = 0;
				continue;
			}
			c_view = v;
			if (c_left-- <= 0)
			{
				out ("== FAIL: ipgo %d\n", c_arg);
				dump ("fail");
				ap_quit (3);
			}
			c_fly[0] = k;
			break;
		}
		if (c_type == C_LAND && !ap_doinput)
		{	/* a modal wait inside the lander (a discovery report:
			 * pages wait for a new button, the end for no input):
			 * nothing down, select every other frame */
			if (!ap_modal++)
				out ("## land: modal wait at frame %lu\n", ap_frames);
			c_fly[0] = 0;
			if (!strcmp (c_mshot, "release"))
			{	/* (stage 34) land ... 0 release: the script ends here and
				 * the real controls take over (keys sent to the emulator:
				 * the input layer's own paths, held keys and all) */
				out ("## land: controls released at frame %lu\n", ap_frames);
				c_menu = 0;
				c_fly[0] = c_fly[1] = 0;
				set_controls ();
				if (ap_in)
					fclose (ap_in);
				ap_in = NULL;
				c_type = C_NONE;
				return;
			}
			if (ap_modal <= c_mhold)
			{	/* (stage 22) reading: nothing down */
				if (ap_modal == c_mhold && c_mshot[0])
					autoplay_platform_shot (c_mshot);
				c_menu = 0;
				break;
			}
			c_menu = ((ap_modal - c_mhold) & 1) ? 0 : 1ul << KEY_MENU_SELECT;
			break;
		}
		if (c_type == C_LAND)
		{	/* scan types: MINERAL_SCAN 0, ENERGY_SCAN 1, BIOLOGICAL_SCAN 2 */
			unsigned k = 0;
			int lv = 0, r;
			if (ap_modal)
			{
				out ("## land: modal wait over at frame %lu (%lu frames)\n",
						ap_frames, ap_modal);
				ap_modal = 0;
				c_menu = 0;
				/* (stage 30) an energy / bio pick-up with a report counts
				 * (the Androsynth ruins' nodes stay on the map) */
				if (c_arg != 0)
					c_view--;
			}
			r = autoplay_land_steer (c_arg, &k, &lv);
			if (r == 1 && c_level >= 0 && lv != c_level)
			{
				out ("## land: hold %d at frame %lu\n", lv, ap_frames);
				c_view--;
			}
			if (r == 1)
				c_level = lv;
			if (r != 1 || c_view <= 0)
			{
				out ("## land done at frame %lu (%s, hold %d)\n", ap_frames,
						r == 0 ? "not on the surface" : r == 2
						? "nothing to fetch" : "count reached", lv);
				c_type = C_NONE;
				c_fly[0] = 0;
				continue;
			}
			if (c_left-- <= 0)
			{
				out ("== FAIL: land\n");
				dump ("fail");
				ap_quit (3);
			}
			c_fly[0] = k;
			break;
		}
		if (c_type == C_HSGO)
		{
			if (strcmp (cur_func, "DoBattle")
					|| LOBYTE (GLOBAL (CurrentActivity)) != IN_HYPERSPACE
					|| (GLOBAL (CurrentActivity) & (START_ENCOUNTER
					| START_INTERPLANETARY)))
			{
				out ("## hsgo %d %d done at frame %lu (%s, activity %04x, "
						"at %d,%d)\n", hs_tx, hs_ty, ap_frames, cur_func,
						(unsigned) GLOBAL (CurrentActivity),
						(int) LOGX_TO_UNIVERSE (GLOBAL_SIS (log_x)),
						(int) LOGY_TO_UNIVERSE (GLOBAL_SIS (log_y)));
				c_type = C_NONE;
				c_fly[0] = 0;
				continue;
			}
			if (c_left-- <= 0)
			{
				out ("== FAIL: hsgo\n");
				dump ("fail");
				ap_quit (3);
			}
			c_fly[0] = hs_steer ();
			break;
		}
		if (c_type == C_FIGHT)
		{
			if (strcmp (cur_func, "DoBattle"))
			{
				out ("## fight over at frame %lu (%s)\n", ap_frames, cur_func);
				c_type = C_NONE;
				c_fly[0] = 0;
				continue;
			}
			if (c_left-- <= 0 && c_soft)
			{	/* (stage 38) the battle goes on, the script with it */
				out ("## fight stopped at frame %lu (soft limit)\n", ap_frames);
				c_type = C_NONE;
				c_fly[0] = 0;
				continue;
			}
			if (c_left < 0)
			{
				out ("== FAIL: fight\n");
				dump ("fail");
				ap_quit (3);
			}
			c_fly[0] = fight_steer ();
			break;
		}
		if (c_type == C_TALK)
		{
			int in_comm = !strcmp (cur_func, "DoCommunication")
					|| !strcmp (cur_func, "DoTalkSegue")
					|| !strcmp (cur_func, "DoLastReplay")
					|| !strcmp (cur_func, "DoConvSummary");
			c_menu = 0;
			if (!in_comm)
			{
				if (++c_view >= 2)
				{
					out ("## talk over at frame %lu (%s)\n", ap_frames,
							cur_func);
					c_type = C_NONE;
					continue;
				}
				break;
			}
			c_view = 0;
			/* c_left: 0 ready; odd = a release frame comes next; 2 + 2n =
			 * n more moves, then select (moves: down, or one up for
			 * "last" - the menu wraps) */
			if (c_left & 1)
				c_left--;	/* release frame */
			else if (c_left == 2)
			{
				out ("## talk: response %d at frame %lu\n", talk_pick,
						ap_frames);
				c_menu = 1ul << KEY_MENU_SELECT;
				c_left = 1;
			}
			else if (c_left > 2)
			{
				c_menu = 1ul << (talk_pick < 0 ? KEY_MENU_UP
						: KEY_MENU_DOWN);
				c_left -= 1;	/* release next, then one move less */
			}
			else if (!strcmp (cur_func, "DoCommunication") && cur_runs >= 2)
			{
				if (c_arg-- <= 0)
				{
					out ("== FAIL: talk: too many responses\n");
					dump ("fail");
					ap_quit (3);
				}
				if (n_picks)
					talk_pick = picks[i_pick < n_picks ? i_pick++
							: n_picks - 1];
				c_left = 2 + 2 * (talk_pick < 0 ? 1 : talk_pick);
				if (c_left == 2)
				{
					out ("## talk: response at frame %lu\n", ap_frames);
					c_menu = 1ul << KEY_MENU_SELECT;
					c_left = 1;
				}
				else
				{
					c_menu = 1ul << (talk_pick < 0 ? KEY_MENU_UP
							: KEY_MENU_DOWN);
					c_left -= 1;
				}
			}
			break;
		}
		if (c_type == C_TYPE)
		{
			TFB_AutoplayChars (c_text);
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_type = C_NONE;
			break;
		}
		/* C_KEYS */
		if (c_left > 0)
		{
			c_left--;
			break;
		}
		if (c_release)
		{	/* one frame up after a press */
			c_release = 0;
			c_menu = 0;
			c_fly[0] = c_fly[1] = 0;
			c_left = 0;
			set_controls ();
			ap_frames++;
			ap_doinput = 0;
			c_type = C_NONE;
			return;
		}
		c_type = C_NONE;
	}
	set_controls ();
	ap_frames++;
	ap_doinput = 0;
#ifdef __ATARI__
	{	/* (stage 18) a frame without the bottom border: where (UQM.LOG
		 * only - the dumps stay the oracle's) */
		extern volatile long hw_tb_late, hw_tb_wrong, hw_vbl_count;
		static long late0, wrong0;
		if (hw_tb_late != late0 || hw_tb_wrong != wrong0)
		{
			log_add (log_Info, "border: %s at frame %lu (%s, VBL %ld)",
					hw_tb_late != late0 ? "late" : "wrong target", ap_frames,
					cur_func, hw_vbl_count);
			late0 = hw_tb_late;
			wrong0 = hw_tb_wrong;
		}
		{	/* (stage 38) late raster band splits, by input function
			 * (logged at quit: ap_band_log) */
			extern volatile long hw_cb_late;
			static long cbl0;
			if (hw_cb_late != cbl0)
			{
				ap_band_add (cur_func, hw_cb_late - cbl0);
				cbl0 = hw_cb_late;
			}
		}
		{	/* (stage 20) a switch that landed late (see hw.s) */
			extern volatile long hw_tb_pslow, hw_tb_bhalt;
			extern volatile short hw_tb_pmax;
			static long slow0;
			if (hw_tb_pslow != slow0)
			{
				log_add (log_Info, "border: switch late at frame %lu (%s, "
						"VBL %ld; most %d bytes past the sync point, %ld"
						" blits halted so far)", ap_frames, cur_func,
						hw_vbl_count, hw_tb_pmax, hw_tb_bhalt);
				slow0 = hw_tb_pslow;
			}
		}
	}
#endif
	if (ap_every && !(ap_frames % ap_every))
	{
		char n[24];
		sprintf (n, "f%lu", ap_frames);
		dump (n);
	}
	if (ap_dirty)
	{
		out_flush ();
		ap_dirty = 0;
	}
}

int autoplay_isect;	/* log DrawablesIntersect calls ("isect 1") */

void
autoplay_isect_log (INTERSECT_CONTROL *c0, INTERSECT_CONTROL *c1,
		TIME_VALUE max, TIME_VALUE r)
{
	INTERSECT_CONTROL *c[2];
	int i;
	c[0] = c0;
	c[1] = c1;
	out ("  isect f%lu max %d -> %d:", ap_frames, (int) max, (int) r);
	for (i = 0; i < 2; i++)
	{
		FRAME f = c[i]->IntersectStamp.frame;
		RECT rc;
		if (f)
			GetFrameRect (f, &rc);
		else
			rc.corner.x = rc.corner.y = rc.extent.width = rc.extent.height = 0;
		out (" [%d,%d -> %d,%d fr %d %d,%d %dx%d]",
				c[i]->IntersectStamp.origin.x, c[i]->IntersectStamp.origin.y,
				c[i]->EndPoint.x, c[i]->EndPoint.y,
				f ? GetFrameIndex (f) : -1, rc.corner.x, rc.corner.y,
				rc.extent.width, rc.extent.height);
	}
	out ("\n");
}

/* the battle display list just before it is drawn: a primitive that is on
 * the free list must not be in it (logged, 20 times at most) */
void
autoplay_displist (void)
{
	static unsigned char isfree[MAX_DISPLAY_PRIMS];
	static int nlog;
	extern PRIM_LINKS DisplayLinks;
	COUNT i, prev = END_OF_LIST, k = 0;
	if (nlog >= 20)
		return;
	memset (isfree, 0, sizeof isfree);
	for (i = DisplayFreeList; i != END_OF_LIST && k < MAX_DISPLAY_PRIMS;
			i = GetSuccLink (GetPrimLinks (&DisplayArray[i])), k++)
		isfree[i] = 1;
	k = 0;
	for (i = GetPredLink (DisplayLinks); i != END_OF_LIST
			&& k < MAX_DISPLAY_PRIMS;
			prev = i, i = GetSuccLink (GetPrimLinks (&DisplayArray[i])), k++)
		if (isfree[i])
		{
			out ("## displist: free prim %d (type %d) linked after prim %d"
					" (type %d) at frame %lu\n", i,
					GetPrimType (&DisplayArray[i]), prev,
					prev == END_OF_LIST ? -1
					: GetPrimType (&DisplayArray[prev]), ap_frames);
			out_flush ();
			nlog++;
			break;
		}
}

/* FreeElement: is the element's primitive in the display list being built
 * (RedrawQueue; the list is empty outside it)? Then DrawBatch would walk
 * from it into the free list. */
void
autoplay_freeprim (void *element, void *caller)
{
	ELEMENT *e = element;
	extern PRIM_LINKS DisplayLinks;
	static int nlog;
	COUNT i, k = 0;
	if (nlog >= 40 || !ap_full)	/* (only while "full" is on) */
		return;
	for (i = GetPredLink (DisplayLinks); i != END_OF_LIST
			&& k < MAX_DISPLAY_PRIMS;
			i = GetSuccLink (GetPrimLinks (&DisplayArray[i])), k++)
		if (i == e->PrimIndex)
		{
			out ("## freed while linked: prim %d (type %d) pl %d fl %04x"
					" mass %d life %d crew %d at %d,%d, frame %lu, caller %p\n",
					i, GetPrimType (&DisplayArray[i]), e->playerNr,
					(unsigned) (e->state_flags & 0xffff), e->mass_points,
					e->life_span, e->crew_level, e->current.location.x,
					e->current.location.y, ap_frames, caller);
			out_flush ();
			nlog++;
			break;
		}
}

TimeCount
autoplay_time (TimeCount real)
{
	if (!autoplay_vtime)
		return real;
	if (autoplay_real)
	{	/* the clock itself, on from where the virtual one stood */
		static TimeCount r0;
		static int had;
		if (had != autoplay_real)
		{
			had = autoplay_real;
			r0 = real - vclock;
		}
		return real - r0;
	}
#ifndef __ATARI__
	{	/* only the game thread runs on virtual time */
		extern unsigned long SDL_ThreadID (void);
		extern unsigned long autoplay_game_thread;
		if (SDL_ThreadID () != autoplay_game_thread)
			return real;
	}
#endif
	return vclock;
}

int
autoplay_sleep (TimeCount until)
{
	if (!autoplay_vtime || autoplay_real)
		return 0;
#ifndef __ATARI__
	{
		extern unsigned long SDL_ThreadID (void);
		extern unsigned long autoplay_game_thread;
		if (SDL_ThreadID () != autoplay_game_thread)
			return 0;
	}
#endif
	vswitches = 0;
	if (ap_sleeplog && (SDWORD) (until - vclock) > 0)	/* the ones that count */
		out ("  sleep f%lu v%lu until %lu\n", ap_frames, (unsigned long) vclock,
				(unsigned long) until);
#ifndef __ATARI__
	/* AP_SLEEPLOG=F: every sleep from frame F on, with the virtual clock
	 * and callers (oracle.sh SETARCH=1, addr2line): finds clock drift */
	if (getenv ("AP_SLEEPLOG") && ap_frames >= (unsigned long) atol (getenv ("AP_SLEEPLOG")))
	{
		extern int backtrace (void **, int);
		void *bt[6] = {0};
		backtrace (bt, 6);
		log_add (log_Info, "SLEEP f%lu v %u until %u from %p %p %p %p", ap_frames,
				(unsigned) vclock, (unsigned) until, bt[2], bt[3], bt[4], bt[5]);
	}
#endif
	if ((SDWORD) (until - vclock) > 0)	/* 32 bits on both builds */
		vclock = until;
	return 1;
}

void
autoplay_taskswitch (void)
{
	if (!autoplay_vtime)
		return;
#ifndef __ATARI__
	{
		extern unsigned long SDL_ThreadID (void);
		extern unsigned long autoplay_game_thread;
		if (SDL_ThreadID () != autoplay_game_thread)
			return;
	}
#endif
	/* not a tick per call: on Linux the game thread also task-switches
	 * while it waits for the renderer, a real-time number of times. Only a
	 * real busy-wait (a million switches without a sleep) moves the clock. */
	if (++vswitches >= 1000000L)
	{
		vswitches = 0;
		vclock++;
	}
}

int
autoplay_seed (DWORD *seed)
{
	if (!autoplay_on || !seed_set)
		return 0;
	*seed = seed_val;
	return 1;
}

/* music by the virtual clock: lengths of tunes played once come from
 * VLEN.TXT (path ms, made from the sound pack by tools/mkvlen.py); other
 * tunes are taken to last 3 s */
#define MAX_TUNES 64
static struct { void *ref; long ms; } tunes[MAX_TUNES];
static int n_tunes;
static void *play_ref;
static int play_cont;
static TimeCount play_start, play_len;

static long
tune_ms (const char *path)
{
	FILE *f;
	char line[160];
	long ms = 3000;
	f = fopen ("VLEN.TXT", "r");
	if (!f)
		return ms;
	while (fgets (line, sizeof line, f))
	{
		char p[128];
		long v;
		if (sscanf (line, "%127s %ld", p, &v) == 2 && !strcmp (p, path))
		{
			ms = v;
			break;
		}
	}
	fclose (f);
	return ms;
}

void
autoplay_music_loaded (void *ref, const char *path)
{
	int i;
	if (!autoplay_on || !ref)
		return;
	for (i = 0; i < n_tunes; i++)
		if (tunes[i].ref == ref)
			break;
	if (i == n_tunes)
	{
		if (n_tunes == MAX_TUNES)
			i = MAX_TUNES - 1;
		else
			n_tunes++;
	}
	tunes[i].ref = ref;
	tunes[i].ms = tune_ms (path);
}

void
autoplay_music_play (void *ref, int continuous)
{
	int i;
	long ms = 3000;
	if (!autoplay_on)
		return;
	for (i = 0; i < n_tunes; i++)
		if (tunes[i].ref == ref)
			ms = tunes[i].ms;
	play_ref = ref;
	play_cont = continuous;
	play_start = GetTimeCounter ();
	play_len = (TimeCount) (ms * ONE_SECOND / 1000);
}

void
autoplay_music_stop (void)
{
	play_ref = NULL;
}

int
autoplay_music_playing (void *ref, int real)
{
	if (!autoplay_vtime)
		return real;
	if (!play_ref)
		return 0;
	if (ref != (void *) ~0 && ref != play_ref)
		return 0;
	if (play_cont)
		return 1;
	return (SDWORD) (GetTimeCounter () - play_start) < (SDWORD) play_len;
}
