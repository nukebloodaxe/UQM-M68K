/* Atari STE port (UQM-M68K): changed 2026 by Nuke Bloodaxe; see the git history. */
/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

/* By Serge van den Boom, 2002-09-12
 */

#include <stdio.h>
#include "libs/timelib.h"
#include "timecommon.h"
#include "uqm/autoplay.h"

void
InitTimeSystem (void)
{
	NativeInitTimeSystem ();
}

void
UnInitTimeSystem (void)
{
	NativeUnInitTimeSystem ();
}

TimeCount
GetTimeCounter (void)
{
	if (autoplay_vtime)	/* (a flag test: GetTimeCounter is called often) */
		return autoplay_time (NativeGetTimeCounter ());
	return NativeGetTimeCounter ();
}

