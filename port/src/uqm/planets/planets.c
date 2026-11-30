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

#include "planets.h"

#include "scan.h"
#include "lander.h"
#include "../colors.h"
#include "../element.h"
#include "../settings.h"
#include "../controls.h"
#include "../sounds.h"
#include "../gameopt.h"
#include "../shipcont.h"
#include "../setup.h"
#include "../uqmdebug.h"
#include "../resinst.h"
#include "../nameref.h"
#include "options.h"
#include "libs/graphics/gfx_common.h"
#include "uqm/autoplay.h"

#ifdef __ATARI__
#include "atari/agfx.h"
#include "../sis.h"
#include "libs/log.h"
/* (stage 32) An orbit's own pens (stage 27, plangen.c) and the status
 * panel. What is drawn while they are on takes their LUT: the date box,
 * the ship picture and gauges redrawn in orbit (the lander's crew, the
 * cargo, a device) got pens that suit the planet's colours. Once the
 * default palette is back those pens are green, cyan, brown... again -
 * David (Steem): back from some moons the ship had green on its edge;
 * the date box came back a solid green with its text gone (s01's Luna).
 * So the palette goes back through here, and if the panel (above the
 * menu) changed under the orbit's pens it is drawn again in the default
 * ones. The Starmap from orbit gets the default pens, the orbit's come
 * back with the orbit view. NOSTATFIX.TST: stage 31's way. */
static Color ste_orb_pal[16];
static signed char ste_orb_on, ste_orb_valid, ste_in_starmap;

/* (stage 32) the orbit view's pens are what is on (not the Starmap's):
 * the lander surface's background job (plangen.c) */
int
ste_orbit_view_pens (void)
{
	return !ste_in_starmap;
}
static unsigned long ste_orb_sum;

static unsigned long
ste_status_sum (void)
{	/* the status panel's groups (x 256..319) above the menu */
	return atari_screen_sum ((SCREEN_WIDTH - STATUS_WIDTH) >> 4,
			STATUS_WIDTH >> 4, 0, RADAR_Y);
}

static int
ste_statfix_off (void)
{
	static signed char off = -1;
	if (off < 0)
	{
		extern int atari_flag_present (const char *);
		off = atari_flag_present ("NOSTATFIX.TST");
	}
	return off;
}

/* the orbit's pens on (plangen.c, at orbit entry; again after the
 * Starmap) */
void
ste_orbit_palette_on (const Color *p)
{
	if (p)
	{
		memcpy (ste_orb_pal, p, sizeof ste_orb_pal);
		ste_orb_valid = 1;
	}
	if (!ste_orb_valid)
		return;
	atari_set_palette (ste_orb_pal);
	ste_orb_on = 1;
	ste_orb_sum = ste_status_sum ();
}

/* back to the default pens; the panel again if it was drawn meanwhile */
void
ste_orbit_palette_off (void)
{
	atari_set_default_palette ();
	if (!ste_orb_on)
		return;
	ste_orb_on = 0;
	if (ste_statfix_off () || ste_status_sum () == ste_orb_sum)
		return;
	DeltaSISGauges (UNDEFINED_DELTA, UNDEFINED_DELTA, UNDEFINED_DELTA);
	DrawStatusMessage (NULL);
	log_add (log_Info, "orbit pens off: status panel drawn again");
}
#endif


// PlanetOrbitMenu() items
enum PlanetMenuItems
{
	// XXX: Must match the enum in menustat.h
	SCAN = 0,
	STARMAP,
	EQUIP_DEVICE,
	CARGO,
	ROSTER,
	GAME_MENU,
	NAVIGATION,
};

CONTEXT PlanetContext;
		// Context for rotating planet view and lander surface view

static void
CreatePlanetContext (void)
{
	CONTEXT oldContext;
	RECT r;

	assert (PlanetContext == NULL);

	// PlanetContext rect is relative to SpaceContext
	oldContext = SetContext (SpaceContext);
	GetContextClipRect (&r);

	PlanetContext = CreateContext ("PlanetContext");
	SetContext (PlanetContext);
	SetContextFGFrame (Screen);
	r.extent.height -= MAP_HEIGHT + MAP_BORDER_HEIGHT;
	SetContextClipRect (&r);

	SetContext (oldContext);
}

static void
DestroyPlanetContext (void)
{
	if (PlanetContext)
	{
		DestroyContext (PlanetContext);
		PlanetContext = NULL;
	}
}

void
DrawScannedObjects (BOOLEAN Reversed)
{
	HELEMENT hElement, hNextElement;

	for (hElement = Reversed ? GetTailElement () : GetHeadElement ();
			hElement; hElement = hNextElement)
	{
		ELEMENT *ElementPtr;

		LockElement (hElement, &ElementPtr);
		hNextElement = Reversed ?
				GetPredElement (ElementPtr) :
				GetSuccElement (ElementPtr);

		if (ElementPtr->state_flags & APPEARING)
		{
			STAMP s;

			s.origin = ElementPtr->current.location;
			s.frame = ElementPtr->next.image.frame;
			DrawStamp (&s);
		}

		UnlockElement (hElement);
	}
}

void
DrawPlanetSurfaceBorder (void)
{
	CONTEXT oldContext;
	RECT oldClipRect;
	RECT clipRect;
	RECT r;

	oldContext = SetContext (SpaceContext);
	GetContextClipRect (&oldClipRect);

	// Expand the context clip-rect so that we can tweak the existing border
	clipRect = oldClipRect;
	clipRect.corner.x -= 1;
	clipRect.extent.width += 2;
	clipRect.extent.height += 1;
	SetContextClipRect (&clipRect);

	BatchGraphics ();

	// Border bulk
	SetContextForeGroundColor (
			BUILD_COLOR (MAKE_RGB15 (0x0A, 0x0A, 0x0A), 0x08));
	r.corner.x = 0;
	r.corner.y = clipRect.extent.height - MAP_HEIGHT - MAP_BORDER_HEIGHT;
	r.extent.width = clipRect.extent.width;
	r.extent.height = MAP_BORDER_HEIGHT - 2;
	DrawFilledRectangle (&r);

	SetContextForeGroundColor (SIS_BOTTOM_RIGHT_BORDER_COLOR);
	
	// Border top shadow line
	r.extent.width -= 1;
	r.extent.height = 1;
	r.corner.x = 1;
	r.corner.y -= 1;
	DrawFilledRectangle (&r);
	
	// XXX: We will need bulk left and right rects here if MAP_WIDTH changes

	// Right shadow line
	r.extent.width = 1;
	r.extent.height = MAP_HEIGHT + 2;
	r.corner.y += MAP_BORDER_HEIGHT - 1;
	r.corner.x = clipRect.extent.width - 1;
	DrawFilledRectangle (&r);

	SetContextForeGroundColor (SIS_LEFT_BORDER_COLOR);
	
	// Left shadow line
	r.corner.x -= MAP_WIDTH + 1;
	DrawFilledRectangle (&r);

	// Border bottom shadow line
	r.extent.width = MAP_WIDTH + 2;
	r.extent.height = 1;
	DrawFilledRectangle (&r);
	
	UnbatchGraphics ();

	SetContextClipRect (&oldClipRect);
	SetContext (oldContext);
}

typedef enum
{
	DRAW_ORBITAL_FULL,
	DRAW_ORBITAL_WAIT,
	DRAW_ORBITAL_UPDATE,

} DRAW_ORBITAL_MODE;

static void
DrawOrbitalDisplay (DRAW_ORBITAL_MODE Mode)
{
	RECT r;

	SetContext (SpaceContext);
	GetContextClipRect (&r);

	BatchGraphics ();
	
	if (Mode != DRAW_ORBITAL_UPDATE)
	{
		SetTransitionSource (NULL);

		DrawSISFrame ();
		DrawSISMessage (NULL);
		DrawSISTitle (GLOBAL_SIS (PlanetName));
		DrawStarBackGround ();
		DrawPlanetSurfaceBorder ();
	}

	if (Mode == DRAW_ORBITAL_WAIT)
	{
		STAMP s;

		SetContext (GetScanContext (NULL));
		s.frame = CaptureDrawable (LoadGraphic (ORBENTER_PMAP_ANIM));
		s.origin.x = -SAFE_X;
		s.origin.y = 0;
		DrawStamp (&s);
		DestroyDrawable (ReleaseDrawable (s.frame));
	}
	else if (Mode == DRAW_ORBITAL_FULL)
	{
		DrawDefaultPlanetSphere ();
	}

	if (Mode != DRAW_ORBITAL_WAIT)
	{
		SetContext (GetScanContext (NULL));
		DrawPlanet (0, BLACK_COLOR);
	}

	if (Mode != DRAW_ORBITAL_UPDATE)
	{
		ScreenTransition (3, &r);
	}

	UnbatchGraphics ();

	// for later RepairBackRect()
	LoadIntoExtraScreen (&r);
}

// Initialise the surface graphics, and start the planet music.
// Called from the GenerateFunctions.generateOribital() function
// (when orbit is entered; either from IP, or from loading a saved game)
// and when "starmap" is selected from orbit and then cancelled;
// also after in-orbit comm and after defeating planet guards in combat.
// SurfDefFrame contains surface definition images when a planet comes
// with its own bitmap (currently only for Earth)
#ifdef __ATARI__
static int v60_orbit;	/* (stage 40) the orbit pushed its 60 Hz view */
#endif

void
LoadPlanet (FRAME SurfDefFrame)
{
	bool WaitMode = !(LastActivity & CHECK_LOAD);
	PLANET_DESC *pPlanetDesc;
#ifdef __ATARI__
	if (!v60_orbit)
	{	/* 60 Hz: the scan readouts and lander icons at the bottom */
		v60_orbit = 1;
		atari_view60_push (V60_ORBIT);
	}
#endif

#ifdef DEBUG
	if (disableInteractivity)
		return;
#endif

	assert (pSolarSysState->InOrbit && !pSolarSysState->TopoFrame);

	CreatePlanetContext ();

	if (WaitMode)
	{
		DrawOrbitalDisplay (DRAW_ORBITAL_WAIT);
	}

	StopMusic ();

	pPlanetDesc = pSolarSysState->pOrbitalDesc;
#ifdef __ATARI__
	LoadLanderData ();	/* (stage 24: here, not at the system's entry) */
	{ extern void atari_heap_log (const char *); atari_heap_log ("orbit start"); }
#endif
	GeneratePlanetSurface (pPlanetDesc, SurfDefFrame);
#ifdef __ATARI__
	{ extern void atari_heap_log (const char *); atari_heap_log ("orbit surface"); }
#endif
	SetPlanetMusic (pPlanetDesc->data_index & ~PLANET_SHIELDED);
	GeneratePlanetSide ();
#ifdef __ATARI__
	{ extern void atari_heap_log (const char *); atari_heap_log ("orbit planetside"); }
#endif

	if (!PLRPlaying ((MUSIC_REF)~0))
		PlayMusic (LanderMusic, TRUE, 1);

	if (WaitMode)
	{
		ZoomInPlanetSphere ();
#ifdef __ATARI__
		{ extern void atari_heap_log (const char *); atari_heap_log ("orbit zoomed"); }
#endif
		DrawOrbitalDisplay (DRAW_ORBITAL_UPDATE);
	}
	else
	{
		DrawOrbitalDisplay (DRAW_ORBITAL_FULL);
	}
#ifdef __ATARI__
	{ extern void atari_heap_log (const char *); atari_heap_log ("orbit shown"); }
#endif
}

void
FreePlanet (void)
{
	COUNT i;
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
#ifdef __ATARI__
	if (v60_orbit)
	{
		v60_orbit = 0;
		atari_view60_pop ();
	}
#endif

	UninitSphereRotation ();

	StopMusic ();
#ifdef __ATARI__
	/* (stage 27) the orbit view's own pens end with the orbit */
	ste_orbit_palette_off ();
	ste_orb_valid = 0;
#endif

	for (i = 0; i < sizeof (pSolarSysState->PlanetSideFrame)
			/ sizeof (pSolarSysState->PlanetSideFrame[0]); ++i)
	{
		DestroyDrawable (ReleaseDrawable (pSolarSysState->PlanetSideFrame[i]));
		pSolarSysState->PlanetSideFrame[i] = 0;
	}

//    FreeLanderData ();

	DestroyStringTable (ReleaseStringTable (pSolarSysState->XlatRef));
	pSolarSysState->XlatRef = 0;
	DestroyDrawable (ReleaseDrawable (pSolarSysState->TopoFrame));
	pSolarSysState->TopoFrame = 0;
	DestroyColorMap (ReleaseColorMap (pSolarSysState->OrbitalCMap));
	pSolarSysState->OrbitalCMap = 0;

	HFree (Orbit->lpTopoData);
	Orbit->lpTopoData = 0;
#ifdef __ATARI__
	{ extern void ste_lander_free (void); ste_lander_free (); }
#endif
	DestroyDrawable (ReleaseDrawable (Orbit->TopoZoomFrame));
	Orbit->TopoZoomFrame = 0;
	DestroyDrawable (ReleaseDrawable (Orbit->SphereFrame));
	Orbit->SphereFrame = NULL;

	DestroyDrawable (ReleaseDrawable (Orbit->TintFrame));
	Orbit->TintFrame = 0;
	Orbit->TintColor = BLACK_COLOR;

	DestroyDrawable (ReleaseDrawable (Orbit->ObjectFrame));
	Orbit->ObjectFrame = 0;
	DestroyDrawable (ReleaseDrawable (Orbit->WorkFrame));
	Orbit->WorkFrame = 0;

#ifdef __ATARI__
	{	/* (the sphere's buffers may be in the planet pool) */
		extern void ste_free (void *);
		ste_free (Orbit->TopoColors);
		ste_free (Orbit->ScratchArray);
	}
#else
	HFree (Orbit->TopoColors);
	HFree (Orbit->ScratchArray);
#endif
	Orbit->TopoColors = NULL;
	Orbit->ScratchArray = NULL;

	DestroyStringTable (ReleaseStringTable (
			pSolarSysState->SysInfo.PlanetInfo.DiscoveryString
			));
	pSolarSysState->SysInfo.PlanetInfo.DiscoveryString = 0;
	FreeLanderFont (&pSolarSysState->SysInfo.PlanetInfo);

	// Need to make sure our own CONTEXTs are not active because
	// we will destroy them now
	SetContext (SpaceContext);
	DestroyPlanetContext ();
	DestroyScanContext ();

}

void
LoadStdLanderFont (PLANET_INFO *info)
{
	info->LanderFont = LoadFont (LANDER_FONT);
	info->LanderFontEff = CaptureDrawable (
			LoadGraphic (LANDER_FONTEFF_PMAP_ANIM));
}

void
FreeLanderFont (PLANET_INFO *info)
{
	DestroyFont (info->LanderFont);
	info->LanderFont = NULL;
	DestroyDrawable (ReleaseDrawable (info->LanderFontEff));
	info->LanderFontEff = NULL;
}

static BOOLEAN
DoPlanetOrbit (MENU_STATE *pMS)
{
	BOOLEAN select = PulsedInputState.menu[KEY_MENU_SELECT];
	BOOLEAN handled;

	if ((GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD))
			|| GLOBAL_SIS (CrewEnlisted) == (COUNT)~0)
		return FALSE;

#ifdef __ATARI__
	{
		extern int ste_ipl_stage;
		if (ste_ipl_stage == 1)
		{
			pMS->CurState = SCAN;
			select = TRUE;
			ste_ipl_stage = 2;
			goto ste_ipl;
		}
	}
#endif
	// XXX: pMS actually refers to pSolarSysState->MenuState
	handled = DoMenuChooser (pMS, PM_SCAN);
	if (handled)
		return TRUE;

	if (!select)
		return TRUE;

#ifdef __ATARI__
ste_ipl:
#endif
	SetFlashRect (NULL);

	switch (pMS->CurState)
	{
		case SCAN:
			ScanSystem ();
			if (GLOBAL (CurrentActivity) & START_ENCOUNTER)
			{	// Found Fwiffo on Pluto
				return FALSE;
			}
			break;
		case EQUIP_DEVICE:
			select = DevicesMenu ();
			if (GLOBAL (CurrentActivity) & START_ENCOUNTER)
			{	// Invoked Talking Pet, a Caster or Sun Device over Chmmr,
				// or a Caster for Ilwrath
				// Going into conversation
				return FALSE;
			}
			break;
		case CARGO:
			CargoMenu ();
			break;
		case ROSTER:
			select = RosterMenu ();
			break;
		case GAME_MENU:
			if (!GameOptions ())
				return FALSE; // abort or load
			break;
		case STARMAP:
		{
			BOOLEAN AutoPilotSet;
			InputFrameCallback *oldCallback;

			// Deactivate planet rotation
			oldCallback = SetInputCallback (NULL);

			RepairSISBorder ();

#ifdef __ATARI__
			{	/* (stage 32) the Starmap in the default pens */
				int had = ste_orb_on;
				ste_orbit_palette_off ();
				ste_in_starmap = 1;
				AutoPilotSet = StarMap ();
				ste_in_starmap = 0;
				if (had && !AutoPilotSet
						&& !(GLOBAL (CurrentActivity) & CHECK_ABORT))
					ste_orbit_palette_on (NULL);
			}
#else
			AutoPilotSet = StarMap ();
#endif
			if (GLOBAL (CurrentActivity) & CHECK_ABORT)
				return FALSE;

			// Reactivate planet rotation
			SetInputCallback (oldCallback);

			if (!AutoPilotSet)
			{	// Redraw the orbital display
				DrawOrbitalDisplay (DRAW_ORBITAL_FULL);
				break;
			}
			// Fall through !!!
		}
		case NAVIGATION:
			return FALSE;
	}

	if (!(GLOBAL (CurrentActivity) & CHECK_ABORT))
	{
		if (select)
		{	// 3DO menu jumps to NAVIGATE after a successful submenu run
			if (optWhichMenu != OPT_PC)
				pMS->CurState = NAVIGATION;
			DrawMenuStateStrings (PM_SCAN, pMS->CurState);
		}
		SetFlashRect (SFR_MENU_3DO);
	}

	return TRUE;
}

static void
on_input_frame (void)
{
	RotatePlanetSphere (TRUE);
}

void
PlanetOrbitMenu (void)
{
	MENU_STATE MenuState;
	InputFrameCallback *oldCallback;

	memset (&MenuState, 0, sizeof MenuState);

	DrawMenuStateStrings (PM_SCAN, SCAN);
	SetFlashRect (SFR_MENU_3DO);

	MenuState.CurState = SCAN;
	SetMenuSounds (MENU_SOUND_ARROWS, MENU_SOUND_SELECT);
	oldCallback = SetInputCallback (on_input_frame);
#ifdef __ATARI__
	{	/* test hook IPLAND[n].TST: see scan.c */
		extern int atari_flag_present (const char *);
		extern int ste_ipl_stage, ste_ipl_wait;
		static int once;
		char name[16];
		int n;
		if (!once)
		{
			once = 1;
			if (atari_flag_present ("IPLAND.TST"))
				ste_ipl_stage = 1, ste_ipl_wait = 0;
			for (n = 1; n <= 9; n++)
			{
				sprintf (name, "IPLAND%d.TST", n);
				if (atari_flag_present (name))
					ste_ipl_stage = 1, ste_ipl_wait = n;
			}
		}
	}
#endif

	MenuState.InputFunc = DoPlanetOrbit; AP_NAME (DoPlanetOrbit);
#ifdef __ATARI__
	{	/* (stage 32) the lander's surface in the menu's spare time */
		extern void ste_surf_bg (int);
		extern int ste_surf_landable (void);
		ste_surf_bg (ste_surf_landable ());
		DoInput (&MenuState, TRUE);
		ste_surf_bg (0);
	}
#else
	DoInput (&MenuState, TRUE);
#endif

	SetInputCallback (oldCallback);

	SetFlashRect (NULL);
#ifdef __ATARI__
	/* (stage 32) the IP menu below in the default pens */
	ste_orbit_palette_off ();
#endif
	DrawMenuStateStrings (PM_STARMAP, -NAVIGATION);
}
