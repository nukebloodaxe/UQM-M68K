/*
 * free.c
 *
 *  Created on: 29.05.2013
 *      Author: mfro
 */

#include <stdlib.h>
#include <mint/osbind.h>
#include "mallint.h"

/* linked list of free blocks struct defined in lib.h */
struct mem_chunk _mchunk_free_list = { VAL_FREE, &_mchunk_free_list, &_mchunk_free_list, 0 };

/* (UQM port) a free block where the last free ended up: the next free's
 * search for its place starts there when it lies below the new block
 * (the walk from the list head was ~1 s of the start-up). Reset to the
 * head whenever malloc/realloc take the block off the list. */
struct mem_chunk *_mchunk_hint = &_mchunk_free_list;
int __mfree_nobackwalk;	/* (stage 46) amain.c: NOBACKWALK.TST */


struct mem_chunk *_mfast[(FAST_LIM >> 2) + 1];
unsigned long _mfast_bytes;
int __malloc_nofast = 1;	/* (off unless amain.c turns them on) */

/* every fast-binned chunk back to the free list (merged); the count */
int _mfast_flush (void)
{
	int k, n = 0;
	for (k = 0; k <= (FAST_LIM >> 2); k++)
	{
		struct mem_chunk *q = _mfast[k], *nx;
		_mfast[k] = 0;
		for (; q; q = nx)
		{
			nx = q->next;
			_mfree_slow (q);
			n++;
		}
	}
	_mfast_bytes = 0;
	return n;
}

void free(void *param)
{
	struct mem_chunk *r = (struct mem_chunk *) param;

#if MALLOC_DEBUG
	nf_debugprintf("free 0x%08lx\n", (unsigned long)r);
#endif
	/* free(NULL) should do nothing */
	if (r == NULL)
		return;

	/* move back to uncover the mem_chunk */
	r = (struct mem_chunk *)(((char *) r) - ALLOC_EXTRA);

	if (r->valid != VAL_ALLOC)
		return;

	if (r->size <= FAST_LIM && !__malloc_nofast
			&& _mfast_bytes + r->size <= FAST_CAP)
	{	/* (stage 43) */
		struct mem_chunk **h = &_mfast[r->size >> 2];
		r->valid = VAL_FAST;
		r->next = *h;
		*h = r;
		_mfast_bytes += r->size;
		return;
	}
	_mfree_slow (r);
}

/* a chunk (allocated or fast-binned) onto the address-ordered free list */
void _mfree_slow (struct mem_chunk *r)
{
	struct mem_chunk *head, *next, *prev;

	r->valid = VAL_FREE;

	/* stick it into free list, preserving ascending address order */
	head = &_mchunk_free_list;
	next = _mchunk_hint;
	if (next != head && next > r && !__mfree_nobackwalk)
	{	/* (UQM port, stage 46) the hint above the new block: back from it
		 * (the same place: the first free block above r) - a resource's
		 * frees go to both ends of the heap (two-ended malloc), so the
		 * hint was often above and the walk began at the head again
		 * (~55 steps a free, the starbase screen's 33 frames freed: 1M
		 * cycles). NOBACKWALK.TST: from the head. */
		struct mem_chunk *p = next->prev;
		while (p != head && p > r)
		{
			next = p;
			p = p->prev;
		}
	}
	else
	{
		next = (next != head && next < r) ? next->next : head->next;
		while (next != head && next < r)
			next = next->next;
	}

	r->next = next;
	r->prev = next->prev;
	r->prev->next = r;
	r->next->prev = r;
	/* merge after if possible */
	if ((struct mem_chunk *)(((char *) r) + r->size) == next && next->valid == VAL_FREE)
	{
		_mbin_del (next);
		r->size += next->size;
		r->next = next->next;
		next->next->prev = r;
	}

	/* merge before if possible, otherwise link it in */
	prev = r->prev;
	if (prev != head && prev->valid == VAL_FREE && (struct mem_chunk *)(((char *) (prev) + (prev)->size)) == r)
	{
		_mbin_del (prev);
		prev->size += r->size;
		prev->next = r->next;
		r->next->prev = prev;
		r = prev;
	}
	
	_mchunk_hint = r;
	prev = r->prev;
	if (prev != head && prev->valid == VAL_SBRK && SBRK_SIZE(prev) == r->size)
	{
		prev->prev->next = r->next;
		r->next->prev = prev->prev;
		_mchunk_hint = head;
		Mfree(prev);
	}
	else
		_mbin_add (r);	/* (stage 39) */
}
