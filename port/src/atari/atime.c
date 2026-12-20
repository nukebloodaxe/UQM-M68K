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
static unsigned long last_t = ~0UL;	/* (NativeGetTimeCounter) */

void NativeInitTimeSystem (void) { t0 = hw_ticks (); last_t = ~0UL; }
void NativeUnInitTimeSystem (void) { }

/* ONE_SECOND = 840 = 4.2 per 5 ms tick */
static TimeCount last_r;
static unsigned short rem;

/* (stage 76) a new tick: carried on from the last answer and its
 * remainder (last_r * 5 + rem == last_t * 21) - a step of a few ticks is
 * a mulu and a divu, not __udivsi3's ~700 cycles; a long gap (or the
 * clock's start) the full divide */
static TimeCount __attribute__ ((noinline))
new_tick (unsigned long t)
{
	unsigned long d = t - last_t;
	if (last_t != ~0UL && d < 3000)
	{
		unsigned long a = (unsigned long) (unsigned short) d * 21u
				+ rem;	/* < 63005: one divu */
		unsigned short q, r;
		__asm__ ("divu.w #5,%0" : "+d" (a));
		q = (unsigned short) a;
		r = (unsigned short) (a >> 16);
		last_r += q;
		rem = r;
	}
	else
	{
		last_r = (TimeCount) ((t * 21) / 5);
		rem = (unsigned short) (t * 21 - (unsigned long) last_r * 5);
	}
	last_t = t;
	return last_r;
}

TimeCount
NativeGetTimeCounter (void)
{
	/* (stage 21) the same tick as the last call: the same answer (the
	 * game polls the clock far more often than 200 times a second; each
	 * was a 32-bit divide). (stage 77) That path without a call or a
	 * register save: $4ba read here (hw_ticks' own read), the new tick's
	 * work in new_tick - ~16 calls a conversation frame. */
	unsigned long t = *(volatile unsigned long *) 0x4baL - t0;
	if (t == last_t)
		return last_r;
	return new_tick (t);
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
