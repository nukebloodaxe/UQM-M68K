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
/* asound.h - interface between the UQM sound layer and the DMA-sound kernel */
#ifndef ATARI_ASOUND_H_
#define ATARI_ASOUND_H_
#include "libs/sndlib.h"
void asnd_init (void);
void asnd_exit (void);
void asnd_play (int ch, const signed char *data, unsigned long len, unsigned long rate);
void asnd_stop (int ch);
int asnd_playing (int ch);
void asnd_volume (int ch, int vol);
void asnd_forget_data (const signed char *data, unsigned long len);
long asnd_tune_find (const char *path);
void asnd_poll (void);
void asnd_rate (unsigned long rate);
unsigned long asnd_get_rate (void);
int asnd_stereo (void);
signed char *asnd_fx_load_raw (const char *path, unsigned long *len);
void asnd_master (int step);
void asnd_fx_prepare (signed char **pd, unsigned long *pn);
int asnd_fx_mode (int positional);
void asnd_pan (int ch, int x);
void asnd_music_play (const unsigned char *mod, unsigned long len, int loop);
void asnd_music_stop (void);
int asnd_music_playing (void);
void asnd_music_pause (int on);
void asnd_music_volume (int vol);
void asnd_music_stop_if (TFB_SoundSample *s);
#endif
