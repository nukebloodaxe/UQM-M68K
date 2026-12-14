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
/* zrun.c - (stage 62, tools/icdrun.sh) an AUTO folder program, after the
 * hard disk driver's: C:\ the current folder, C:\UQM.PRG run */
#include <mint/osbind.h>
int
main (void)
{
	char m[] = "ZRUN: drive ?, C:\\UQM.PRG\r\n";
	Dsetdrv (2);
	Dsetpath ("\\");
	m[12] = 'A' + (char) Dgetdrv ();
	(void) Cconws (m);
	Pexec (0, "C:\\UQM.PRG", "\0", 0L);
	return 0;
}
