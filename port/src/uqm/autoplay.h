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
/* autoplay.h - scripted play for logic tests (Atari STE port + Linux oracle)
 *
 * The same file is compiled into the STE build and into the oracle (UQM
 * 0.8.0 on Linux with this commit): a script drives the virtual controls,
 * time can be virtual (advanced only by the game's own sleeps), the random
 * seed is fixed, music "playing" follows the virtual clock, and state dumps
 * are written as text so the two builds can be compared line by line.
 * See autoplay.c for the script language.
 */
#ifndef UQM_AUTOPLAY_H_
#define UQM_AUTOPLAY_H_

#include "libs/compiler.h"
#include "libs/timelib.h"

extern int autoplay_on;		/* a script is loaded and running */
extern int autoplay_real;	/* (stage 98) the real controls for now */
void autoplay_sel (const char *menu, int state);
extern int autoplay_vtime;	/* virtual time on */
extern int autoplay_wanted;	/* 1 until the script was looked for, then autoplay_on */

void autoplay_input (void);		/* UpdateInputState: drives the controls */
void autoplay_func (void *fn);		/* DoInput: the input function about to run */
void autoplay_name (void *fn, const char *name);	/* names of input functions */
#define AP_NAME(f) autoplay_name ((void *) (f), #f)
void autoplay_mark (const char *name);
void autoplay_displist (void);
void autoplay_freeprim (void *element, void *caller);	/* FreeElement */	/* RedrawQueue, before DrawBatch */	/* a named state outside DoInput */
TimeCount autoplay_time (TimeCount real);	/* GetTimeCounter */
int autoplay_sleep (TimeCount until);	/* SleepThreadUntil: 1 = done (virtual) */
void autoplay_taskswitch (void);
int autoplay_seed (DWORD *seed);	/* SeedRandomNumbers: 1 = use *seed */
#define AUTOPLAY_VCLOCK0 1000000UL	/* vtime's start: fixed on both builds */
#define AUTOPLAY_IPGO_OUT (-99)	/* ipgo out: autoplay_ip_steer target */
#define AUTOPLAY_IPGO_SHIP (-98)	/* ipgo ship: the first group in view */

/* music: PLRPlaying follows the virtual clock */
void autoplay_music_loaded (void *ref, const char *path);
void autoplay_music_play (void *ref, int continuous);
void autoplay_music_stop (void);
int autoplay_music_playing (void *ref, int real);

/* platform side: screenshot (may do nothing), exit */
void autoplay_platform_shot (const char *name);
long autoplay_platform_solid (void *frame);	/* collidable pixels */

#endif
