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

#include "restart.h"
#ifdef __ATARI__
#include "atari/atari.h"
#include "libs/log.h"
#endif

#include "colors.h"
#include "controls.h"
#include "credits.h"
#include "starmap.h"
#include "fmv.h"
#include "menustat.h"
#include "gamestr.h"
#include "globdata.h"
#include "intel.h"
#include "supermelee/melee.h"
#include "resinst.h"
#include "nameref.h"
#include "save.h"
#include "settings.h"
#include "setup.h"
#include "sounds.h"
#include "setupmenu.h"
#include "util.h"
#include "starcon.h"
#include "uqmversion.h"
#include "libs/graphics/gfx_common.h"
#include "libs/inplib.h"
#include "uqm/autoplay.h"


enum
{
	START_NEW_GAME = 0,
	LOAD_SAVED_GAME,
	PLAY_SUPER_MELEE,
	SETUP_GAME,
	QUIT_GAME
};

// Draw the full restart menu. Nothing is done with selections.
static void
DrawRestartMenuGraphic (MENU_STATE *pMS)
{
	RECT r;
	STAMP s;
	TEXT t;
	UNICODE buf[64];

	s.frame = pMS->CurFrame;
	GetFrameRect (s.frame, &r);
	s.origin.x = (SCREEN_WIDTH - r.extent.width) >> 1;
	s.origin.y = (SCREEN_HEIGHT - r.extent.height) >> 1;
	
	SetContextBackGroundColor (BLACK_COLOR);
	BatchGraphics ();
	ClearDrawable ();
	FlushColorXForms ();
	DrawStamp (&s);

	// Put the version number in the bottom right corner.
	SetContextFont (TinyFont);
	t.pStr = buf;
	t.baseline.x = SCREEN_WIDTH - 3;
	t.baseline.y = SCREEN_HEIGHT - 2;
	t.align = ALIGN_RIGHT;
	t.CharCount = (COUNT)~0;
	sprintf (buf, "v%d.%d.%d%s", UQM_MAJOR_VERSION, UQM_MINOR_VERSION,
			UQM_PATCH_VERSION, UQM_EXTRA_VERSION);
	SetContextForeGroundColor (WHITE_COLOR);
	font_DrawText (&t);

	UnbatchGraphics ();
}

static void
DrawRestartMenu (MENU_STATE *pMS, BYTE NewState, FRAME f)
{
	POINT origin;
	origin.x = 0;
	origin.y = STE_L200 ? (SCREEN_HEIGHT - LOGIC_HEIGHT) / 2 : 0;
			/* (stage 94: the picture is centred, 20 lines less each end) */
	Flash_setOverlay(pMS->flashContext,
			&origin, SetAbsFrameIndex (f, NewState + 1));
}

#ifdef __ATARI__
/* (stage 83) the main menu's costs on the real clock (840 ticks a second),
 * one UQM.LOG line as the menu is left: the entry (RestartMenu's start to
 * the first frame of DoRestart's loop), the frames' work, the cursor moves
 * (the press's own frame), the return from Setup */
static struct
{
	long t0, entry, frames, work, wmax, moves, mwork, mmax, setup, smax;
} mm;

static void
mm_frame (TimeCount t, int moved)
{
	long w = (long) (GetTimeCounter () - t);
	mm.frames++;
	mm.work += w;
	if (w > mm.wmax)
		mm.wmax = w;
	if (moved)
	{
		mm.moves++;
		mm.mwork += w;
		if (w > mm.mmax)
			mm.mmax = w;
	}
}
#endif

static BOOLEAN
DoRestart (MENU_STATE *pMS)
{
	static TimeCount LastInputTime;
	static TimeCount InactTimeOut;
	BOOLEAN l200_was;
	TimeCount TimeIn = GetTimeCounter ();

	/* Cancel any presses of the Pause key. */
	GamePaused = FALSE;
#ifdef __ATARI__
	{	/* (stage 40) 60 Hz: the main menu's picture, 8 off each end */
		extern void atari_view60_base (int);
		atari_view60_base (8);
	}
#endif

	if (pMS->Initialized)
		Flash_process(pMS->flashContext);

	if (!pMS->Initialized)
	{
		if (pMS->hMusic)
		{
			StopMusic ();
			DestroyMusic (pMS->hMusic);
			pMS->hMusic = 0;
		}
#ifdef __ATARI__
		{	/* (stage 54) 0.8.0 has no main-menu tune: the optional
			 * drop-in MAINMENU.PAK's (tools/mkmenumus.py) - (stage 58)
			 * asked first: with it, UQM.LOG no longer says "Trying to get
			 * undefined resource 'music.mainmenu'" (testers read it as
			 * an error) */
			extern long asnd_tune_find (const char *path);
			if (asnd_tune_find ("ste/mainmenu"))
				pMS->hMusic = LoadMusicFile ("ste/mainmenu");
			else
				pMS->hMusic = LoadMusic (MAINMENU_MUSIC);
		}
#else
		pMS->hMusic = LoadMusic (MAINMENU_MUSIC);
#endif
		InactTimeOut = (pMS->hMusic ? 120 : 20) * ONE_SECOND;
		pMS->flashContext = Flash_createOverlay (ScreenContext,
				NULL, NULL);
		Flash_setMergeFactors (pMS->flashContext, -3, 3, 16);
		Flash_setSpeed (pMS->flashContext, (6 * ONE_SECOND) / 16, 0,
				(6 * ONE_SECOND) / 16, 0);
		Flash_setFrameTime (pMS->flashContext, ONE_SECOND / 16);
		Flash_setState(pMS->flashContext, FlashState_fadeIn,
				(3 * ONE_SECOND) / 16);
		DrawRestartMenu (pMS, pMS->CurState, pMS->CurFrame);
		Flash_start (pMS->flashContext);
		PlayMusic (pMS->hMusic, TRUE, 1);
		LastInputTime = GetTimeCounter ();
		pMS->Initialized = TRUE;

		SleepThreadUntil (FadeScreen (FadeAllToColor, ONE_SECOND / 2));
#ifdef __ATARI__
		mm.entry = (long) (GetTimeCounter () - mm.t0);
#endif
	}
	else if (GLOBAL (CurrentActivity) & CHECK_ABORT)
	{
		return FALSE;
	}
#ifdef __ATARI__
	else if (atari_test_flag ("SETUP.TST"))
	{	/* test hook: act as if Setup had been selected */
		pMS->CurState = SETUP_GAME;
		PulsedInputState.menu[KEY_MENU_SELECT] = 1;
		return DoRestart (pMS);
	}
#endif
	else if (PulsedInputState.menu[KEY_MENU_SELECT])
	{
		switch (pMS->CurState)
		{
			case LOAD_SAVED_GAME:
				LastActivity = CHECK_LOAD;
				GLOBAL (CurrentActivity) = IN_INTERPLANETARY;
				break;
			case START_NEW_GAME:
				LastActivity = CHECK_LOAD | CHECK_RESTART;
				GLOBAL (CurrentActivity) = IN_INTERPLANETARY;
				break;
			case PLAY_SUPER_MELEE:
				GLOBAL (CurrentActivity) = SUPER_MELEE;
				break;
			case SETUP_GAME:
				Flash_pause(pMS->flashContext);
				Flash_setState(pMS->flashContext, FlashState_fadeIn,
						(3 * ONE_SECOND) / 16);
				l200_was = STE_L200;
#ifdef __ATARI__
				{	/* (stage 95) the first time a picture is read: to
					 * black before it, no bands on the screen whose
					 * colours a slow drive's DMA makes late */
					extern int SetupMenu_ready (void);
					extern void atari_pic_palette_leave (void);
					if (!SetupMenu_ready ())
						atari_pic_palette_leave ();
				}
#endif
				SetupMenu ();
#ifdef __ATARI__
				TimeIn = GetTimeCounter ();	/* the return's cost */
				Flash_forgetKept (pMS->flashContext);	/* (stage 83) */
#endif
				SetMenuSounds (MENU_SOUND_UP | MENU_SOUND_DOWN,
						MENU_SOUND_SELECT);
				LastInputTime = GetTimeCounter ();
				SetTransitionSource (NULL);
				BatchGraphics ();
				if (l200_was != STE_L200)
				{	/* (stage 94) the Display choice moved the picture: the
					 * selected item's flash to its new place first (it puts
					 * back what was under it at the old one) */
					DrawRestartMenu (pMS, pMS->CurState, pMS->CurFrame);
					Flash_preUpdate (pMS->flashContext);
					DrawRestartMenuGraphic (pMS);
					Flash_postUpdate (pMS->flashContext);
				}
				else
				DrawRestartMenuGraphic (pMS);
				ScreenTransition (3, NULL);
				DrawRestartMenu (pMS, pMS->CurState, pMS->CurFrame);
				Flash_continue(pMS->flashContext);
				UnbatchGraphics ();
#ifdef __ATARI__
				{
					long w = (long) (GetTimeCounter () - TimeIn);
					mm.setup += w;
					if (w > mm.smax)
						mm.smax = w;
				}
#endif
				return TRUE;
			case QUIT_GAME:
				SleepThreadUntil (FadeScreen (FadeAllToBlack, ONE_SECOND / 2));
				GLOBAL (CurrentActivity) = CHECK_ABORT;
				break;
		}

		Flash_pause(pMS->flashContext);

		return FALSE;
	}
	else if (PulsedInputState.menu[KEY_MENU_UP] ||
			PulsedInputState.menu[KEY_MENU_DOWN])
	{
		BYTE NewState;

		NewState = pMS->CurState;
		if (PulsedInputState.menu[KEY_MENU_UP])
		{
			if (NewState == START_NEW_GAME)
				NewState = QUIT_GAME;
			else
				--NewState;
		}
		else if (PulsedInputState.menu[KEY_MENU_DOWN])
		{
			if (NewState == QUIT_GAME)
				NewState = START_NEW_GAME;
			else
				++NewState;
		}
		if (NewState != pMS->CurState)
		{
			BatchGraphics ();
			DrawRestartMenu (pMS, NewState, pMS->CurFrame);
			UnbatchGraphics ();
			pMS->CurState = NewState;
		}

		LastInputTime = GetTimeCounter ();
#ifdef __ATARI__
		mm_frame (TimeIn, 1);
		SleepThreadUntil (TimeIn + ONE_SECOND / 30);
		return TRUE;
#endif
	}
	else if (PulsedInputState.menu[KEY_MENU_LEFT] ||
			PulsedInputState.menu[KEY_MENU_RIGHT])
	{	// Does nothing, but counts as input for timeout purposes
		LastInputTime = GetTimeCounter ();
	}
	else if (MouseButtonDown)
	{
		Flash_pause(pMS->flashContext);
		DoPopupWindow (GAME_STRING (MAINMENU_STRING_BASE + 54));
#ifdef __ATARI__
		Flash_forgetKept (pMS->flashContext);	/* (stage 83) */
#endif
				// Mouse not supported message
		SetMenuSounds (MENU_SOUND_UP | MENU_SOUND_DOWN, MENU_SOUND_SELECT);	
		SetTransitionSource (NULL);
		BatchGraphics ();
		DrawRestartMenuGraphic (pMS);
		DrawRestartMenu (pMS, pMS->CurState, pMS->CurFrame);
		ScreenTransition (3, NULL);
		UnbatchGraphics ();
		Flash_continue(pMS->flashContext);

		LastInputTime = GetTimeCounter ();
	}
	else
	{	// No input received, check if timed out
		if (GetTimeCounter () - LastInputTime > InactTimeOut)
		{
			SleepThreadUntil (FadeMusic (0, ONE_SECOND));
			StopMusic ();
			FadeMusic (NORMAL_VOLUME, 0);

			GLOBAL (CurrentActivity) = (ACTIVITY)~0;
			return FALSE;
		}
	}

#ifdef __ATARI__
	mm_frame (TimeIn, 0);
#endif
	SleepThreadUntil (TimeIn + ONE_SECOND / 30);

	return TRUE;
}

static BOOLEAN
RestartMenu (MENU_STATE *pMS)
{
	TimeCount TimeOut;

#ifdef __ATARI__
	memset (&mm, 0, sizeof mm);
	mm.t0 = (long) GetTimeCounter ();
#endif
	ReinitQueue (&race_q[0]);
	ReinitQueue (&race_q[1]);

	SetContext (ScreenContext);

	GLOBAL (CurrentActivity) |= CHECK_ABORT;
	if (GLOBAL_SIS (CrewEnlisted) == (COUNT)~0
			&& GET_GAME_STATE (UTWIG_BOMB_ON_SHIP)
			&& !GET_GAME_STATE (UTWIG_BOMB))
	{	// player blew himself up with Utwig bomb
		SET_GAME_STATE (UTWIG_BOMB_ON_SHIP, 0);

		SleepThreadUntil (FadeScreen (FadeAllToWhite, ONE_SECOND / 8)
				+ ONE_SECOND / 60);
		SetContextBackGroundColor (
				BUILD_COLOR (MAKE_RGB15 (0x1F, 0x1F, 0x1F), 0x0F));
		ClearDrawable ();
		FlushColorXForms ();

		TimeOut = ONE_SECOND / 8;
	}
	else
	{
		TimeOut = ONE_SECOND / 2;

		if (LOBYTE (LastActivity) == WON_LAST_BATTLE)
		{
			GLOBAL (CurrentActivity) = WON_LAST_BATTLE;
			Victory ();
			Credits (TRUE);

			FreeGameData ();
			
			GLOBAL (CurrentActivity) = CHECK_ABORT;
		}
	}

	LastActivity = 0;
	NextActivity = 0;

	// TODO: This fade is not always necessary, especially after a splash
	//   screen. It only makes a user wait.
	SleepThreadUntil (FadeScreen (FadeAllToBlack, TimeOut));
	if (TimeOut == ONE_SECOND / 8)
		SleepThread (ONE_SECOND * 3);

	pMS->CurFrame = CaptureDrawable (LoadGraphic (RESTART_PMAP_ANIM));

	DrawRestartMenuGraphic (pMS);
	GLOBAL (CurrentActivity) &= ~CHECK_ABORT;
	SetMenuSounds (MENU_SOUND_UP | MENU_SOUND_DOWN, MENU_SOUND_SELECT);
	SetDefaultMenuRepeatDelay ();
#ifdef __ATARI__
	if (atari_test_flag ("MELEE.TST"))
		GLOBAL (CurrentActivity) = SUPER_MELEE;	/* test hook */
	else if (atari_test_flag ("CREDITS.TST"))
		GLOBAL (CurrentActivity) = (ACTIVITY)~0;	/* as on a time-out */
	else if (atari_test_flag ("NEWGAME.TST"))
	{	/* test hook: as if New Game had been selected */
		LastActivity = CHECK_LOAD | CHECK_RESTART;
		GLOBAL (CurrentActivity) = IN_INTERPLANETARY;
	}
	else if (atari_test_flag ("LOADGAME.TST"))
	{	/* test hook: as if Load Game had been selected (the slot picker
		 * comes up) */
		LastActivity = CHECK_LOAD;
		GLOBAL (CurrentActivity) = IN_INTERPLANETARY;
	}
	else
#endif
	DoInput (pMS, TRUE);
#ifdef __ATARI__
	log_add (log_Info, "main menu: entry %ld ticks; %ld frames, work %ld "
			"(most %ld); %ld moves, %ld (most %ld); Setup returns %ld "
			"(most %ld) - ticks of 1/840 s", mm.entry, mm.frames, mm.work,
			mm.wmax, mm.moves, mm.mwork, mm.mmax, mm.setup, mm.smax);
	{
		extern long atari_addg_n, atari_addg_chk, atari_addg_diff;
		extern long atari_flash_kept, atari_flash_reused;
		extern long atari_mf_used, atari_mf_miss, atari_mf_chk,
				atari_mf_diff;
		extern void atari_mflash_free (void);
		extern void SetupMenu_release (void);
		log_add (log_Info, "main menu: %ld flash frames from UQM.PAK, %ld "
				"made (MFCHK: %ld checked, %ld differ); %ld by groups "
				"(ADDGCHK: %ld checked, %ld differ); items' frames kept %ld "
				"times, taken back %ld", atari_mf_used, atari_mf_miss,
				atari_mf_chk, atari_mf_diff, atari_addg_n, atari_addg_chk,
				atari_addg_diff, atari_flash_kept, atari_flash_reused);
		atari_mflash_free ();
		/* (stage 83) Setup's strings were kept while the menu was up */
		SetupMenu_release ();
	}
	{	/* the menu picture has its own colours: out to black, the default
		 * colours back before the next screen draws anything */
		extern void atari_pic_palette_leave (void);
		/* (stage 54) the flash first: Flash_terminate puts the selected
		 * item's own picture back, and after the leave's clear it stayed
		 * on the black screen (in the plain colours) through the fade */
		if (pMS->flashContext)
			Flash_terminate (pMS->flashContext);
		pMS->flashContext = 0;
		atari_pic_palette_leave ();
	}
#endif
	
	StopMusic ();
	if (pMS->hMusic)
	{
		DestroyMusic (pMS->hMusic);
		pMS->hMusic = 0;
	}

	if (pMS->flashContext)
		Flash_terminate (pMS->flashContext);
	pMS->flashContext = 0;
	DestroyDrawable (ReleaseDrawable (pMS->CurFrame));
	pMS->CurFrame = 0;

	if (GLOBAL (CurrentActivity) == (ACTIVITY)~0)
		return (FALSE); // timed out

	if (GLOBAL (CurrentActivity) & CHECK_ABORT)
		return (FALSE); // quit

#ifdef __ATARI__
	{	/* (stage 54) MENUSHOT.TST under autoplay: the screen as the menu
		 * leaves it (MNULEAVE.SHT: black - not the selected item) */
		extern int autoplay_on;
		extern int atari_flag_present (const char *);
		extern void autoplay_platform_shot (const char *);
		if (autoplay_on && atari_flag_present ("MENUSHOT.TST"))
			autoplay_platform_shot ("MNULEAVE");
	}
#endif
	TimeOut = FadeScreen (FadeAllToBlack, ONE_SECOND / 2);
	
	SleepThreadUntil (TimeOut);
	FlushColorXForms ();

	SeedRandomNumbers ();

	return (LOBYTE (GLOBAL (CurrentActivity)) != SUPER_MELEE);
}

static BOOLEAN
TryStartGame (void)
{
	MENU_STATE MenuState;

	LastActivity = GLOBAL (CurrentActivity);
	GLOBAL (CurrentActivity) = 0;

	memset (&MenuState, 0, sizeof (MenuState));
	MenuState.InputFunc = DoRestart; AP_NAME (DoRestart);
#ifdef __ATARI__
	log_burst ();	/* (stage 91) UQM.LOG in few writes from here on */
#endif

	while (!RestartMenu (&MenuState))
	{	// spin until a game is started or loaded
		if (LOBYTE (GLOBAL (CurrentActivity)) == SUPER_MELEE &&
				!(GLOBAL (CurrentActivity) & CHECK_ABORT))
		{
			FreeGameData ();
			Melee ();
			MenuState.Initialized = FALSE;
		}
		else if (GLOBAL (CurrentActivity) == (ACTIVITY)~0)
		{	// timed out
			SleepThreadUntil (FadeScreen (FadeAllToBlack, ONE_SECOND / 2));
			return (FALSE);
		}
		else if (GLOBAL (CurrentActivity) & CHECK_ABORT)
		{	// quit
			return (FALSE);
		}
	}

	return TRUE;
}

BOOLEAN
StartGame (void)
{
	do
	{
		while (!TryStartGame ())
		{
			if (GLOBAL (CurrentActivity) == (ACTIVITY)~0)
			{	// timed out
				GLOBAL (CurrentActivity) = 0;
				SplashScreen (0);
				Credits (FALSE);
			}

			if (GLOBAL (CurrentActivity) & CHECK_ABORT)
				return (FALSE); // quit
		}

		if (LastActivity & CHECK_RESTART)
		{	// starting a new game
#ifdef __ATARI__
			if (!atari_test_flag ("NOINTRO.TST"))
#endif
			Introduction ();
		}
	
	} while (GLOBAL (CurrentActivity) & CHECK_ABORT);

	{
		extern STAR_DESC starmap_array[];
		extern const BYTE element_array[];
		extern const PlanetFrame planet_array[];

		star_array = starmap_array;
		Elements = element_array;
		PlanData = planet_array;
	}

	PlayerControl[0] = HUMAN_CONTROL | STANDARD_RATING;
	PlayerControl[1] = COMPUTER_CONTROL | AWESOME_RATING;

	return (TRUE);
}

