/* Atari STE port (UQM-M68K): changed 2026 by Nuke Bloodaxe; see the git history. */
//Copyright Paul Reiche, Fred Ford. 1992-2002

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

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "libs/memlib.h"
#include "libs/log.h"
#include "libs/misc.h"


#ifdef __ATARI__
/* heap map: tag the block with our caller (see amain.c atari_heap_map) */
#define MEM_TAG(p) do { if (p) ((void **) (p))[-3] = \
		__builtin_return_address (0); } while (0)
#else
#define MEM_TAG(p)
#endif

bool
mem_init (void)
{	// This is a stub
	return true;
}

bool
mem_uninit (void)
{	// This is a stub
	return true;
}

void *
HMalloc (size_t size)
{
	void *p = malloc (size);
	if (p == NULL && size > 0)
	{
#ifdef __ATARI__
		{	extern void atari_heap_log (const char *);
			extern void atari_heap_map (const char *);
			log_add (log_Fatal, "HMalloc(%lu) FATAL: out of memory, called"
					" from %lx", (unsigned long) size,
					(unsigned long) __builtin_return_address (0));
			atari_heap_log ("out of memory");
			atari_heap_map ("out of memory");
		}
#else
		log_add (log_Fatal, "HMalloc() FATAL: out of memory.");
#endif
		fflush (stderr);
		explode ();
	}
	MEM_TAG (p);

	return p;
}

void
HFree (void *p)
{
	free (p);
}

void *
HCalloc (size_t size)
{
	void *p;

	p = HMalloc (size);
	memset (p, 0, size);
	MEM_TAG (p);

	return p;
}

void *
HRealloc (void *p, size_t size)
{
	p = realloc (p, size);
	if (p == NULL && size > 0)
	{
#ifdef __ATARI__
		{	extern void atari_heap_log (const char *);
			extern void atari_heap_map (const char *);
			log_add (log_Fatal, "HRealloc(%lu) FATAL: out of memory, called"
					" from %lx", (unsigned long) size,
					(unsigned long) __builtin_return_address (0));
			atari_heap_log ("out of memory");
			atari_heap_map ("out of memory");
		}
#else
		log_add (log_Fatal, "HRealloc() FATAL: out of memory.");
#endif
		fflush (stderr);
		explode ();
	}
	MEM_TAG (p);

	return p;
}

