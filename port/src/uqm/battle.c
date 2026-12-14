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

#include "battle.h"
#ifdef __ATARI__
#include "atari/atari.h"
#endif

#include "battlecontrols.h"
#include "controls.h"
#include "init.h"
#include "element.h"
#include "ship.h"
#include "process.h"
#include "tactrans.h"
		// for flee_preprocess()
#include "intel.h"
#ifdef NETPLAY
#	include "supermelee/netplay/netmelee.h"
#	ifdef NETPLAY_CHECKSUM
#		include "supermelee/netplay/checksum.h"
#	endif
#	include "supermelee/netplay/notifyall.h"
#endif
#include "supermelee/pickmele.h"
#include "resinst.h"
#include "nameref.h"
#include "setup.h"
#include "settings.h"
#include "sounds.h"
#include "libs/async.h"
#include "libs/graphics/gfx_common.h"
#include "libs/log.h"
#include "libs/mathlib.h"
#include "uqm/autoplay.h"


BYTE battle_counter[NUM_SIDES];
		// The number of ships still available for battle to each side.
		// A ship that has warped out is no longer available.
BOOLEAN instantVictory;
size_t battleInputOrder[NUM_SIDES];
		// Indices of the sides in the order their input is processed.
		// Network sides are last so that the sides will never be waiting
		// on eachother, and games with a 0 frame delay are theoretically
		// possible.
#ifdef NETPLAY
BattleFrameCounter battleFrameCount;
		// Used for synchronisation purposes during netplay.
#endif

static BOOLEAN
RunAwayAllowed (void)
{
	return (LOBYTE (GLOBAL (CurrentActivity)) == IN_ENCOUNTER
			|| LOBYTE (GLOBAL (CurrentActivity)) == IN_LAST_BATTLE)
			&& GET_GAME_STATE (STARBASE_AVAILABLE)
			&& !GET_GAME_STATE (BOMB_CARRIER);
}

static void
DoRunAway (STARSHIP *StarShipPtr)
{
	ELEMENT *ElementPtr;

	LockElement (StarShipPtr->hShip, &ElementPtr);
	if (GetPrimType (&DisplayArray[ElementPtr->PrimIndex]) == STAMP_PRIM
			&& ElementPtr->life_span == NORMAL_LIFE
			&& !(ElementPtr->state_flags & FINITE_LIFE)
			&& ElementPtr->mass_points != MAX_SHIP_MASS * 10
			&& !(ElementPtr->state_flags & APPEARING))
	{
		battle_counter[0]--;

		ElementPtr->turn_wait = 3;
		ElementPtr->thrust_wait = 4;
		ElementPtr->colorCycleIndex = 0;
		ElementPtr->preprocess_func = flee_preprocess;
		ElementPtr->mass_points = MAX_SHIP_MASS * 10;
		ZeroVelocityComponents (&ElementPtr->velocity);
		StarShipPtr->cur_status_flags &=
				~(SHIP_AT_MAX_SPEED | SHIP_BEYOND_MAX_SPEED);

		SetPrimColor (&DisplayArray[ElementPtr->PrimIndex],
				BUILD_COLOR (MAKE_RGB15 (0x0B, 0x00, 0x00), 0x2E));
				// XXX: I think this is supposed to be the same as the
				// first entry of the color cycle table in flee_preeprocess,
				// but it is slightly different (0x0A as red value). - SvdB.
		SetPrimType (&DisplayArray[ElementPtr->PrimIndex], STAMPFILL_PRIM);
	
		StarShipPtr->ship_input_state = 0;
	}
	UnlockElement (StarShipPtr->hShip);
}

static void
setupBattleInputOrder(void)
{
	size_t i;

#ifndef NETPLAY
	for (i = 0; i < NUM_SIDES; i++)
		battleInputOrder[i] = i;
#else
	int j;

	i = 0;
	// First put the locally controlled players in the array.
	for (j = 0; j < NUM_SIDES; j++) {
		if (!(PlayerControl[j] & NETWORK_CONTROL)) {
			battleInputOrder[i] = j;
			i++;
		}
	}
	
	// Next put the network controlled players in the array.
	for (j = 0; j < NUM_SIDES; j++) {
		if (PlayerControl[j] & NETWORK_CONTROL) {
			battleInputOrder[i] = j;
			i++;
		}
	}
#endif
}

BATTLE_INPUT_STATE
frameInputHuman (HumanInputContext *context, STARSHIP *StarShipPtr)
{
	(void) StarShipPtr;
	return CurrentInputToBattleInput (context->playerNr);
}

static void
ProcessInput (void)
{
	BOOLEAN CanRunAway;
	size_t sideI;

#ifdef NETPLAY
	netInput ();
#endif

	CanRunAway = RunAwayAllowed ();
		
	for (sideI = 0; sideI < NUM_SIDES; sideI++)
	{
		HSTARSHIP hBattleShip, hNextShip;
		size_t cur_player = battleInputOrder[sideI];

		for (hBattleShip = GetHeadLink (&race_q[cur_player]);
				hBattleShip != 0; hBattleShip = hNextShip)
		{
			BATTLE_INPUT_STATE InputState;
			STARSHIP *StarShipPtr;

			StarShipPtr = LockStarShip (&race_q[cur_player], hBattleShip);
			hNextShip = _GetSuccLink (StarShipPtr);

			if (StarShipPtr->hShip)
			{
				// TODO: review and see if we have to do this every frame, or
				//   if we can do this once somewhere
				StarShipPtr->control = PlayerControl[cur_player];
				
				InputState = PlayerInput[cur_player]->handlers->frameInput (
						PlayerInput[cur_player], StarShipPtr);

#if CREATE_JOURNAL
				JournalInput (InputState);
#endif /* CREATE_JOURNAL */
#ifdef NETPLAY
				if (!(PlayerControl[cur_player] & NETWORK_CONTROL))
				{
					BattleInputBuffer *bib = getBattleInputBuffer(cur_player);
					Netplay_NotifyAll_battleInput (InputState);
					flushPacketQueues ();

					BattleInputBuffer_push (bib, InputState);
							// Add this input to the end of the buffer.
					BattleInputBuffer_pop (bib, &InputState);
							// Get the input from the front of the buffer.
				}
#endif

				StarShipPtr->ship_input_state = 0;
				if (StarShipPtr->RaceDescPtr->ship_info.crew_level)
				{
					if (InputState & BATTLE_LEFT)
						StarShipPtr->ship_input_state |= LEFT;
					else if (InputState & BATTLE_RIGHT)
						StarShipPtr->ship_input_state |= RIGHT;
					if (InputState & BATTLE_THRUST)
						StarShipPtr->ship_input_state |= THRUST;
					if (InputState & BATTLE_WEAPON)
						StarShipPtr->ship_input_state |= WEAPON;
					if (InputState & BATTLE_SPECIAL)
						StarShipPtr->ship_input_state |= SPECIAL;

					if (CanRunAway && cur_player == 0 &&
							(InputState & BATTLE_ESCAPE))
						DoRunAway (StarShipPtr);
				}
			}

			UnlockStarShip (&race_q[cur_player], hBattleShip);
		}
	}
	
#ifdef NETPLAY
	flushPacketQueues ();
#endif

	if (GLOBAL (CurrentActivity) & (CHECK_LOAD | CHECK_ABORT))
		GLOBAL (CurrentActivity) &= ~IN_BATTLE;
}

#if DEMO_MODE || CREATE_JOURNAL
DWORD BattleSeed;
#endif /* DEMO_MODE */

static MUSIC_REF BattleRef;

void
BattleSong (BOOLEAN DoPlay)
{
	if (BattleRef == 0)
	{
		if (inHyperSpace ())
			BattleRef = LoadMusic (HYPERSPACE_MUSIC);
		else if (inQuasiSpace ())
			BattleRef = LoadMusic (QUASISPACE_MUSIC);
		else
			BattleRef = LoadMusic (BATTLE_MUSIC);
	}

	if (DoPlay)
		PlayMusic (BattleRef, TRUE, 1);
}

void
FreeBattleSong (void)
{
	DestroyMusic (BattleRef);
	BattleRef = 0;
}

#ifdef __ATARI__
int atari_bench;
int atari_bench_cpu2;	/* CPU2.TST: see melee.c, asnd_null.c */
extern int atari_flag_present (const char *name);
long atari_bframe;	/* the benchmark's battle frame (logs) */
int atari_fpslog;
int atari_realtime;	/* setup menu "Battle Speed" (config.atari_realtime) */
int atari_norender;	/* read by RedrawQueue */
static int atari_logiconly;
static TimeCount rt_sched;
static int rt_now;	/* this frame is paced in real time */
static long rt_drawn;	/* frames actually drawn */
unsigned long atari_bench_seed = 0x5eed1234;
#endif

/* FRZnnn.TST (nnn <= 60): hold battle frame nnn (battle start, warp-in) */
static int
atari_frz_early (long f)
{
	static int any = -1;
	char n[16];
	if (any < 0)
		{
			extern int atari_flag_glob (const char *);
			any = atari_flag_glob ("FRZ*.TST");
		}
	if (!any)
		return 0;
	n[0] = 'F'; n[1] = 'R'; n[2] = 'Z';
	n[3] = '0' + (char) (f / 100); n[4] = '0' + (char) (f / 10 % 10);
	n[5] = '0' + (char) (f % 10);
	strcpy (n + 6, ".TST");
	return atari_flag_present (n);
}

static BOOLEAN
DoBattle (BATTLE_STATE *bs)
{
	extern UWORD nth_frame;
	RECT r;
	BYTE battle_speed;

	SetMenuSounds (MENU_SOUND_NONE, MENU_SOUND_NONE);
#ifdef __ATARI__
	{	/* benchmark: time frames 100..700 of a seeded battle */
		static long bframe;
		static TimeCount bt0, bs0;
		static long blate0, bdrawn0;
		static unsigned long bhash[3];
		static int bcount[3];
		if (atari_bench)
		{
			bframe++;
			atari_bframe = bframe;
			{	/* battle start: frames 1-100 and the longest of them */
				static TimeCount bl;
				static long bmax, bmaxat;
				TimeCount now = GetTimeCounter ();
				if (bframe == 1)
					bs0 = now;
				else if (bframe <= 100 && (long) (now - bl) > bmax)
				{
					bmax = now - bl;
					bmaxat = bframe;
				}
				bl = now;
				if (bframe == 100)
					log_add (log_Info, "BENCH: start, frames 1-100 in %ld ticks"
							" (longest %ld, frame %ld)", (long) (now - bs0),
							bmax, bmaxat);
			}
			if (bframe == 100)
			{
				extern volatile long hw_tb_late;
				bt0 = GetTimeCounter ();
				blate0 = hw_tb_late;
				{
					extern volatile long hw_tb_slack;
					hw_tb_slack = 0x7fffffffL;
				}
				bdrawn0 = rt_drawn;
			}
			if ((bframe == 250 && atari_test_flag ("FREEZE.TST"))
					|| (bframe == 450 && atari_test_flag ("FRZ450.TST"))
					|| (bframe == 650 && atari_test_flag ("FRZ650.TST"))
					|| (bframe == 500 && atari_test_flag ("FRZ500.TST"))
					|| (bframe <= 60 && atari_frz_early (bframe)))
				for (;;)	/* hold this frame for a screenshot */
					;
			{	/* slowest 24-frame stretch (one game second) and the
				 * largest element count seen */
				static TimeCount ring[24];
				static long worst, worst_at;
				static int maxel;
				TimeCount now = GetTimeCounter ();
				int k = bframe % 24, n = 0;
				HELEMENT h, hn;
				if (bframe >= 124 && bframe <= 700
						&& (long) (now - ring[k]) > worst)
				{
					worst = now - ring[k];
					worst_at = bframe;
				}
				ring[k] = now;
				if (!(bframe & 7))
				{
					for (h = GetHeadElement (); h; h = hn)
					{
						ELEMENT *e;
						LockElement (h, &e);
						hn = GetSuccElement (e);
						UnlockElement (h);
						n++;
					}
					if (n > maxel)
						maxel = n;
				}
				if (bframe == 700 && worst)
					log_add (log_Info, "BENCH: slowest second %ld.%ld fps"
							" (frames %ld-%ld), most elements %d",
							24L * ONE_SECOND / worst,
							(240L * ONE_SECOND / worst) % 10, worst_at - 24,
							worst_at, maxel);
			}
			if (bframe > 700 && bframe % 1000 == 0)
			{	/* a long run: the heap must not shrink ship after ship */
				char w[24];
				sprintf (w, "frame %ld", bframe);
				atari_heap_log (w);
				{ extern void asnd_log (void); asnd_log (); }
				{ extern unsigned long isect_n, isect_bad;
				  if (isect_n) log_add (log_Info, "isect check: %lu tests, %lu bad", isect_n, isect_bad); }
			}
			if (bframe == 300 || bframe == 500 || bframe == 700)
			{	/* state hash: any change in game behaviour shows here */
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
					n++;
					UnlockElement (h);
				}
				bhash[bframe / 200 - 1] = hash;	/* logged after timing */
				bcount[bframe / 200 - 1] = n;
			}
			if (bframe == 700)
			{
				extern volatile long hw_tb_late;
				TimeCount d = GetTimeCounter () - bt0;
				log_add (log_Info, "BENCH: 600 frames in %ld ticks = %ld.%ld fps"
						" (border misses %ld)",
						(long) d, 600L * ONE_SECOND / d,
						(6000L * ONE_SECOND / d) % 10, hw_tb_late - blate0);
				{
					extern volatile long hw_tb_slack;
					extern volatile long hw_tb_last, hw_tb_ltgt, hw_tb_larm,
							hw_tb_lvbl, hw_vbl_count;
					extern void * volatile hw_shown;
					log_add (log_Info, "BENCH: border slack min %ld bytes",
							hw_tb_slack);
					if (hw_tb_late != blate0)
						log_add (log_Info, "BENCH: last miss: counter %lx target"
								" %lx armed %lx at vbl %ld (now %ld, shown %lx)",
								hw_tb_last, hw_tb_ltgt, hw_tb_larm, hw_tb_lvbl,
								hw_vbl_count, (long) hw_shown);
				}
				log_add (log_Info, "BENCH: drawn %ld = %ld.%ld fps",
						rt_drawn - bdrawn0, (rt_drawn - bdrawn0) * ONE_SECOND / d,
						((rt_drawn - bdrawn0) * ONE_SECOND * 10 / d) % 10);
				{
					extern long atari_flip_waits, atari_flip_n, atari_flip_bad;
					log_add (log_Info, "BENCH: flips %ld, waited %ld, bad %ld",
							atari_flip_n, atari_flip_waits, atari_flip_bad);
				}
				log_add (log_Info, "BENCH: state at 300/500/700: %d %08lx, %d %08lx, %d %08lx",
						bcount[0], bhash[0], bcount[1], bhash[1], bcount[2], bhash[2]);
				{ extern unsigned long isect_n, isect_bad;
				  if (isect_n) log_add (log_Info, "BENCH: isect check: %lu tests, %lu bad", isect_n, isect_bad); }
			}
		}
	}
	if (atari_fpslog)
	{	/* frame-rate log: every 5 s of battle (file writes can make the
		 * bottom border flash, so only on request: FPSLOG.TST) */
		static TimeCount t0, tlast;
		static int frames, slow;
		static long worst;
		TimeCount now = GetTimeCounter ();
		frames++;
		if (tlast && (long) (now - tlast) > worst)
			worst = now - tlast;
		if (tlast && now - tlast > ONE_SECOND / 16)
			slow++;
		tlast = now;
		if (!t0)
			t0 = now;
		else if (now - t0 >= 5 * ONE_SECOND)
		{
			extern long atari_stat_rect, atari_stat_rect_px, atari_stat_img,
					atari_stat_rebuild, atari_stat_full;
			log_add (log_Info, "per frame: rects %ld (%ld px) images %ld rebuilds %ld; full clears %ld",
					atari_stat_rect / frames, atari_stat_rect_px / frames,
					atari_stat_img / frames, atari_stat_rebuild / frames,
					atari_stat_full);
			atari_stat_rect = atari_stat_rect_px = atari_stat_img = atari_stat_rebuild = 0;
			atari_stat_full = 0;
			log_add (log_Info, "longest frame %ld ticks (35 = 24 fps), %d frames over 52",
					worst, slow);
			worst = 0;
			slow = 0;
			log_add (log_Info, "battle: %d frames in %ld ticks = %ld.%ld fps"
					" (%ld drawn = %ld.%ld fps)",
					frames, (long) (now - t0),
					(long) frames * ONE_SECOND / (now - t0),
					((long) frames * ONE_SECOND * 10 / (now - t0)) % 10,
					rt_drawn, rt_drawn * ONE_SECOND / (now - t0),
					(rt_drawn * ONE_SECOND * 10 / (now - t0)) % 10);
			frames = 0;
			rt_drawn = 0;
			t0 = now;
		}
	}
#endif

#if defined (NETPLAY) && defined (NETPLAY_CHECKSUM)
	if (getNumNetConnections() > 0 &&
			battleFrameCount % NETPLAY_CHECKSUM_INTERVAL == 0)
	{
		crc_State state;
		Checksum checksum;

		crc_init(&state);
		crc_processState (&state);
		checksum = (Checksum) crc_finish (&state);

		Netplay_NotifyAll_checksum ((uint32) battleFrameCount,
				(uint32) checksum);
		flushPacketQueues ();
		addLocalChecksum (battleFrameCount, checksum);
	}
#endif
	ProcessInput ();
			// Also calls NetInput()
#if defined (NETPLAY) && defined (NETPLAY_CHECKSUM)
	if (getNumNetConnections() > 0)
	{
		size_t delay = getBattleInputDelay();

		if (battleFrameCount >= delay
				&& (battleFrameCount - delay) % NETPLAY_CHECKSUM_INTERVAL == 0)
		{
			if (!(GLOBAL (CurrentActivity) & CHECK_ABORT))
			{
				if (!verifyChecksums (battleFrameCount - delay)) {
					GLOBAL(CurrentActivity) |= CHECK_ABORT;
					resetConnections (ResetReason_syncLoss);
				}
			}
		}
	}
#endif

	if (bs->first_time)
	{
		r.corner.x = SIS_ORG_X;
		r.corner.y = SIS_ORG_Y;
		r.extent.width = SIS_SCREEN_WIDTH;
		r.extent.height = SIS_SCREEN_HEIGHT;
		SetTransitionSource (&r);
	}
	BatchGraphics ();

#ifdef __ATARI__
	/* real-time mode: logic keeps a fixed 24 Hz schedule; the drawing is
	 * skipped (at most 2 frames running) while behind it. (Stage 51:
	 * decided before the frame callback - hyperspace's radar, ~140k
	 * cycles, is then not drawn in a frame that is not shown either) */
	/* (stage 17) hyperspace always runs like that: travel at the game's
	 * speed matters more than every frame of it. Not under autoplay's
	 * virtual clock (nothing is ever behind there). */
	rt_now = atari_realtime || (inHQSpace () && !autoplay_vtime);
	if (rt_now)
	{
		static int skipped;
		TimeCount now = GetTimeCounter ();
		if (!rt_sched || (long) (now - rt_sched) > 8 * BATTLE_FRAME_RATE)
			rt_sched = now;		/* (re)start the schedule */
		atari_norender = (long) (now - rt_sched) > BATTLE_FRAME_RATE / 2
				&& skipped < 2 && !bs->first_time;
		skipped = atari_norender ? skipped + 1 : 0;
	}
	if (atari_logiconly && !bs->first_time)
		atari_norender = 1;	/* LOGIC.TST: measure game logic alone */
	if (!atari_norender)
		rt_drawn++;
#endif

	// Call the callback function, if set
	if (bs->frame_cb)
		bs->frame_cb ();

	RedrawQueue (TRUE);
#ifdef __ATARI__
	atari_norender = 0;
#endif

	if (bs->first_time)
	{
		bs->first_time = FALSE;
		ScreenTransition (3, &r);
	}
	UnbatchGraphics ();
	if ((!(GLOBAL (CurrentActivity) & IN_BATTLE)) ||
			(GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD)))
	{
		return FALSE;
	}

	battle_speed = HIBYTE (nth_frame);
	if (battle_speed == (BYTE)~0)
	{	// maximum speed, nothing rendered at all
		Async_process ();
		TaskSwitch ();
	}
#ifdef __ATARI__
	else if (atari_bench)
		TaskSwitch ();	/* benchmark: no frame pacing, raw throughput */
	else if (rt_now)
	{
		rt_sched += BATTLE_FRAME_RATE;
		SleepThreadUntil (rt_sched);
	}
	else
	{	/* Smooth: every frame drawn, at most 24 per second. UQM waits a
		 * frame period from the end of the last wait; with the 200 Hz
		 * clock that overshoots by 2.5 ms on average (22 fps at best),
		 * so keep a schedule instead (no catching up beyond one frame) */
		TimeCount now = GetTimeCounter ();
		TimeCount next = bs->NextTime + BATTLE_FRAME_RATE / (battle_speed + 1);
		if ((long) (now - next) > (long) BATTLE_FRAME_RATE)
			next = now;
		SleepThreadUntil (next);
		bs->NextTime = next;
	}
#else
	else
	{
		SleepThreadUntil (bs->NextTime
				+ BATTLE_FRAME_RATE / (battle_speed + 1));
		bs->NextTime = GetTimeCounter ();
	}
#endif

	if ((GLOBAL (CurrentActivity) & IN_BATTLE) == 0)
		return FALSE;

#ifdef NETPLAY
	battleFrameCount++;
#endif
	return TRUE;
}

#ifdef NETPLAY
COUNT
GetPlayerOrder (COUNT i)
{
	// Iff 'myTurn' is set on a connection, the local party will be
	// processed first.
	// If neither is network controlled, the top player (1) is handled
	// first.
	if (((PlayerControl[0] & NETWORK_CONTROL) &&
			!NetConnection_getDiscriminant (netConnections[0])) ||
			((PlayerControl[1] & NETWORK_CONTROL) &&
			NetConnection_getDiscriminant (netConnections[1])))
		return i;
	else
		return 1 - i;
}
#endif

// Let each player pick his ship.
static BOOLEAN
selectAllShips (SIZE num_ships)
{
	if (num_ships == 1) {
		// HyperSpace in full game.
		return GetNextStarShip (NULL, 0);
	}
	
#ifdef NETPLAY
	if ((PlayerControl[0] & NETWORK_CONTROL) &&
			(PlayerControl[1] & NETWORK_CONTROL))
	{
		log_add (log_Error, "Only one side at a time can be network "
				"controlled.\n");
		return FALSE;
	}
#endif

	return GetInitialStarShips ();
}

BOOLEAN
Battle (BattleFrameCallback *callback)
{
	SIZE num_ships;

#ifdef __ATARI__
	{	/* (stage 40) 60 Hz: 8 lines off each end of the arena */
		extern void atari_view60_push (int);
		atari_view60_push (8);
	}
#endif

#if !(DEMO_MODE || CREATE_JOURNAL)
	if (LOBYTE (GLOBAL (CurrentActivity)) != SUPER_MELEE) {
		// In Supermelee, the RNG is already initialised.
		TFB_SeedRandom (GetTimeCounter ());
	}
#else /* DEMO_MODE */
	if (BattleSeed == 0)
		BattleSeed = TFB_Random ();
	TFB_SeedRandom (BattleSeed);
	BattleSeed = TFB_Random (); /* get next battle seed */
#endif /* DEMO_MODE */

	BattleSong (FALSE);
#ifdef __ATARI__
	/* benchmark: fixed seed -> the same battle every run (no input) */
	{
		extern int atari_bench;
		extern int atari_noswept;
		if (atari_test_flag ("FPSLOG.TST"))
			atari_fpslog = 1;
		if (atari_test_flag ("LOGIC.TST"))
			atari_logiconly = 1;
		if (atari_test_flag ("RTIME.TST"))
			atari_realtime = 1;	/* test hook; normally the setup menu */
		rt_sched = 0;
		if (atari_test_flag ("NOSWEPT.TST"))
			atari_noswept = 1;
		if (atari_test_flag ("BENCH.TST"))
		{
			extern unsigned long atari_bench_seed;
			atari_bench = 1;
			if (atari_test_flag ("SEED2.TST"))
				atari_bench_seed = 0x13572468;
			if (atari_test_flag ("SEED3.TST"))
				atari_bench_seed = 0x0badcafe;
			TFB_SeedRandom (atari_bench_seed);
			if (atari_test_flag ("HUM1.TST"))
				PlayerControl[0] = HUMAN_CONTROL | STANDARD_RATING;
			atari_bench_cpu2 = atari_flag_present ("CPU2.TST");
			if (atari_test_flag ("CYB2.TST"))
			{	/* both sides: awesome cyborgs (busier battles) */
				PlayerControl[0] = CYBORG_CONTROL | AWESOME_RATING;
				PlayerControl[1] = CYBORG_CONTROL | AWESOME_RATING;
			}
		}
	}
#endif
	
	num_ships = InitShips ();

	if (instantVictory)
	{
		num_ships = 0;
		battle_counter[0] = 1;
		battle_counter[1] = 0;
		instantVictory = FALSE;
	}
	
	if (num_ships)
	{
		BATTLE_STATE bs;

		GLOBAL (CurrentActivity) |= IN_BATTLE;
		battle_counter[0] = CountLinks (&race_q[0]);
		battle_counter[1] = CountLinks (&race_q[1]);

		if (optMeleeScale != TFB_SCALE_STEP)
			SetGraphicScaleMode (optMeleeScale);

		setupBattleInputOrder ();
#ifdef NETPLAY
		initBattleInputBuffers ();
#ifdef NETPLAY_CHECKSUM
		initChecksumBuffers ();
#endif  /* NETPLAY_CHECKSUM */
		battleFrameCount = 0;
		ResetWinnerStarShip ();
		setBattleStateConnections (&bs);
#endif  /* NETPLAY */

		if (!selectAllShips (num_ships)) {
			GLOBAL (CurrentActivity) |= CHECK_ABORT;
			goto AbortBattle;
		}

		BattleSong (TRUE);
#ifdef __ATARI__
		atari_heap_log ("battle start");
		{ extern void asnd_fx_log (const char *); asnd_fx_log ("battle start"); }
		{
			extern int atari_test_flag (const char *name);
			extern void asnd_vol_check (void);
			if (atari_test_flag ("VOLCHK.TST"))
				asnd_vol_check ();
		}
		if (atari_test_flag ("MEMMAP.TST"))
			atari_heap_map ("battle start");
#endif
		bs.NextTime = 0;
#ifdef NETPLAY
		initBattleStateDataConnections ();
		{
			bool allOk = negotiateReadyConnections (true, NetState_inBattle);
			if (!allOk) {
				GLOBAL (CurrentActivity) |= CHECK_ABORT;
				goto AbortBattle;
			}
		}
#endif  /* NETPLAY */
#ifdef __ATARI__
		{
			extern int atari_bench;
			extern unsigned long atari_bench_seed;
			if (atari_bench)	/* again: the pick menu may draw randoms */
				TFB_SeedRandom (atari_bench_seed);
		}
		if (atari_test_flag ("SKIP2.TST"))
		{
			extern UWORD nth_frame;
			nth_frame = MAKE_WORD (1, 2);	/* experiment: draw every 2nd */
		}
#endif
		bs.InputFunc = DoBattle; AP_NAME (DoBattle);
		bs.frame_cb = callback;
		bs.first_time = inHQSpace ();

		DoInput (&bs, FALSE);

AbortBattle:
#ifdef __ATARI__
		atari_arena_stop ();
#endif
		if (LOBYTE (GLOBAL (CurrentActivity)) == SUPER_MELEE)
		{
			if (GLOBAL (CurrentActivity) & CHECK_ABORT)
			{
				// Do not return to the main menu when a game is aborted,
				// (just to the supermelee menu).
#ifdef NETPLAY
				waitResetConnections(NetState_inSetup);
						// A connection may already be in inSetup (set from
						// GetMeleeStarship). This is not a problem, although
						// it will generate a warning in debug mode.
#endif

				GLOBAL (CurrentActivity) &= ~CHECK_ABORT;
			}
			else
			{
				// Show the result of the battle.
				MeleeGameOver ();
			}
		}

#ifdef NETPLAY
		uninitBattleInputBuffers();
#ifdef NETPLAY_CHECKSUM
		uninitChecksumBuffers ();
#endif  /* NETPLAY_CHECKSUM */
		setBattleStateConnections (NULL);
#endif  /* NETPLAY */

		StopDitty ();
		StopMusic ();
		StopSound ();
	}

	UninitShips ();
	FreeBattleSong ();

	
#ifdef __ATARI__
	{
		extern void atari_view60_pop (void);
		atari_view60_pop ();
	}
#endif
	return (BOOLEAN) (num_ships < 0);
}

