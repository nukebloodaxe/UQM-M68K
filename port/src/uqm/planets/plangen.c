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
#include "../nameref.h"
#include "../resinst.h"
#include "../setup.h"
#include "options.h"
#include "libs/graphics/gfx_common.h"
#include "libs/graphics/drawable.h"
#include "libs/mathlib.h"
#include "libs/log.h"
#include "libs/memlib.h"
#include <math.h>
#include <time.h>
#ifdef __ATARI__
#include "atari/agfx.h"
#include "atari/aplanet.h"
#include "atari/amath.h"
/* The STE's orbit view (atari/aplanet.c, aplan.s): the topography is a
 * palette image, the sphere a planar image rendered from a texture of
 * palette indices + light variance. Orbit->TopoColors holds that texture
 * (unsigned short, TEX_W x MAP_HEIGHT, ap_texel4) and Orbit->ScratchArray
 * the shade table (bytes, 4 * AP_Q per palette colour, ap_shade4):
 * FreePlanet frees both. */
#define TEX_W (MAP_WIDTH + AP_SPAN)

/* The orbit's big buffers come from a block taken at start-up (amain.c:
 * the heap is fragmented by the time a planet is orbited), reset at each
 * orbit; HMalloc when it is full. ste_free knows the difference. */
extern void *atari_planet_pool;
extern long atari_planet_pool_size;
static long pool_used;
static void *
ste_pool_alloc (long n)
{
	n = (n + 3) & ~3L;
	if (atari_planet_pool && pool_used + n <= atari_planet_pool_size)
	{
		void *p = (char *) atari_planet_pool + pool_used;
		pool_used += n;
		return p;
	}
	return HMalloc (n);
}
/* temporary pool space (valid until the next ste_pool_alloc) */
void *
ste_scratch (long n)
{
	if (atari_planet_pool && pool_used + n <= atari_planet_pool_size)
		return (char *) atari_planet_pool + pool_used;
	return NULL;
}

void
ste_free (void *p)
{
	if (p && (!atari_planet_pool || (char *) p < (char *) atari_planet_pool
			|| (char *) p >= (char *) atari_planet_pool
			+ atari_planet_pool_size))
		HFree (p);
}
/* time stamps of the orbit set-up's phases (PLANLOG.TST) */
static long tlog_t0;
static int tlog_on = -1;
static void
TLOG (const char *what)
{
	extern int atari_flag_present (const char *);
	long t = *(volatile long *) 0x4baL;
	if (tlog_on < 0)
		tlog_on = atari_flag_present ("PLANLOG.TST");
	if (tlog_on && what)
		log_add (log_Info, "planet: %s at %ld ms", what, (t - tlog_t0) * 5);
	if (!what)
		tlog_t0 = t;
}
#else
#define TLOG(x)
#endif


#undef PROFILE_ROTATION

// define USE_ALPHA_SHIELD to use an aloha overlay instead of
// an additive overlay for the shield effect
#undef USE_ALPHA_SHIELD

#define SHIELD_GLOW_COMP    120
#define SHIELD_REFLECT_COMP 100

#define NUM_BATCH_POINTS 64
#define RADIUS 37
//2*RADIUS
#define TWORADIUS (RADIUS << 1)
//RADIUS^2
#define RADIUS_2 (RADIUS * RADIUS)
// distance beyond which all pixels are transparent (for aa)
#define RADIUS_THRES  ((RADIUS + 1) * (RADIUS + 1))
#define DIAMETER (TWORADIUS + 1)
#if 0
#	define SPHERE_SPAN_X (MAP_WIDTH >> 1)
#else
#	define SPHERE_SPAN_X (MAP_HEIGHT)
#endif
		// XXX: technically, the sphere's span over X should be MAP_WIDTH/2
		// but this causes visible surface compression over X, because
		// the surface dims ratio is H x H*PI, instead of H x 2*H
		// see bug #885

#define DIFFUSE_BITS 16
#define AA_WEIGHT_BITS 16

#ifndef M_TWOPI
  #ifndef M_PI
     #define M_PI 3.14159265358979323846
  #endif
  #define M_TWOPI (M_PI * 2.0)
#endif
#ifndef M_DEG2RAD
#define M_DEG2RAD (M_TWOPI / 360.0)
#endif

#ifndef __ATARI__
DWORD light_diff[DIAMETER][DIAMETER];
#endif

typedef struct 
{
	POINT p[4];
	DWORD m[4];
} MAP3D_POINT;

#ifndef __ATARI__
MAP3D_POINT map_rotate[DIAMETER][DIAMETER];
#endif

typedef struct
{
	double x, y, z;
} POINT3;

#ifdef __ATARI__
/* the topography as palette indices; the palette from the planet's
 * colormap (as the PC's RGB15 values) */
static void
RenderTopography (FRAME DstFrame, SBYTE *pTopoData, int w, int h)
{
	const PlanetFrame *PlanDataPtr;
	const XLAT_DESC *xlatDesc;
	const BYTE *xlat_tab;
	BYTE *cbase, *dst;
	Color pal[256];
	SIZE base, d;
	BYTE AlgoType;
	int i, n;
	long k;

	if (pSolarSysState->XlatRef == 0)
		return;
	PlanDataPtr = &PlanData[
			pSolarSysState->pOrbitalDesc->data_index & ~PLANET_SHIELDED];
	AlgoType = PLANALGO (PlanDataPtr->Type);
	base = PlanDataPtr->base_elevation;
	xlatDesc = (const XLAT_DESC *) pSolarSysState->XlatPtr;
	xlat_tab = (const BYTE *) xlatDesc->xlat_tab;
	cbase = GetColorMapAddress (pSolarSysState->OrbitalCMap);
	n = cbase[1] - cbase[0] + 1;
	if (n < 1 || n > 256)
		n = 256;
	for (i = 0; i < n; i++)
	{
		const BYTE *ctab = cbase + 2 + i * 3;
		int r = ctab[0] >> 1, g = ctab[1] >> 1, b = ctab[2] >> 1;
		pal[i].r = (r << 3) | (r >> 2);
		pal[i].g = (g << 3) | (g >> 2);
		pal[i].b = (b << 3) | (b >> 2);
		pal[i].a = 0xff;
	}
	dst = atari_frame_make_idx (DstFrame, pal, n, -1, 0);
	if (!dst)
		return;
	{	/* (stage 28) the index is a function of the elevation byte
		 * alone: a 256-entry table, then one table pass (axlat) */
		extern void axlat (const void *src, void *dst, long n,
				const BYTE *tab);
		BYTE tab[256];
		for (k = 0; k < 256; k++)
		{
			d = (SBYTE) k;
			if (AlgoType == GAS_GIANT_ALGO)
				d &= 255;
			else
			{
				d += base;
				if (d < 0)
					d = 0;
				else if (d > 255)
					d = 255;
			}
			d = xlat_tab[d] - cbase[0];
			tab[k] = (BYTE) (d < 0 ? 0 : d >= n ? n - 1 : d);
		}
		axlat (pTopoData, dst, (long) w * h, tab);
	}
	atari_frame_changed (DstFrame);
}
#else
static void
RenderTopography (FRAME DstFrame, SBYTE *pTopoData, int w, int h)
{
	FRAME OldFrame;

	OldFrame = SetContextFGFrame (DstFrame);

	if (pSolarSysState->XlatRef == 0)
	{
		// There is currently nothing we can do w/o an xlat table
		// This is still called for Earth for 4x scaled topo, but we
		// do not need it because we cannot land on Earth.
	}
	else
	{
		COUNT i;
		BYTE AlgoType;
		SIZE base, d;
		const XLAT_DESC *xlatDesc;
		POINT pt;
		const PlanetFrame *PlanDataPtr;
		PRIMITIVE BatchArray[NUM_BATCH_POINTS];
		PRIMITIVE *pBatch;
		SBYTE *pSrc;
		const BYTE *xlat_tab;
		BYTE *cbase;
		POINT oldOrigin;
		RECT ClipRect;

		oldOrigin = SetContextOrigin (MAKE_POINT (0, 0));
		GetContextClipRect (&ClipRect);
		SetContextClipRect (NULL);

		pBatch = &BatchArray[0];
		for (i = 0; i < NUM_BATCH_POINTS; ++i, ++pBatch)
		{
			SetPrimNextLink (pBatch, i + 1);
			SetPrimType (pBatch, POINT_PRIM);
		}
		SetPrimNextLink (&pBatch[-1], END_OF_LIST);

		PlanDataPtr = &PlanData[
				pSolarSysState->pOrbitalDesc->data_index & ~PLANET_SHIELDED
				];
		AlgoType = PLANALGO (PlanDataPtr->Type);
		base = PlanDataPtr->base_elevation;
		xlatDesc = (const XLAT_DESC *) pSolarSysState->XlatPtr;
		xlat_tab = (const BYTE *) xlatDesc->xlat_tab;
		cbase = GetColorMapAddress (pSolarSysState->OrbitalCMap);

		i = NUM_BATCH_POINTS;
		pBatch = &BatchArray[i];
		pSrc = pTopoData;
		for (pt.y = 0; pt.y < h; ++pt.y)
		{
			for (pt.x = 0; pt.x < w; ++pt.x, ++pSrc)
			{
				BYTE *ctab;

				d = *pSrc;
				if (AlgoType == GAS_GIANT_ALGO)
				{	// make elevation value non-negative
					d &= 255;
				}
				else
				{
					d += base;
					if (d < 0)
						d = 0;
					else if (d > 255)
						d = 255;
				}

				--pBatch;
				pBatch->Object.Point.x = pt.x;
				pBatch->Object.Point.y = pt.y;

				d = xlat_tab[d] - cbase[0];
				ctab = (cbase + 2) + d * 3;

				// fixed planet surfaces being too dark
				// ctab shifts were previously >> 3 .. -Mika
				SetPrimColor (pBatch, BUILD_COLOR (MAKE_RGB15 (ctab[0] >> 1,
								ctab[1] >> 1, ctab[2] >> 1), d));
				
				if (--i == 0)
				{	// flush the batch and start the next one
					DrawBatch (BatchArray, 0, 0);
					i = NUM_BATCH_POINTS;
					pBatch = &BatchArray[i];
				}
			}
		}

		if (i < NUM_BATCH_POINTS)
		{
			DrawBatch (BatchArray, i, 0);
		}

		SetContextClipRect (&ClipRect);
		SetContextOrigin (oldOrigin);
	}

	SetContextFGFrame (OldFrame);
}
#endif

static inline void
P3mult (POINT3 *res, POINT3 *vec, double cnst)
{
	res->x = vec->x * cnst;
	res->y = vec->y * cnst;
	res->z = vec->z * cnst;
}

static inline void
P3sub (POINT3 *res, POINT3 *v1, POINT3 *v2)
{
	res->x = v1->x - v2->x;
	res->y = v1->y - v2->y;
	res->z = v1->z - v2->z;
}

static inline double
P3dot (POINT3 *v1, POINT3 *v2)
{
	return (v1->x * v2->x + v1->y * v2->y + v1->z * v2->z);
}

static inline void
P3norm (POINT3 *res, POINT3 *vec)
{
	double mag = sqrt (P3dot (vec, vec));
	P3mult (res, vec, 1/mag);
}

// GenerateSphereMask builds a shadow map for the rotating planet
//  loc indicates the planet's position relative to the sun
#ifndef __ATARI__
static void
GenerateSphereMask (POINT loc)
{
	POINT pt;
	POINT3 light;
	double lrad;
	const DWORD step = 1 << DIFFUSE_BITS;
	int y, x;

#define AMBIENT_LIGHT 0.1
#define LIGHT_Z       1.2
	// lrad is the distance from the sun to the planet
	lrad = sqrt (loc.x * loc.x + loc.y * loc.y);
	// light is the sun's position.  the z-coordinate is whatever
	// looks good
	light.x = -((double)loc.x);
	light.y = -((double)loc.y);
	light.z = LIGHT_Z * lrad;
	P3norm (&light, &light);
	
	for (pt.y = 0, y = -RADIUS; pt.y <= TWORADIUS; ++pt.y, y++)
	{
		DWORD y_2 = y * y;

		for (pt.x = 0, x = -RADIUS; pt.x <= TWORADIUS; ++pt.x, x++)
		{
			DWORD x_2 = x * x;
			DWORD rad_2 = x_2 + y_2;
			DWORD diff_int = 0;
			POINT3 norm;
			double diff;
			
			if (rad_2 < RADIUS_THRES) 
			{
				// norm is the sphere's surface normal.
				norm.x = (double)x;
				norm.y = (double)y;
				norm.z = (sqrt (RADIUS_2 - x_2) * sqrt (RADIUS_2 - y_2)) /
						RADIUS;
				P3norm (&norm, &norm);
				// diffuse component is norm dot light
				diff = P3dot (&norm, &light);
				// negative diffuse is bad
				if (diff < 0)
					diff = 0.0;
#if 0
				// Specular is not used in practice and is left here
				//  if someone decides to use it later for some reason.
				//  Specular highlight is only good for perfectly smooth
				//  surfaces, like balls (of which planets are not)
				//  This is the Phong equation
#define LIGHT_INTENS  0.3
#define MSHI          2
				double fb, spec;
				POINT3 rvec;
				POINT3 view;

				// always view along the z-axis
				// ideally use a view point, and have the view change
				// per pixel, but that is too much effort for now.
				// the view MUST be normalized!
				view.x = 0;
				view.y = 0;
				view.z = 1.0;

				// specular highlight is the phong equation:
				// (rvec dot view)^MSHI
				// where rvec = (2*diff)*norm - light (reflection of light
				// around norm)
				P3mult (&rvec, &norm, 2 * diff);
				P3sub (&rvec, &rvec, &light);
				fb = P3dot (&rvec, &view);
				if (fb > 0.0)
					spec = LIGHT_INTENS * pow (fb, MSHI);
				else
					spec = 0;
#endif
				// adjust for the ambient light
				if (diff < AMBIENT_LIGHT)
					diff = AMBIENT_LIGHT;
				// Now we antialias the edge of the spere to look nice
				if (rad_2 > RADIUS_2) 
				{
					diff *= 1 - (sqrt(rad_2) - RADIUS);
					if (diff < 0) 
						diff = 0;
				}
				// diff_int allows us multiply by a ratio without using
				// floating-point.
				diff_int = (DWORD)(diff * step);
			}

			light_diff[pt.y][pt.x] = diff_int;
		}
	}
}

//create_aa_points creates weighted averages for
//  4 points around the 'ideal' point at x,y
//  the concept is to compute the weight based on the
//  distance from the integer location points to the ideal point
static void
create_aa_points (MAP3D_POINT *ppt, double x, double y)
{
	double deltax, deltay, inv_deltax, inv_deltay;
	COORD nextx, nexty;
	COUNT i;
	double d1, d2, d3, d4, m[4];

	if (x < 0)
		x = 0;
	else if (x >= SPHERE_SPAN_X)
		x = SPHERE_SPAN_X - 1;
	if (y < 0)
		y = 0;
	else if (y >= MAP_HEIGHT)
		y = MAP_HEIGHT - 1;

	// get  the integer value of this point
	ppt->p[0].x = (COORD)x;
	ppt->p[0].y = (COORD)y;
	deltax = x - ppt->p[0].x;
	deltay = y - ppt->p[0].y;
	
	// if this point doesn't need modificaton, set m[0]=0
	if (deltax == 0 && deltay == 0)
	{
		ppt->m[0] = 0;
		return;
	}

	// get the neighboring points surrounding the 'ideal' point
	if (deltax != 0)
		nextx = ppt->p[0].x + 1;
	else
		nextx = ppt->p[0].x;
	if (deltay != 0)
		nexty = ppt->p[0].y + 1;
	else 
		nexty = ppt->p[0].y;
	//(x1,y)
	ppt->p[1].x = nextx;
	ppt->p[1].y = ppt->p[0].y;
	//(x,y1)
	ppt->p[2].x = ppt->p[0].x;
	ppt->p[2].y = nexty;
	//(x1y1)
	ppt->p[3].x = nextx;
	ppt->p[3].y = nexty;
	//the square  1x1, so opposite poinnts are at 1-delta
	inv_deltax = 1.0 - fabs (deltax);
	inv_deltax *= inv_deltax;
	inv_deltay = 1.0 - fabs (deltay);
	inv_deltay *= inv_deltay;
	deltax *= deltax;
	deltay *= deltay;
	//d1-d4 contain the distances from the poinnts to the ideal point
	d1 = sqrt (deltax + deltay);
	d2 = sqrt (inv_deltax + deltay);
	d3 = sqrt (deltax + inv_deltay);
	d4 = sqrt (inv_deltax + inv_deltay);
	//compute the weights.  the sum(ppt->m[])=65536
	m[0] = 1 / (1 + d1 * (1 / d2 + 1 / d3 + 1 / d4));
	m[1] = m[0] * d1 / d2;
	m[2] = m[0] * d1 / d3;
	m[3] = m[0] * d1 / d4;

	for (i = 0; i < 4; i++)
		ppt->m[i] = (DWORD)(m[i] * (1 << AA_WEIGHT_BITS) + 0.5);
}

static inline BYTE
get_color_channel (Color c, int channel)
{
	switch (channel)
	{
		case 0:
			return c.r;
		case 1:
			return c.g;
		case 2:
			return c.b;
		default:
			return 0;
	}
}

// Creates either a red, green, or blue value by
// computing the weighted averages of the 4 points in p
static BYTE
get_avg_channel (Color p[4], DWORD mult[4], int channel)
{
	COUNT j;
	DWORD ci = 0;
	
	//sum(mult[])==65536
	//c is the red/green/blue value of this pixel
	for (j = 0; j < 4; j++)
	{
		BYTE c = get_color_channel (p[j], channel);
		ci += c * mult[j];
	}
	ci >>= AA_WEIGHT_BITS;
	//check for overflow
	if (ci > 255)
		ci = 255;
	
	return ((UBYTE)ci);
}

// CreateSphereTiltMap creates 'map_rotate' to map the topo data
//  for a tilted planet.  It also does the sphere->plane mapping
static void
CreateSphereTiltMap (int angle)
{
	int x, y;
	const double multx = ((double)SPHERE_SPAN_X / M_PI);
	const double multy = ((double)MAP_HEIGHT / M_PI);
	const double xadj = ((double)SPHERE_SPAN_X / 2.0);

	for (y = -RADIUS; y <= RADIUS; y++)
	{
		int y_2 = y * y;

		for (x = -RADIUS; x <= RADIUS; x++)
		{
			double dx, dy, newx, newy;
			double da, rad, rad_2;
			double xa, ya;
			MAP3D_POINT *ppt = &map_rotate[y + RADIUS][x + RADIUS];
			
			rad_2 = x * x + y_2;

			if (rad_2 >= RADIUS_THRES)
			{	// pixel won't be present
				ppt->p[0].x = x + RADIUS;
				ppt->p[0].y = y + RADIUS;
				ppt->m[0] = 0;

				continue;
			}
			
			rad = sqrt (rad_2);
			// antialiasing goes beyond the actual radius
			if (rad >= RADIUS)
				rad = (double)RADIUS - 0.1;
			
			da = atan2 ((double)y, (double)x);
			// compute the planet-tilt
			da += M_DEG2RAD * angle;
			dx = rad * cos (da);
			dy = rad * sin (da);

			// Map the sphere onto a plane
			xa = acos (-dx / RADIUS);
			ya = acos (-dy / RADIUS);
			newx = multx * xa;
			newy = multy * ya;
			// Adjust for vertical curvature
			if (ya <= 0.05 || ya >= 3.1 /* almost PI */)
				newx = xadj; // exact centerline
			else
				newx = xadj + ((newx - xadj) / sin (ya));

			create_aa_points (ppt, newx, newy);
		}
	}
}

#endif /* !__ATARI__ */

//CreateShieldMask
// The shield is created in two parts.  This routine creates the Halo.
// The red tint of the planet is currently applied in RenderPlanetSphere
// This was done because the shield glows and needs to modify how the planet
// gets lit. Currently, the planet area is transparent in the mask made by
// this routine, but a filter can be applied if desired too.

// HALO rim size
#define SHIELD_HALO          7
#define SHIELD_RADIUS        (RADIUS + SHIELD_HALO)
#define SHIELD_DIAM          ((SHIELD_RADIUS << 1) + 1)
#define SHIELD_RADIUS_2      (SHIELD_RADIUS * SHIELD_RADIUS)
#define SHIELD_RADIUS_THRES  ((SHIELD_RADIUS + 1) * (SHIELD_RADIUS + 1))
#define SHIELD_HALO_GLOW     (SHIELD_GLOW_COMP + SHIELD_REFLECT_COMP)
#define SHIELD_HALO_GLOW_MIN (SHIELD_HALO_GLOW >> 2)

#ifdef __ATARI__
static int ste_shield_dbl;	/* SHIELDDB.TST (stage 52) */
#endif

static FRAME
CreateShieldMask (void)
{
	Color clear;
	Color *pix;
	int x, y;
	FRAME ShieldFrame;
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;

	ShieldFrame = CaptureDrawable (
			CreateDrawable (WANT_PIXMAP | WANT_ALPHA,
				SHIELD_DIAM, SHIELD_DIAM, 1));

#ifdef __ATARI__
	{
		extern int atari_flag_present (const char *);
		Color *scratch = HMalloc (sizeof (Color) * SHIELD_DIAM * SHIELD_DIAM);
		ste_shield_dbl = atari_flag_present ("SHIELDDB.TST");
		if (!scratch)
			return ShieldFrame;
		pix = scratch;
	}
#else
	pix = Orbit->ScratchArray;
#endif
	//  This is 100% transparent.
	clear = BUILD_COLOR_RGBA (0, 0, 0, 0);

	for (y = -SHIELD_RADIUS; y <= SHIELD_RADIUS; y++)
	{
		for (x = -SHIELD_RADIUS; x <= SHIELD_RADIUS; ++x, ++pix)
		{
#ifdef __ATARI__
			int rad_2 = atari_muls16 (x, x) + atari_muls16 (y, y);
#else
			int rad_2 = x * x + y * y;
#endif
			// This is a non-transparent red for the halo
			int red = SHIELD_HALO_GLOW;
			int alpha = 255;
			double rad;
			
			if (rad_2 >= SHIELD_RADIUS_THRES)
			{	// outside all bounds
				*pix = clear;
				continue;
			}
			// Inside the halo
			if (rad_2 <= RADIUS_2)
			{	// planet's pixels, ours transparent
				*pix = clear;
				continue;
			}
			
			// The halo itself
#ifdef __ATARI__
			if (!ste_shield_dbl)
			{	/* (stage 52) the same pixels without doubles (~5 s of
				 * soft-float at a shielded world's orbit entry): r8 =
				 * rad * 256 exactly as below; RADIUS + 0.8 is 256 R +
				 * 204.8; red * (r8 - 256 R) / 256.0 and (red - min) *
				 * (...) / 256.0 / 7 are positive rationals whose
				 * truncation is the integer quotient (a denominator of
				 * 256 or 1792 never rounds a double up to an integer).
				 * SHIELDDB.TST: the doubles as before. */
				long d = (long) square_root ((DWORD) rad_2 << 16)
						- 256L * RADIUS;
				/* (d < 2048: 16-bit multiplies, a divu.w) */
				if (d <= 204)
				{
					alpha = (int) (atari_mulu16 (red, d) >> 8);
					red = 255;
				}
				else
				{
					red -= (int) atari_divs16 ((long) atari_mulu16
							(red - SHIELD_HALO_GLOW_MIN, d),
							256 * SHIELD_HALO);
					if (red < 0)
						red = 0;
				}
				*pix = BUILD_COLOR_RGBA (red, 0, 0, alpha);
				continue;
			}
			{	/* (doubles from an integer square root) */
				rad = square_root ((DWORD) rad_2 << 16) / 256.0;
			}
#else
			rad = sqrt (rad_2);
#endif

			if (rad <= RADIUS + 0.8)
			{	// pixels common between the shield and planet
				// do antialiasing using alpha
				alpha = (int) (red * (rad - RADIUS));
				red = 255;
			}
			else
			{	// shield pixels
				red -= (int) ((red - SHIELD_HALO_GLOW_MIN) * (rad - RADIUS)
						/ SHIELD_HALO);
				if (red < 0)
					red = 0;
			}
			
			*pix = BUILD_COLOR_RGBA (red, 0, 0, alpha);
		}
	}
	
#ifdef __ATARI__
	pix -= SHIELD_DIAM * SHIELD_DIAM;
	WriteFramePixelColors (ShieldFrame, pix, SHIELD_DIAM, SHIELD_DIAM);
	HFree (pix);
#else
	WriteFramePixelColors (ShieldFrame, Orbit->ScratchArray,
			SHIELD_DIAM, SHIELD_DIAM);
#endif
	SetFrameHot (ShieldFrame, MAKE_HOT_SPOT (SHIELD_RADIUS + 1,
				SHIELD_RADIUS + 1));
	
	return ShieldFrame;
}

// SetShieldThrobEffect adjusts the red levels in the shield glow graphic
//  the throbbing cycle is tied to the planet rotation cycle
#define SHIELD_THROBS 12
		// throb cycles per revolution
#define THROB_CYCLE      ((MAP_WIDTH << 8) / SHIELD_THROBS)
#define THROB_HALF_CYCLE (THROB_CYCLE >> 1)

#define THROB_MAX_LEVEL 256
#define THROB_MIN_LEVEL 100
#define THROB_D_LEVEL   (THROB_MAX_LEVEL - THROB_MIN_LEVEL)

static inline int
shield_level (int offset)
{
	int level;

	offset = (offset << 8) % THROB_CYCLE;
	level = abs (offset - THROB_HALF_CYCLE);
	level = THROB_MIN_LEVEL + level * THROB_D_LEVEL / THROB_HALF_CYCLE;

	return level;
}

// See description above
// offset is effectively the angle of rotation around the planet's axis
void
SetShieldThrobEffect (FRAME ShieldFrame, int offset, FRAME ThrobFrame)
{
	int i;
	int width, height;
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	Color *pix;
	int level;

	level = shield_level (offset);

	width = GetFrameWidth (ShieldFrame);
	height = GetFrameHeight (ShieldFrame);
	ReadFramePixelColors (ShieldFrame, Orbit->ScratchArray, width, height);
	
	for (i = 0, pix = Orbit->ScratchArray; i < width * height; ++i, ++pix)
	{
		Color p = *pix;

		if (p.a == 255)
		{	// adjust color data for full-alpha pixels
			p.r = p.r * level / THROB_MAX_LEVEL;
			p.g = p.g * level / THROB_MAX_LEVEL;
			p.b = p.b * level / THROB_MAX_LEVEL;
		}
		else if (p.a > 0)
		{	// adjust alpha for translucent pixels
			p.a = p.a * level / THROB_MAX_LEVEL;
		}

		*pix = p;
	}
	
	WriteFramePixelColors (ThrobFrame, Orbit->ScratchArray, width, height);
	SetFrameHot (ThrobFrame, GetFrameHot (ShieldFrame));
}

// Apply the shield to the topo image
#ifdef __ATARI__
static void
ApplyShieldTint (void)
{	/* additive full red over the map: red at 255 in its palette */
	const Color *pal;
	Color p[256];
	int i, n;
	if (!atari_frame_idx (pSolarSysState->TopoFrame, &pal, &n))
		return;
	if (n > 256)
		n = 256;
	for (i = 0; i < n; i++)
	{
		p[i] = pal[i];
		p[i].r = 0xff;
	}
	atari_frame_set_pal (pSolarSysState->TopoFrame, p, n);
}
#else
static void
ApplyShieldTint (void)
{
	DrawMode mode, oldMode;
	FRAME oldFrame;
	Color tint;
	RECT r;

	// TopoFrame will be permanently changed
	oldFrame = SetContextFGFrame (pSolarSysState->TopoFrame);
	SetContextClipRect (NULL);
	GetContextClipRect (&r);

	tint = BUILD_COLOR_RGBA (0xff, 0x00, 0x00, 0xff);
#ifdef USE_ALPHA_SHIELD
	mode = MAKE_DRAW_MODE (DRAW_ALPHA, 150);
#else
	mode = MAKE_DRAW_MODE (DRAW_ADDITIVE, DRAW_FACTOR_1);
#endif
	oldMode = SetContextDrawMode (mode);
	SetContextForeGroundColor (tint);
	DrawFilledRectangle (&r);
	SetContextDrawMode (oldMode);
	SetContextFGFrame (oldFrame);
}
#endif

#ifdef __ATARI__
void
RenderPlanetSphere (FRAME MaskFrame, int offset, BOOLEAN doThrob)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	unsigned short *pl = atari_frame_make_planar (MaskFrame, NULL);
	(void) doThrob;
	if (pl && Orbit->TopoColors && Orbit->ScratchArray)
	{
		extern int atari_flag_present (const char *);
		static long t0, n;
		static int mode = -1;	/* 0 asm, 1 C (NOAPREND), 2 check */
		long t = *(volatile long *) 0x4baL;
		const unsigned short *tex = (const unsigned short *) Orbit->TopoColors;
		const BYTE *shade4 = (const BYTE *) Orbit->ScratchArray;
		if (mode < 0)
			mode = atari_flag_present ("NOAPREND.TST") ? 1
					: atari_flag_present ("APRCHK.TST") ? 2 : 0;
		if (mode == 1)
			ap_rend_c ((unsigned char *) pl, (DIAMETER + 15) >> 4, tex,
					offset, shade4);
		else
			ap_rend ((unsigned char *) pl, tex, offset, shade4);
		if (mode == 2)
		{	/* the C version into a copy, compared */
			static long frames, bad;
			long sz = DIAMETER * ((DIAMETER + 15) >> 4) * 8;
			BYTE *ref = HMalloc (sz);
			if (ref)
			{
				memcpy (ref, pl, sz);
				ap_rend_c (ref, (DIAMETER + 15) >> 4, tex, offset, shade4);
				if (memcmp (ref, pl, sz))
					bad++;
				HFree (ref);
			}
			if (++frames % 50 == 0)
				log_add (log_Info, "sphere check: %ld frames, %ld differ",
						frames, bad);
		}
		atari_frame_changed (MaskFrame);
		if (n == 0)
			t0 = t;
		if (++n == 101)
		{	/* (the time includes drawing them) */
			log_add (log_Info, "sphere: 100 frames in %ld ms", (t - t0) * 5);
			n = 0;
		}
	}
	SetFrameHot (MaskFrame, MAKE_HOT_SPOT (RADIUS + 1, RADIUS + 1));
}
#else
static inline UBYTE
calc_map_light (UBYTE val, DWORD dif, int lvf)
{
	int i;

	// apply diffusion
	i = (dif * val) >> DIFFUSE_BITS;
	// apply light variance for 3d lighting effect
	i += (lvf * val) >> 7;

	if (i < 0)
		i = 0;
	else if (i > 255)
		i = 255;

	return ((UBYTE)i);
}

static inline Color
get_map_pixel (Color *pixels, int x, int y)
{
	return pixels[y * (MAP_WIDTH + SPHERE_SPAN_X) + x];
}

static inline int
get_map_elev (SBYTE *elevs, int x, int y, int offset)
{
	return elevs[y * MAP_WIDTH + (offset + x) % MAP_WIDTH];
}

// RenderPlanetSphere builds a frame for the rotating planet view
// offset is effectively the angle of rotation around the planet's axis
// We use the SDL routines to directly write to the SDL_Surface to improve performance
void
RenderPlanetSphere (FRAME MaskFrame, int offset, BOOLEAN doThrob)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	POINT pt;
	Color *pix;
	Color clear;
	int x, y;
	Color *pixels;
	SBYTE *elevs;
	int shLevel;

#if PROFILE_ROTATION
	static clock_t t = 0;
	static int frames_done = 1;
	clock_t t1;
	t1 = clock ();
#endif


	shLevel = shield_level (offset);

	pix = Orbit->ScratchArray;
	clear = BUILD_COLOR_RGBA (0, 0, 0, 0);
	pixels = Orbit->TopoColors + offset;
	elevs = Orbit->lpTopoData;
	
	for (pt.y = 0, y = -RADIUS; pt.y <= TWORADIUS; ++pt.y, ++y)
	{
		for (pt.x = 0, x = -RADIUS; pt.x <= TWORADIUS; ++pt.x, ++x, ++pix)
		{
			Color c;
			DWORD diffus = light_diff[pt.y][pt.x];
			int i;
			MAP3D_POINT *ppt = &map_rotate[pt.y][pt.x];
			int lvf; // light variance factor
	
			if (diffus == 0)
			{	// full diffusion
				*pix = clear;
				continue;
			}

			// get pixel from topo map and factor from light variance map
			if (ppt->m[0] == 0) 
			{	// exact pixel from the topo map
				c = get_map_pixel (pixels, ppt->p[0].x, ppt->p[0].y);
				lvf = get_map_elev (elevs, ppt->p[0].x, ppt->p[0].y, offset);
			}
			else
			{	// fractional pixel -- blend from 4
				Color p[4];
				int lvsum;

				// compute 'ideal' pixel
				for (i = 0; i < 4; i++)
					p[i] = get_map_pixel (pixels, ppt->p[i].x, ppt->p[i].y);
				
				c.r = get_avg_channel (p, ppt->m, 0);
				c.g = get_avg_channel (p, ppt->m, 1);
				c.b = get_avg_channel (p, ppt->m, 2);

				// compute 'ideal' light variance
				for (i = 0, lvsum = 0; i < 4; i++)
					lvsum += get_map_elev (elevs, ppt->p[0].x, ppt->p[0].y,
							offset) * ppt->m[i];
				lvf = lvsum >> AA_WEIGHT_BITS;
			}
		
			// Apply the lighting model.  This also bounds the sphere
			// to make it circular.
			if (pSolarSysState->pOrbitalDesc->data_index & PLANET_SHIELDED)
			{
				int r;
				
				// add lite red filter (3/4) component
				c.g = (c.g >> 1) + (c.g >> 2);
				c.b = (c.b >> 1) + (c.b >> 2);

				c.r = calc_map_light (c.r, diffus, lvf);
				c.g = calc_map_light (c.g, diffus, lvf);
				c.b = calc_map_light (c.b, diffus, lvf);

				// The shield is glow + reflect (+ filter for others)
				r = calc_map_light (SHIELD_REFLECT_COMP, diffus, 0);
				r += SHIELD_GLOW_COMP;
				
				if (doThrob)
				{	// adjust red level for throbbing shield
					r = r * shLevel / THROB_MAX_LEVEL;
				}

				r += c.r;
				if (r > 255)
					r = 255;
				c.r = r;
			} 
			else
			{
				c.r = calc_map_light (c.r, diffus, lvf);
				c.g = calc_map_light (c.g, diffus, lvf);
				c.b = calc_map_light (c.b, diffus, lvf);
			}

			c.a = 0xff;
			*pix = c;
		}
	}
	
	WriteFramePixelColors (MaskFrame, Orbit->ScratchArray, DIAMETER, DIAMETER);
	SetFrameHot (MaskFrame, MAKE_HOT_SPOT (RADIUS + 1, RADIUS + 1));

#if PROFILE_ROTATION
	t += clock() - t1;
	if (frames_done == MAP_WIDTH)
	{
		log_add (log_Debug, "Rotation frames/sec: %d/%ld(msec)=%f",
				frames_done,
				(long int) (((double)t / CLOCKS_PER_SEC) * 1000.0 + 0.5),
				frames_done / ((double)t / CLOCKS_PER_SEC + 0.5));
		frames_done = 1;
		t = clock () - t1;
	}
	else
		frames_done++;
#endif
}
#endif /* !__ATARI__ */


#define RANGE_SHIFT 6

static void
DitherMap (SBYTE *DepthArray)
{
#define DITHER_VARIANCE  (1 << (RANGE_SHIFT - 3))
	COUNT i;
	SBYTE *elev;
	DWORD rand_val = 0;

#ifdef __ATARI__
	/* (stage 28) the same, four points a random value without the long
	 * shifts (big-endian: the low byte first) */
	(void) i; (void) rand_val;
	{	/* (stage 29) amisc.s, the generator inline; DITHERC.TST: the C */
		extern void adither (SBYTE *map, long n, DWORD *seed);
		extern int atari_flag_present (const char *);
		static int c = -1;
		if (c < 0)
			c = atari_flag_present ("DITHERC.TST");
		if (!c)
		{	/* (RandomContext: the seed is its only member) */
			adither (DepthArray, MAP_WIDTH * MAP_HEIGHT, (DWORD *) SysGenRNG);
			return;
		}
	}
	{
		union { DWORD l; BYTE b[4]; } u;
		SBYTE *end = DepthArray + MAP_WIDTH * MAP_HEIGHT;
		elev = DepthArray;
		while (end - elev >= 4)
		{
			u.l = RandomContext_Random (SysGenRNG);
			elev[0] += DITHER_VARIANCE / 2 - (u.b[3] & (DITHER_VARIANCE - 1));
			elev[1] += DITHER_VARIANCE / 2 - (u.b[2] & (DITHER_VARIANCE - 1));
			elev[2] += DITHER_VARIANCE / 2 - (u.b[1] & (DITHER_VARIANCE - 1));
			elev[3] += DITHER_VARIANCE / 2 - (u.b[0] & (DITHER_VARIANCE - 1));
			elev += 4;
		}
		if (elev < end)
		{
			int k;
			u.l = RandomContext_Random (SysGenRNG);
			for (k = 3; elev < end; k--)
				*elev++ += DITHER_VARIANCE / 2 - (u.b[k] & (DITHER_VARIANCE - 1));
		}
	}
#else
	for (i = 0, elev = DepthArray; i < MAP_WIDTH * MAP_HEIGHT; ++i, ++elev)
	{
		// Use up the random value byte by byte
		if ((i & 3) == 0)
			rand_val = RandomContext_Random (SysGenRNG);
		else
			rand_val >>= 8;

		// Bring the elevation point up or down
		*elev += DITHER_VARIANCE / 2 - (rand_val & (DITHER_VARIANCE - 1));
	}
#endif
}

static void
MakeCrater (RECT *pRect, SBYTE *DepthArray, SIZE rim_delta, SIZE
		crater_delta, BOOLEAN SetDepth)
{
	COORD x, y, lf_x, rt_x;
	SIZE A, B;
	long Asquared, TwoAsquared,
				Bsquared, TwoBsquared;
	long d, dx, dy;
	COUNT TopIndex, BotIndex, rim_pixels;

	A = pRect->extent.width >> 1;
	B = pRect->extent.height >> 1;

	x = 0;
	y = B;

	Asquared = (DWORD)A * A;
	TwoAsquared = Asquared << 1;
	Bsquared = (DWORD)B * B;
	TwoBsquared = Bsquared << 1;

	dx = 0;
	dy = TwoAsquared * B;
	d = Bsquared - (dy >> 1) + (Asquared >> 2);

	A += pRect->corner.x;
	B += pRect->corner.y;
	TopIndex = (B - y) * MAP_WIDTH;
	BotIndex = (B + y) * MAP_WIDTH;
	rim_pixels = 1;
	while (dx < dy)
	{
		if (d > 0)
		{
			lf_x = A - x;
			rt_x = A + x;
			if (SetDepth)
			{
				memset (&DepthArray[TopIndex + lf_x], 0, rt_x - lf_x + 1);
				memset (&DepthArray[BotIndex + lf_x], 0, rt_x - lf_x + 1);
			}
			if (lf_x == rt_x)
			{
				DepthArray[TopIndex + lf_x] += rim_delta;
				DepthArray[BotIndex + lf_x] += rim_delta;
				rim_pixels = 0;
			}
			else
			{
				do
				{
					DepthArray[TopIndex + lf_x] += rim_delta;
					DepthArray[BotIndex + lf_x] += rim_delta;
					if (lf_x != rt_x)
					{
						DepthArray[TopIndex + rt_x] += rim_delta;
						DepthArray[BotIndex + rt_x] += rim_delta;
					}
					++lf_x;
					--rt_x;
				} while (--rim_pixels);

				while (lf_x < rt_x)
				{
					DepthArray[TopIndex + lf_x] += crater_delta;
					DepthArray[BotIndex + lf_x] += crater_delta;
					DepthArray[TopIndex + rt_x] += crater_delta;
					DepthArray[BotIndex + rt_x] += crater_delta;
					++lf_x;
					--rt_x;
				}

				if (lf_x == rt_x)
				{
					DepthArray[TopIndex + lf_x] += crater_delta;
					DepthArray[BotIndex + lf_x] += crater_delta;
				}
			}
		
			--y;
			TopIndex += MAP_WIDTH;
			BotIndex -= MAP_WIDTH;
			dy -= TwoAsquared;
			d -= dy;
		}

		++rim_pixels;
		++x;
		dx += TwoBsquared;
		d += Bsquared + dx;
	}

	d += ((((Asquared - Bsquared) * 3) >> 1) - (dx + dy)) >> 1;

	while (y > 0)
	{
		lf_x = A - x;
		rt_x = A + x;
		if (SetDepth)
		{
			memset (&DepthArray[TopIndex + lf_x], 0, rt_x - lf_x + 1);
			memset (&DepthArray[BotIndex + lf_x], 0, rt_x - lf_x + 1);
		}
		if (lf_x == rt_x)
		{
			DepthArray[TopIndex + lf_x] += rim_delta;
			DepthArray[BotIndex + lf_x] += rim_delta;
		}
		else
		{
			do
			{
				DepthArray[TopIndex + lf_x] += rim_delta;
				DepthArray[BotIndex + lf_x] += rim_delta;
				if (lf_x != rt_x)
				{
					DepthArray[TopIndex + rt_x] += rim_delta;
					DepthArray[BotIndex + rt_x] += rim_delta;
				}
				++lf_x;
				--rt_x;
			} while (--rim_pixels);

			while (lf_x < rt_x)
			{
				DepthArray[TopIndex + lf_x] += crater_delta;
				DepthArray[BotIndex + lf_x] += crater_delta;
				DepthArray[TopIndex + rt_x] += crater_delta;
				DepthArray[BotIndex + rt_x] += crater_delta;
				++lf_x;
				--rt_x;
			}

			if (lf_x == rt_x)
			{
				DepthArray[TopIndex + lf_x] += crater_delta;
				DepthArray[BotIndex + lf_x] += crater_delta;
			}
		}
		
		if (d < 0)
		{
			++x;
			dx += TwoBsquared;
			d += dx;
		}

		rim_pixels = 1;
		--y;
		TopIndex += MAP_WIDTH;
		BotIndex -= MAP_WIDTH;
		dy -= TwoAsquared;
		d += Asquared - dy;
	}

	lf_x = A - x;
	rt_x = A + x;
	if (SetDepth)
		memset (&DepthArray[TopIndex + lf_x], 0, rt_x - lf_x + 1);
	if (lf_x == rt_x)
	{
		DepthArray[TopIndex + lf_x] += rim_delta;
	}
	else
	{
		do
		{
			DepthArray[TopIndex + lf_x] += rim_delta;
			if (lf_x != rt_x)
				DepthArray[TopIndex + rt_x] += rim_delta;
			++lf_x;
			--rt_x;
		} while (--rim_pixels);

		while (lf_x < rt_x)
		{
			DepthArray[TopIndex + lf_x] += crater_delta;
			DepthArray[TopIndex + rt_x] += crater_delta;
			++lf_x;
			--rt_x;
		}

		if (lf_x == rt_x)
		{
			DepthArray[TopIndex + lf_x] += crater_delta;
		}
	}
}

#define NUM_BAND_COLORS 4

static void
MakeStorms (COUNT storm_count, SBYTE *DepthArray)
{
#define MAX_STORMS 8
	COUNT i;
	RECT storm_r[MAX_STORMS];
	RECT *pstorm_r;

	pstorm_r = &storm_r[i = storm_count];
	while (i--)
	{
		BOOLEAN intersect;
		DWORD rand_val;
		UWORD loword, hiword;
		SIZE band_delta;

		--pstorm_r;
		do
		{
			COUNT j;

			intersect = FALSE;

			rand_val = RandomContext_Random (SysGenRNG);
			loword = LOWORD (rand_val);
			hiword = HIWORD (rand_val);
			switch (HIBYTE (hiword) & 31)
			{
				case 0:
					pstorm_r->extent.height =
							(LOBYTE (hiword) % (MAP_HEIGHT >> 2))
							+ (MAP_HEIGHT >> 2);
					break;
				case 1:
				case 2:
				case 3:
				case 4:
					pstorm_r->extent.height =
							(LOBYTE (hiword) % (MAP_HEIGHT >> 3))
							+ (MAP_HEIGHT >> 3);
					break;
				default:
					pstorm_r->extent.height =
							(LOBYTE (hiword) % (MAP_HEIGHT >> 4))
							+ 4;
					break;
			}

			if (pstorm_r->extent.height <= 4)
				pstorm_r->extent.height += 4;

			rand_val = RandomContext_Random (SysGenRNG);
			loword = LOWORD (rand_val);
			hiword = HIWORD (rand_val);

			pstorm_r->extent.width = pstorm_r->extent.height
					+ (LOBYTE (loword) % pstorm_r->extent.height);

			pstorm_r->corner.x = HIBYTE (loword)
					% (MAP_WIDTH - pstorm_r->extent.width);
			pstorm_r->corner.y = LOBYTE (loword)
					% (MAP_HEIGHT - pstorm_r->extent.height);

			for (j = i + 1; j < storm_count; ++j)
			{
				COORD x, y;
				SIZE w, h;

				x = storm_r[j].corner.x - pstorm_r->corner.x;
				y = storm_r[j].corner.y - pstorm_r->corner.y;
				w = x + storm_r[j].extent.width + 4;
				h = y + storm_r[j].extent.height + 4;
				intersect = (BOOLEAN) (w > 0 && h > 0
						&& x < pstorm_r->extent.width + 4
						&& y < pstorm_r->extent.height + 4);
				if (intersect)
					break;
			}

		} while (intersect);

		MakeCrater (pstorm_r, DepthArray, 6, 6, FALSE);
		++pstorm_r->corner.x;
		++pstorm_r->corner.y;
		pstorm_r->extent.width -= 2;
		pstorm_r->extent.height -= 2;

		band_delta = HIBYTE (loword) & ((3 << RANGE_SHIFT) + 20);

		MakeCrater (pstorm_r, DepthArray,
				band_delta, band_delta, TRUE);
		++pstorm_r->corner.x;
		++pstorm_r->corner.y;
		pstorm_r->extent.width -= 2;
		pstorm_r->extent.height -= 2;

		band_delta += 2;
		if (pstorm_r->extent.width > 2 && pstorm_r->extent.height > 2)
		{
			MakeCrater (pstorm_r, DepthArray,
					band_delta, band_delta, TRUE);
			++pstorm_r->corner.x;
			++pstorm_r->corner.y;
			pstorm_r->extent.width -= 2;
			pstorm_r->extent.height -= 2;
		}

		band_delta += 2;
		if (pstorm_r->extent.width > 2 && pstorm_r->extent.height > 2)
		{
			MakeCrater (pstorm_r, DepthArray,
					band_delta, band_delta, TRUE);
			++pstorm_r->corner.x;
			++pstorm_r->corner.y;
			pstorm_r->extent.width -= 2;
			pstorm_r->extent.height -= 2;
		}

		band_delta += 4;
		MakeCrater (pstorm_r, DepthArray,
				band_delta, band_delta, TRUE);
	}
}

static void
MakeGasGiant (COUNT num_bands, SBYTE *DepthArray, RECT *pRect, SIZE
		depth_delta)
{
	COORD last_y, next_y;
	SIZE band_error, band_bump, band_delta;
	COUNT i, j, band_height;
	SBYTE *lpDst;
	UWORD loword, hiword;
	DWORD rand_val;

	band_height = pRect->extent.height / num_bands;
	band_bump = pRect->extent.height % num_bands;
	band_error = num_bands >> 1;
	lpDst = DepthArray;

	band_delta = ((LOWORD (RandomContext_Random (SysGenRNG))
			& (NUM_BAND_COLORS - 1)) << RANGE_SHIFT)
			+ (1 << (RANGE_SHIFT - 1));
	last_y = next_y = 0;
	for (i = num_bands; i > 0; --i)
	{
		COORD cur_y;

		rand_val = RandomContext_Random (SysGenRNG);
		loword = LOWORD (rand_val);
		hiword = HIWORD (rand_val);

		next_y += band_height;
		if ((band_error -= band_bump) < 0)
		{
			++next_y;
			band_error += num_bands;
		}
		if (i == 1)
			cur_y = pRect->extent.height;
		else
		{
			RECT r;

			cur_y = next_y
					+ ((band_height - 2) >> 1)
					- ((LOBYTE (hiword) % (band_height - 2)) + 1);
			r.corner.x = r.corner.y = 0;
			r.extent.width = pRect->extent.width;
			r.extent.height = 5;
			DeltaTopography (50,
					&DepthArray[(cur_y - 2) * r.extent.width],
					&r, depth_delta);
		}

		for (j = cur_y - last_y; j > 0; --j)
		{
			COUNT k;

			for (k = pRect->extent.width; k > 0; --k)
				*lpDst++ += band_delta;
		}

		last_y = cur_y;
		band_delta = (band_delta
				+ ((((LOBYTE (loword) & 1) << 1) - 1) << RANGE_SHIFT))
				& (((1 << RANGE_SHIFT) * NUM_BAND_COLORS) - 1);
	}

	MakeStorms (4 + (RandomContext_Random (SysGenRNG) & 3) + 1, DepthArray);

	DitherMap (DepthArray);
}

static void
ValidateMap (SBYTE *DepthArray)
{
	BYTE state;
	BYTE pixel_count[2], lb[2];
	SBYTE last_byte;
	COUNT i;
	SBYTE *lpDst;

	i = MAP_WIDTH - 1;
	lpDst = DepthArray;
	last_byte = *lpDst++;
	state = pixel_count[0] = pixel_count[1] = 0;
	do
	{
		if (pixel_count[state]++ == 0)
			lb[state] = last_byte;

		if (last_byte > *lpDst)
		{
			if (last_byte - *lpDst > 128)
				state ^= 1;
		}
		else
		{
			if (*lpDst - last_byte > 128)
				state ^= 1;
		}
		last_byte = *lpDst++;
	} while (--i);

	i = MAP_WIDTH * MAP_HEIGHT;
	lpDst = DepthArray;
	if (pixel_count[0] > pixel_count[1])
		last_byte = lb[0];
	else
		last_byte = lb[1];
#ifdef __ATARI__
	{	/* (stage 28) the same loop in assembler */
		extern void avalid (SBYTE *p, long n, int last);
		avalid (lpDst, (long) i, last_byte);
		return;
	}
#endif
	do
	{
		if (last_byte > *lpDst)
		{
			if (last_byte - *lpDst > 128)
				*lpDst = last_byte;
		}
		else
		{
			if (*lpDst - last_byte > 128)
				*lpDst = last_byte;
		}
		last_byte = *lpDst++;
	} while (--i);
}

#ifdef __ATARI__
static void
planet_orbit_init (void)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	FRAME f;
	int i;

	/* sphere: two pen images, transparent = 16 outside the planet */
	Orbit->SphereFrame = CaptureDrawable (CreateDrawable (
			WANT_PIXMAP | WANT_ALPHA, DIAMETER, DIAMETER, 2));
	for (i = 0; i < 2; i++)
	{
		f = SetAbsFrameIndex (Orbit->SphereFrame, i);
		atari_frame_make_planar (f, NULL);
	}
	Orbit->TintFrame = CaptureDrawable (CreateDrawable (
			WANT_PIXMAP, MAP_WIDTH, MAP_HEIGHT, 1));
	atari_frame_make_idx (Orbit->TintFrame, NULL, 0, -1, 0);
	Orbit->ObjectFrame = 0;
	Orbit->WorkFrame = 0;
	Orbit->lpTopoData = HCalloc (MAP_WIDTH * MAP_HEIGHT);
	Orbit->TopoZoomFrame = 0;	/* (made when the lander goes down) */
	Orbit->TopoColors = NULL;	/* texture, see above */
	Orbit->ScratchArray = NULL;	/* shade table */
	pool_used = 0;
}

/* (stage 49) UQM.PAK's _orbt/all (tools/mkorbit.py: aplanet.c's own
 * ap_orbit_palette and ap_shade run on the host for every world the
 * oracle's orbdump saw): this world's record - taken only where its inputs
 * are this map's (the colours, how much of the map each covers, shielded,
 * the default palette). On a hit: *op the orbit palette (returns 2 if it
 * moved, 1 if not) and ap_shade_memo every search ap_shade will make.
 * NOORBT.TST: never; ORBCHK.TST: both, compared. */
static unsigned long ste_orb_seed;
static int ste_orb_type = -1;
/* (stage 52) a defined world (Earth: its map and elevations are a picture
 * in the content): type 254 in _orbt/all - mkorbit.py takes its inputs
 * from tools/deforb.gz (DEFDUMP.TST's DEFORB.RAW: the oracle's orbdump
 * never orbits Earth) - and its light map in _orbt/defd (DEFLMAP.RAW),
 * each taken only where its inputs are this map's */
#define STE_ORB_DEFINED 254
static int ste_defdump = -1;	/* DEFDUMP.TST */

static void
ste_def_append (const char *fn, const void *a, long na, const void *b,
		long nb)
{
	FILE *f = fopen (fn, "ab");
	if (!f)
		return;
	fwrite (a, 1, na, f);
	if (nb)
		fwrite (b, 1, nb, f);
	fclose (f);
}

/* the defined world's light map from _orbt/defd: "ODEF", u16 version 1,
 * u16 count, then per record u32 seed, u16 w, u16 h, the elevations it
 * was made from (w * h), the light map (w * h). 1: *topo is the light map
 * now. NODEFLM.TST: never; DEFLMCHK.TST: compared with ap_light_map. */
long atari_defd_hits;
static int __attribute__ ((optimize ("Os")))	/* (once an orbit) */
ste_defd_light (SBYTE *topo, int w, int h)
{
	extern long auio_pack_locate (void *, const char *, unsigned long *);
	extern long auio_pack_read (unsigned long, void *, long);
	extern int atari_flag_present (const char *);
	static signed char off = -1;
	unsigned long base, at;
	unsigned char hd[8], buf[1024];
	long size, n, i, k, len = (long) w * h;
	if (off < 0)
		off = atari_flag_present ("NODEFLM.TST");
	if (off || ste_orb_type != STE_ORB_DEFINED)
		return 0;
	size = auio_pack_locate (contentDir, "_orbt/defd", &base);
	if (size < 8 || auio_pack_read (base, hd, 8) != 8
			|| memcmp (hd, "ODEF", 4) || hd[4] || hd[5] != 1)
		return 0;
	n = (hd[6] << 8) | hd[7];
	for (at = base + 8, i = 0; i < n; i++, at += 8 + 2 * len)
	{
		unsigned long sd;
		if (auio_pack_read (at, hd, 8) != 8)
			return 0;
		sd = ((unsigned long) hd[0] << 24) | ((unsigned long) hd[1] << 16)
				| ((unsigned) hd[2] << 8) | hd[3];
		if (((hd[4] << 8) | hd[5]) != w || ((hd[6] << 8) | hd[7]) != h)
			return 0;	/* (records of one size: no walking past) */
		if (sd != ste_orb_seed)
			continue;
		for (k = 0; k < len; k += sizeof buf)
		{	/* the elevations, a KB at a time */
			long m = len - k < (long) sizeof buf ? len - k : (long) sizeof buf;
			if (auio_pack_read (at + 8 + k, buf, m) != m
					|| memcmp (buf, topo + k, m))
				break;
		}
		if (k < len)
			continue;
		if (atari_flag_present ("DEFLMCHK.TST"))
		{
			SBYTE *ref = HMalloc (len);
			if (ref)
			{
				memcpy (ref, topo, len);
				ap_light_map (ref, w, h);
			}
			if (auio_pack_read (at + 8 + len, topo, len) != len)
				memcpy (topo, ref, len);
			log_add (log_Info, "defined world's light map check: %s",
					!ref ? "not checked (memory)" : memcmp (ref, topo, len)
					? "DIFFER" : "same");
			HFree (ref);
			atari_defd_hits++;
			return 1;
		}
		if (auio_pack_read (at + 8 + len, topo, len) != len)
			return 0;	/* (cannot happen: topo half read - give up) */
		atari_defd_hits++;
		return 1;
	}
	return 0;
}
long atari_orbt_hits, atari_orbt_miss;	/* (UQM.LOG at exit) */

static int
ste_orbt_find (const Color *cpal, const long *cnt, int nc,
		BOOLEAN shielded, Color *op, unsigned char *pr)
{
	extern long auio_pack_locate (void *, const char *, unsigned long *);
	extern long auio_pack_read (unsigned long, void *, long);
	extern const Color *atari_def_pal (void);
	extern unsigned short ap_shade_memo[4096];
	static signed char state = -1;	/* -1 not looked, 0 none, 1 there */
	static unsigned long base;
	static long size;
	unsigned char e[4], *dir = NULL, *rec = NULL;
	long first, count, i, k;
	int res = 0;
	if (ste_orb_type < 0)
		return 0;
	if (state < 0)
	{
		unsigned char h[56];
		const Color *d = atari_def_pal ();
		extern int atari_flag_present (const char *);
		state = 0;
		if (atari_flag_present ("NOORBT.TST"))
			return 0;
		size = auio_pack_locate (contentDir, "_orbt/all", &base);
		if (size < 1080 || auio_pack_read (base, h, 56) != 56
				|| memcmp (h, "ORBT", 4) || h[4] || h[5] != 3)
			return 0;
		for (i = 0; i < 16; i++)
			if (h[8 + i * 3] != d[i].r || h[9 + i * 3] != d[i].g
					|| h[10 + i * 3] != d[i].b)
				return 0;
		state = 1;
	}
	if (!state)
		return 0;
	/* the bucket: the top byte of seed * 2654435761 (mkorbit.py) */
	if (auio_pack_read (base + 56 + ((ste_orb_seed * 2654435761UL) >> 24) * 4,
			e, 4) != 4)
		return 0;
	first = (e[0] << 8) | e[1];
	count = (e[2] << 8) | e[3];
	/* (the buffers are freed before anything else is allocated: the
	 * heap's layout stays as without them) */
	if (!count || !(dir = HMalloc (count * 10)))
		goto miss;
	if (auio_pack_read (base + 1080 + first * 10, dir, count * 10)
			!= count * 10)
		goto miss;
	for (i = 0; i < count && !res; i++)
	{
		const unsigned char *d = dir + i * 10;
		unsigned long off, s4 = ((unsigned long) d[0] << 24)
				| ((unsigned long) d[1] << 16) | ((unsigned) d[2] << 8) | d[3];
		long need = 4 + 5L * nc, nm;
		const unsigned char *q;
		if (s4 != ste_orb_seed || d[4] != ste_orb_type)
			continue;
		off = ((unsigned long) d[6] << 24) | ((unsigned long) d[7] << 16)
				| ((unsigned) d[8] << 8) | d[9];
		if (!rec && !(rec = HMalloc (4 + 5 * 256 + 20)))
			break;
		if (auio_pack_read (base + off, rec, need + 20) != need + 20
				|| ((rec[0] << 8) | rec[1]) != nc
				|| (rec[2] & 1) != (shielded ? 1 : 0))
			continue;
		for (k = 0, q = rec + 4; k < nc; k++, q += 3)
			if (q[0] != cpal[k].r || q[1] != cpal[k].g || q[2] != cpal[k].b)
				break;
		if (k < nc)
			continue;
		for (k = 0, q = rec + 4 + 3 * nc; k < nc; k++, q += 2)
			if ((long) ((q[0] << 8) | q[1]) != cnt[k])
				break;
		if (k < nc)
			continue;
		q = rec + need;
		memcpy (op, atari_def_pal (), 16 * sizeof (Color));
		if (rec[2] & 2)
		{
			static const unsigned char fp[6] = { 7, 8, 10, 11, 13, 15 };
			for (k = 0; k < 6; k++, q += 3)
			{
				op[fp[k]].r = q[0];
				op[fp[k]].g = q[1];
				op[fp[k]].b = q[2];
			}
		}
		nm = (q[0] << 8) | q[1];
		q += 2;
		{	/* the searches: straight into the memo */
			unsigned long mo = base + off + (q - rec);
			long ml = nm * 4 + 3L * nc;	/* + the map's dither pairs */
			unsigned char *m = HMalloc (ml);
			if (!m || auio_pack_read (mo, m, ml) != ml)
			{
				HFree (m);
				continue;
			}
			memcpy (pr, m + nm * 4, 3 * nc);
			memset (ap_shade_memo, 0, 4096 * 2);
			for (k = 0; k < nm; k++)
				ap_shade_memo[((m[k * 4] << 8) | m[k * 4 + 1]) & 4095] =
						(unsigned short) ((m[k * 4 + 2] << 8) | m[k * 4 + 3]);
			HFree (m);
		}
		res = (rec[2] & 2) ? 2 : 1;
	}
miss:
	HFree (rec);
	HFree (dir);
	if (res)
		atari_orbt_hits++;
	else
		atari_orbt_miss++;
	return res;
}

/* the sphere's texture and shade table from the (palette) map and the
 * light map; n = the map palette's size */
static void
ste_sphere_texture (BOOLEAN shielded)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	const Color *pal;
	int n, x, y, nc;
	BYTE *idx = atari_frame_idx (pSolarSysState->TopoFrame, &pal, &n);
	unsigned short *tex, *shade;
	BYTE *shade4, cmap[256];
	Color cpal[256];
	unsigned short rawcnt[256];
	int orbt = 0;	/* (stage 49) the world's _orbt record: 1, 2 (moved) */
	unsigned char orbt_pr[3 * 256];	/* its dither pairs (k, p1, p2) */
	static int orbt_chk = -1;
	extern void acount (const BYTE *s, long n, unsigned short *cnt);
	extern void atexrow (const BYTE *s, const SBYTE *lv, unsigned short *t,
			int n, const unsigned short *base, const unsigned short *lvt);

	if (!idx)
	{
		log_add (log_Warning, "planet map is not a palette image");
		return;
	}
	atari_frame_dither (pSolarSysState->TopoFrame, 1);
	if (n > 256)
		n = 256;
	/* the colours the map uses, numbered densely (Earth's map has a
	 * 255-colour palette) */
	/* (stage 28) one counting pass in assembler (acount: the map has
	 * 14070 pixels, a count fits a word): the used colours and how much
	 * of the map each has (for the orbit palette below) */
	memset (rawcnt, 0, sizeof rawcnt);
	acount (idx, MAP_WIDTH * MAP_HEIGHT, rawcnt);
	{	/* (stage 44) for the map's dither (agfx.c): its colours */
		extern const unsigned char *atari_dith_hint_idx;
		extern unsigned char atari_dith_hint_used[256];
		extern int atari_dith_hint_haspr;
		for (x = 0; x < 256; x++)
			atari_dith_hint_used[x] = rawcnt[x] != 0;
		atari_dith_hint_idx = idx;
		atari_dith_hint_haspr = 0;
	}
	for (x = 0, nc = 0; x < 256; x++)
		if (rawcnt[x] && x < n)
		{
			cpal[nc] = pal[x];
			cmap[x] = (BYTE) nc++;
		}
		else
			cmap[x] = 0;
	if (nc == 0)
	{
		cpal[0] = pal[0];
		nc = 1;
	}
	tex = ste_pool_alloc (sizeof (unsigned short) * TEX_W * MAP_HEIGHT);
	shade4 = ste_pool_alloc (4 * AP_Q * nc);
	shade = HMalloc (sizeof (unsigned short) * AP_Q * nc);
	if (!tex || !shade || !shade4)
	{
		ste_free (tex);
		HFree (shade);
		ste_free (shade4);
		return;
	}
	{	/* tex = ap_texel4 (i, lvf): a base per colour + (lvf >> 3) * 4 */
		unsigned short basev[256], lvt[256];
		for (x = 0; x < 256; x++)
		{
			basev[x] = ap_texel4 (cmap[x], 0);
			lvt[x] = (unsigned short) ((((SBYTE) x) >> 3) << 2);
		}
		for (y = 0; y < MAP_HEIGHT; y++)
		{
			const BYTE *s = idx + y * MAP_WIDTH;
			const SBYTE *lv = Orbit->lpTopoData + y * MAP_WIDTH;
			unsigned short *t = tex + y * TEX_W;
			atexrow (s, lv, t, MAP_WIDTH, basev, lvt);
			memcpy (t + MAP_WIDTH, t, AP_SPAN * sizeof *t);
		}
	}
	{	/* (stage 27) the orbit view's own pens (NOORBPAL.TST: none) */
		extern int atari_flag_present (const char *);
		extern const Color *atari_def_pal (void);
		static int off = -1;
		if (off < 0)
		{
			extern int ap_nolift;
			off = atari_flag_present ("NOORBPAL.TST");
			ap_nolift = atari_flag_present ("NODARKLIFT.TST");
			{
				extern int ap_shade_c, ap_shade_chk;
				ap_shade_c = atari_flag_present ("SHADEC.TST");
				ap_shade_chk = atari_flag_present ("SHADECHK.TST");
				{
					extern int ap_light_c, ap_light_row1, ap_tex_c;
					ap_light_c = atari_flag_present ("LIGHTC.TST");
					ap_light_row1 = atari_flag_present ("LIGHTROW1.TST");
					ap_tex_c = atari_flag_present ("APTEXC.TST");
				}
			}
		}
		TLOG ("texture array");
		if (orbt_chk < 0)
		{
			extern int atari_orbt_chk;
			atari_orbt_chk = orbt_chk = atari_flag_present ("ORBCHK.TST");
		}
		if (!off)
		{
			long cnt[256];
			Color op[16];
			memset (cnt, 0, sizeof cnt);
			for (x = 0; x < 256; x++)
				cnt[cmap[x]] += rawcnt[x];
			if (ste_orb_type == STE_ORB_DEFINED && ste_defdump > 0)
			{	/* DEFDUMP.TST: orbdump's record (tools/deforb.gz) */
				unsigned char r[10 + 5 * 256], *q = r + 10;
				r[0] = ste_orb_seed >> 24; r[1] = ste_orb_seed >> 16;
				r[2] = ste_orb_seed >> 8; r[3] = ste_orb_seed;
				r[4] = STE_ORB_DEFINED; r[5] = shielded ? 1 : 0;
				r[6] = r[7] = 0;
				r[8] = nc >> 8; r[9] = nc;
				for (x = 0; x < nc; x++, q += 3)
					q[0] = cpal[x].r, q[1] = cpal[x].g, q[2] = cpal[x].b;
				for (x = 0; x < nc; x++, q += 2)
					q[0] = cnt[x] >> 8, q[1] = cnt[x];
				ste_def_append ("DEFORB.RAW", r, q - r, NULL, 0);
			}
			orbt = ste_orbt_find (cpal, cnt, nc, shielded, op, orbt_pr);
			if (orbt && orbt_chk)
			{	/* ORBCHK.TST: the palette as before too */
				Color o2[16];
				int mv = ap_orbit_palette (cpal, cnt, nc, shielded,
						atari_def_pal (), o2);
				log_add (log_Info, "orbit table check: palette %s",
						(mv ? 2 : 1) == orbt && !memcmp (o2, op, sizeof o2)
						? "same" : "DIFFER");
			}
			if (tlog_on > 0)
				log_add (log_Info, "planet: orbit table %s", orbt ? "hit"
						: "miss");
			if (orbt ? orbt == 2 : ap_orbit_palette (cpal, cnt, nc, shielded,
					atari_def_pal (), op))
			{
				TLOG ("orbit palette fit");
				{	/* (stage 32) through planets.c: the status panel */
					extern void ste_orbit_palette_on (const Color *);
					ste_orbit_palette_on (op);
				}
				if (tlog_on > 0)
				{
					int k;
					char b[16 * 4 + 1];
					for (k = 0; k < 16; k++)
						sprintf (b + k * 4, "%x%x%x ", op[k].r >> 4,
								op[k].g >> 4, op[k].b >> 4);
					log_add (log_Info, "planet: orbit palette %s", b);
				}
			}
			TLOG ("orbit palette");
		}
	}
	{
		extern int ap_shade_prefilled;
		ap_shade_prefilled = orbt != 0;
		ap_shade (shade, cpal, nc, NULL, shielded, atari_pen_of, atari_pal);
		ap_shade_prefilled = 0;
		if (orbt)
		{	/* the map's dither pairs, by its palette index (agfx.c) */
			extern unsigned char atari_dith_hint_pr[3][256];
			extern int atari_dith_hint_haspr;
			extern Color atari_dith_hint_hw[16];
			for (x = 0; x < 256; x++)
				if (rawcnt[x] && x < n)
				{
					atari_dith_hint_pr[0][x] = orbt_pr[cmap[x] * 3];
					atari_dith_hint_pr[1][x] = orbt_pr[cmap[x] * 3 + 1];
					atari_dith_hint_pr[2][x] = orbt_pr[cmap[x] * 3 + 2];
				}
			memcpy (atari_dith_hint_hw, atari_pal, sizeof atari_dith_hint_hw);
			{	/* (and the map's colours they are for: a shielded world's
				 * map is tinted afterwards - then they are not used) */
				extern unsigned long atari_dith_hint_sum;
				extern unsigned long atari_dith_col_sum (const Color *,
						const unsigned char *, int);
				extern unsigned char atari_dith_hint_used[256];
				atari_dith_hint_sum = atari_dith_col_sum (pal,
						atari_dith_hint_used, n < 256 ? n : 256);
			}
			atari_dith_hint_haspr = 1;
		}
		if (orbt && orbt_chk)
		{	/* ORBCHK.TST: the searches as before too */
			unsigned short *s2 = HMalloc ((long) nc * AP_Q * 2);
			if (s2)
			{
				long k, bad = 0;
				ap_shade (s2, cpal, nc, NULL, shielded, atari_pen_of,
						atari_pal);
				for (k = 0; k < (long) nc * AP_Q; k++)
					bad += s2[k] != shade[k];
				log_add (log_Info, "orbit table check: shade %ld of %ld "
						"differ", bad, (long) nc * AP_Q);
				HFree (s2);
			}
		}
	}
	{	/* (stage 29) SHADECHK.TST: the C loop too, compared */
		extern int ap_shade_c, ap_shade_chk;
		if (ap_shade_chk && !ap_shade_c)
		{
			unsigned short *s2 = HMalloc ((long) nc * AP_Q * 2);
			if (s2)
			{
				long k, bad = 0;
				ap_shade_c = 1;
				ap_shade (s2, cpal, nc, NULL, shielded, atari_pen_of, atari_pal);
				ap_shade_c = 0;
				for (k = 0; k < (long) nc * AP_Q; k++)
					bad += s2[k] != shade[k];
				log_add (log_Info, "shade table check: %ld of %ld differ", bad,
						(long) nc * AP_Q);
				HFree (s2);
			}
			{	/* (stage 44) ap_pair_n's assembler v C: 4096 colours
				 * (each 12-bit colour, the low nibbles varied) */
				extern int ap_pair_c;
				extern void ap_pair_n (const Color *, int,
						int (*) (int, int, int), const Color *,
						unsigned char *, unsigned char *, unsigned char *);
				Color *cc = HMalloc (256 * sizeof (Color));
				unsigned char *o = HMalloc (6 * 256);
				long k, bad = 0, q;
				if (cc && o)
				{
					for (q = 0; q < 16; q++)
					{
						for (k = 0; k < 256; k++)
						{
							long key = q * 256 + k, j = (key * 7 + q) & 15;
							cc[k].r = (BYTE) (((key >> 8) << 4) | j);
							cc[k].g = (BYTE) ((key & 0xf0) | ((j * 3) & 15));
							cc[k].b = (BYTE) (((key & 15) << 4) | ((j * 5) & 15));
						}
						ap_pair_n (cc, 256, atari_pen_of, atari_pal, o, o + 256,
								o + 512);
						ap_pair_c = 1;
						ap_pair_n (cc, 256, atari_pen_of, atari_pal, o + 768,
								o + 1024, o + 1280);
						ap_pair_c = 0;
						for (k = 0; k < 768; k++)
							bad += o[k] != o[768 + k];
					}
					log_add (log_Info, "pair check: %ld of 4096 differ", bad);
				}
				HFree (cc);
				HFree (o);
			}
		}
	}
	TLOG ("shade table");
	if (tlog_on > 0)
		log_add (log_Info, "planet: %d colours, %d used", n, nc);
	ap_shade4 (shade4, shade, nc, NULL);
	HFree (shade);
	Orbit->TopoColors = (Color *) tex;
	Orbit->ScratchArray = (Color *) shade4;
}
#else
static void
planet_orbit_init (void)
{
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;

	Orbit->SphereFrame = CaptureDrawable (CreateDrawable (
			WANT_PIXMAP | WANT_ALPHA, DIAMETER, DIAMETER, 2));
	Orbit->TintFrame = CaptureDrawable (CreateDrawable (
			WANT_PIXMAP, MAP_WIDTH, MAP_HEIGHT, 1));
	Orbit->ObjectFrame = 0;
	Orbit->WorkFrame = 0;
	Orbit->lpTopoData = HCalloc (MAP_WIDTH * MAP_HEIGHT);
	Orbit->TopoZoomFrame = CaptureDrawable (CreateDrawable (
			WANT_PIXMAP, MAP_WIDTH << 2, MAP_HEIGHT << 2, 1));
	Orbit->TopoColors = HMalloc (sizeof (Orbit->TopoColors[0])
			* (MAP_HEIGHT * (MAP_WIDTH + SPHERE_SPAN_X)));
	// always allocate the scratch array to largest needed size
	Orbit->ScratchArray = HMalloc (sizeof (Orbit->ScratchArray[0])
			* (SHIELD_DIAM) * (SHIELD_DIAM));
}
#endif

#ifdef __ATARI__
/* (stage 28) the sphere's set-up: the geometry and the tilt's texels from
 * UQM.PAK (tools/mksphere.py: _sphere/geom, _sphere/tNNN), the light half
 * here (aplanet.c ap_setup_fast; ~1.2 s less than ap_setup on 8 MHz);
 * without the tables, or a tilt they lack, ap_setup. NOSPHTAB.TST: always
 * ap_setup; APSCHK.TST: both, compared ("sphere table check: same"), and
 * once every table's cos / sin against the STE's own. */
static void
ste_ap_setup (int lx, int ly, int tilt)
{
	extern int atari_flag_present (const char *);
	extern void *auio_load (uio_DirHandle *, const char *, long *);
	static int nofast = -1, chk, chk_all;
	enum { GN = 6 + 3 * (AP_R + 1) * (AP_R + 1) * 2 };
	int ok = 0;
	unsigned char *t = NULL;
	long tn = 0;
	if (nofast < 0)
	{
		nofast = atari_flag_present ("NOSPHTAB.TST");
		chk = atari_flag_present ("APSCHK.TST");
	}
	if (!nofast && tilt >= -180 && tilt < 820)
	{
		long gn = 0;
		unsigned char *g = auio_load (contentDir, "_sphere/geom", &gn);
		char name[24];
		sprintf (name, "_sphere/t%03d", tilt + 180);
		if (g && gn == GN && !memcmp (g, "APSG", 4) && g[5] == AP_R)
		{
			t = auio_load (contentDir, name, &tn);
			if (t)
				ok = ap_setup_fast (lx, ly, (const unsigned short *) (g + 6),
						TEX_W, t, tn);
		}
		HFree (g);
		if (!ok && tlog_on > 0)
			log_add (log_Info, "planet: no sphere table for tilt %d", tilt);
	}
	if (ok && chk)
	{
		unsigned short *o = HMalloc (AP_D * AP_D * 2);
		unsigned char *l = HMalloc (AP_D * AP_D * 2);
		extern unsigned short ap_off[];
		extern unsigned char ap_lq[], ap_th[], ap_x0[], ap_nx[];
		unsigned char x0[AP_D], nx[AP_D];
		int cnt = ap_count, same = 0;
		if (o && l)
		{
			memcpy (o, ap_off, cnt * 2);
			memcpy (l, ap_lq, cnt);
			memcpy (l + AP_D * AP_D, ap_th, cnt);
			memcpy (x0, ap_x0, AP_D);
			memcpy (nx, ap_nx, AP_D);
			ap_setup (lx, ly, tilt, TEX_W, MAP_HEIGHT);
			same = cnt == ap_count && !memcmp (o, ap_off, cnt * 2)
					&& !memcmp (l, ap_lq, cnt)
					&& !memcmp (l + AP_D * AP_D, ap_th, cnt)
					&& !memcmp (x0, ap_x0, AP_D) && !memcmp (nx, ap_nx, AP_D);
			{	/* the table's cos / sin as the STE makes them */
				double a = tilt * (3.14159265358979323846 * 2.0 / 360.0);
				long ct = (long) floor (cos (a) * 16384 + 0.5),
						st = (long) floor (sin (a) * 16384 + 0.5);
				if ((short) ((t[4] << 8) | t[5]) != ct
						|| (short) ((t[6] << 8) | t[7]) != st)
					same = 0;
			}
		}
		log_add (log_Info, "sphere table check: tilt %d %s", tilt,
				same ? "same" : "DIFFER");
		HFree (o);
		HFree (l);
		if (!chk_all)
		{	/* every table's cos / sin (a tilt's texels follow from them
			 * by integer arithmetic, the same on the host) */
			int k, bad = 0, seen = 0;
			chk_all = 1;
			for (k = -180; k < 820; k++)
			{
				char name[24];
				long n = 0;
				unsigned char *u;
				sprintf (name, "_sphere/t%03d", k + 180);
				u = auio_load (contentDir, name, &n);
				if (!u)
					continue;
				seen++;
				{
					double a = k * (3.14159265358979323846 * 2.0 / 360.0);
					long ct = (long) floor (cos (a) * 16384 + 0.5),
							st = (long) floor (sin (a) * 16384 + 0.5);
					if (n < 10 || (short) ((u[4] << 8) | u[5]) != ct
							|| (short) ((u[6] << 8) | u[7]) != st)
						bad++;
				}
				HFree (u);
			}
			log_add (log_Info, "sphere tables: %d tilts, %d with another "
					"cos / sin than the STE's", seen, bad);
		}
	}
	HFree (t);
	if (!ok)
		ap_setup (lx, ly, tilt, TEX_W, MAP_HEIGHT);
}

static unsigned frandom_seed = 0x12345678;
unsigned
ste_frandom_seed (int set, unsigned v)
{
	if (set)
		frandom_seed = v;
	return frandom_seed;
}
#endif
static unsigned
frandom (void)
{
#ifdef __ATARI__
#define seed frandom_seed
#else
	static unsigned seed = 0x12345678;
#endif
	
	if (seed == 0)
		seed = 15807;
	seed = (seed >> 4) * 227;

	return seed;
#undef seed
}

static inline int
TopoVarianceFactor (int step, int allowed, int min)
{
#define SCALE_SHIFT 8
	return ((abs(step) * allowed) >> SCALE_SHIFT) + min;
}

static inline int
TopoVarianceCalc (int factor)
{
	if (factor == 0)
		return 0;
	else
		return (frandom () % factor) - (factor >> 1);
}

static void
TopoScale4x (SBYTE *pDstTopo, SBYTE *pSrcTopo, int num_faults, int fault_var)
{
		// Interpolate the topographical data by connecting the elevations
		// to their nearest neighboors using straight lines (in random
		// direction) with random variance factors defined by
		// num_faults and fault_var args
#define AVG_VARIANCE 250
	int x, y;
	const int w = MAP_WIDTH, h = MAP_HEIGHT;
	const int spitch = MAP_WIDTH, dpitch = MAP_WIDTH * 4;
	SBYTE *pSrc;
	SBYTE *pDst;
	int* prevrow;
	int* prow;
	int elev[5][5];
	int var_allow, var_min;
	static const struct line_def_t
	{
		int x0, y0, x1, y1;
		int dx, dy;
	}
	fill_lines[4][6] = 
	{
		{	// diag set 0
			{ 0,  2,  2,  0,  1, -1},
			{ 0,  3,  3,  0,  1, -1},
			{ 0,  4,  4,  0,  1, -1},
			{ 1,  4,  4,  1,  1, -1},
			{ 2,  4,  4,  2,  1, -1},
			{-1, -1, -1, -1,  0,  0}, // term
		},
		{	// diag set 1
			{ 0,  2,  2,  4,  1,  1},
			{ 0,  1,  3,  4,  1,  1},
			{ 0,  0,  4,  4,  1,  1},
			{ 1,  0,  4,  3,  1,  1},
			{ 2,  0,  4,  2,  1,  1},
			{-1, -1, -1, -1,  0,  0}, // term
		},
		{	// horizontal
			{ 0,  1,  4,  1,  1,  0},
			{ 0,  2,  4,  2,  1,  0},
			{ 0,  3,  4,  3,  1,  0},
			{-1, -1, -1, -1,  0,  0}, // term
		},
		{	// vertical
			{ 1,  0,  1,  4,  0,  1},
			{ 2,  0,  2,  4,  0,  1},
			{ 3,  0,  3,  4,  0,  1},
			{-1, -1, -1, -1,  0,  0}, // term
		},
	};
	
	prevrow = (int *) HMalloc ((MAP_WIDTH * 4 + 1) * sizeof(prevrow[0]));

	var_allow = (num_faults << SCALE_SHIFT) / AVG_VARIANCE;
	var_min = fault_var << SCALE_SHIFT;

	//memset (pDstTopo, 0, MAP_WIDTH * MAP_HEIGHT * 16);

	// init the first row in advance
	pSrc = pSrcTopo;
	prow = prevrow;
#define STEP_RANGE (4 - 1)
	prow[0] = ((int)pSrc[0]) << SCALE_SHIFT;;
	for (x = 0; x < w; ++x, ++pSrc, prow += 4)
	{
		int x2;
		int val, step, rndfact;

		// next point in row
		if (x < w - 1)
			// one right
			prow[4] = ((int)pSrc[1]) << SCALE_SHIFT;
		else
			// wrap around
			prow[4] = ((int)pSrc[1 - spitch]) << SCALE_SHIFT;

		// compute elevations between 2 points
		val = prow[0];
		step = (prow[4] - val) / STEP_RANGE;
		rndfact = TopoVarianceFactor (step, var_allow, var_min);
		for (x2 = 1, val += step; x2 < 4; ++x2, val += step)
			prow[x2] = val + TopoVarianceCalc (rndfact);
	}

	pSrc = pSrcTopo;
	pDst = pDstTopo;
	for (y = 0; y < h; ++y, pDst += dpitch * 3)
	{
		int x2, y2;
		SBYTE *p;
		int val, step, rndfact;
		const struct line_def_t* pld;

		prow = prevrow;
		// prime the first interpolated column
		elev[4][0] = prow[0];
		if (y < h - 1)
			elev[4][4] = ((int)pSrc[spitch]) << SCALE_SHIFT;
		else
			elev[4][4] = elev[4][0];
		// compute elevations for interpolated column
		val = elev[4][0];
		step = (elev[4][4] - val) / STEP_RANGE;
		rndfact = TopoVarianceFactor (step, var_allow, var_min);
		for (y2 = 1, val += step; y2 < 4; ++y2, val += step)
			elev[4][y2] = val + TopoVarianceCalc (rndfact);

		for (x = 0; x < w; ++x, ++pSrc, pDst += 4, prow += 4)
		{
			// recall the first interpolated row from prevrow
			for (x2 = 0; x2 <= 4; ++x2)
				elev[x2][0] = prow[x2];
			// recall the first interpolated column
			for (y2 = 1; y2 <= 4; ++y2)
				elev[0][y2] = elev[4][y2];
			
			if (y < h - 1)
			{
				if (x < w - 1)
					// one right, one down
					elev[4][4] = ((int)pSrc[1 + spitch]) << SCALE_SHIFT;
				else
					// wrap around, one down
					elev[4][4] = ((int)pSrc[1]) << SCALE_SHIFT;
			}
			else
			{
				elev[4][4] = elev[4][0];
			}

			// compute elevations for the rest of square borders first
			val = elev[0][4];
			step = (elev[4][4] - val) / STEP_RANGE;
			rndfact = TopoVarianceFactor (step, var_allow, var_min);
			for (x2 = 1, val += step; x2 < 4; ++x2, val += step)
				elev[x2][4] = val + TopoVarianceCalc (rndfact);

			val = elev[4][0];
			step = (elev[4][4] - val) / STEP_RANGE;
			rndfact = TopoVarianceFactor (step, var_allow, var_min);
			for (y2 = 1, val += step; y2 < 4; ++y2, val += step)
				elev[4][y2] = val + TopoVarianceCalc (rndfact);

			// fill in the rest by connecting opposing elevations
			// some randomness to determine which elevations to connect
			for (pld = fill_lines[frandom () & 3]; pld->x0 >= 0; ++pld)
			{
				int num_steps;

				x2 = pld->x0;
				y2 = pld->y0;
				val = elev[x2][y2];
				num_steps = pld->x1 - pld->x0;
				if (num_steps == 0)
					num_steps = pld->y1 - pld->y0;
				step = (elev[pld->x1][pld->y1] - val) / num_steps;
				rndfact = TopoVarianceFactor (step, var_allow, var_min);
				
				for (x2 += pld->dx, y2 += pld->dy, val += step;
						x2 != pld->x1 || y2 != pld->y1;
						x2 += pld->dx, y2 += pld->dy, val += step)
				{
					elev[x2][y2] = val + TopoVarianceCalc (rndfact);
				}
			}

			// output the interpolated topography
			for (y2 = 0; y2 < 4; ++y2)
			{
				p = pDst + y2 * dpitch;
				for (x2 = 0; x2 < 4; ++x2, ++p)
				{
					int e = elev[x2][y2] >> SCALE_SHIFT;
					if (e > 127)
						e = 127;
					else if (e < -128)
						e = -128;
					*p = (SBYTE)e;
				}
			}

			// save last interpolated row to prevrow for later
			for (x2 = 0; x2 < 4; ++x2)
				prow[x2] = elev[x2][4];
		}
		// save last row point
		prow[0] = elev[4][4];
	}
	
	HFree (prevrow);
}


// GenerateLightMap produces a surface light variance map for the
//  rotating planet by, first, transforming absolute elevation data
//  into normalized relative and then applying a weighted
//  average-median of surrounding points
// Lots of pure Voodoo here ;)
//  the goal is a 3D illusion, not mathematically correct lighting

#define LMAP_AVG_BLOCK    ((MAP_HEIGHT + 4) / 5)
#define LMAP_MAX_DIST     ((LMAP_AVG_BLOCK + 1) >> 1)
#define LMAP_WEIGHT_THRES (LMAP_MAX_DIST * 2 / 3)

typedef struct
{
	int min;
	int max;
	int avg;

} elev_block_t;

static inline void
get_vblock_avg (elev_block_t *pblk, SBYTE *pTopo, int x, int y)
{
	SBYTE *elev = pTopo;
	int y0, y1, i;
	int min = 127, max = -127;
	int avg = 0, total_weight = 0;

	// surface wraps around along x
	x = (x + MAP_WIDTH) % MAP_WIDTH;
	
	y0 = y - LMAP_MAX_DIST;
	y1 = y + LMAP_MAX_DIST;
	if (y0 < 0)
		y0 = 0;
	if (y1 > MAP_HEIGHT)
		y1 = MAP_HEIGHT;

	elev = pTopo + y0 * MAP_WIDTH + x;
	for (i = y0; i < y1; ++i, elev += MAP_WIDTH)
	{
		int delta = abs (i - y);
		int weight = 255; // full weight
		int v = *elev;

		if (delta >= LMAP_WEIGHT_THRES)
		{	// too far -- progressively reduced weight
			weight = weight * (LMAP_MAX_DIST - delta + 1)
					/ (LMAP_MAX_DIST - LMAP_WEIGHT_THRES + 2);
		}

		if (v > max)
			max = v;
		if (v < min)
			min = v;
		avg += v * weight;
		total_weight += weight;
	}
	avg /= total_weight;

	pblk->min = min;
	pblk->max = max;
	pblk->avg = avg / (y1 - y0);
}

// See description above
static void
GenerateLightMap (SBYTE *pTopo, int w, int h)
{
#define LMAP_BLOCKS       (2 * LMAP_MAX_DIST + 1)
	int x, y;
	elev_block_t vblocks[LMAP_BLOCKS];
			// we use a running block average to reduce the amount of work
			// where a block is a vertical line of map points
	SBYTE *elev;
	int min, max, med;
	int sfact, spread;

	// normalize the topo data
	min = 127;
	max = -128;
	for (x = 0, elev = pTopo; x < w * h; ++x, ++elev)
	{
		int v = *elev;
		if (v > max)
			max = v;
		if (v < min)
			min = v;
	}
	med = (min + max) / 2;
	spread = max - med;

	if (spread == 0)
	{	// perfectly smooth surface -- nothing to do but
		// level it out completely
		if (max != 0)
			memset (pTopo, 0, w * h);
		return;
	}

	// these are whatever looks right
	if (spread < 10)
		sfact = 30; // minimal spread
	else if (spread < 30)
		sfact = 60;
	else
		sfact = 100; // full spread
	
	// apply spread
	for (x = 0, elev = pTopo; x < w * h; ++x, ++elev)
	{
		int v = *elev;
		v = (v - med) * sfact / spread;
		*elev = v;
	}

	// compute and apply weighted averages of surrounding points
	for (y = 0, elev = pTopo; y < h; ++y)
	{
		elev_block_t *pblk;
		int i;

		// prime the running block average
		// get the minimum, maximum and avg elevation for each block
		for (i = -LMAP_MAX_DIST; i < LMAP_MAX_DIST; ++i)
		{
			// blocks wrap around on both sides
			pblk = vblocks + ((i + LMAP_BLOCKS) % LMAP_BLOCKS);

			get_vblock_avg (pblk, pTopo, i, y);
		}

		for (x = 0; x < w; ++x, ++elev)
		{
			int avg = 0, total_weight = 0;

			min = 127;
			max = -127;

			// prepare next block as we move along x
			pblk = vblocks + ((x + LMAP_MAX_DIST) % LMAP_BLOCKS);
			get_vblock_avg (pblk, pTopo, x + LMAP_MAX_DIST, y);

			// compute the min, max and weighted avg of blocks
			for (i = x - LMAP_MAX_DIST; i <= x + LMAP_MAX_DIST; ++i)
			{
				int delta = abs (i - x);
				int weight = 255; // full weight

				pblk = vblocks + ((i + LMAP_BLOCKS) % LMAP_BLOCKS);

				if (delta >= LMAP_WEIGHT_THRES)
				{	// too far -- progressively reduced weight
					weight = weight * (LMAP_MAX_DIST - delta + 1)
							/ (LMAP_MAX_DIST - LMAP_WEIGHT_THRES + 2);
				}

				if (pblk->max > max)
					max = pblk->max;
				if (pblk->min < min)
					min = pblk->min;
				
				avg += pblk->avg * weight;
				total_weight += weight;
			}
			avg /= total_weight;

			// This is mostly Voodoo
			// figure out what kind of relative lighting factor
			// to assign to this point
#if 0
			// relative to median
			med = (min + max) / 2; // median
			*elev = (int)*elev - med;
#else
			// relative to median of (average, median)
			med = (min + max) / 2; // median
			med = (med + avg) / 2;
			*elev = (int)*elev - med;
#endif
		}
	}
}

#ifdef __ATARI__
static SBYTE *ste_elev;		/* elevations for the lander (or NULL) */
static int ste_faults, ste_fvar;

/* TopoScale4x's arithmetic in 16-bit operations: frandom's 32-bit
 * product from two mulu.w, the variance's modulo as a multiply of the
 * random's high word (the same range, uniform), the steps' / 3 by divs.w
 * (|quotient| < 32768), |step| * allowed by mulu.w */
#define MULU16(a, b) ({ unsigned long r_ = (unsigned short) (a); \
		__asm__ ("mulu.w %1,%0" : "+d" (r_) : "d" ((unsigned short) (b))); \
		r_; })
static inline unsigned
frandom16 (void)
{	/* frandom: seed = (seed >> 4) * 227 */
	unsigned seed = frandom_seed, s4;
	if (seed == 0)
		seed = 15807;
	s4 = seed >> 4;
	seed = (MULU16 (s4 >> 16, 227) << 16) + MULU16 (s4 & 0xffff, 227);
	frandom_seed = seed;
	return seed;
}
static inline unsigned
umod32_16 (unsigned x, unsigned f)
{	/* x % f, f <= 65535 */
	unsigned long r = x >> 16;
	__asm__ ("divu.w %1,%0" : "+d" (r) : "d" ((unsigned short) f));
	r = (r & 0xffff0000UL) | (x & 0xffff);
	__asm__ ("divu.w %1,%0" : "+d" (r) : "d" ((unsigned short) f));
	return r >> 16;
}
static inline int
divs_small (int v, int d)
{	/* v / d (d 2..4), divs.w when the quotient fits */
	long r = v;
	if (v <= -32767 * d || v >= 32767 * d)
		return v / d;
	__asm__ ("divs.w %1,%0" : "+d" (r) : "d" ((short) d));
	return (short) r;
}
#define div3(v) divs_small ((v), 3)
static inline int
var_factor (int step, int allowed, int min)
{
	unsigned a = step < 0 ? -step : step;
	if (a > 65535 || allowed > 65535)
		return ((abs (step) * allowed) >> SCALE_SHIFT) + min;
	return (int) (MULU16 (a, allowed) >> SCALE_SHIFT) + min;
}
static inline int
var_calc (int factor)
{
	if (factor == 0)
		return 0;
	if ((unsigned) factor <= 65535)
	{	/* uniform in 0..factor-1 as the PC's % factor, by a multiply
		 * (frandom's sequence depends on what was made before it on
		 * the PC too: the surfaces are never the same twice) */
		unsigned r = frandom16 () >> 16;
		return (int) (MULU16 (r, factor) >> 16) - (factor >> 1);
	}
	return (frandom16 () % factor) - (factor >> 1);
}

/* the lander's surface (stage 13): TopoScale4x's algorithm - each map cell
 * becomes 4x4 points, its edges interpolated with variance, the inside by
 * lines between opposite edge points in one of 4 random directions, with
 * variance - written straight into the planar bands of atari_surf.
 * - Elevations in 1/64 (the PC: 1/256): every point fits a word; the
 *   variance is scaled the same, so the same surface statistics.
 * - Points live in one strip of words: point (X, yy) of row y (X = 4 *
 *   cell + x, yy = 0..4) at strip[4 * y + 5 * X + yy]: a cell's left
 *   column is the previous cell's right column, a row's top edge the
 *   previous row's bottom edge - nothing is copied.
 * - Randoms: a 32-bit lagged Fibonacci generator (x[n] = x[n-55] +
 *   x[n-24]) filled a row at a time (ls_rand: long adds) and read as
 *   words: per row 3 for the left edge, then 16 a cell (bottom edge 3,
 *   right edge 3, the direction 1 - top 2 bits -, the inside 9). The PC's
 *   frandom state depends on everything generated before it, so its
 *   surfaces are never the same twice either.
 * - A point's dither phase (4x4 Bayer) is its place in its cell: pm[(e >>
 *   6) * 16 + phase] = its pen * 4 (the map's colours, the -128..127 clamp
 *   built in); pat[parity][x][pen] = its four plane bits at its place in
 *   the byte, or-ed per row and written by movep.l (ls_cells, alsurf.s).
 * Made a few cells at a time (ste_surf_idle: while the player picks the
 * landing site) and finished when the lander goes down
 * (ste_lander_surface). ls_row_c is the same in C (NOLSASM.TST; LSCHK.TST
 * compares every row of the assembler with it). */
#define LS_SHIFT 6
#define LS_LEVELS 1024		/* pm: (e >> LS_SHIFT) + 512, 16 phases each */
#define LS_W 242		/* MAP_WIDTH (checked in ls_begin), MAP_HEIGHT 75 */
#define LS_RLONGS ((3 + 16 * LS_W + 1) / 2)
#define LS_RLONGS2 ((1 + 8 * LS_W + 1) / 2)	/* (stage 36: ls_cells2) */
#define LS_STRIP (4 * 75 + 5 * (4 * LS_W + 1) + 8)
typedef struct
{	/* (alsurf.s reads this layout) */
	short *e;			/* 0: the cell's point (0, 0) in the strip */
	const short *nb;		/* 4: E(4, 4) of each cell of the row */
	const unsigned short *rnd;	/* 8 */
	unsigned char *dst;		/* 12: the band byte of the cell (row 0) */
	const unsigned char *pm;	/* 16: pm + 512 * 16 */
	const unsigned long *pat;	/* 20: pat + 32 (longs) */
	unsigned short allow;		/* 24 */
	unsigned short vmin;		/* 26 */
	short x;			/* 28: cell in the row */
	short n;			/* 30: cells to do */
	const unsigned short *ftab;	/* 32: f of |st| < LS_FTAB */
} LsState;
_Static_assert (sizeof (LsState) == 36, "LsState layout (alsurf.s)");
#define LS_FTAB 4096		/* (alsurf.s FTAB) */
extern void ls_cells (LsState *);
extern void ls_cells2 (LsState *);
extern void ls_rand (unsigned long *, int);
extern void ls_wrap (unsigned char *);
extern unsigned char *atari_surf_band (void *surf, int band, int *stride);
extern int atari_surf_cmp (void *surf, int y, const unsigned char *pens,
		int n);

static struct
{
	void *surf;
	short *strip;
	unsigned long *rb;	/* 55 + rlongs */
	unsigned long *T;	/* (v2) 512 levels x 16 phases: plane bits */
	unsigned short *nz;	/* (v2) ftab2 (4096 words) + the noise rows */
	int v2, rlongs;
	BYTE *pm;
	unsigned short *ftab;
	BYTE *pens;		/* C path / check: 4 rows of pens */
	short *cstrip;		/* check: the strip for the C version */
	short nb[LS_W];
	LsState st;
	int y, row_on, use_asm, chk, bad, rows_chk;
	long work, t_begin;
} lj;
static unsigned long ls_pat[128];
static void *ls_kept;	/* the last landing's surface (this orbit) */

/* a block of randoms after the 55 of history (rb + 55 ..); then
 * ls_block_done keeps its last 55 as the next history */
static void
ls_block (void)
{
	int i;
	if (lj.use_asm)
		ls_rand (lj.rb, lj.rlongs);
	else
		for (i = 0; i < lj.rlongs; i++)
			lj.rb[55 + i] = lj.rb[i] + lj.rb[i + 31];
}
static void
ls_block_done (void)
{
	memmove (lj.rb, lj.rb + lj.rlongs, 55 * sizeof lj.rb[0]);
}

static inline unsigned short
ls_f (short st, unsigned short allow, unsigned short vmin)
{
	unsigned short a = st < 0 ? -st : st;
	return (unsigned short) (MULU16 (a, allow) >> SCALE_SHIFT) + vmin;
}

/* np points from strip[a] towards strip[b] (step (b - a) / n) at pts:
 * np = n - 1 inside a cell; the edges take 3 at thirds (TopoScale4x: the
 * third lands on the end point, with variance) */
static inline const unsigned short *
ls_line (short *e, int a, int b, int n, const int *pts, int np,
		const unsigned short *r, unsigned short allow, unsigned short vmin)
{
	short v = e[a], st;
	unsigned short f, half;
	int k;
	st = (short) (((long) e[b] - v) / n);
	f = ls_f (st, allow, vmin);
	half = f >> 1;
	v -= half;
	for (k = 0; k < np; k++)
	{
		v += st;
		e[pts[k]] = (short) (v + (unsigned short) (MULU16 (*r++, f) >> 16));
	}
	return r;
}
#define EI(x, y) (5 * (x) + (y))

/* one row's cells in C: the same points and randoms as ls_cells; pens
 * into out (4 rows of MAP_WIDTH * 4) */
static void
ls_row_c (short *e, const short *nb, const unsigned short *r,
		const BYTE *pm, BYTE *out, unsigned short allow,
		unsigned short vmin)
{
	static const signed char cases[4][5][5] = {
		{ {0, 2, 2, 0, 2}, {0, 3, 3, 0, 3}, {0, 4, 4, 0, 4},
				{1, 4, 4, 1, 3}, {2, 4, 4, 2, 2} },
		{ {0, 2, 2, 4, 2}, {0, 1, 3, 4, 3}, {0, 0, 4, 4, 4},
				{1, 0, 4, 3, 3}, {2, 0, 4, 2, 2} },
		{ {0, 1, 4, 1, 4}, {0, 2, 4, 2, 4}, {0, 3, 4, 3, 4},
				{-1, 0, 0, 0, 0} },
		{ {1, 0, 1, 4, 4}, {2, 0, 2, 4, 4}, {3, 0, 3, 4, 4},
				{-1, 0, 0, 0, 0} } };
	static const int bot[3] = { EI (1, 4), EI (2, 4), EI (3, 4) };
	static const int rig[3] = { EI (4, 1), EI (4, 2), EI (4, 3) };
	const int dpitch = MAP_WIDTH * 4;
	int c, i;
	for (c = 0; c < MAP_WIDTH; c++, e += 20, out += 4)
	{
		int cs, y2, x2;
		e[EI (4, 4)] = *nb++;
		r = ls_line (e, EI (0, 4), EI (4, 4), 3, bot, 3, r, allow, vmin);
		r = ls_line (e, EI (4, 0), EI (4, 4), 3, rig, 3, r, allow, vmin);
		cs = *r++ >> 14;
		for (i = 0; i < 5 && cases[cs][i][0] >= 0; i++)
		{
			const signed char *l = cases[cs][i];
			int n = l[4], dx = (l[2] - l[0]) / n, dy = (l[3] - l[1]) / n;
			int pts[3], k;
			for (k = 1; k < n; k++)
				pts[k - 1] = EI (l[0] + dx * k, l[1] + dy * k);
			r = ls_line (e, EI (l[0], l[1]), EI (l[2], l[3]), n, pts, n - 1, r,
					allow, vmin);
		}
		for (y2 = 0; y2 < 4; y2++)
			for (x2 = 0; x2 < 4; x2++)
				out[y2 * dpitch + x2] = pm[((e[EI (x2, y2)] >> LS_SHIFT) + 512)
						* 16 + y2 * 4 + x2] >> 2;
	}
}

/* (stage 36) the cheaper version, ls_cells2's: a line's variance from a
 * noise row picked by |st| (lj.nz: ftab2, then rows of pre-scaled uniform
 * values a bucket each, 2^(1/8) apart) at a random even offset; points
 * v + *p++. Pens from T by (e & $7fc0): elevations past +-256 levels
 * wrap (they are clamped to +-128 anyway: the colours are the same up to
 * there). One random word a line. */
#define LS_TMASK 0x7fc0
#define LS_NZROW 130		/* words a noise row (128 + reads past the start) */
static inline const unsigned short *
ls_line2 (short *e, int a, int b, int n, const int *pts, int np,
		const unsigned short *r)
{
	short v = e[a], st;
	unsigned short as;
	const short *q;
	int k;
	st = (short) (((long) e[b] - v) / n);
	as = st < 0 ? -st : st;
	q = (const short *) ((const char *) lj.nz
			+ (unsigned short) (lj.nz[(as & 0x1ffe) >> 1] + (*r++ & 0xfe)));
	for (k = 0; k < np; k++)
	{
		v += st;
		e[pts[k]] = (short) (v + *q++);
	}
	return r;
}
static inline const unsigned short *
ls_lineX (short *e, int a, int b, int n, const int *pts, int np,
		const unsigned short *r)
{
	if (lj.v2)
		return ls_line2 (e, a, b, n, pts, np, r);
	return ls_line (e, a, b, n, pts, np, r, lj.st.allow, lj.st.vmin);
}
/* the pen of elevation e at phase ph (T's wrap) */
static inline int
ls_pen2 (const BYTE *pm, short e, int ph)
{
	int lv = (e & LS_TMASK) >> 6;
	if (lv >= 256)
		lv -= 512;
	return pm[(lv + 512) * 16 + ph] >> 2;
}
/* one row in C as ls_cells2 (the same points, randoms and pens); returns
 * the randoms' end */
static const unsigned short *
ls_row_c2 (short *e, const short *nb, const unsigned short *r,
		const BYTE *pm, BYTE *out)
{
	static const signed char cases[4][5][5] = {
		{ {0, 2, 2, 0, 2}, {0, 3, 3, 0, 3}, {0, 4, 4, 0, 4},
				{1, 4, 4, 1, 3}, {2, 4, 4, 2, 2} },
		{ {0, 2, 2, 4, 2}, {0, 1, 3, 4, 3}, {0, 0, 4, 4, 4},
				{1, 0, 4, 3, 3}, {2, 0, 4, 2, 2} },
		{ {0, 1, 4, 1, 4}, {0, 2, 4, 2, 4}, {0, 3, 4, 3, 4},
				{-1, 0, 0, 0, 0} },
		{ {1, 0, 1, 4, 4}, {2, 0, 2, 4, 4}, {3, 0, 3, 4, 4},
				{-1, 0, 0, 0, 0} } };
	static const int bot[3] = { EI (1, 4), EI (2, 4), EI (3, 4) };
	static const int rig[3] = { EI (4, 1), EI (4, 2), EI (4, 3) };
	const int dpitch = MAP_WIDTH * 4;
	int c, i;
	for (c = 0; c < MAP_WIDTH; c++, e += 20, out += 4)
	{
		int cs, y2, x2;
		e[EI (4, 4)] = *nb++;
		r = ls_line2 (e, EI (0, 4), EI (4, 4), 3, bot, 3, r);
		r = ls_line2 (e, EI (4, 0), EI (4, 4), 3, rig, 3, r);
		cs = *r++ >> 14;
		for (i = 0; i < 5 && cases[cs][i][0] >= 0; i++)
		{
			const signed char *l = cases[cs][i];
			int n = l[4], dx = (l[2] - l[0]) / n, dy = (l[3] - l[1]) / n;
			int pts[3], k;
			for (k = 1; k < n; k++)
				pts[k - 1] = EI (l[0] + dx * k, l[1] + dy * k);
			r = ls_line2 (e, EI (l[0], l[1]), EI (l[2], l[3]), n, pts, n - 1,
					r);
		}
		for (y2 = 0; y2 < 4; y2++)
			for (x2 = 0; x2 < 4; x2++)
				out[y2 * dpitch + x2] = ls_pen2 (pm, e[EI (x2, y2)],
						y2 * 4 + x2);
	}
	return r;
}

/* (stage 36) the noise block: 4096 words of ftab2 (|st| >> 1 -> the byte
 * offset of its row), then the rows from the bucket of vmin to that of
 * the largest |st|. Bucket b: f = 64 * 2^(b / 8); f goes to the bucket
 * nearest in ratio. Rows: one shuffle of 0..127, turned by 37 a row, as
 * (2u + 1) * f >> 8 - f / 2 (uniform in -f/2 .. f - f/2 - 1, the old
 * r * f >> 16 - f / 2) */
static unsigned
ls_f2 (int m)	/* 64 * 2^(m / 16) */
{
	static const unsigned short p16[16] = { 0, 2902, 5932, 9096, 12400,
			15850, 19454, 23216, 27146, 31249, 35534, 40009, 44682, 49562,
			54658, 59979 };	/* 65536 * (2^(k/16) - 1) */
	return ((65536UL + p16[m & 15]) << (m >> 4)) >> 10;
}
static unsigned short *
ls_noise_make (unsigned short allow, unsigned short vmin)
{
	unsigned short *nz;
	unsigned char perm[128];
	unsigned short xs = (unsigned short) (frandom16 () >> 16) | 1;
	int j, b, b0, b1, k;
	unsigned long fmax = vmin + ((8190UL * allow) >> 8);
	if (fmax > 65535)
		fmax = 65535;
	for (b0 = 0; b0 < 80 && vmin >= ls_f2 (2 * b0 + 1); b0++)
		;
	for (b1 = b0; b1 < 80 && fmax >= ls_f2 (2 * b1 + 1); b1++)
		;
	nz = HMalloc (8192 + (b1 - b0 + 1) * LS_NZROW * 2);
	if (!nz)
		return NULL;
	{	/* (f by adds; the buckets' bounds once) */
		unsigned long acc = 0, thr = ls_f2 (2 * b0 + 1);
		for (j = 0, b = b0; j < 4096; j++, acc += 2UL * allow)
		{
			unsigned long f = vmin + (acc >> 8);
			while (b < b1 && f >= thr)
				thr = ls_f2 (2 * ++b + 1);
			nz[j] = (unsigned short) (8192 + (b - b0) * LS_NZROW * 2);
		}
	}
	for (k = 0; k < 128; k++)
		perm[k] = (unsigned char) k;
	for (k = 127; k > 0; k--)
	{
		int i2;
		unsigned char t;
		xs ^= xs << 7;
		xs ^= xs >> 9;
		xs ^= xs << 8;
		i2 = (int) (MULU16 (xs, k + 1) >> 16);
		t = perm[k];
		perm[k] = perm[i2];
		perm[i2] = t;
	}
	for (b = b0; b <= b1; b++)
	{
		unsigned f = ls_f2 (2 * b);
		short *row = (short *) (nz + 4096 + (b - b0) * LS_NZROW);
		short val[128];
		unsigned long acc;
		int u;
		if (f > 65535)
			f = 65535;
		/* (2u + 1) f >> 8 - f / 2 for u = 0..127, by adds */
		for (u = 0, acc = f; u < 128; u++, acc += 2UL * f)
			val[u] = (short) ((long) (acc >> 8) - (long) (f >> 1));
		for (k = 0; k < LS_NZROW; k++)
			row[k] = val[perm[(k + 37 * b) & 127]];
	}
	return nz;
}

static void
ls_free (void)
{
	atari_surf_free (lj.surf);
	HFree (lj.strip);
	HFree (lj.rb);
	HFree (lj.pm);
	HFree (lj.ftab);
	HFree (lj.T);
	HFree (lj.nz);
	HFree (lj.pens);
	HFree (lj.cstrip);
	memset (&lj, 0, sizeof lj);
}

static void
ls_finish_log (const char *what)
{
	log_add (log_Info, "lander surface %s: work %ld ms, %ld ms since "
			"started%s%s", what, lj.work * 5,
			(*(volatile long *) 0x4baL - lj.t_begin) * 5,
			lj.use_asm ? "" : " (C)",
			lj.chk ? (lj.bad ? ", CHECK FAILED" : ", check: same") : "");
	if (lj.chk)
		log_add (log_Info, "lander surface check: %d rows, %d differ",
				lj.rows_chk, lj.bad);
}

/* set up the job (the surface, tables, the top edge); 0 when there is no
 * surface to make or no memory */
static int
ls_begin (void)
{
	const PlanetFrame *PlanDataPtr;
	const XLAT_DESC *xlat_tab_d;
	const BYTE *xlat_tab;
	BYTE *cbase;
	const Color *pal;
	int n, i, gas, base;
	unsigned short xs;
	extern int atari_flag_present (const char *);

	if (lj.surf)
		return 1;
	if (!ste_elev || !pSolarSysState->XlatRef || MAP_WIDTH != LS_W
			|| MAP_HEIGHT > 75
			|| !atari_frame_idx (pSolarSysState->TopoFrame, &pal, &n))
		return 0;
	memset (&lj, 0, sizeof lj);
	lj.t_begin = *(volatile long *) 0x4baL;
	if (n > 256)
		n = 256;
	PlanDataPtr = &PlanData[
			pSolarSysState->pOrbitalDesc->data_index & ~PLANET_SHIELDED];
	gas = PLANALGO (PlanDataPtr->Type) == GAS_GIANT_ALGO;
	base = PlanDataPtr->base_elevation;
	xlat_tab_d = (const XLAT_DESC *) pSolarSysState->XlatPtr;
	xlat_tab = (const BYTE *) xlat_tab_d->xlat_tab;
	cbase = GetColorMapAddress (pSolarSysState->OrbitalCMap);
	lj.use_asm = !atari_flag_present ("NOLSASM.TST");
	lj.v2 = !atari_flag_present ("LSOLD.TST");
	lj.rlongs = lj.v2 ? LS_RLONGS2 : LS_RLONGS;
	lj.chk = lj.use_asm && atari_flag_present ("LSCHK.TST");
	{
		int st;
		lj.surf = atari_surf_new (MAP_WIDTH * 4, MAP_HEIGHT * 4, pal, n);
		if (lj.surf && (!atari_surf_band (lj.surf, 0, &st) || st != 616))
			lj.use_asm = lj.chk = 0;	/* (alsurf.s's band layout) */
	}
	lj.strip = HMalloc (LS_STRIP * sizeof (short));
	lj.rb = HMalloc ((55 + lj.rlongs) * sizeof (unsigned long));
	lj.pm = HMalloc (LS_LEVELS * 16);
	if (!lj.v2)
		lj.ftab = HMalloc (LS_FTAB * sizeof (unsigned short));
	else
		lj.T = HMalloc (512 * 16 * sizeof (unsigned long));
	if (!lj.use_asm || lj.chk)
		lj.pens = HMalloc (MAP_WIDTH * 4 * 4);
	if (lj.chk)
		lj.cstrip = HMalloc (LS_STRIP * sizeof (short));
	if (!lj.surf || !lj.strip || !lj.rb || !lj.pm
			|| (lj.v2 ? !lj.T : !lj.ftab)
			|| ((!lj.use_asm || lj.chk) && !lj.pens)
			|| (lj.chk && !lj.cstrip))
	{
		log_add (log_Warning, "lander surface: out of memory");
		ls_free ();
		return 0;
	}
	{	/* pm: elevation e (clamped) -> map colour (RenderTopography) ->
		 * its dither pens at each phase, * 4 */
		static const unsigned char bay[16] = { 0, 8, 2, 10, 12, 4, 14, 6,
				3, 11, 1, 9, 15, 7, 13, 5 };
		static const unsigned long pen4[16] = {
			0, 0x01000000UL, 0x10000UL, 0x01010000UL,
			0x100UL, 0x01000100UL, 0x10100UL, 0x01010100UL,
			1UL, 0x01000001UL, 0x10001UL, 0x01010001UL,
			0x101UL, 0x01000101UL, 0x10101UL, 0x01010101UL };
		BYTE pens[16];
		int e, ph, lastc = -1;
		for (e = 0; e < LS_LEVELS; e++)
		{
			int d = e - 512, c;
			d = d < -128 ? -128 : d > 127 ? 127 : d;
			if (gas)
				d &= 255;
			else
			{
				d += base;
				d = d < 0 ? 0 : d > 255 ? 255 : d;
			}
			c = xlat_tab[d] - cbase[0];
			c = c < 0 ? 0 : c >= n ? n - 1 : c;
			if (c != lastc)
			{
				int p1, p2, k;
				atari_surf_pair (lj.surf, c, &p1, &p2, &k);
				for (ph = 0; ph < 16; ph++)
					pens[ph] = (BYTE) ((bay[ph] < k ? p2 : p1) << 2);
				lastc = c;
			}
			{	/* (stage 36: 4 longs, not memcpy's call) */
				unsigned long *d = (unsigned long *) (lj.pm + e * 16);
				const unsigned long *q = (const unsigned long *) pens;
				d[0] = q[0]; d[1] = q[1]; d[2] = q[2]; d[3] = q[3];
			}
		}
		for (i = 0; i < 128; i++)	/* [parity][x][pen] */
			ls_pat[i] = pen4[i & 15] << (7 - (i >> 4));
		if (lj.v2)
		{	/* T[level (wrapped)][phase]: the pen's plane bits at the
			 * pixel's place in the high nibble */
			int lv;
			const BYTE *last = NULL;
			for (lv = 0; lv < 512; lv++)
			{
				const BYTE *pp = lj.pm + ((lv < 256 ? lv : lv - 512) + 512)
						* 16;
				unsigned long *t = lj.T + lv * 16;
				if (last && !memcmp (pp, last, 16))
				{	/* the level before's pens (most levels) */
					const unsigned long *u = t - 16;
					int k;
					for (k = 0; k < 16; k++)
						t[k] = u[k];
				}
				else
					for (ph = 0; ph < 16; ph++)
						t[ph] = pen4[pp[ph] >> 2] << (7 - (ph & 3));
				last = pp;
			}
		}
	}
	/* the PC's (num_faults << 8) / 250 and fault_var << 8, in 1/64 */
	lj.st.allow = (unsigned short) ((ste_faults << SCALE_SHIFT)
			/ AVG_VARIANCE);
	lj.st.vmin = (unsigned short) (ste_fvar << LS_SHIFT);
	if (lj.v2)
	{
		lj.nz = ls_noise_make (lj.st.allow, lj.st.vmin);
		if (!lj.nz)
		{
			log_add (log_Warning, "lander surface: out of memory");
			ls_free ();
			return 0;
		}
		lj.st.ftab = lj.nz;
		lj.st.pm = (const unsigned char *) lj.T;
		if (!lj.use_asm || lj.chk)
			;	/* (pm kept: the C pens) */
		else
		{
			HFree (lj.pm);
			lj.pm = NULL;
		}
	}
	else
	{
		for (i = 0; i < LS_FTAB; i++)
			lj.ftab[i] = ls_f ((short) i, lj.st.allow, lj.st.vmin);
		lj.st.ftab = lj.ftab;
		lj.st.pm = lj.pm + 512 * 16;
	}
	lj.st.pat = ls_pat + 32;
	xs = (unsigned short) (frandom16 () >> 16) | 1;
	for (i = 0; i < 55 * 2; i++)
	{	/* the generator's history from a 16-bit xorshift */
		xs ^= xs << 7;
		xs ^= xs >> 9;
		xs ^= xs << 8;
		lj.rb[i >> 1] = (lj.rb[i >> 1] << 16) | xs;
	}
	lj.rb[0] |= 1;	/* (an odd member: the lagged sum's low bit runs) */
	{	/* the top edge of row 0 */
		const unsigned short *r;
		short *e = lj.strip;
		static const int tp[3] = { 5, 10, 15 };
		long t0 = *(volatile long *) 0x4baL;
		ls_block ();
		r = (const unsigned short *) (lj.rb + 55);
		e[0] = ((short) ste_elev[0]) << LS_SHIFT;
		for (i = 0; i < MAP_WIDTH; i++, e += 20)
		{
			e[20] = ((short) ste_elev[i + 1 < MAP_WIDTH ? i + 1 : 0])
					<< LS_SHIFT;
			r = ls_lineX (e, 0, 20, 3, tp, 3, r);
		}
		ls_block_done ();
		lj.work += *(volatile long *) 0x4baL - t0;
	}
	return 1;
}

static void
ls_row_start (void)
{
	const int y = lj.y, w = MAP_WIDTH;
	short *e = lj.strip + 4 * y;
	static const int lp[3] = { 1, 2, 3 };
	int x, st;
	ls_block ();
	if (y < MAP_HEIGHT - 1)
	{
		const SBYTE *b = ste_elev + (y + 1) * w;
		for (x = 0; x < w - 1; x++)
			lj.nb[x] = ((short) b[x + 1]) << LS_SHIFT;
		lj.nb[w - 1] = ((short) b[0]) << LS_SHIFT;
		e[4] = ((short) b[0]) << LS_SHIFT;
	}
	else
	{
		for (x = 0; x < w; x++)
			lj.nb[x] = e[EI (4 * x + 4, 0)];
		e[4] = e[0];
	}
	lj.st.rnd = ls_lineX (e, 0, 4, 3, lp, 3,
			(const unsigned short *) (lj.rb + 55));
	lj.st.e = e;
	lj.st.nb = lj.nb;
	lj.st.dst = atari_surf_band (lj.surf, y, &st);
	lj.st.x = 0;
	lj.row_on = 1;
	if (lj.chk)
		memcpy (lj.cstrip, lj.strip, LS_STRIP * sizeof (short));
}

static void
ls_row_end (void)
{
	if (lj.use_asm)
		ls_wrap (atari_surf_band (lj.surf, lj.y, NULL));
	if (lj.chk)
	{	/* the C version from the same start */
		/* (rnd: the row's block, after the 3 left-edge words) */
		const unsigned short *rend = (const unsigned short *) (lj.rb + 55)
				+ 3 + 16 * MAP_WIDTH;
		if (lj.v2)
			rend = ls_row_c2 (lj.cstrip + 4 * lj.y, lj.nb,
					(const unsigned short *) (lj.rb + 55) + 1, lj.pm, lj.pens);
		else
			ls_row_c (lj.cstrip + 4 * lj.y, lj.nb,
					(const unsigned short *) (lj.rb + 55) + 3, lj.pm, lj.pens,
					lj.st.allow, lj.st.vmin);
		int bp, bs, br, i;
		lj.rows_chk++;
		bp = atari_surf_cmp (lj.surf, lj.y * 4, lj.pens, 4);
		for (bs = -1, i = 0; i < LS_STRIP; i++)
			if (lj.cstrip[i] != lj.strip[i])
			{	/* (v2: a cell's inside points are not kept) */
				int o = i - 4 * lj.y, X = o / 5, yy = o % 5;
				if (lj.v2 && o >= 0 && X <= 4 * MAP_WIDTH && (X & 3)
						&& yy != 0 && yy != 4)
					continue;
				bs = i;
				break;
			}
		br = lj.st.rnd != rend;
		if (bp || bs >= 0 || br)
		{
			if (lj.bad++ < 4)
				log_add (log_Warning, "lander surface check: row %d differs "
						"(pens %d rows, strip from %d: %d v %d, rnd %d)",
						lj.y, bp, bs, bs >= 0 ? lj.strip[bs] : 0,
						bs >= 0 ? lj.cstrip[bs] : 0, br);
		}
	}
	ls_block_done ();
	lj.row_on = 0;
	lj.y++;
}

/* up to ncells cells; 1 when the surface is complete */
static int
ls_work (int ncells)
{
	long t0 = *(volatile long *) 0x4baL;
	while (lj.y < MAP_HEIGHT && ncells > 0)
	{
		if (!lj.row_on)
			ls_row_start ();
		if (lj.use_asm)
		{
			int k = MAP_WIDTH - lj.st.x;
			if (k > ncells)
				k = ncells;
			lj.st.n = (short) k;
			if (lj.v2)
				ls_cells2 (&lj.st);
			else
				ls_cells (&lj.st);
			ncells -= k;
		}
		else
		{
			if (lj.v2)
				lj.st.rnd = ls_row_c2 (lj.st.e, lj.nb, lj.st.rnd, lj.pm,
						lj.pens);
			else
			{
				ls_row_c (lj.st.e, lj.nb, lj.st.rnd, lj.pm, lj.pens,
						lj.st.allow, lj.st.vmin);
				lj.st.rnd += 16 * MAP_WIDTH;
			}
			atari_surf_pens (lj.surf, lj.y * 4, lj.pens, 4);
			lj.st.x = MAP_WIDTH;
			ncells -= MAP_WIDTH;
		}
		if (lj.st.x >= MAP_WIDTH)
			ls_row_end ();
	}
	lj.work += *(volatile long *) 0x4baL - t0;
	return lj.y >= MAP_HEIGHT;
}

/* while the player picks the landing site: make the surface until the
 * game time 'until' (GetTimeCounter) */
void
ste_surf_idle (DWORD until)
{
	if (ls_kept || (!lj.surf && !ls_begin ()))
		return;
	while (lj.y < MAP_HEIGHT && (long) (until - GetTimeCounter ()) > 4)
		ls_work (lj.use_asm ? 8 : MAP_WIDTH);
}

/* (stage 32) The surface depends on the planet's map only, not on the
 * site, so it is made in the spare time of every sleep while the orbit
 * menu runs (the sphere's frames, the scan menu and the scans' line
 * waits, the site picker, the lander's warm-up and launch), not only
 * while the site is picked: a quick pick waited ~10 s at landing. Not
 * in the Starmap (other pens: the surface's pm comes from the orbit's
 * LUT), not while the lander is down (it has the surface). Under the
 * autoplay's virtual clock a fixed 32 cells a sleep (machine time only:
 * the surface is visual, frandom is its own). NOLSBG.TST: the picker
 * only, as stage 31. */
static signed char ls_bg;	/* 1 on (the orbit menu), 0 off, -1 failed */
static signed char ls_taken;	/* the lander has the surface */
static signed char ls_in_begin;	/* (its allocations: no squeeze of lj) */
static long ls_bg_work;
static signed char ls_noslice;	/* LSNOSLICE.TST: spare time only */

static void ls_bg_job_ (TimeCount until, int vt);
static void
ls_bg_job (TimeCount until, int vt)
{
	int was = lj.surf && lj.y < MAP_HEIGHT;
	ls_bg_job_ (until, vt);
	if (was && lj.y >= MAP_HEIGHT)
		log_add (log_Info, "lander surface ready in the orbit's spare time "
				"(%ld ms of work, %ld ms since started)", lj.work * 5,
				(*(volatile long *) 0x4baL - lj.t_begin) * 5);
}

static void
ls_bg_job_ (TimeCount until, int vt)
{
	extern int ste_orbit_view_pens (void);
	extern void atari_pump (void);
	if (ls_bg <= 0 || ls_taken || ls_kept || (lj.surf && lj.y >= MAP_HEIGHT)
			|| !ste_orbit_view_pens ())
		return;
	if (!lj.surf)
	{
		int ok;
		ls_in_begin = 1;
		ok = ls_begin ();
		ls_in_begin = 0;
		if (!ok)
		{
			ls_bg = -1;	/* (no memory, or no surface here: not again) */
			return;
		}
	}
	if (!until && !vt)
	{	/* TaskSwitch (the menus' input loops spin there): one slice, and
		 * while the loop is busy (the sphere's frames) enough slices for
		 * a quarter of the time since the last call (LSNOSLICE.TST: one
		 * slice only) */
		static long last;
		long now = *(volatile long *) 0x4baL, owed = 0;
		if (last && now - last < 200 / 4 && !ls_noslice)
			owed = (now - last) / 3;	/* (200 Hz ticks: 1/4 of all) */
		last = now;
		do
		{
			long t0 = lj.work;
			ls_work (lj.use_asm ? 8 : MAP_WIDTH);
			ls_bg_work += lj.work - t0;
			owed -= lj.work - t0;
		} while (owed > 0 && lj.y < MAP_HEIGHT);
		last = *(volatile long *) 0x4baL;
		return;
	}
	if (vt)
	{
		long t0 = lj.work;
		ls_work (lj.use_asm ? 32 : MAP_WIDTH);
		ls_bg_work += lj.work - t0;
		return;
	}
	{	/* the sleep's spare time; and when there is (almost) none - the
		 * sphere's frame is ~70 of its ~83 ms - a 12 ms slice at most
		 * once every ~70 ms (the sphere turns by the time that went by:
		 * the same speed, ~10 frames a second instead of ~12) */
		static TimeCount last_forced;
		TimeCount now = GetTimeCounter ();
		TimeCount end = until - 4;
		if ((long) (end - now) < ONE_SECOND / 80
				&& (long) (now - last_forced) >= ONE_SECOND / 12 - 10
				&& !ls_noslice)
		{
			end = now + ONE_SECOND / 80;
			last_forced = now;
		}
		while (lj.y < MAP_HEIGHT && (long) (end - GetTimeCounter ()) > 0)
		{
			long t0 = lj.work;
			ls_work (lj.use_asm ? 8 : MAP_WIDTH);
			ls_bg_work += lj.work - t0;
			atari_pump ();
		}
	}
}

/* a world the lander can go down to (not a gas giant, no shield) */
int
ste_surf_landable (void)
{
	const PLANET_DESC *d = pSolarSysState->pOrbitalDesc;
	if (!d || !pSolarSysState->TopoFrame || (d->data_index & PLANET_SHIELDED))
		return 0;
	return PLANALGO (PlanData[d->data_index & ~PLANET_SHIELDED].Type)
			!= GAS_GIANT_ALGO;
}

/* planets.c PlanetOrbitMenu: on while its input loop runs */
void
ste_surf_bg (int on)
{
	extern void (*atari_sleep_job) (TimeCount, int);
	static signed char off = -1;
	if (off < 0)
	{
		extern int atari_flag_present (const char *);
		off = atari_flag_present ("NOLSBG.TST");
		ls_noslice = atari_flag_present ("LSNOSLICE.TST");
	}
	if (off)
		return;
	atari_sleep_job = ls_bg_job;
	if (on && ls_bg == 0)
		ls_bg = 1;
	else if (!on && ls_bg > 0)
		ls_bg = 0;
}

/* the player did not land after all */
void
ste_surf_abort (void)
{
	if (ls_bg > 0)
		return;	/* (stage 32: kept going for a later landing) */
	if (lj.surf)
	{
		ls_finish_log ("dropped");
		ls_free ();
	}
}

/* the surface for the lander (the caller frees it: atari_surf_free) or
 * NULL: finishes what ste_surf_idle began */
void *
ste_lander_surface (void)
{
	void *surf;
	long t0 = *(volatile long *) 0x4baL;
	if (ls_kept)
	{	/* the same orbit's surface again (the PC makes it once an orbit) */
		surf = ls_kept;
		ls_kept = NULL;
		ls_taken = 1;
		log_add (log_Info, "lander surface: the last landing's");
		return surf;
	}
	if (!lj.surf && !ls_begin ())
		return NULL;
	while (!ls_work (MAP_WIDTH))
	{	/* (the music read-ahead) */
		extern void atari_pump (void);
		atari_pump ();
	}
	ls_finish_log ("made");
	log_add (log_Info, "lander surface: waited %ld ms at landing (%ld ms "
			"made in the orbit's spare time)",
			(*(volatile long *) 0x4baL - t0) * 5, ls_bg_work * 5);
	ls_taken = 1;
	surf = lj.surf;
	lj.surf = NULL;
	ls_free ();
	return surf;
}
#undef EI

/* the lander is back up: its surface is kept for another landing on this
 * planet (freed with the planet, or by ste_surf_squeeze) */
void
ste_surf_keep (void *surf)
{
	ls_taken = 0;
	if (ls_kept && ls_kept != surf)
		atari_surf_free (ls_kept);
	ls_kept = surf;
}

/* memory ran out (libcmini malloc's __malloc_squeeze, amain.c): drop the
 * kept surface; nonzero if something was freed */
int
ste_surf_squeeze (void)
{
	if (!ls_kept && lj.surf && !ls_taken && ls_bg != 0 && !ls_in_begin)
	{	/* (stage 32) a surface being made in the background */
		ls_free ();
		ls_bg = -1;
		log_add (log_Info, "memory low: the lander surface being made is "
				"dropped");
		return 1;
	}
	if (!ls_kept)
		return 0;
	atari_surf_free (ls_kept);
	ls_kept = NULL;
	log_add (log_Info, "memory low: the kept lander surface is dropped");
	return 1;
}

void
ste_lander_free (void)
{
	if (ls_bg)
		ls_bg = 0;	/* (the next orbit starts again) */
	ls_taken = 0;
	ls_bg_work = 0;
	ste_surf_abort ();
	atari_surf_free (ls_kept);
	ls_kept = NULL;
	HFree (ste_elev);
	ste_elev = NULL;
}
#endif

#ifdef __ATARI__
#include "atari/asurf.h"
/* (stage 27) 1: this orbit's terrain came from SURF.PAK (the light map
 * will too), 2: SURFCHK.TST - computed as before and compared */
static int ste_surf_pack;
static int
ste_surf_from_pack (PLANET_DESC *pPlanetDesc, const PlanetFrame *pd,
		SBYTE *topo)
{
	unsigned long rng0, rng1;
	int crater;
	static int chk = -1;
	extern int atari_flag_present (const char *);
	SBYTE *dst = topo;
	if (chk < 0)
		chk = atari_flag_present ("SURFCHK.TST");
	if (chk)
	{
		dst = HMalloc (MAP_WIDTH * MAP_HEIGHT);
		if (!dst)
			return 0;
	}
	if (!atari_surf_load (pPlanetDesc->rand_seed,
			pPlanetDesc->data_index & ~PLANET_SHIELDED, dst, MAP_WIDTH,
			MAP_HEIGHT, &rng0, &rng1, &crater))
	{
		if (dst != topo)
			HFree (dst);
		return 0;
	}
	if (crater & 2)
	{	/* (stage 29) a gas giant: the bands before the dither; no
		 * ValidateMap, no light map (MakeGasGiant) */
		atari_surf_drop ();
		if (chk)
		{
			DWORD after;
			RECT r;
			r.corner.x = r.corner.y = 0;
			r.extent.width = MAP_WIDTH;
			r.extent.height = MAP_HEIGHT;
			memset (topo, 0, MAP_WIDTH * MAP_HEIGHT);
			MakeGasGiant (pd->num_faults, topo, &r, pd->fault_depth);
			after = RandomContext_GetSeed (SysGenRNG);
			RandomContext_SeedRandom (SysGenRNG, rng0);
			if (!(crater & 4))
				DitherMap (dst);
			else	/* (as MakeGasGiant + DitherMap leave it) */
				RandomContext_SeedRandom (SysGenRNG, rng1);
			log_add (log_Info, "surface pack check: gas giant %08lx terrain %s, "
					"rng %s", (unsigned long) pPlanetDesc->rand_seed,
					memcmp (dst, topo, MAP_WIDTH * MAP_HEIGHT) ? "DIFFER" : "same",
					after == rng1 && RandomContext_GetSeed (SysGenRNG) == rng1
					? "same" : "DIFFER");
			RandomContext_SeedRandom (SysGenRNG, after);
			HFree (dst);
			return 1;
		}
		if (!(crater & 4))
		{	/* (stage 36: a final terrain needs no dither) */
			RandomContext_SeedRandom (SysGenRNG, rng0);
			DitherMap (topo);
		}
		RandomContext_SeedRandom (SysGenRNG, rng1);
		TLOG ("gas giant from the surface pack");
		return 1;
	}
	if (!chk)
	{
		if (crater & 4)
			;	/* (stage 36) the final terrain: nothing to replay */
		else
		{
			if (crater & 1)
			{
				RandomContext_SeedRandom (SysGenRNG, rng0);
				DitherMap (topo);
			}
			ValidateMap (topo);
		}
		RandomContext_SeedRandom (SysGenRNG, rng1);
		TLOG ("terrain from the surface pack");
		return 1;
	}
	{	/* the world as before, then the pack's version next to it */
		DWORD seed = RandomContext_GetSeed (SysGenRNG);
		DWORD after;
		RECT r;
		COUNT i;
		r.corner.x = r.corner.y = 0;
		r.extent.width = MAP_WIDTH;
		r.extent.height = MAP_HEIGHT;
		(void) seed;
		memset (topo, 0, MAP_WIDTH * MAP_HEIGHT);
		if (pd->num_faults)
			DeltaTopography (pd->num_faults, topo, &r, pd->fault_depth);
		for (i = 0; i < pd->num_blemishes; ++i)
		{
			RECT crater_r;
			UWORD loword;
			loword = LOWORD (RandomContext_Random (SysGenRNG));
			switch (HIBYTE (loword) & 31)
			{
				case 0:
					crater_r.extent.width = (LOBYTE (loword)
							% (MAP_HEIGHT >> 2)) + (MAP_HEIGHT >> 2);
					break;
				case 1: case 2: case 3: case 4:
					crater_r.extent.width = (LOBYTE (loword)
							% (MAP_HEIGHT >> 3)) + (MAP_HEIGHT >> 3);
					break;
				default:
					crater_r.extent.width = (LOBYTE (loword)
							% (MAP_HEIGHT >> 4)) + 4;
					break;
			}
			loword = LOWORD (RandomContext_Random (SysGenRNG));
			crater_r.extent.height = crater_r.extent.width;
			crater_r.corner.x = HIBYTE (loword)
					% (MAP_WIDTH - crater_r.extent.width);
			crater_r.corner.y = LOBYTE (loword)
					% (MAP_HEIGHT - crater_r.extent.height);
			MakeCrater (&crater_r, topo, pd->fault_depth << 2,
					-(pd->fault_depth << 2), FALSE);
		}
		if (PLANALGO (pd->Type) == CRATERED_ALGO)
			DitherMap (topo);
		ValidateMap (topo);
		after = RandomContext_GetSeed (SysGenRNG);
		/* the pack's: dither from rng0 (stage 36: unless final) */
		if (!(crater & 4))
		{
			if (crater & 1)
			{
				RandomContext_SeedRandom (SysGenRNG, rng0);
				DitherMap (dst);
			}
			ValidateMap (dst);
		}
		log_add (log_Info, "surface pack check: world %08lx terrain %s, "
				"rng %s", (unsigned long) pPlanetDesc->rand_seed,
				memcmp (dst, topo, MAP_WIDTH * MAP_HEIGHT) ? "DIFFER" : "same",
				after == rng1 ? "same" : "DIFFER");
		RandomContext_SeedRandom (SysGenRNG, after);
		HFree (dst);
	}
	return 2;
}
#endif

// Sets the SysGenRNG to the required state first.
void
GeneratePlanetSurface (PLANET_DESC *pPlanetDesc, FRAME SurfDefFrame)
{
	RECT r;
	const PlanetFrame *PlanDataPtr;
	PLANET_INFO *PlanetInfo = &pSolarSysState->SysInfo.PlanetInfo;
	COUNT i, y;
	POINT loc;
	CONTEXT OldContext;
	CONTEXT TopoContext;
	PLANET_ORBIT *Orbit = &pSolarSysState->Orbit;
	BOOLEAN shielded = (pPlanetDesc->data_index & PLANET_SHIELDED) != 0;

	RandomContext_SeedRandom (SysGenRNG, pPlanetDesc->rand_seed);

	TopoContext = CreateContext ("Plangen.TopoContext");
	OldContext = SetContext (TopoContext);
	TLOG (NULL);
	planet_orbit_init ();
	TLOG ("init");
#ifdef __ATARI__
	ste_surf_pack = 0;
	atari_surf_drop ();
	atari_set_default_palette ();	/* (an orbit's own pens: see below) */
#endif

	PlanDataPtr = &PlanData[pPlanetDesc->data_index & ~PLANET_SHIELDED];
#ifdef __ATARI__
	/* (stage 49) the world's key in UQM.PAK's _orbt/all */
	ste_orb_seed = pPlanetDesc->rand_seed;
	if (ste_defdump < 0)
	{
		extern int atari_flag_present (const char *);
		ste_defdump = atari_flag_present ("DEFDUMP.TST");
	}
	ste_orb_type = SurfDefFrame ? STE_ORB_DEFINED
			: (int) (pPlanetDesc->data_index & ~PLANET_SHIELDED);
#endif

	if (SurfDefFrame)
	{	// This is a defined planet; pixmap for the topography and
		// elevation data is supplied in Surface Definition frame
		BOOLEAN DeleteDef = FALSE;
		FRAME ElevFrame;

		// surface pixmap
		SurfDefFrame = SetAbsFrameIndex (SurfDefFrame, 0);
		if (GetFrameWidth (SurfDefFrame) != MAP_WIDTH
				|| GetFrameHeight (SurfDefFrame) != MAP_HEIGHT)
		{
			pSolarSysState->TopoFrame = CaptureDrawable (RescaleFrame (
					SurfDefFrame, MAP_WIDTH, MAP_HEIGHT));
			// will not need the passed FRAME anymore
			DeleteDef = TRUE;
		}
		else
			pSolarSysState->TopoFrame = SurfDefFrame;

		if (GetFrameCount (SurfDefFrame) > 1)
		{	// 2nd frame is elevation data 
			int i;
			SBYTE* elev;

			ElevFrame = SetAbsFrameIndex (SurfDefFrame, 1);
			if (GetFrameWidth (ElevFrame) != MAP_WIDTH
					|| GetFrameHeight (ElevFrame) != MAP_HEIGHT)
			{
				ElevFrame = CaptureDrawable (RescaleFrame (ElevFrame,
						MAP_WIDTH, MAP_HEIGHT));
			}

			// grab the elevation data in 1 byte per pixel format
			ReadFramePixelIndexes (ElevFrame, (BYTE *)Orbit->lpTopoData,
					MAP_WIDTH, MAP_HEIGHT);
			// the supplied data is in unsigned format, must convert
			for (i = 0, elev = Orbit->lpTopoData;
					i < MAP_WIDTH * MAP_HEIGHT;
					++i, ++elev)
			{
				*elev = *(BYTE *)elev - 128;
			}
		}
		else
		{	// no elevation data -- planet flat as a pancake
			memset (Orbit->lpTopoData, 0, MAP_WIDTH * MAP_HEIGHT);
		}

		if (DeleteDef)
			DestroyDrawable (ReleaseDrawable (SurfDefFrame));
	}
	else
	{	// Generate planet surface elevation data and look

		r.corner.x = r.corner.y = 0;
		r.extent.width = MAP_WIDTH;
		r.extent.height = MAP_HEIGHT;
#ifdef __ATARI__
		/* (stage 27) the optional surface pack: the terrain before the
		 * dither, the dither and ValidateMap from the stored RNG state */
		ste_surf_pack = 0;
		if (PLANALGO (PlanDataPtr->Type) == TOPO_ALGO
				|| PLANALGO (PlanDataPtr->Type) == CRATERED_ALGO
				|| PLANALGO (PlanDataPtr->Type) == GAS_GIANT_ALGO)
			ste_surf_pack = ste_surf_from_pack (pPlanetDesc, PlanDataPtr,
					Orbit->lpTopoData);
		if (!ste_surf_pack)
#endif
		{
			memset (Orbit->lpTopoData, 0, MAP_WIDTH * MAP_HEIGHT);
			switch (PLANALGO (PlanDataPtr->Type))
			{
				case GAS_GIANT_ALGO:
					MakeGasGiant (PlanDataPtr->num_faults,
							Orbit->lpTopoData, &r, PlanDataPtr->fault_depth);
					break;
				case TOPO_ALGO:
				case CRATERED_ALGO:
					if (PlanDataPtr->num_faults)
						DeltaTopography (PlanDataPtr->num_faults,
								Orbit->lpTopoData, &r,
								PlanDataPtr->fault_depth);
					TLOG ("faults");

					for (i = 0; i < PlanDataPtr->num_blemishes; ++i)
					{
						RECT crater_r;
						UWORD loword;
				
						loword = LOWORD (RandomContext_Random (SysGenRNG));
						switch (HIBYTE (loword) & 31)
						{
							case 0:
								crater_r.extent.width =
										(LOBYTE (loword) % (MAP_HEIGHT >> 2))
										+ (MAP_HEIGHT >> 2);
								break;
							case 1:
							case 2:
							case 3:
							case 4:
								crater_r.extent.width =
										(LOBYTE (loword) % (MAP_HEIGHT >> 3))
										+ (MAP_HEIGHT >> 3);
								break;
							default:
								crater_r.extent.width =
										(LOBYTE (loword) % (MAP_HEIGHT >> 4))
										+ 4;
								break;
						}
					
						loword = LOWORD (RandomContext_Random (SysGenRNG));
						crater_r.extent.height = crater_r.extent.width;
						crater_r.corner.x = HIBYTE (loword)
								% (MAP_WIDTH - crater_r.extent.width);
						crater_r.corner.y = LOBYTE (loword)
								% (MAP_HEIGHT - crater_r.extent.height);
						MakeCrater (&crater_r, Orbit->lpTopoData,
								PlanDataPtr->fault_depth << 2,
								-(PlanDataPtr->fault_depth << 2),
								FALSE);
					}

					TLOG ("craters");
					if (PLANALGO (PlanDataPtr->Type) == CRATERED_ALGO)
						DitherMap (Orbit->lpTopoData);
					TLOG ("dither");
					ValidateMap (Orbit->lpTopoData);
					break;
			}
		}
		TLOG ("terrain");
		pSolarSysState->TopoFrame = CaptureDrawable (
				CreateDrawable (WANT_PIXMAP, (SIZE)MAP_WIDTH,
				(SIZE)MAP_HEIGHT, 1));
		pSolarSysState->OrbitalCMap = CaptureColorMap (
				LoadColorMap (PlanDataPtr->CMapInstance));
		pSolarSysState->XlatRef = CaptureStringTable (
				LoadStringTable (PlanDataPtr->XlatTabInstance));

		if (PlanetInfo->SurfaceTemperature > HOT_THRESHOLD)
		{
			pSolarSysState->OrbitalCMap = SetAbsColorMapIndex (
					pSolarSysState->OrbitalCMap, 2);
			pSolarSysState->XlatRef = SetAbsStringTableIndex (
					pSolarSysState->XlatRef, 2);
		}
		else if (PlanetInfo->SurfaceTemperature > COLD_THRESHOLD)
		{
			pSolarSysState->OrbitalCMap = SetAbsColorMapIndex (
					pSolarSysState->OrbitalCMap, 1);
			pSolarSysState->XlatRef = SetAbsStringTableIndex (
					pSolarSysState->XlatRef, 1);
		}
		pSolarSysState->XlatPtr = GetStringAddress (pSolarSysState->XlatRef);
		RenderTopography (pSolarSysState->TopoFrame,
				Orbit->lpTopoData, MAP_WIDTH, MAP_HEIGHT);
		TLOG ("map");

	}

#ifdef __ATARI__
	/* the lander's surface is made when it goes down (ste_lander_surface):
	 * keep the elevations it is made from */
	HFree (ste_elev);
	ste_elev = NULL;
	if (!shielded && PlanetInfo->AtmoDensity != GAS_GIANT_ATMOSPHERE)
	{
		ste_elev = HMalloc (MAP_WIDTH * MAP_HEIGHT);
		if (ste_elev)
			memcpy (ste_elev, Orbit->lpTopoData, MAP_WIDTH * MAP_HEIGHT);
		ste_faults = PlanDataPtr->num_faults;
		ste_fvar = PlanDataPtr->fault_depth
				* (PLANALGO (PlanDataPtr->Type) == CRATERED_ALGO ? 2 : 1);
	}
#else
	if (!shielded && PlanetInfo->AtmoDensity != GAS_GIANT_ATMOSPHERE)
	{	// produce 4x scaled topo image for Planetside
		// for the planets that we can land on
		SBYTE *pScaledTopo = HMalloc (MAP_WIDTH * 4 * MAP_HEIGHT * 4);
		if (pScaledTopo)
		{
			TopoScale4x (pScaledTopo, Orbit->lpTopoData,
					PlanDataPtr->num_faults, PlanDataPtr->fault_depth
					* (PLANALGO (PlanDataPtr->Type) == CRATERED_ALGO ? 2 : 1  ));
			RenderTopography (Orbit->TopoZoomFrame, pScaledTopo,
					MAP_WIDTH * 4, MAP_HEIGHT * 4);

			HFree (pScaledTopo);
		}
	}
#endif

	// Generate a pixel array from the Topography map.
	// We use this instead of lpTopoData because it needs to be
	// WAP_WIDTH+SPHERE_SPAN_X wide and we need this method for Earth anyway.
	// It may be more efficient to build it from lpTopoData instead of the
	// FRAMPTR though.
#ifndef __ATARI__
	ReadFramePixelColors (pSolarSysState->TopoFrame, Orbit->TopoColors,
			MAP_WIDTH + SPHERE_SPAN_X, MAP_HEIGHT);
	// Extend the width from MAP_WIDTH to MAP_WIDTH+SPHERE_SPAN_X
	for (y = 0; y < MAP_HEIGHT * (MAP_WIDTH + SPHERE_SPAN_X);
			y += MAP_WIDTH + SPHERE_SPAN_X)
		memcpy (Orbit->TopoColors + y + MAP_WIDTH, Orbit->TopoColors + y,
				SPHERE_SPAN_X * sizeof (Orbit->TopoColors[0]));
#endif

	if (PLANALGO (PlanDataPtr->Type) != GAS_GIANT_ALGO)
	{	// convert topo data to a light map, based on relative
		// map point elevations
#ifdef __ATARI__
		{	/* the same map, without libgcc's multiplies and divides;
			 * LMCHK.TST: the original too, compared */
			extern int atari_test_flag (const char *);
			SBYTE *ref = NULL;
			if (atari_test_flag ("LMCHK.TST"))
			{
				ref = HMalloc (MAP_WIDTH * MAP_HEIGHT);
				if (ref)
				{
					memcpy (ref, Orbit->lpTopoData, MAP_WIDTH * MAP_HEIGHT);
					GenerateLightMap (ref, MAP_WIDTH, MAP_HEIGHT);
				}
			}
			if (ste_surf_pack == 2)
			{	/* SURFCHK.TST: the pack's light map next to ap_light_map */
				SBYTE *pk = HMalloc (MAP_WIDTH * MAP_HEIGHT);
				if (pk)
				{
					memcpy (pk, Orbit->lpTopoData, MAP_WIDTH * MAP_HEIGHT);
					atari_surf_light (pk, MAP_WIDTH, MAP_HEIGHT);
				}
				ap_light_map (Orbit->lpTopoData, MAP_WIDTH, MAP_HEIGHT);
				log_add (log_Info, "surface pack check: light map %s",
						!pk ? "not checked (memory)" : memcmp (pk,
						Orbit->lpTopoData, MAP_WIDTH * MAP_HEIGHT)
						? "DIFFER" : "same");
				HFree (pk);
			}
			else if (ste_defdump > 0 && ste_orb_type == STE_ORB_DEFINED)
			{	/* DEFDUMP.TST: the elevations and their light map
				 * (tools/deflmap.gz) */
				unsigned char hd[8];
				long len = MAP_WIDTH * MAP_HEIGHT;
				hd[0] = ste_orb_seed >> 24; hd[1] = ste_orb_seed >> 16;
				hd[2] = ste_orb_seed >> 8; hd[3] = ste_orb_seed;
				hd[4] = MAP_WIDTH >> 8; hd[5] = MAP_WIDTH;
				hd[6] = MAP_HEIGHT >> 8; hd[7] = MAP_HEIGHT;
				ste_def_append ("DEFLMAP.RAW", hd, 8, Orbit->lpTopoData, len);
				ap_light_map (Orbit->lpTopoData, MAP_WIDTH, MAP_HEIGHT);
				ste_def_append ("DEFLMAP.RAW", Orbit->lpTopoData, len, NULL,
						0);
			}
			else if (ste_defd_light (Orbit->lpTopoData, MAP_WIDTH,
					MAP_HEIGHT))
				;	/* (stage 52) a defined world's, made offline */
			else if (!ste_surf_pack
					|| !atari_surf_light (Orbit->lpTopoData, MAP_WIDTH,
					MAP_HEIGHT))
				ap_light_map (Orbit->lpTopoData, MAP_WIDTH, MAP_HEIGHT);
			if (ref)
			{
				log_add (log_Info, "light map check: %s", memcmp (ref,
						Orbit->lpTopoData, MAP_WIDTH * MAP_HEIGHT)
						? "DIFFER" : "same");
				HFree (ref);
			}
		}
#else
		GenerateLightMap (Orbit->lpTopoData, MAP_WIDTH, MAP_HEIGHT);
#endif
		TLOG ("light map");
	}
	else
	{	// gas giants are pretty much flat
		memset (Orbit->lpTopoData, 0, MAP_WIDTH * MAP_HEIGHT);
	}
			
	if (pSolarSysState->pOrbitalDesc->pPrevDesc ==
			&pSolarSysState->SunDesc[0])
	{	// this is a planet -- get its location
		loc = pSolarSysState->pOrbitalDesc->location;
	}
	else
	{	// this is a moon -- get its planet's location
		loc = pSolarSysState->pOrbitalDesc->pPrevDesc->location;
	}
	
	// Rotating planet sphere initialization
#ifdef __ATARI__
	ste_sphere_texture (shielded);
	TLOG ("texture");
	ste_ap_setup (loc.x, loc.y, PlanetInfo->AxialTilt);
	{	/* the planar arrays and the (static) mask of both frames */
		unsigned short *m0, *m1;
		atari_frame_make_planar (SetAbsFrameIndex (Orbit->SphereFrame, 0),
				&m0);
		atari_frame_make_planar (SetAbsFrameIndex (Orbit->SphereFrame, 1),
				&m1);
		if (!m0 || !m1 || !ap_setup_planar (m0, (DIAMETER + 15) >> 4,
				ste_pool_alloc (ap_planar_bytes ())))
		{
			ste_free (Orbit->TopoColors);	/* (no sphere then) */
			Orbit->TopoColors = NULL;
		}
		else
			memcpy (m1, m0, DIAMETER * ((DIAMETER + 15) >> 4) * 2);
	}
	TLOG ("sphere set-up");
#else
	GenerateSphereMask (loc);
	CreateSphereTiltMap (PlanetInfo->AxialTilt);
#endif
	if (shielded)
		Orbit->ObjectFrame = CreateShieldMask ();
	InitSphereRotation (1 - 2 * (PlanetInfo->AxialTilt & 1), shielded);
	TLOG ("first frame");

	if (shielded)
	{	// This overwrites pSolarSysState->TopoFrame, so everything that
		// needs it has to come before
		ApplyShieldTint ();
	}

	SetContext (OldContext);
	DestroyContext (TopoContext);
	TLOG ("done");
}

