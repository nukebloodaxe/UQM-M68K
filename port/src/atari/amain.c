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
/* amain.c - TOS start-up and the main-thread pump */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <mint/osbind.h>
#include "libs/graphics/gfx_common.h"
#include "libs/inplib.h"
#include "uqm/starcon.h"
#include "atari/atari.h"
#include "libs/log.h"

extern void __mallocChunkSize (size_t);
static void *old_ssp;
long atari_t0;	/* $4ba at start: the heap lines give the time since */
static int started;

void
atari_shutdown (void)
{
	if (!started)
		return;
	started = 0;
	{
		extern int __malloc_check;
		extern long __malloc_check_bad, __malloc_check_n;
		if (__malloc_check)
			log_add (log_Info, "malloc: %ld large requests checked, %ld"
					" differ", __malloc_check_n, __malloc_check_bad);
	}
	{	/* (stage 17) the bottom border over the whole run */
		extern volatile long hw_tb_ok, hw_tb_late, hw_tb_smax, hw_tb_wrong,
				hw_tb_wlast, hw_tb_wtgt;
		log_add (log_Info, "border: %ld frames, %ld late, %ld with a target "
				"in another screen (last: counter %lx target %lx), largest "
				"slack %ld bytes", hw_tb_ok, hw_tb_late, hw_tb_wrong,
				hw_tb_wlast, hw_tb_wtgt, hw_tb_smax);
		{	/* (stage 20) where the switch itself landed */
			extern volatile short hw_tb_pmin, hw_tb_pmax;
			extern volatile long hw_tb_pslow, hw_tb_bhalt;
			extern volatile long hw_tb_rearm;
			log_add (log_Info, "border: switch %d-%d bytes past the sync "
					"point, %ld late by 24+ bytes; %ld with a blit halted "
					"around it; %ld early, counted again", hw_tb_pmin,
					hw_tb_pmax, hw_tb_pslow, hw_tb_bhalt, hw_tb_rearm);
		}
		{
			extern volatile long hw_vbl_lmax, hw_vbl_lwhen, hw_vbl_lcnt;
			log_add (log_Info, "vbl: latest %ld bytes into the display (%ld"
					" lines, at VBL %ld), %ld VBLs 8+ lines late",
					hw_vbl_lmax, hw_vbl_lmax / 160, hw_vbl_lwhen, hw_vbl_lcnt);
		}
		{	/* (stage 38) parked planar versions taken back (agfx.c) */
			extern long atari_park_hits, atari_park_puts;
			extern long atari_c2p1_n, atari_c2p1_bad;
			log_add (log_Info, "park: %ld planar versions parked, %ld taken back",
					atari_park_puts, atari_park_hits);
			log_add (log_Info, "c2p: %ld pictures in one call (%ld differ from"
					" the row loop: C2P1CHK.TST)", atari_c2p1_n, atari_c2p1_bad);
		}
		{	/* (stage 45) the status panel's snapshots (agfx.c) */
			extern long atari_snap_hits, atari_snap_checked, atari_snap_bad,
					atari_snap_takes;
			log_add (log_Info, "sis snapshot: %ld put back, %ld taken, %ld"
					" checked, %ld differ", atari_snap_hits, atari_snap_takes,
					atari_snap_checked, atari_snap_bad);
			{	/* (stage 53) DrawSISFrame's frame */
				extern long atari_fs_hits, atari_fs_takes, atari_fs_bad,
						atari_fs_checked;
				extern int atari_fs_rows (void);
				log_add (log_Info, "frame snapshot: %ld put back, %ld taken"
						" (%d distinct rows), %ld checked, %ld differ",
						atari_fs_hits, atari_fs_takes, atari_fs_rows (),
						atari_fs_checked, atari_fs_bad);
			}
		}
		{	/* (stage 38) raster band splits over the whole run */
			extern volatile long hw_cb_splits, hw_cb_late;
			log_add (log_Info, "bands: %ld splits, %ld late", hw_cb_splits,
					hw_cb_late);
		}
		{	/* (stage 19) what the VBL handler itself took at most */
			extern volatile long hw_vbl_smax, hw_vbl_swhen, hw_vbl_hmax,
					hw_vbl_hwhen;
			extern volatile long hw_flip_torn;
			log_add (log_Info, "vbl: longest sound fill %ld ms (at VBL %ld),"
					" longest hook %ld ms (at VBL %ld)", hw_vbl_smax * 5,
					hw_vbl_swhen, hw_vbl_hmax * 5, hw_vbl_hwhen);
			log_add (log_Info, "flip: %ld base writes split by a frame's end"
					" (counter set right)", hw_flip_torn);
		}
		if (hw_tb_late)
		{	/* (stage 18) the last late one: counter v target, a flip
			 * armed then, at which VBL */
			extern volatile long hw_tb_last, hw_tb_ltgt, hw_tb_larm,
					hw_tb_lvbl;
			log_add (log_Info, "border: last late at VBL %ld: counter %lx"
					" target %lx, flip armed %lx", hw_tb_lvbl, hw_tb_last,
					hw_tb_ltgt, hw_tb_larm);
		}
	}
	{	/* (stage 51) the draw memo (frame.c): captures not drawn, drawn
		 * whole, drawn in part (something drew over the panel), by
		 * changed boxes */
		extern long atari_memo_skips, atari_memo_draws, atari_memo_parts,
				atari_memo_moves;
		if (atari_memo_skips + atari_memo_draws)
			log_add (log_Info, "memo: %ld skipped, %ld drawn whole, %ld in"
					" part, %ld by changed boxes", atari_memo_skips,
					atari_memo_draws, atari_memo_parts, atari_memo_moves);
	}
	{ extern void asnd_exit (void); asnd_exit (); }
	hw_border (0);
	hw_exit ();
	if (old_ssp)
	{	/* (stage 51) back to user mode on THIS stack: TOS's Super (ssp)
		 * returns with the USP the start-up's Super (0L) left behind -
		 * the stack depth of atari_startup, not of exit ()'s handlers.
		 * Since stage 1 every quit's rts here popped a stray address
		 * (a bus error, TOS's bombs, Pterm (-1)) and the atexit
		 * handlers after this one (the log's) never ran. */
		register void *ssp __asm__ ("d3") = old_ssp;
		__asm__ volatile (
			"move.l %0,-(%%sp)\n\t"
			"move.w #32,-(%%sp)\n\t"
			"move.l %%sp,%%a0\n\t"
			"move.l %%a0,%%usp\n\t"
			"trap #1\n\t"
			"addq.l #6,%%sp"
			: : "d" (ssp) : "d0", "d1", "d2", "a0", "a1", "a2", "cc",
			"memory");
	}
	old_ssp = NULL;
}

void *atari_planet_pool;
long atari_planet_pool_size = 120 * 1024L;

/* memory ran out (libcmini malloc): drop what can be made again */
extern int (*__malloc_squeeze) (void);
static int
atari_squeeze (void)
{
	extern int ste_surf_squeeze (void);
	extern int atari_pre_squeeze (void);
	extern int ste_stars_squeeze (void);	/* (stage 29) solarsys.c */
	extern int atari_park_squeeze (void);	/* (stage 38) agfx.c */
	extern int ste_sb_release (void);	/* (stage 46) starbase.c */
	extern int ste_ip_release (void);	/* (stage 50) solarsys.c */
	return atari_park_squeeze () || ste_sb_release () || ste_ip_release ()
			|| ste_stars_squeeze ()
			|| ste_surf_squeeze () || atari_pre_squeeze ();
}

long atari_free_at_start;

void
atari_startup (void)
{
	long free_mem;
	/* one big arena for malloc: TOS 1.x can only track a few dozen
	 * Malloc blocks; keep 64 KB for GEMDOS buffers and the stack */
	{	/* (stage 39) MALLOCCHK.TST: malloc's size bins against the walk */
		extern int __malloc_check;
		__malloc_check = atari_flag_present ("MALLOCCHK.TST");
	}
	{	/* (stage 43) FASTBIN.TST: libcmini's fast bins on (off by
		 * default: they cost the heap its largest blocks, mallint.h) */
		extern int __malloc_nofast;
		__malloc_nofast = !atari_flag_present ("FASTBIN.TST");
	}
	{	/* (stage 46) NOBACKWALK.TST: free's search from the head when the
		 * hint lies above the block (tc/cmini free.c) */
		extern int __mfree_nobackwalk;
		__mfree_nobackwalk = atari_flag_present ("NOBACKWALK.TST");
	}
	free_mem = (long) Malloc (-1L);
	/* (stage 52) 60 KB, not 64: malloc rounds the chunk up to 8 KB, so
	 * what TOS keeps is 52-60 KB (the stack is in the program's own
	 * memory, _stksize) - stage 52's 5 KB of code had cost 8 KB of heap.
	 * The "start:" line in UQM.LOG gives both figures. */
	/* (stage 53) taken exactly now (tc/cmini malloc.c): TOS keeps 52 KB,
	 * the low end of stage 52's 52-60, and the program's size moves the
	 * heap byte for byte, with no 8 KB steps */
	if (free_mem > 128 * 1024L)
		__mallocChunkSize ((free_mem - 52 * 1024L) & -16L);
	atari_free_at_start = free_mem;	/* (stage 52: logged with the heap) */

	{	/* the planet views' big buffers (plangen.c ste_pool_alloc): taken
		 * now, while the heap is one block - by the time a planet is
		 * orbited it is fragmented (largest free block 34-104 KB) */
		extern void *atari_planet_pool;
		extern long atari_planet_pool_size;
		atari_planet_pool = malloc (atari_planet_pool_size);
		if (!atari_planet_pool)
			atari_planet_pool_size = 0;
	}
	__malloc_squeeze = atari_squeeze;
	old_ssp = (void *) Super (0L);
	atari_t0 = *(volatile long *) 0x4baL;
	hw_init ();
	started = 1;
	atexit (atari_shutdown);
}

void
atari_main_pump (void)
{
	TFB_ProcessEvents ();
	ProcessUtilityKeys ();
	TFB_FlushGraphics ();
	if (QuitPosted)
	{
		/* Ctrl+Alt+Undo: leave at once, restoring the machine */
		exit (0);
	}
}

/* heap state to UQM.LOG: free bytes, largest free block, block count
 * (libcmini keeps one address-ordered free list) */
struct mem_chunk { unsigned long valid; struct mem_chunk *next, *prev;
	unsigned long size; };
extern struct mem_chunk _mchunk_free_list;

long
atari_heap_free (long *largest)
{
	struct mem_chunk *q;
	long tot = 0, big = 0;
	for (q = _mchunk_free_list.next; q != &_mchunk_free_list; q = q->next)
		if (q->valid == 0xf4ee0abcL)
		{
			tot += q->size;
			if ((long) q->size > big)
				big = q->size;
		}
	if (largest)
		*largest = big;
	{	/* (stage 43) chunks held in malloc's fast bins are free too */
		extern unsigned long _mfast_bytes;
		tot += _mfast_bytes;
	}
	return tot;
}

extern long atari_free_at_start;

void __attribute__ ((optimize ("Os")))	/* (stage 52: size) */
atari_heap_log (const char *where)
{
	long big, tot = atari_heap_free (&big);
	long t = (*(volatile long *) 0x4baL - atari_t0) / 2;
	log_add (log_Info, "heap at %s: %ld KB free, largest block %ld KB (t %ld.%02ld s)",
			where, tot >> 10, big >> 10, t / 100, t % 100);
	if (!strcmp (where, "start"))
		log_add (log_Info, "start: TOS had %ld bytes free, the heap %ld"
				" (52 KB kept back)", atari_free_at_start, tot);
	{
		extern int atari_plnchk;
		extern long atari_plnchk_n, atari_plnchk_bad;
		if (atari_plnchk)
			log_add (log_Info, "PLN1 check: %ld images, %ld differ",
					atari_plnchk_n, atari_plnchk_bad);
	}
}

/* MEMMAP.TST: who holds the heap. Every allocated chunk carries its
 * caller's address (libcmini malloc, HMalloc); the chunks of an arena lie
 * end to end. Logs the 40 largest holders as text offsets
 * (tools/memmap.sh maps them to functions). */
void
atari_heap_map (const char *where)
{
	static struct { unsigned long tag; long bytes; long n; } t[400];
	struct mem_chunk *q;
	int i, k, nt = 0;
	long used = 0;
	extern void atari_startup (void);
	for (q = _mchunk_free_list.next; q != &_mchunk_free_list; q = q->next)
		if (q->valid == 0xb04d0abcUL)
		{
			char *p = (char *) q + 20, *end = p + *(unsigned long *) (q + 1);
			while (p < end)
			{
				struct mem_chunk *c = (struct mem_chunk *) p;
				if (c->size < 16)
					break;
				if (c->valid == 0xa11c0abcL)
				{
					unsigned long tag = (unsigned long) c->next;
					for (i = 0; i < nt && t[i].tag != tag; i++)
						;
					if (i == nt && nt < 399)
						nt++, t[i].tag = tag, t[i].bytes = 0, t[i].n = 0;
					t[i].bytes += c->size;
					t[i].n++;
					used += c->size;
				}
				p += c->size;
			}
		}
	log_add (log_Info, "heap map at %s: %ld KB in use, %d callers"
			" (ref atari_startup = %lx)", where, used >> 10, nt,
			(long) atari_startup);
	for (k = 0; k < 80; k++)
	{
		int best = -1;
		for (i = 0; i < nt; i++)
			if (t[i].bytes && (best < 0 || t[i].bytes > t[best].bytes))
				best = i;
		if (best < 0)
			break;
		log_add (log_Info, "  map %lx %ld bytes in %ld blocks", t[best].tag,
				t[best].bytes, t[best].n);
		t[best].bytes = 0;
	}
}

int atari_flag_present (const char *name);
/* Test hooks: a file of this name in the game folder triggers a one-shot
 * shortcut (used by the Hatari scripts). */
int
atari_test_flag (const char *name)
{
	static char used[16][16];
	int i;
	FILE *f;
	for (i = 0; i < 16; i++)
		if (!strcmp (used[i], name))
			return 0;
	if (!atari_flag_present (name))	/* (stage 49: the listed *.TST) */
		return 0;
	(void) f;
	for (i = 0; i < 16; i++)
		if (!used[i][0])
		{
			strncpy (used[i], name, 15);
			break;
		}
	return 1;
}

/* (stage 49) GEMDOS's 8.3 form of a name: upper case, the name part cut
 * to 8 characters, the extension to 3 (as Fopen would look it up) */
static void
flag_83 (const char *s, char *o)
{
	int n = 0, k;
	while (*s && *s != '.' && n < 8)
	{
		*o++ = (*s >= 'a' && *s <= 'z') ? *s - 32 : *s;
		s++, n++;
	}
	while (*s && *s != '.')
		s++;
	if (*s == '.')
	{
		*o++ = '.';
		s++;
		for (k = 0; k < 3 && *s; k++, s++)
			*o++ = (*s >= 'a' && *s <= 'z') ? *s - 32 : *s;
	}
	*o = 0;
}

/* a test hook's file exists (asked any number of times). (stage 49) The
 * *.TST files are listed once (Fsfirst / Fsnext) and asked from memory:
 * this was an Fopen and an Fclose at every call - many at each orbit,
 * conversation and screen, and on a real disk each is a trip through
 * GEMDOS's directory search (Hatari's GEMDOS drive answers them on the
 * host, so no profile showed them). Other names: GEMDOS as before. */
int
atari_flag_present (const char *name)
{
	static char tst[24][13];
	static int ntst = -1;
	const char *dot = strrchr (name, '.');
	if (dot && (dot[1] == 'T' || dot[1] == 't') && (dot[2] == 'S'
			|| dot[2] == 's') && (dot[3] == 'T' || dot[3] == 't') && !dot[4]
			&& !strchr (name, '\\') && !strchr (name, ':'))
	{
		char q[13];
		int i;
		if (ntst < 0)
		{
			_DTA dta, *old = Fgetdta ();
			Fsetdta (&dta);
			ntst = 0;
			if (Fsfirst ("*.TST", 0) == 0)
				do
				{
					if (ntst >= 24)
					{	/* (more than this: GEMDOS for every call) */
						ntst = 99;
						break;
					}
					flag_83 (dta.dta_name, tst[ntst++]);
				} while (Fsnext () == 0);
			Fsetdta (old);
		}
		if (ntst <= 24)
		{
			flag_83 (name, q);
			for (i = 0; i < ntst; i++)
				if (!strcmp (tst[i], q))
					return 1;
			return 0;
		}
	}
	{
		FILE *f = fopen (name, "rb");
		if (!f)
			return 0;
		fclose (f);
		return 1;
	}
}

/* any file matching a GEMDOS wildcard (e.g. "FRZ*.TST") */
int
atari_flag_glob (const char *pat)
{
	return Fsfirst (pat, 0) == 0;
}

/* (stage 31) a development run: a test hook (*.TST) or AUTOPLAY.TXT next to
 * the program (the sigil is shown only when this is 0). The CPU-only
 * self-tests (c2p, memcmp, square_root, the aligned blit, the sound mixer)
 * run only then: they check assembler against C references - nothing a real
 * machine could change - and cost ~1.2 s of every start. The BLiTTER's
 * self-test always runs. */
int
atari_dev_run (void)
{
	static int v = -1;
	if (v < 0)
		v = atari_flag_glob ("*.TST") || atari_flag_present ("AUTOPLAY.TXT");
	return v;
}

/* SELFTEST.TST: the long start-up self-tests (else short ones, ~1 s) */
int
atari_selftest_full (void)
{
	static int v = -1;
	if (v < 0)
		v = atari_flag_present ("SELFTEST.TST");
	return v;
}

/* empty: a breakpoint target for tools/prof.sh (BPOFF=atari_prof_mark) */
void __attribute__ ((noinline))
atari_prof_mark (void)
{
}

void __attribute__((noinline))
atari_prof_mark2 (void)
{
	__asm__ volatile ("");
}
