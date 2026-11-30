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
/* aplancheck.c: aplanet.c's fixed-point sphere set-up against plangen.c's
 * doubles (GenerateSphereMask, CreateSphereTiltMap; nearest texel).
 * cc -O2 -DAP_HOST -I../../port/src aplancheck.c ../../port/src/atari/aplanet.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
typedef struct { unsigned char r, g, b, a; } Color;
#include "atari/aplanet.h"
extern unsigned short ap_off[]; extern unsigned char ap_lq[], ap_x0[], ap_nx[];
#define RADIUS 37
#define TWORADIUS 74
#define RADIUS_2 (RADIUS*RADIUS)
#define RADIUS_THRES ((RADIUS+1)*(RADIUS+1))
#define SPHERE_SPAN_X 75
#define MAP_HEIGHT 75
#define TW (242 + 75)
static double ref_diff[75][75], ref_x[75][75], ref_y[75][75];
static void ref (int locx, int locy, int angle)
{
	double lrad = sqrt ((double)locx*locx + (double)locy*locy), lx=-(double)locx, ly=-(double)locy, lz=1.2*lrad, l;
	int x, y;
	l = sqrt (lx*lx+ly*ly+lz*lz); lx/=l; ly/=l; lz/=l;
	for (y = -RADIUS; y <= RADIUS; y++) for (x = -RADIUS; x <= RADIUS; x++) {
		long rad_2 = x*x+y*y; double diff = 0;
		if (rad_2 < RADIUS_THRES) {
			double nx=x, ny=y, nz=(sqrt(RADIUS_2-x*x)*sqrt(RADIUS_2-y*y))/RADIUS, n=sqrt(nx*nx+ny*ny+nz*nz);
			diff = (nx*lx+ny*ly+nz*lz)/n; if (diff<0) diff=0; if (diff<0.1) diff=0.1;
			if (rad_2 > RADIUS_2) { diff *= 1-(sqrt(rad_2)-RADIUS); if (diff<0) diff=0; }
		}
		ref_diff[y+RADIUS][x+RADIUS] = diff;
		ref_x[y+RADIUS][x+RADIUS] = -1;
		if (rad_2 >= RADIUS_THRES) continue;
		{
			double multx = SPHERE_SPAN_X/M_PI, multy = MAP_HEIGHT/M_PI, xadj = SPHERE_SPAN_X/2.0;
			double rad = sqrt(rad_2), da, dx, dy, xa, ya, newx, newy;
			if (rad >= RADIUS) rad = RADIUS - 0.1;
			da = atan2((double)y,(double)x) + M_PI*2/360*angle;
			dx = rad*cos(da); dy = rad*sin(da);
			xa = acos(-dx/RADIUS); ya = acos(-dy/RADIUS);
			newx = multx*xa; newy = multy*ya;
			if (ya <= 0.05 || ya >= 3.1) newx = xadj; else newx = xadj + ((newx-xadj)/sin(ya));
			if (newx < 0) newx = 0; else if (newx >= SPHERE_SPAN_X) newx = SPHERE_SPAN_X-1;
			if (newy < 0) newy = 0; else if (newy >= MAP_HEIGHT) newy = MAP_HEIGHT-1;
			ref_x[y+RADIUS][x+RADIUS] = newx; ref_y[y+RADIUS][x+RADIUS] = newy;
		}
	}
}
int main (void)
{
	int t, bad_t = 0, bad_l = 0, tot = 0, far = 0, transp = 0;
	double maxe = 0;
	for (t = 0; t < 400; t++) {
		int lx = (rand()%20000)-10000, ly = (rand()%20000)-10000, ang = (rand()%61)-30;
		int row, k = 0;
		if (t == 0) lx = ly = 0;
		ref (lx, ly, ang);
		ap_setup (lx, ly, ang, TW, MAP_HEIGHT);
		for (row = 0; row < 75; row++) {
			int x;
			for (x = 0; x < 75; x++) {
				int in = x >= ap_x0[row] && x < ap_x0[row] + ap_nx[row];
				double d = ref_diff[row][x];
				if (!in) { if (d*65536 >= 1 && ref_x[row][x] >= 0) transp++; continue; }
				tot++;
				{
					int tx = ap_off[k] % TW, ty = ap_off[k] / TW;
					double ex = fabs(tx - ref_x[row][x]), ey = fabs(ty - ref_y[row][x]);
					int lq = (int) floor (d*16+0.5);
					if (ex > 0.75 || ey > 0.75) bad_t++;
					if (ex > 2 || ey > 2) { far++; if (far < 8) printf("tex t%d (%d,%d) r2 %d: ap %d,%d ref %.2f,%.2f\n", t, x-37, row-37, (x-37)*(x-37)+(row-37)*(row-37), tx, ty, ref_x[row][x], ref_y[row][x]); }
					if (ex > maxe) maxe = ex; if (ey > maxe) maxe = ey;
					if (abs (lq - ap_lq[k]) > 1) { bad_l++; if (bad_l < 8) printf("light t%d (%d,%d) r2 %d: ap %d ref %.3f\n", t, x-37, row-37, (x-37)*(x-37)+(row-37)*(row-37), ap_lq[k], d*16); }
				}
				k++;
			}
		}
	}
	printf ("%d pixels: texel off > 0.75: %d, > 2: %d (max %.2f); light level off > 1: %d; missing: %d\n",
		tot, bad_t, far, maxe, bad_l, transp);
	return 0;
}
