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
/* aautoplay.c - the STE side of autoplay (uqm/autoplay.c): screenshots.
 * "shot NAME" writes NAME.SHT (8.3: the first 8 characters): "UQMS",
 * 16 palette words (the hardware shadow: the top of the screen's colours;
 * raster bands are not saved), then the 240 displayed lines (38400 bytes,
 * planar) read from the video base registers. tools/autoplay/shot2png.py
 * makes a PNG. */
#include <stdio.h>
#include <string.h>
#include "uqm/autoplay.h"
#include "atari.h"

void
autoplay_platform_shot (const char *name)
{
	char fn[16];
	FILE *f;
	unsigned long base;
	strncpy (fn, name, 8);
	fn[8] = 0;
	strcat (fn, ".SHT");
	base = ((unsigned long) *(volatile unsigned char *) 0xffff8201 << 16)
			| ((unsigned long) *(volatile unsigned char *) 0xffff8203 << 8)
			| *(volatile unsigned char *) 0xffff820d;
	f = fopen (fn, "wb");
	if (!f)
		return;
	fwrite ("UQMS", 1, 4, f);
	fwrite (hw_pal_shadow, 2, 16, f);
	fwrite ((void *) base, 1, 38400, f);
	fclose (f);
}

#include "libs/graphics/drawable.h"
#include "libs/graphics/tfb_draw.h"
extern long atari_canvas_solid (TFB_Canvas canvas);

long
autoplay_platform_solid (void *frame)
{
	FRAME f = frame;
	if (!f || !f->image)
		return -1;
	return atari_canvas_solid (f->image->NormalImg);
}
