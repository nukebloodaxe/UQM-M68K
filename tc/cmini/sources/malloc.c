#include <stddef.h>	/* for size_t */
#include <stdlib.h>
#include <string.h>
#include <mint/osbind.h>
#include <errno.h>
#include "mallint.h"

/* CAUTION: use _mallocChunkSize() to tailor to your environment,
 *          do not make the default too large, as the compiler
 *          gets screwed on a 1M machine otherwise (stack/heap clash)
 */
/* minimum chunk to ask OS for */
static size_t MINHUNK =	8192L;	/* default */
static size_t MAXHUNK = 32 * 1024L; /* max. default */

#define MALLOC_SMALL 96

/* tune chunk size */
void __mallocChunkSize(size_t siz) { MAXHUNK = MINHUNK = siz; }

/* (UQM port) called when memory runs out: it may free caches (returns
 * nonzero if it did), then the allocation is tried once more */
int (*__malloc_squeeze)(void);


/* (UQM port, stage 25) the best fit's walk: the smallest free block of
 * n bytes or more, the lowest of equals, the first exact one at once -
 * the same block as before. The list head's size (0, never read) is a
 * sentinel while the walk runs, so the inner loop only compares sizes:
 * most free blocks are small pieces that a large request passes over. */
/* (UQM port, stage 33) the walk past blocks smaller than n, two links a
 * turn: ~42 cycles a block (the C loop was ~58). The list ends at the head,
 * whose size is ~0 while it runs. */
static inline struct mem_chunk *skip_lt_next (struct mem_chunk *q,
		unsigned long n)
{
	__asm__ (
	"1:	cmp.l 12(%0),%1\n"
	"	jls 2f\n"
	"	move.l 4(%0),%0\n"
	"	cmp.l 12(%0),%1\n"
	"	jls 2f\n"
	"	move.l 4(%0),%0\n"
	"	jra 1b\n"
	"2:\n"
	: "+a" (q) : "d" (n), "m" (*q) : "cc");
	return q;
}

static inline struct mem_chunk *skip_lt_prev (struct mem_chunk *q,
		unsigned long n)
{
	__asm__ (
	"1:	cmp.l 12(%0),%1\n"
	"	jls 2f\n"
	"	move.l 8(%0),%0\n"
	"	cmp.l 12(%0),%1\n"
	"	jls 2f\n"
	"	move.l 8(%0),%0\n"
	"	jra 1b\n"
	"2:\n"
	: "+a" (q) : "d" (n), "m" (*q) : "cc");
	return q;
}

/* (stage 33) past blocks that are no better than the best so far: size - n
 * (unsigned: a block under n is huge) at or above lim = best - n */
static inline struct mem_chunk *skip_nb_next (struct mem_chunk *q,
		unsigned long n, unsigned long lim)
{
	unsigned long t;
	__asm__ (
	"1:	move.l 12(%0),%1\n"
	"	sub.l %2,%1\n"
	"	cmp.l %3,%1\n"
	"	jcs 2f\n"
	"	move.l 4(%0),%0\n"
	"	move.l 12(%0),%1\n"
	"	sub.l %2,%1\n"
	"	cmp.l %3,%1\n"
	"	jcs 2f\n"
	"	move.l 4(%0),%0\n"
	"	jra 1b\n"
	"2:\n"
	: "+a" (q), "=&d" (t) : "d" (n), "d" (lim), "m" (*q) : "cc");
	return q;
}

static inline __attribute__ ((always_inline)) struct mem_chunk *
bestfit (struct mem_chunk *head, size_t n)
{
	struct mem_chunk *q = head->next, *best;
	unsigned long bs;
	head->size = ~0UL;
	for (;;)
	{	/* the first that fits */
		q = skip_lt_next (q, n);
		if (q == head)
		{
			head->size = 0;
			return head;
		}
		if (q->valid != VAL_SBRK)
			break;
		q = q->next;
	}
	best = q;
	bs = q->size;
	while (bs != n)
	{	/* a smaller one; the head (size bs - 1 now) ends the walk */
		head->size = bs - 1;
		q = skip_nb_next (q->next, n, bs - n);
		if (q == head)
			break;
		if (q->valid != VAL_SBRK)
		{
			best = q;
			bs = q->size;
		}
	}
	head->size = 0;
	return best;
}

/* (stage 51) the big blocks' list (mallint.h) */
struct mbig_head _mchunk_big = { { VAL_FREE, 0, 0, 0 }, MBIG, MBIG };
long _mchunk_nbig;
int __malloc_check;
long __malloc_check_bad, __malloc_check_n;

/* the walk's choice from the big blocks alone (n >= MB_MIN): the smallest
 * that fits, the lowest of equals, the first exact one at once. The
 * sentinel's size (0, never read otherwise) ends the walk past blocks too
 * small, as bestfit's head does: ~44 cycles a block passed */
static inline struct mem_chunk *bigfit (struct mem_chunk *head, size_t n)
{
	struct mem_chunk *q = MB_NEXT (MBIG), *best;
	unsigned long bs, t;
	__asm__ (	/* the first that fits (the sentinel's 0 never does) */
	"	cmp.l %0,%2\n"
	"	jeq 2f\n"
	"1:	cmp.l 12(%0),%1\n"
	"	jls 2f\n"
	"	move.l 16(%0),%0\n"
	"	cmp.l %0,%2\n"
	"	jne 1b\n"
	"2:\n"
	: "+a" (q) : "d" (n), "a" (MBIG) : "cc", "memory");
	if (q == MBIG)
		return head;
	best = q;
	bs = q->size;
	while (bs != n)
	{	/* a smaller one: size - n (unsigned) under bs - n */
		unsigned long lim = bs - n;
		__asm__ (
		"1:	move.l 16(%0),%0\n"
		"	cmp.l %0,%3\n"
		"	jeq 2f\n"
		"	move.l 12(%0),%1\n"
		"	sub.l %2,%1\n"
		"	cmp.l %4,%1\n"
		"	jcc 1b\n"
		"2:\n"
		: "+a" (q), "=&d" (t) : "d" (n), "a" (MBIG), "d" (lim)
		: "cc", "memory");
		if (q == MBIG)
			break;
		best = q;
		bs = q->size;
	}
	return best;
}

void *malloc(size_t n)
{
	struct mem_chunk *head, *q, *p, *s;
	size_t sz;
	int squeezed = 0;

#if MALLOC_DEBUG
	nf_debugprintf("malloc %lu -> ", n);
#endif
	/* add a mem_chunk to required size and round up */
	n = ALLOC_EXTRA + ((n + MALLOC_ALIGNMENT - 1) & ~(MALLOC_ALIGNMENT - 1));
	{
	size_t const sz0 = n;

	if (n <= FAST_LIM)
	{	/* (stage 43) a chunk of this size from its fast bin */
		struct mem_chunk **h = &_mfast[n >> 2];
		q = *h;
		if (q)
		{
			*h = q->next;
			_mfast_bytes -= q->size;
			q->valid = VAL_ALLOC;
			q->next = (struct mem_chunk *) __builtin_return_address (0);
			return (char *) q + ALLOC_EXTRA;
		}
	}

retry:
	/* (UQM port, stage 16) two ends, best fit: small blocks (strings,
	 * resource entries, list nodes - thousands, long-lived) come from the
	 * highest free block that fits, the others from the smallest one that
	 * fits (the lowest of equals). First fit left the heap in pieces:
	 * 384 KB free and no block of 36 KB. */
	head = &_mchunk_free_list;
	if (n <= ALLOC_EXTRA + MALLOC_SMALL)
	{	/* (stage 33: the walk in assembler, the head a sentinel) */
		q = head->prev;
		head->size = ~0UL;
		for (;;)
		{
			q = skip_lt_prev (q, n);
			if (q == head || q->valid != VAL_SBRK)
				break;
			q = q->prev;
		}
		head->size = 0;
	}
	else
	{
		if (__malloc_check)
		{	/* (MALLOCCHK.TST) the whole walk, compared */
			struct mem_chunk *w = bestfit (head, n);
			q = bigfit (head, n);
			__malloc_check_n++;
			if (q != w)
			{
				__malloc_check_bad++;
				q = w;
			}
		}
		else
			q = bigfit (head, n);
	}

	/* if not enough memory, get more from the system */
	if (q == head && _mfast_bytes)
	{	/* (stage 43) the fast bins' chunks merged back, then again */
		_mfast_flush ();
		goto retry;
	}
	if (q == head)
	{
		size_t const page_size = 8192;
		if ((n + SBRK_EXTRA) > MINHUNK)
		{
			sz = n;
			sz += SBRK_EXTRA;
		} else
		{
			sz = MINHUNK;
			if (MINHUNK < MAXHUNK)
				MINHUNK <<= 1;
		}

		/* (UQM-M68K stage 53) the first chunk, of the size the program
		 * set (__mallocChunkSize): taken exactly - rounded up to 8 KB, a
		 * few bytes more of program cost 8 KB of heap */
		if (sz == MAXHUNK)
			sz = (sz + 15) & -16L;
		else
			sz = (sz + page_size - 1) & -page_size;

		q = (struct mem_chunk *) Malloc(sz);
		if (q == NULL) /* can't alloc any more? */
		{
			if (!squeezed && __malloc_squeeze)
			{
				int (*f)(void) = __malloc_squeeze;
				squeezed = 1;
				__malloc_squeeze = 0;	/* (no recursion) */
				n = f ();
				__malloc_squeeze = f;
				if (n)
				{
					n = sz0;
					goto retry;
				}
			}
			errno = ENOMEM;
#if MALLOC_DEBUG
			nf_debugprintf("NULL\n");
#endif
			return NULL;
		}

		/* Note: q may be below the highest allocated chunk */
		p = head->next;
		while (p != head && q > p)
			p = p->next;
		
		q->size = SBRK_EXTRA;
		sz -= SBRK_EXTRA;
		q->valid = VAL_SBRK;
		SBRK_SIZE(q) = sz;
		q->next = s = (struct mem_chunk *) ((char *) q + SBRK_EXTRA);
		q->prev = p->prev;
		q->prev->next = q;
		q->next->prev = q;
		
		s->size = sz;
		s->valid = VAL_FREE;
		s->next = p;
		s->next->prev = s;
		_mbin_add (s);
		
		q = s;
	}

	if (q->size > (n + ALLOC_EXTRA))
	{
		/* split, leave part of free list (the bins: only if the rest
		 * belongs in another one) */
		if (q->size - n >= MB_MIN)
			q->size -= n;	/* (still big: in its place on the list) */
		else
		{
			_mbin_del (q);
			q->size -= n;
			_mbin_add (q);
		}
		q = (struct mem_chunk *)(((char *) q) + q->size);
		q->size = n;
		q->valid = VAL_ALLOC;
	} else
	{
		/* just unlink it */
		_mbin_del (q);
		if (q == _mchunk_hint)
			_mchunk_hint = head;
		q->next->prev = q->prev;
		q->prev->next = q->next;
		q->valid = VAL_ALLOC;
	}

	/* (UQM port) an allocated chunk's link fields are free: the caller's
	 * address goes there for the heap map (amain.c atari_heap_map) */
	q->next = (struct mem_chunk *) __builtin_return_address (0);

	/* hand back ptr to after chunk desc */
	s = (struct mem_chunk *)(((char *) q) + ALLOC_EXTRA);

#if MALLOC_DEBUG
	nf_debugprintf("0x%08lx\n", (unsigned long)s);
#endif
	return (void *) s;
	}
}
