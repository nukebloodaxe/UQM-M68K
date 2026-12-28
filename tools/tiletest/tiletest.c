/*
 * UQM-M68K - The Ur-Quan Masters for the Atari STE
 * Copyright (C) 2026 Nuke Bloodaxe
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
/* tiletest.c - (stage 92, run.sh) TILES.BIN through atile.s into OUT.BIN
 * (odd-sized pieces), then N samples flat out for the time */
#include <mint/osbind.h>
#include <stdio.h>
extern long atile_init (unsigned char **c);
extern void atile_mix (signed char *d, long n), atile_mixh (signed char *d, long n);
static unsigned char *ch[32];
static signed char o[65536];
#define HZ (*(volatile long *) 0x4ba)
int
main (void)
{
	long f, n = 0, i, t, half, tot = 0, want, r = 7;
	char b[120];
	Super (0L);
	f = Fopen ("TILES.BIN", 0);
	for (i = 0; i < 32; i++)
	{
		ch[i] = (unsigned char *) Malloc (32768L);
		if ((n = Fread ((short) f, 32768L, ch[i])) <= 0)
			break;
		tot += n;
	}
	Fclose ((short) f);
	half = !*(short *) (ch[0] + 4);
	f = Fcreate ("OUT.BIN", 0);
	if (atile_init (ch) != 1)
		Cconws ("## not tiles\r\n");
	want = 12517L * 25;
	for (n = 0; n < want; n += i)
	{
		r = (r * 75 + 74) % 65537;
		i = 8 + (r & 0x7f8);
		if (half)
			atile_mixh (o, i);
		else
			atile_mix (o, i);
		Fwrite ((short) f, i, o);
	}
	Fclose ((short) f);
	atile_init (ch);
	t = HZ;
	for (n = 0; n < 12517L * 60; n += 2048)
		if (half)
			atile_mixh (o, 2048L);
		else
			atile_mix (o, 2048L);
	t = HZ - t;
	sprintf (b, "## %ld bytes of tiles, %s: 60 s in %ld ms = %ld.%02ld %% of the CPU\r\n", tot,
			half ? "6258 Hz twice" : "12517 Hz", t * 5, t * 5 / 600, t * 5 % 600 / 6);
	Cconws (b);
	Cconws ("## END\r\n");
	for (;;)
		Vsync ();
}
