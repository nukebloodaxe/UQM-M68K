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
/* aplanet.h - the STE's rotating planet (aplanet.c) */
#ifndef ATARI_APLANET_H_
#define ATARI_APLANET_H_
#define AP_R 37			/* plangen.c RADIUS */
#define AP_D (2 * AP_R + 1)	/* DIAMETER */
#define AP_SPAN 75		/* SPHERE_SPAN_X (= MAP_HEIGHT) */
#define AP_QBIAS 16		/* light levels: 16 = 1.0; a pixel's level */
#define AP_Q 49			/* + the texel's variance runs -16..32 */
extern int ap_count;
void ap_setup (int locx, int locy, int tilt, int tw, int maph);
void ap_geom (unsigned short *g);	/* (stage 28) (R + 1)^2 x 3 words */
int ap_setup_fast (int locx, int locy, const unsigned short *geom, int tw,
		const unsigned char *t, long n);
unsigned short ap_texel (int i, int lvf);
int ap_pair (int r, int g, int b, int (*pen_of) (int r, int g, int b),
		const Color *hw, int *pp1, int *pp2);
void ap_shade (unsigned short *shade, const Color *pal, int n,
		const unsigned char *used, int shielded,
		int (*pen_of) (int r, int g, int b), const Color *hw);
int ap_orbit_palette (const Color *pal, const long *cnt, int n, int shielded,
		const Color *def, Color *out);
void ap_render (unsigned char *out, const unsigned short *tex, int offset,
		const unsigned short *shade);
void ap_light_map (signed char *topo, int w, int h);
long ap_delta_topo_bytes (int width, int height);
int ap_delta_topo (unsigned num_iterations, signed char *DepthArray,
		int width, int height, short depth_delta,
		unsigned long (*rnd) (void), short *scratch);

/* planar renderer (aplan.s) */
extern short *ap_pw, *ap_lw;
extern unsigned char ap_rows[];
extern const unsigned long ap_spread[16];
long ap_planar_bytes (void);
int ap_setup_planar (unsigned short *mask, int wpl, short *buf);
unsigned short ap_texel4 (int i, int lvf);
void ap_shade4 (unsigned char *shade4, const unsigned short *shade, int n,
		const unsigned char *used);
void ap_rend_c (unsigned char *planes, int wpl, const unsigned short *tex,
		int offset, const unsigned char *shade4);
void ap_rend (unsigned char *planes, const unsigned short *tex, int offset,
		const unsigned char *shade4);
#endif
