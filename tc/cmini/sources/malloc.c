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

/* (stage 39) the bins' choice: the smallest block of n or more, the lowest
 * of equals - the walk's (MALLOCCHK.TST: both, compared, the walk's used) */
struct mem_chunk *_mchunk_bins[MB_N];
#define L4(n) n, n, n, n
#define L8(n) L4 (n), L4 (n)
#define L16(n) L8 (n), L8 (n)
#define L32(n) L16 (n), L16 (n)
const unsigned char _mlog2[256] = { 0, 0, 1, 1, L4 (2), L8 (3), L16 (4),
		L32 (5), L32 (6), L32 (6), L32 (7), L32 (7), L32 (7), L32 (7) };
int __malloc_check;
long __malloc_check_bad, __malloc_check_n;

unsigned long _mchunk_bmap[(MB_N + 31) >> 5];
long _mchunk_nbig;
int _mchunk_binson;
static int mb_count;

/* the bins from the free list as it stands */
static void bins_build (struct mem_chunk *head)
{
	struct mem_chunk *q;
	memset (_mchunk_bins, 0, sizeof _mchunk_bins);
	memset (_mchunk_bmap, 0, sizeof _mchunk_bmap);
	_mchunk_nbig = 0;
	_mchunk_binson = 1;
	for (q = head->next; q != head; q = q->next)
		if (q->valid == VAL_FREE)
			_mbin_add (q);
}

/* more than lim blocks on the free list? */
static int list_longer (struct mem_chunk *head, int lim)
{
	struct mem_chunk *q;
	for (q = head->next; q != head; q = q->next)
		if (--lim < 0)
			return 1;
	return 0;
}

/* the lowest set bit of a nonzero byte */
static const unsigned char mlow[256] = {
	0, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	5, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	6, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	5, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	7, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	5, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	6, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	5, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0,
	4, 0, 1, 0, 2, 0, 1, 0, 3, 0, 1, 0, 2, 0, 1, 0 };

#define MB_ON 96	/* free blocks: the bins built */
#define MB_OFF 16	/* big ones in them: dropped */
static struct mem_chunk *binfit (struct mem_chunk *head, size_t n)
{
	int b = _mbin (n), k;
	struct mem_chunk *q, *best = 0;
	unsigned long w;
	for (q = _mchunk_bins[b]; q; q = MB_NEXT (q))
		if (q->size >= n && (!best || q->size < best->size
				|| (q->size == best->size && q < best)))
			best = q;
	if (best)
		return best;
	/* the next non-empty bin: every block there is larger than n */
	b++;
	for (k = b >> 5; k < ((MB_N + 31) >> 5); k++, b = k << 5)
	{
		w = _mchunk_bmap[k] & (~0UL << (b & 31));
		if (w)
		{
			b = k << 5;
			if (!(w & 0xffff))
			{
				w >>= 16;
				b += 16;
			}
			if (!(w & 0xff))
			{
				w >>= 8;
				b += 8;
			}
			b += mlow[w & 0xff];
			for (q = _mchunk_bins[b]; q; q = MB_NEXT (q))
				if (!best || q->size < best->size
						|| (q->size == best->size && q < best))
					best = q;
			return best;
		}
	}
	return head;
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
		if (_mchunk_binson && _mchunk_nbig < MB_OFF)
			_mchunk_binson = 0;	/* (a short list again: the walk) */
		else if (!_mchunk_binson && ++mb_count >= 64)
		{
			mb_count = 0;
			if (list_longer (head, MB_ON))
				bins_build (head);
		}
		if (!_mchunk_binson)
			q = bestfit (head, n);
		else if (__malloc_check)
		{
			struct mem_chunk *w = bestfit (head, n);
			q = binfit (head, n);
			__malloc_check_n++;
			if (q != w)
			{
				__malloc_check_bad++;
				q = w;
			}
		}
		else
			q = binfit (head, n);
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
		if (!_mchunk_binson || (q->size >= MB_MIN && q->size - n >= MB_MIN
				&& _mbin (q->size) == _mbin (q->size - n)))
			q->size -= n;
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
