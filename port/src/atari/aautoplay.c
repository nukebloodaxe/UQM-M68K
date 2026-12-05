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

void __attribute__ ((optimize ("Os")))	/* (stage 52: size) */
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
	{	/* (stage 52) the raster bands' table that shows (or is about to):
		 * "BAND", u16 count, then per entry u16 line (0x8000: the plain
		 * palette from there on), 16 palette words - shot2png.py applies
		 * them line by line */
		extern void * volatile hw_cb_pend, * volatile hw_cb_active;
		const unsigned short *t = hw_cb_pend ? hw_cb_pend : hw_cb_active;
		if (t == (const unsigned short *) -1L)
			t = NULL;	/* (-1: going off) */
		if (t)
		{
			int k, cnt = t[0];
			const unsigned char *e = (const unsigned char *) (t + 1);
			fwrite ("BAND", 1, 4, f);
			fwrite (t, 2, 1, f);
			for (k = 0; k < cnt; k++, e += 40)
			{
				unsigned short ln = *(const unsigned short *) (e + 4);
				if (*(const unsigned long *) e & 0x80000000UL)
					ln |= 0x8000;
				fwrite (&ln, 2, 1, f);
				fwrite (e + 8, 2, 16, f);
			}
		}
	}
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
