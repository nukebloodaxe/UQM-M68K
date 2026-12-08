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
/* atari.h - shared declarations for the Atari STE platform layer */
#ifndef ATARI_ATARI_H_
#define ATARI_ATARI_H_

/* hw.s */
extern void hw_init (void);
extern void hw_exit (void);
extern void hw_set_screen (void *addr);
extern void hw_flip (void *addr);
extern void * volatile hw_flip_addr;
extern void hw_border (int on);
extern long hw_ticks (void);
extern volatile long hw_vbl_count;
extern unsigned short hw_pal_shadow[16];
extern volatile unsigned char hw_pal_dirty;
extern volatile unsigned char kbd_state[128];
extern volatile unsigned char kbd_fifo[64];
extern volatile unsigned short kbd_head, kbd_tail;
extern volatile unsigned char joy_state[2];
extern void (*hw_vbl_hook) (void);

/* athread.c */
void atari_pump (void);
extern void (*atari_pump_hook) (void);

/* atime.c */
void atari_idle (void);
unsigned long atari_ms (void);

/* agfx.c */
void atari_gfx_present (void);
void atari_prof_mark (void);
void atari_arena_begin (void);
void atari_arena_end (void);
void atari_arena_stop (void);
void atari_arena_release (void);
struct rect;
int atari_arena_bg (const struct rect *r, long key);
void atari_arena_bg_done (long key);
extern int atari_arena_hold;
/* stamps outside the arena are left out of the display list (process.c);
 * the window (in primitive coordinates) comes from the last arena
 * DrawBatch (frame.c) */
struct atari_cull { short x0, y0, x1, y1; char valid, arm; };
extern struct atari_cull atari_cull;
int atari_stamp_offscreen (const void *prim, unsigned short index);
/* battle stars (galaxy.c -> frame.c): per layer, the stars sorted by their
 * wrapped x and the projection last applied to the layer; DrawBatch draws
 * only the stars inside the arena instead of walking all 180 primitives
 * (whose positions are then not kept up to date, except each layer's
 * first one, which MoveGalaxy compares). */
struct atari_star { unsigned short u; short y; unsigned short prim, pad; };
struct atari_star_layer {
	const struct atari_star *s;	/* n stars, ascending u = x & xmask,
					 * then a u = $ffff sentinel */
	const short *raw;		/* the layer's POINTs (x, y), prim order */
	const unsigned char *bucket;	/* first star with u >= k << bshift */
	short n, xmask, h, offx, offy, r, bshift;
	char yok;			/* every raw y in [0, h) */
	long dx, dy;
	unsigned short prim0;
};
struct atari_starfield {
	char valid;
	void *base;			/* DisplayArray */
	unsigned short last;		/* last star primitive */
	struct atari_star_layer l[3];
	/* (stage 42) hyperspace: each star stamp has its own (animated)
	 * frame; margin[k] = how far any of layer k's frames reaches from
	 * its hot spot (the window is widened by it, astamp clips) */
	char mixed;
	short margin[3];
};
extern struct atari_starfield atari_stars;
void atari_stars_flush (void);

/* amain.c */
void atari_startup (void);
int atari_preflight (void);	/* (stage 55) 0: the machine can run it */
void atari_main_pump (void);
void atari_shutdown (void);
int atari_test_flag (const char *name);
long atari_heap_free (long *largest);
void atari_heap_log (const char *where);
void atari_heap_map (const char *where);
void atari_prof_mark2 (void);

#define ATARI_SCREEN_W 320
#define ATARI_SCREEN_H 240

#endif
