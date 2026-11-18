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
/* apal.c - default 16-colour palette (stage 1: hand-picked for UQM's
 * UI and melee; tools/mkpal.py will replace it with fitted palettes) */
#include "atari/agfx.h"
static const Color def_pal[16] = {
	{0x00,0x00,0x00,0xff}, {0xff,0xff,0xff,0xff}, {0x88,0x88,0x88,0xff}, {0x44,0x44,0x44,0xff},
	{0xcc,0x00,0x00,0xff}, {0xff,0x88,0x00,0xff}, {0xff,0xff,0x00,0xff}, {0x00,0xcc,0x00,0xff},
	{0x00,0x66,0x00,0xff}, {0x00,0x00,0xcc,0xff}, {0x44,0x88,0xff,0xff}, {0x00,0xcc,0xcc,0xff},
	{0xcc,0x00,0xcc,0xff}, {0x88,0x44,0x00,0xff}, {0xcc,0xcc,0xcc,0xff}, {0x66,0x00,0x00,0xff},
};
void atari_set_default_palette (void) { atari_set_palette (def_pal); }
const Color *atari_def_pal (void) { return def_pal; }
