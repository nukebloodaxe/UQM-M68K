/* definitions needed in malloc.c and realloc.c */

#define MALLOC_DEBUG 0
#if MALLOC_DEBUG
#include <mint/arch/nf_ops.h>
#endif

struct mem_chunk
{
	unsigned long valid;
#define VAL_FREE  0xf4ee0abcL
#define VAL_ALLOC 0xa11c0abcL
#define VAL_SBRK  0xb04d0abcUL

	struct mem_chunk *next;
	struct mem_chunk *prev;
	unsigned long size;
	/* unsigned long alloc_size; */
};

#define MALLOC_ALIGNMENT 4
#define VAL_FAST  0xfa570abcL	/* (UQM port, stage 43) in a fast bin */
#define ALLOC_EXTRA ((sizeof(struct mem_chunk) + MALLOC_ALIGNMENT - 1) & ~(MALLOC_ALIGNMENT - 1))

#define SBRK_EXTRA ((sizeof(struct mem_chunk) + sizeof(size_t) + (MALLOC_ALIGNMENT - 1)) & ~(MALLOC_ALIGNMENT - 1))
#define SBRK_SIZE(ch) (*(size_t *)((char *)(ch) + sizeof(*(ch))))

/* linked list of free blocks */
extern struct mem_chunk _mchunk_free_list;
extern struct mem_chunk *_mchunk_hint;	/* free.c */

void __mallocChunkSize(size_t siz);

/* (UQM port, stage 39) size bins over the free blocks of MB_MIN bytes or
 * more: malloc's large requests (MB_MIN and up) look only at the bins of
 * their size and above instead of walking the whole address-ordered free
 * list (~100 blocks a call late in a session: ~14 % of a ship's load or
 * the outfit screen's start). The choice is the walk's: the smallest
 * block that fits, the lowest of equals. A block's bin links sit in its
 * first 8 bytes after the header (free blocks only); the list itself is
 * unchanged (coalescing, the small requests' walk from the top).
 * Every change of a free block's size or membership goes through
 * _mbin_del (before) and _mbin_add (after). The bins are kept only while
 * the free list is long (malloc.c: built from the list when a count every
 * 64 large requests finds more than 96 blocks, dropped under 16 big
 * ones): on a short list the walk is cheaper than keeping them. */
#define MB_MIN (ALLOC_EXTRA + 96 + 4)
#define MB_N 32
extern struct mem_chunk *_mchunk_bins[MB_N];
extern unsigned long _mchunk_bmap[(MB_N + 31) >> 5];	/* non-empty bins */
extern long _mchunk_nbig;	/* blocks in the bins */
extern int _mchunk_binson;	/* the bins are kept (a long free list) */
extern int __malloc_check;		/* nonzero: the walk too, compared */
extern long __malloc_check_bad, __malloc_check_n;
#define MB_NEXT(q) (((struct mem_chunk **) ((char *) (q) + ALLOC_EXTRA))[0])
#define MB_PREV(q) (((struct mem_chunk **) ((char *) (q) + ALLOC_EXTRA))[1])

extern const unsigned char _mlog2[256];	/* malloc.c: floor (log2 i) */
static inline __attribute__ ((always_inline)) int _mbin (unsigned long s)
{	/* one bin an octave: floor (log2 s) */
	if (s >> 16)
		return s >> 24 ? 24 + _mlog2[s >> 24] : 16 + _mlog2[s >> 16];
	return s >> 8 ? 8 + _mlog2[s >> 8] : _mlog2[s];
}

static inline __attribute__ ((always_inline)) void
_mbin_add (struct mem_chunk *q)
{
	if (_mchunk_binson && q->size >= MB_MIN)
	{
		int b = _mbin (q->size);
		struct mem_chunk **h = &_mchunk_bins[b];
		MB_NEXT (q) = *h;
		MB_PREV (q) = 0;
		if (*h)
			MB_PREV (*h) = q;
		else
			_mchunk_bmap[b >> 5] |= 1UL << (b & 31);
		*h = q;
		_mchunk_nbig++;
	}
}

static inline __attribute__ ((always_inline)) void
_mbin_del (struct mem_chunk *q)
{
	if (_mchunk_binson && q->size >= MB_MIN)
	{
		struct mem_chunk *n = MB_NEXT (q), *p = MB_PREV (q);
		if (p)
			MB_NEXT (p) = n;
		else
		{
			int b = _mbin (q->size);
			_mchunk_bins[b] = n;
			if (!n)
				_mchunk_bmap[b >> 5] &= ~(1UL << (b & 31));
		}
		if (n)
			MB_PREV (n) = p;
		_mchunk_nbig--;
	}
}

/* (UQM port, stage 43) fast bins: a freed chunk of FAST_LIM bytes or less
 * (header included) goes onto a LIFO list of its exact size instead of the
 * address-ordered free list, and malloc takes a chunk of that size from
 * there first - no walk in either (free's search for its place and the
 * small requests' walk from the top were ~1000-2700 cycles a call in a
 * late heap). The chunks stay allocated as far as the list is concerned
 * (never merged) until _mfast_flush gives them all back to free's slow
 * path: when malloc finds no block (before asking GEMDOS or squeezing).
 * At most FAST_CAP bytes are held; over that a free takes the slow path.
 * __malloc_nofast: none binned - the default: the pinned chunks cost the
 * heap its largest blocks (s08's battle start: 308 -> 206 KB, s11 202 ->
 * 183 KB) for ~2 % of a ship's load. amain.c clears it for FASTBIN.TST. */
#define FAST_LIM (ALLOC_EXTRA + 512)
#define FAST_CAP (48 * 1024L)
extern struct mem_chunk *_mfast[(FAST_LIM >> 2) + 1];
extern unsigned long _mfast_bytes;
extern int __malloc_nofast;
int _mfast_flush (void);
void _mfree_slow (struct mem_chunk *r);
