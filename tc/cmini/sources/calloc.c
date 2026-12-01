/* from the TOS GCC library */
/* malloc, free, realloc: dynamic memory allocation */
/* 5/2/92 sb -- modified for Heat-n-Serve C to accomodate its 16-bit size_t */
/* 5/5/92 sb -- calloc() gets its own file to reduce library drag */

#include <stdlib.h>
#include <string.h>
#include "mallint.h"

#ifdef __GNUC__
#pragma GCC optimize("-O1")
#endif

void *calloc(size_t n, size_t sz)
{
	void *r;
	size_t total;

	/* (UQM port, stage 42) both under 64 K (always, in practice): one
	 * mulu.w, not __mulsi3 (~240 cycles; 723 callocs a ship's load) */
	if (!((n | sz) & 0xffff0000UL))
	{
		unsigned long t = (unsigned short) n;
		__asm__ ("mulu.w %1,%0" : "+d" (t) : "d" ((unsigned short) sz) : "cc");
		total = t;
	}
	else
		total = n * sz;

	r = malloc(total);
	if (r != NULL)
	{
		bzero(r, total);
		((struct mem_chunk *)((char *) r - ALLOC_EXTRA))->next =
				(struct mem_chunk *) __builtin_return_address (0);
	}

	return r;
}
