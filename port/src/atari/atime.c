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
/* atime.c - time base from the 200 Hz system timer ($4ba) */
#include "libs/timelib.h"
#include "atari.h"

static unsigned long t0;

void NativeInitTimeSystem (void) { t0 = hw_ticks (); }
void NativeUnInitTimeSystem (void) { }

/* ONE_SECOND = 840 = 4.2 per 5 ms tick */
TimeCount
NativeGetTimeCounter (void)
{
	/* (stage 21) the same tick as the last call: the same answer (the
	 * game polls the clock far more often than 200 times a second; each
	 * was a 32-bit divide) */
	static unsigned long last_t = ~0UL;
	static TimeCount last_r;
	unsigned long t = hw_ticks () - t0;
	if (t != last_t)
	{
		last_t = t;
		last_r = (TimeCount) ((t * 21) / 5);
	}
	return last_r;
}

unsigned long
atari_ms (void)
{
	return (hw_ticks () - t0) * 5;
}

/* Nothing to wait for but the next tick; keep it cheap. */
void
atari_idle (void)
{
}
