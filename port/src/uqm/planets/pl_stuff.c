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
#include "libs/log.h"
#include "../colors.h"
#include "../setup.h"
#include "libs/graphics/gfx_common.h"
#include "libs/graphics/drawable.h"
#include "libs/mathlib.h"
#include "scan.h"
#include "options.h"

#include <math.h>


// define USE_ADDITIVE_SCAN_BLIT to use additive blittting
// instead of transparency for the planet scans.
// It still doesn't look right though (it is too bright)
#define USE_ADDITIVE_SCAN_BLIT

static int rotFrameIndex;
static int rotDirection;
static bool throbShield;
static int rotPointIndex;

// Draw the planet sphere and any extra graphic (like a shield) if present
void
DrawPlanetSphere (int x, int y)
{
	STAMP s;
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;

	s.origin.x = x;
	s.origin.y = y;

	BatchGraphics ();
#ifdef __ATARI__
	/* the shield halo first, the planet over it: the halo's inside is
	 * transparent and the sphere covers it, so it looks the same - and
	 * the BLiTTER's masked blit of the 89-pixel halo over the sphere
	 * damaged the sphere's pixels under its transparent middle (CPU
	 * blits do not; HANDOFF "Known issues") */
	if (Orbit->ObjectFrame)
	{
		s.frame = Orbit->ObjectFrame;
		DrawStamp (&s);
	}
	s.frame = Orbit->SphereFrame;
	DrawStamp (&s);
#else
	s.frame = Orbit->SphereFrame;
	DrawStamp (&s);
	if (Orbit->ObjectFrame)
	{
		s.frame = Orbit->ObjectFrame;
		DrawStamp (&s);
	}
#endif
	UnbatchGraphics ();
}

void
DrawDefaultPlanetSphere (void)
{
	CONTEXT oldContext;

	oldContext = SetContext (PlanetContext);
	DrawPlanetSphere (SIS_SCREEN_WIDTH / 2, PLANET_ORG_Y);
	SetContext (oldContext);
}

void
InitSphereRotation (int direction, BOOLEAN shielded)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;

	rotDirection = direction;
	rotPointIndex = 0;
#ifdef __ATARI__
	throbShield = false;	/* (aplanet.c draws the PC's shield) */
	(void) shielded;
#else
	throbShield = shielded && optWhichShield == OPT_3DO;
#endif

	if (throbShield)
	{
		// ObjectFrame must contain the shield graphic
		Orbit->WorkFrame = Orbit->ObjectFrame;
		// We need a scratch frame so that we can apply throbbing
		// to the shield, so create one
		Orbit->ObjectFrame = CaptureDrawable (CreateDrawable (
				WANT_PIXMAP | WANT_ALPHA,
				GetFrameWidth (Orbit->ObjectFrame),
				GetFrameHeight (Orbit->ObjectFrame), 2));
	}

	// Render the first sphere/shield frame
	// Prepare will set the next one
	rotFrameIndex = 1;
	PrepareNextRotationFrame ();
}

void
UninitSphereRotation (void)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;

	if (Orbit->WorkFrame)
	{
		DestroyDrawable (ReleaseDrawable (Orbit->ObjectFrame));
		Orbit->ObjectFrame = Orbit->WorkFrame;
		Orbit->WorkFrame = NULL;
	}
}

void
PrepareNextRotationFrame (void)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;

	// Generate the next rotation frame
	// We alternate between the frames because we do not call FlushGraphics()
	// The frame we just drew may not have made it to the screen yet
	rotFrameIndex ^= 1;

	// Go to next point, taking care of wraparounds
#ifdef __ATARI__
	{	/* frames take longer than PLANET_ROTATION_RATE here: turn by the
		 * time that went by (the PC's 12 s a revolution) */
		static TimeCount last;
		TimeCount now = GetTimeCounter ();
		int steps = 1;
		if (last && now > last)
			steps = (int) ((now - last + PLANET_ROTATION_RATE / 2)
					/ PLANET_ROTATION_RATE);
		if (steps < 1)
			steps = 1;
		if (steps > 3)
			steps = 1;	/* (a pause: a menu, a scan) */
		last = now;
		rotPointIndex += rotDirection * steps;
	}
#else
	rotPointIndex += rotDirection;
#endif
	if (rotPointIndex < 0)
		rotPointIndex = MAP_WIDTH - 1;
	else if (rotPointIndex >= MAP_WIDTH)
		rotPointIndex = 0;

	// prepare the next sphere frame
	Orbit->SphereFrame = SetAbsFrameIndex (Orbit->SphereFrame, rotFrameIndex);
	RenderPlanetSphere (Orbit->SphereFrame, rotPointIndex, throbShield);
	
	if (throbShield)
	{	// prepare the next shield throb frame
		Orbit->ObjectFrame = SetAbsFrameIndex (Orbit->ObjectFrame,
				rotFrameIndex);
		SetShieldThrobEffect (Orbit->WorkFrame, rotPointIndex,
				Orbit->ObjectFrame);
	}
}

#define ZOOM_RATE  24
#define ZOOM_TIME  (ONE_SECOND * 6 / 5)

// This takes care of zooming the planet sphere into place
// when entering orbit
#ifdef __ATARI__
/* (stage 19) exp (-2.0 * i / 28) for the fly-in's 28 steps: exp () in
 * software doubles was ~310k cycles a frame (1.1 s of the 3.2 s zoom). */
#define STE_ZFRAMES 28
typedef char ste_zoom_frames_check[
		ZOOM_TIME / (ONE_SECOND / ZOOM_RATE) == STE_ZFRAMES ? 1 : -1];
static const double ste_zoom_exp[STE_ZFRAMES] = {
	1.0, 0.9310627797040227, 0.8668778997501816,
	0.8071177470053893, 0.751477293075286, 0.6996725373751304,
	0.6514390575310556, 0.6065306597126334, 0.5647181220077593,
	0.5257880244257798, 0.4895416595569531, 0.4557940183280172,
	0.42437284567695, 0.3951177613268873, 0.36787944117144233,
	0.34251885509304564, 0.31890655732397044, 0.2969220257278962,
	0.2764530466295643, 0.257395142052568, 0.2396510364417758,
	0.22313016014842982, 0.20774818714360085, 0.19342660460039254,
	0.1800923121479524, 0.16767724875179707, 0.15611804531597107,
	0.1453557012338466,
};
#endif

void
ZoomInPlanetSphere (void)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	const int base = GSCALE_IDENTITY;
	int dx, dy;
	int oldScale;
	int oldMode;
	int i;
	int frameCount;
	int zoomCorner;
	RECT frameRect;
	RECT repairRect;
	TimeCount NextTime;

	frameCount = ZOOM_TIME / (ONE_SECOND / ZOOM_RATE);

	// Planet zoom in from a randomly chosen corner
	zoomCorner = TFB_Random ();
	dx = 1 - (zoomCorner & 1) * 2;
	dy = 1 - (zoomCorner & 2);

	if (Orbit->ObjectFrame)
		GetFrameRect (Orbit->ObjectFrame, &frameRect);
	else
		GetFrameRect (Orbit->SphereFrame, &frameRect);
	repairRect = frameRect;

#ifdef __ATARI__
	{
	TimeCount ste_t0 = GetTimeCounter ();
	for (i = 0; i <= frameCount; ++i)
	{
		POINT pt;

		if (i > 0 && i < frameCount)
		{	/* (stage 19) behind the clock (a frame is ~70 ms of work,
			 * the PC shows one every 1/24 s): on to the frame that is
			 * due, the fly-in then takes the PC's 1.2 s. With the
			 * autoplay's virtual clock every frame is due in turn. */
			int due = (int) ((GetTimeCounter () - ste_t0)
					/ (ONE_SECOND / ZOOM_RATE));
			if (due > frameCount)
				due = frameCount;
			if (due > i)
				i = due;
		}
		NextTime = GetTimeCounter () + (ONE_SECOND / ZOOM_RATE);
		{
			double scale = i < frameCount ? 1.134 - ste_zoom_exp[i] : 1.0;
			pt.x = SIS_SCREEN_WIDTH / 2 + (int) (dx * (1.0 - scale)
					* (SIS_SCREEN_WIDTH * 6 / 10) + 0.5);
			pt.y = PLANET_ORG_Y + (int) (dy * (1.0 - scale)
					* (SCAN_SCREEN_HEIGHT * 6 / 10) + 0.5);
		}
#else
	{
	for (i = 0; i <= frameCount; ++i)
	{
		double scale;
		POINT pt;

		NextTime = GetTimeCounter () + (ONE_SECOND / ZOOM_RATE);

		// Use 1 + e^-2 - e^(-2x / frameCount)) function to get a decelerating
		// zoom like the one 3DO does (supposedly)
		if (i < frameCount)
			scale = 1.134 - exp (-2.0 * i / frameCount);
		else
			scale = 1.0; // final frame

		// start from beyond the screen
		pt.x = SIS_SCREEN_WIDTH / 2 + (int) (dx * (1.0 - scale)
				* (SIS_SCREEN_WIDTH * 6 / 10) + 0.5);
		pt.y = PLANET_ORG_Y + (int) (dy * (1.0 - scale)
				* (SCAN_SCREEN_HEIGHT * 6 / 10) + 0.5);
#endif

		SetContext (PlanetContext);

		BatchGraphics ();
		if (i > 0)
			RepairBackRect (&repairRect);

#ifdef __ATARI__
		/* (a scaled sphere is a rescale through an RGB canvas and a
		 * conversion back every frame here: ~1 s a frame. It flies in
		 * at full size.) */
		(void) oldMode; (void) oldScale; (void) base;
		DrawPlanetSphere (pt.x, pt.y);
#else
		oldMode = SetGraphicScaleMode (TFB_SCALE_BILINEAR);
		oldScale = SetGraphicScale ((int)(base * scale + 0.5));
		DrawPlanetSphere (pt.x, pt.y);
		SetGraphicScale (oldScale);
		SetGraphicScaleMode (oldMode);
#endif

		UnbatchGraphics ();

		repairRect.corner.x = pt.x + frameRect.corner.x;
		repairRect.corner.y = pt.y + frameRect.corner.y;

		PrepareNextRotationFrame ();

		SleepThreadUntil (NextTime);
	}
	}
}

void
RotatePlanetSphere (BOOLEAN keepRate)
{
	static TimeCount NextTime;
	TimeCount Now = GetTimeCounter ();

	if (keepRate && Now < NextTime)
		return; // not time yet

	NextTime = Now + PLANET_ROTATION_RATE;
	DrawDefaultPlanetSphere ();

	PrepareNextRotationFrame ();
}

#ifdef __ATARI__
#include "atari/agfx.h"
/* the map's indices with tint / 2 added to its palette (the PC adds the
 * tint over the map with DRAW_ADDITIVE, factor 1/2) */
static void
renderTintFrame (Color tintColor)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	const Color *pal;
	Color p[256];
	int i, n;
	BYTE *src = atari_frame_idx (pSolarSysState->TopoFrame, &pal, &n);
	BYTE *dst;
	if (!src)
		return;
	if (n > 256)
		n = 256;
	for (i = 0; i < n; i++)
	{
		int r = pal[i].r + (tintColor.r >> 1), g = pal[i].g + (tintColor.g >> 1),
				b = pal[i].b + (tintColor.b >> 1);
		p[i].r = r > 255 ? 255 : r;
		p[i].g = g > 255 ? 255 : g;
		p[i].b = b > 255 ? 255 : b;
		p[i].a = 0xff;
	}
	dst = atari_frame_make_idx (Orbit->TintFrame, p, n, -1, 0);
	if (dst)
	{
		atari_frame_dither (Orbit->TintFrame, 1);
		memcpy (dst, src, (size_t) MAP_WIDTH * MAP_HEIGHT);
		atari_frame_changed (Orbit->TintFrame);
	}
}
#else
static void
renderTintFrame (Color tintColor)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	CONTEXT oldContext;
	DrawMode mode, oldMode;
	STAMP s;
	RECT r;

	oldContext = SetContext (OffScreenContext);
	SetContextFGFrame (Orbit->TintFrame);
	SetContextClipRect (NULL);
	// get the rect of the whole context (or our frame really)
	GetContextClipRect (&r);

	// copy the topo frame to the tint frame
	s.origin.x = 0;
	s.origin.y = 0;
	s.frame = pSolarSysState->TopoFrame;
	DrawStamp (&s);

	// apply the tint
#ifdef USE_ADDITIVE_SCAN_BLIT
	mode = MAKE_DRAW_MODE (DRAW_ADDITIVE, DRAW_FACTOR_1 / 2);
#else
	mode = MAKE_DRAW_MODE (DRAW_ALPHA, DRAW_FACTOR_1 / 2);	
#endif
	oldMode = SetContextDrawMode (mode);
	SetContextForeGroundColor (tintColor);
	DrawFilledRectangle (&r);
	SetContextDrawMode (oldMode);

	SetContext (oldContext);
}
#endif

// tintColor.a is ignored
void
DrawPlanet (int tintY, Color tintColor)
{
	STAMP s;
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;

	s.origin.x = 0;
	s.origin.y = 0;
	
	BatchGraphics ();
	if (sameColor (tintColor, BLACK_COLOR))
	{	// no tint -- just draw the surface
		s.frame = pSolarSysState->TopoFrame;
		DrawStamp (&s);
	}
	else
	{	// apply different scan type tints
		FRAME tintFrame = Orbit->TintFrame;
		int height = GetFrameHeight (tintFrame);

		if (!sameColor (tintColor, Orbit->TintColor))
		{
			renderTintFrame (tintColor);
			Orbit->TintColor = tintColor;
		}
		
		if (tintY < height - 1)
		{	// untinted piece showing, draw regular topo
			s.frame = pSolarSysState->TopoFrame;
			DrawStamp (&s);
		}

		if (tintY >= 0)
		{	// tinted piece showing, draw tinted piece
			RECT oldClipRect;
			RECT clipRect;

			// adjust cliprect to confine the tint
			GetContextClipRect (&oldClipRect);
			clipRect = oldClipRect;
			clipRect.extent.height = tintY + 1;
			SetContextClipRect (&clipRect);
			s.frame = tintFrame;
			DrawStamp (&s);
			SetContextClipRect (&oldClipRect);
		}
	}
	UnbatchGraphics ();
}

