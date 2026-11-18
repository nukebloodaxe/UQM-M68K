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
/* asurf.h - (stage 27) the optional planet surface pack (asurf.c) */
#ifndef ASURF_H
#define ASURF_H
int atari_surf_load (unsigned long seed, int type, signed char *terr, int w,
		int h, unsigned long *rng0, unsigned long *rng1, int *crater);
int atari_surf_light (signed char *topo, int w, int h);
void atari_surf_drop (void);
void atari_surf_stats (long *hits, long *miss);
void atari_surf_row_hook (signed char *mrow, int y);
#endif
