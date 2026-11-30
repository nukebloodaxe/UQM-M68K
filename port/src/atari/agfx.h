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
/* agfx.h - Atari graphics back end extras */
#ifndef ATARI_AGFX_H_
#define ATARI_AGFX_H_
#include "libs/gfxlib.h"
extern Color atari_pal[16];
extern long atari_pal_version;
void atari_set_palette (const Color *p);
unsigned long atari_screen_sum (int g0, int ng, int y0, int h);
void atari_set_default_palette (void);
void atari_set_melee_palette (void);
/* fast arena point plotting (agfx.c / frame.c) */
struct atari_pt
{
	short x0, y0, x1, y1;
	unsigned short *pl;
	unsigned long *rows;
	const unsigned char *lut;
};
extern struct atari_pt atari_pt;
int atari_points_prepare (const RECT *clip, DrawMode mode);
long apoints (void *prims, long index, unsigned short *screen,
		unsigned long *rows, const unsigned char *lut, long ox, long oy,
		long x0, long y0, long x1, long y1);

static inline void
atari_plot (int x, int y, Color c)
{
	unsigned short *p, b;
	int col;
	if (x < atari_pt.x0 || x >= atari_pt.x1 || y < atari_pt.y0
			|| y >= atari_pt.y1)
		return;
	col = atari_pt.lut[((c.r & 0xf0) << 4) | (c.g & 0xf0) | (c.b >> 4)];
	p = atari_pt.pl + (short) y * (short) 80 + ((x >> 3) & ~1) * 2;
	b = 0x8000 >> (x & 15);
	if (col & 1) p[0] |= b; else p[0] &= ~b;
	if (col & 2) p[1] |= b; else p[1] &= ~b;
	if (col & 4) p[2] |= b; else p[2] &= ~b;
	if (col & 8) p[3] |= b; else p[3] &= ~b;
	atari_pt.rows[y] |= 0x80000000UL >> (x >> 4);
}
/* indexed frames (planet views) */
BYTE *atari_frame_make_idx (FRAME f, const Color *pal, int n, int trans,
		int penidx);
BYTE *atari_frame_idx (FRAME f, const Color **pal, int *n);
void atari_frame_changed (FRAME f);
void atari_frame_set_pal (FRAME f, const Color *pal, int n);
int atari_pen_of (int r, int g, int b);
unsigned short *atari_frame_make_planar (FRAME f, unsigned short **mask);
void atari_frame_dither (FRAME f, int on);
/* the lander's surface (planar bands) */
void *atari_surf_new (int w, int h, const Color *pal, int n);
void atari_surf_rows (void *surf, int y, const unsigned char *idx, int n);
void atari_surf_draw (void *surf, int x, int y, const RECT *clip);
void atari_surf_pens (void *surf, int y, const unsigned char *pens, int n);
void atari_surf_pair (void *surf, int i, int *p1, int *p2, int *k);
void atari_surf_free (void *surf);
/* (stage 40) 60 Hz frames show 224 of the 240 lines: which ones, by
 * screen (the buffer lines left out above) */
#define V60_SIS   0	/* title bar to the status panel's menu */
#define V60_FULL  8	/* pictures, menus, melee: 8 off each end */
#define V60_COMM 10	/* subtitles to the responses' last line */
#define V60_ORBIT 16	/* the scan readouts and lander icons */
extern void atari_view60_base (int lines);
extern void atari_view60_push (int lines);
extern void atari_view60_pop (void);
extern void atari_view60_sis (void);

#endif
