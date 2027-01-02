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
#include <mint/basepage.h>
#include <mint/sysvars.h>
#include "libs/graphics/gfx_common.h"
#include "libs/inplib.h"
#include "uqm/starcon.h"
#include "atari/atari.h"
#include "libs/log.h"

extern void __mallocChunkSize (size_t);
static void *old_ssp;
long atari_t0;	/* $4ba at start: the heap lines give the time since */
static int started;

/* (stage 55) the machine as the game found it, put back at the end */
static short old_rez = -1;	/* Getrez () when it was not low resolution */
static long old_mste = -1;	/* a Mega STE's speed / cache register */
int atari_safe_display;	/* (stage 57) Alternate held at start: 200 lines */
long atari_mch = -1;		/* the _MCH cookie (-1: no cookie jar) */
/* a fatal error's text (uqmlog.c) or a crash's: shown on the screen
 * after the machine is restored, so a player sees why the game ended */
char atari_fatal_msg[256];
extern long hw_mste_speed (long set);
extern void hw_crash_on (void), hw_crash_off (void);
static void restore_display (void);
int atari_dev_run (void);

/* (stage 60) the cookie jar's names and the boot drive, for UQM.LOG: a
 * hard disk driver or a resident program in a real machine's log */
static char cookie_names[200];
static int boot_dev;

static long
get_mch (void)
{	/* (supervisor, Supexec) the cookie jar at $5a0 */
	long *p = *(long **) 0x5a0L;
	int k = 0, i;
	atari_mch = -1;
	boot_dev = *(volatile short *) 0x446L;
	if (p)
		for (; p[0]; p += 2)
		{
			if (p[0] == 0x5f4d4348L)	/* '_MCH' */
				atari_mch = p[1];
			if (k < (int) sizeof cookie_names - 6)
			{
				if (k)
					cookie_names[k++] = ' ';
				for (i = 24; i >= 0; i -= 8)
				{
					char c = (char) (p[0] >> i);
					cookie_names[k++] = c >= 32 && c < 127 ? c : '?';
				}
			}
		}
	cookie_names[k] = 0;
	return 0;
}

/* (stage 60) the boot drive's AUTO programs (a disk cache, a driver) */
void atari_mfp_log (void);

static void
log_auto (void)
{
	char pat[16], b[160];
	int k = 0;
	_DTA *old = Fgetdta (), d;
	snprintf (pat, sizeof pat, "%c:\\AUTO\\*.PRG", 'A' + (boot_dev & 15));
	Fsetdta (&d);
	b[0] = 0;
	/* (a floppy boot drive: no - a disk access with no disk in it waits
	 * for TOS's "insert disk" alert, under the game's interrupts) */
	if ((boot_dev & 15) >= 2 && Fsfirst (pat, 0x27) == 0)
		do
		{
			int l = (int) strlen (d.dta_name);
			if (k + l + 2 >= (int) sizeof b)
				break;
			if (k)
				b[k++] = ' ';
			memcpy (b + k, d.dta_name, l + 1);
			k += l;
		} while (Fsnext () == 0);
	Fsetdta (old);
	log_add (log_Info, "machine: cookies %s; boot drive %c, AUTO: %s",
			cookie_names[0] ? cookie_names : "(none)", 'A' + (boot_dev & 15),
			b[0] ? b : "(none)");
}

/* (stage 66) the MFP's interrupts as TOS and the drivers left them: each
 * enabled channel and where its vector points (ROM, below the program - a
 * resident driver - or above), the timer and VBL hooks: DharkStar's late
 * band splits at IPL 3 in any code, with the game's own reads and no mask
 * held, point at another IPL 6 handler (a driver's HDC interrupt?) */
static unsigned char mfp_r[8];
static unsigned long mfp_v[16], mfp_etv, mfp_vbq[8];
static int mfp_nvbq;
static long
mfp_peek (void)
{
	volatile unsigned char *m = (volatile unsigned char *) 0xfffffa01L;
	int k;
	mfp_r[0] = m[0x02];	/* AER */
	mfp_r[1] = m[0x06];	/* IERA */
	mfp_r[2] = m[0x08];	/* IERB */
	mfp_r[3] = m[0x12];	/* IMRA */
	mfp_r[4] = m[0x14];	/* IMRB */
	mfp_r[5] = m[0x16];	/* VR */
	for (k = 0; k < 16; k++)
		mfp_v[k] = *(volatile unsigned long *) (long) (((mfp_r[5] & 0xf0)
				<< 2) + k * 4);
	mfp_etv = *(volatile unsigned long *) 0x400L;
	mfp_nvbq = *(volatile short *) 0x454L;
	{
		unsigned long *q = *(unsigned long **) 0x456L;
		for (k = 0; k < 8 && k < mfp_nvbq; k++)
			mfp_vbq[k] = q ? q[k] : 0;
	}
	return 0;
}

void
atari_mfp_log (void)
{
	static const char *nm[16] = { "GPIP0", "GPIP1", "GPIP2", "GPIP3 (BLiTTER)",
		"Timer D", "Timer C", "GPIP4 (ACIA)", "GPIP5 (FDC/HDC)", "Timer B",
		"TX error", "TX empty", "RX error", "RX full", "Timer A",
		"GPIP6", "GPIP7" };
	unsigned long lo = (unsigned long) _base->p_tbase;
	unsigned long hi = lo + _base->p_tlen;
	char b[600];
	int k, n = 0;
	Supexec (mfp_peek);
	for (k = 15; k >= 0; k--)
	{
		int on = k >= 8 ? (mfp_r[1] >> (k - 8)) & 1 : (mfp_r[2] >> k) & 1;
		unsigned long v = mfp_v[k];
		if (!on)
			continue;
		n += snprintf (b + n, sizeof b - n, " %s %06lx (%s)%s", nm[k], v,
				v >= 0xe00000 ? "ROM" : v >= lo && v < hi ? "the game"
				: v < lo ? "below the game" : "above the game",
				(k >= 8 ? (mfp_r[3] >> (k - 8)) & 1 : (mfp_r[4] >> k) & 1)
				? "" : " masked");
	}
	log_add (log_Info, "mfp: AER %02x VR %02x; enabled:%s", mfp_r[0],
			mfp_r[5], n ? b : " none");
	n = 0;
	for (k = 0; k < mfp_nvbq && k < 8; k++)
		if (mfp_vbq[k])
			n += snprintf (b + n, sizeof b - n, " %06lx", mfp_vbq[k]);
	log_add (log_Info, "mfp: etv_timer %06lx; VBL queue (%d slots):%s",
			mfp_etv, mfp_nvbq, n ? b : " empty");
}

/* (stage 55) the reason the game is about to stop, for the screen (the
 * first one set wins; a crash's replaces it) */
void
atari_set_fatal (const char *s)
{
	if (!atari_fatal_msg[0])
		snprintf (atari_fatal_msg, sizeof atari_fatal_msg, "%s", s);
}

/* messages before the game takes the machine: TOS's text screen, 38
 * columns a line (low resolution has 40) */
static void
pf_say (const char *s)
{
	Cconws ("\033E\033e\r\n UQM-M68K - The Ur-Quan Masters\r\n"
			" for the Atari STE\r\n\r\n");
	Cconws (s);
}

static void
pf_wait (void)
{
	Cconws ("\r\n Press a key.");
	while (Cconis ())
		(void) Cnecin ();
	(void) Cnecin ();
}

/* (stage 55) before anything touches the hardware: is this a machine the
 * game can run on? Returns 0 to go on. Each refusal says why on the
 * screen and waits for a key; UQM.LOG is not open yet. */
int
atari_preflight (void)
{
	long fh, free_mem;
	int any = atari_flag_present ("ANYMACH.TST");
	if (atari_flag_present ("MEDRES.TST") && Getrez () == 0)
		(void) Setscreen ((void *) -1L, (void *) -1L, 1);	/* (test:
				 * as if started from a medium resolution desktop) */
	if (Getrez () == 2 && !any)
	{
		pf_say (" This game needs a colour monitor\r\n"
				" (or a TV): it uses low resolution,\r\n"
				" which a monochrome monitor cannot\r\n"
				" show.\r\n");
		pf_wait ();
		return 1;
	}
	(void) Supexec (get_mch);
	/* STE (0x00010000) and Mega STE (0x00010010); an ST (no jar, or 0),
	 * TT (0x0002xxxx) or Falcon (0x0003xxxx) lacks the STE's video
	 * registers, DMA sound or the GLUE timing the border relies on */
	if (atari_mch != 0x00010000L && atari_mch != 0x00010010L && !any)
	{
		pf_say (" This game needs an Atari STE or\r\n"
				" Mega STE: it uses the STE's video,\r\n"
				" DMA sound and BLiTTER hardware.\r\n");
		pf_wait ();
		return 1;
	}
	fh = Fopen ("UQM.PAK", 0);
	if (fh < 0)
	{
		pf_say (" UQM.PAK was not found.\r\n\r\n"
				" Put UQM.PAK in the same folder as\r\n"
				" UQM.PRG and start UQM.PRG from that\r\n"
				" folder.\r\n");
		pf_wait ();
		return 1;
	}
	Fclose ((short) fh);
	/* memory: a 4 MB STE has ~2.7 MB free once the program is loaded
	 * (its code and BSS are ~1.4 MB); the game is tested with that. A
	 * 2 MB machine has ~0.6 MB: it would fail at once. (Stage 98: the
	 * warning from 2.42 MB down, was 2.5: a plain 4 MB STE with a hard disk
	 * driver has 2.52, and the program grows) */
	free_mem = (long) Malloc (-1L);
	if (free_mem < 1800000L)
	{
		char b[16];
		pf_say (" This game needs a 4 MB STE.\r\n\r\n"
				" Free memory now: ");
		ltoa (free_mem / 1024, b, 10);
		Cconws (b);
		Cconws (" KB.\r\n");
		pf_wait ();
		return 1;
	}
	if (free_mem < 2420000L && !atari_flag_present ("LOWMEM.TST"))
	{
		char b[16];
		int k;
		pf_say (" Less memory is free than the game\r\n"
				" was tested with (4 MB STE, about\r\n"
				" 2650 KB free). Free now: ");
		ltoa (free_mem / 1024, b, 10);
		Cconws (b);
		Cconws (" KB.\r\n\r\n"
				" Programs in the AUTO folder and\r\n"
				" desk accessories use memory; the\r\n"
				" game may run out later on.\r\n\r\n"
				" Esc: quit. Any other key: play.");
		while (Cconis ())
			(void) Cnecin ();
		k = (int) (Cnecin () & 0xff);
		if (k == 27)
			return 1;
	}
	/* (stage 57) Alternate held while the game starts: the safe display
	 * for this run (200 lines, no border trick, the desktop's rate) - for
	 * a monitor or scaler that cannot show the overscan picture, so the
	 * player can reach Setup -> Atari STE Options -> Display */
	if (Kbshift (-1) & 8)
		atari_safe_display = 1;
	/* low resolution: a colour desktop is often in medium (put back at
	 * the end, restore_display) */
	if (Getrez () != 0)
	{
		old_rez = Getrez ();
		(void) Setscreen ((void *) -1L, (void *) -1L, 0);
	}
	return 0;
}

/* (stage 55) a CPU exception (hw.s cr_*): the hardware is already put
 * back and interrupts are TOS's again; log the fault, keep its text for
 * the screen, quit through exit () (the log's and atari_shutdown's atexit
 * handlers). */
void
atari_crash (void)
{
	extern volatile short hw_crash_vec, hw_crash_sr;
	extern volatile long hw_crash_pc, hw_crash_addr, hw_crash_regs[16];
	static const char *const what[] = { "", "", "bus error",
			"address error", "illegal instruction", "division by zero",
			"", "", "privilege violation",
			"ended by hand (Control + Alt + Undo held)" };	/* (stage 98) */
	const char *w = (hw_crash_vec >= 2 && hw_crash_vec <= 9
			&& what[hw_crash_vec][0]) ? what[hw_crash_vec] : "exception";
	long tb = (long) _base->p_tbase;
	long pc = hw_crash_pc;
	int i;
	char *m = atari_fatal_msg;
	log_add (log_Fatal, "crash: %s at PC %06lx (text + %lx; ref atari_startup"
			" = %lx), SR %04x, access address %06lx", w, pc, pc - tb,
			(long) atari_startup, (unsigned short) hw_crash_sr,
			hw_crash_addr);
	for (i = 0; i < 16; i += 4)
		log_add (log_Fatal, "crash: %c%d-%d %08lx %08lx %08lx %08lx",
				i < 8 ? 'd' : 'a', i & 7, (i & 7) + 3, hw_crash_regs[i],
				hw_crash_regs[i + 1], hw_crash_regs[i + 2],
				hw_crash_regs[i + 3]);
	{	/* (stage 98) who called: the stack's words that point into the
		 * program, as offsets (tools/addr2sym.sh) */
		const unsigned long *q = (const unsigned long *)
				(hw_crash_regs[15] & ~1UL);
		const unsigned short *w2 = (const unsigned short *) q;
		char b[200];
		int n = 0, k;
		b[0] = 0;
		for (k = 0; k < 400 && n < 14 && (unsigned long) (w2 + k + 2)
				< 0x3f0000UL; k++)
		{
			unsigned long v = (unsigned long) w2[k] << 16 | w2[k + 1];
			if (v > (unsigned long) tb && v < (unsigned long) tb
					+ _base->p_tlen && !(v & 1))
			{
				snprintf (b + strlen (b), sizeof b - strlen (b), " %lx",
						v - tb);
				n++, k++;
			}
		}
		log_add (log_Fatal, "crash: the stack points into the text at%s", b);
	}
	/* (overrides a fatal text from before: this is what ended it) */
	snprintf (m, sizeof atari_fatal_msg, "The game stopped: %s\r\n"
			" at text + %lx. UQM.LOG (next to\r\n UQM.PRG) has the "
			"details - please\r\n send it with a bug report.", w, pc - tb);
	exit (3);
}

/* the screen as the game found it, and the reason it ended if it was not
 * the player's choice (user mode, the hardware already restored) */
static void
restore_display (void)
{
	if (atari_fatal_msg[0])
	{
		pf_say (" ");
		Cconws (atari_fatal_msg);
		Cconws ("\r\n");
		if (!atari_dev_run ())	/* (test runs: no one to press a key) */
			pf_wait ();
	}
	if (old_rez >= 0)
	{
		(void) Setscreen ((void *) -1L, (void *) -1L, old_rez);
		old_rez = -1;
	}
}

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
					"around it; %ld early, counted again", hw_tb_ok ? hw_tb_pmin
					: 0, hw_tb_pmax,	/* (stage 58: 32767 with no switch) */ hw_tb_pslow, hw_tb_bhalt, hw_tb_rearm);
		}
		{	/* (stage 82) the switches timed by Timer D */
			extern volatile long hw_bt_n, hw_bt_end, hw_bt_lt, hw_bt_arm;
			extern volatile unsigned char hw_bt_lmax;
			log_add (log_Info, "border: %ld switches timed by Timer D (an own"
					" read, a disk read, a slowed CPU, or %ld times after a"
					" lost or slow switch); %ld with the beam already at line"
					" 199's end, %ld with the first write 3+ ticks late, at"
					" most %u ticks (~13 cycles a tick)", hw_bt_n, hw_bt_arm,
					hw_bt_end, hw_bt_lt, (unsigned) hw_bt_lmax);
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
	{ extern void atari_video_total (void); atari_video_total (); }
	{ extern void asnd_exit (void); asnd_exit (); }
	{ extern void log_burst_end (void); log_burst_end (); }	/* (stage 95) */
	hw_border (0);
	hw_crash_off ();	/* (stage 55) TOS's exception vectors back */
	hw_exit ();
	if (old_mste >= 0)	/* (stage 55) a Mega STE's speed and cache */
		(void) hw_mste_speed (old_mste);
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
	restore_display ();	/* (stage 55) resolution; a fatal error's text */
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
	extern int asnd_ahead_drop (void);	/* (stage 87) asnd_dma.c */
	extern int auio_keep_drop (void);	/* (stage 92) auio.c */
	extern int asnd_tiles_drop (void);	/* (stage 92) asnd_dma.c */
	return asnd_ahead_drop () || auio_keep_drop () || atari_park_squeeze () || ste_sb_release () || ste_ip_release ()
			|| ste_stars_squeeze ()
			|| ste_surf_squeeze () || atari_pre_squeeze ()
			|| asnd_tiles_drop ();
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
	/* (stage 55) a Mega STE runs the game at 8 MHz with the cache off:
	 * the border and the band splits are counted in 8 MHz cycles */
	old_mste = hw_mste_speed (0);
	{ extern void atari_video_flags (void); atari_video_flags (); }
	hw_init ();
	{	/* (stage 77) lean interrupts (hw.s: TOS's Timer C work and its VBL
		 * routine but every 8th frame skipped - floppy polling with delay
		 * loops, key repeat, etv_timer, Dosound: none of them used) from
		 * the start, not only in the arena (stage 3): ~2.9 % of the CPU
		 * in a conversation. NOLEANALL.TST: the arena only, as before;
		 * NOLEAN.TST: never. */
		extern volatile unsigned char hw_lean;
		extern unsigned char atari_lean_all;
		atari_lean_all = !atari_flag_present ("NOLEANALL.TST")
				&& !atari_flag_present ("NOLEAN.TST");
		hw_lean = atari_lean_all;
	}
	{	/* (stage 78) NOAGSTATE.TST: getGameState in C (globdata.c) for
		 * every call, not agame.s's */
		extern char ags_off;
		ags_off = atari_flag_present ("NOAGSTATE.TST");
	}
	{	/* (stage 77) NOC2PUNI.TST: c2p_row_op's one-index groups the
		 * usual way too (astamp.s) */
		extern char c2p_nouni;
		c2p_nouni = atari_flag_present ("NOC2PUNI.TST");
	}
	hw_crash_on ();	/* (stage 55) a CPU exception restores the machine */
	started = 1;
	atexit (atari_shutdown);
}

void
atari_main_pump (void)
{
	{	/* (stage 55) CRASHT.TST: an address error ~300 pumps in (the
		 * crash handler's test: the machine restored, UQM.LOG's lines) */
		static int n;
		if (n >= 0 && ++n == 300)
		{
			n = -1;
			if (atari_flag_present ("CRASHT.TST"))
				__asm__ volatile ("move.l 1,%%d0" : : : "d0");	/* (gcc
						 * would read an odd address a byte at a time) */
		}
	}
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
	if (!strcmp (where, "start"))	/* (stage 55) */
		log_add (log_Info, "machine: _MCH %08lx (%s), TOS %x, Mega STE speed"
				" register %s, desktop resolution %d", atari_mch,
				atari_mch == 0x10010L ? "Mega STE" : atari_mch == 0x10000L
				? "STE" : "other", (unsigned) ((OSHEADER *) *(long *) 0x4f2L)
				->os_version, old_mste < 0 ? "none" : (old_mste & 3) == 3
				? "was 16 MHz + cache, set 8 MHz" : (old_mste & 2)
				? "was 16 MHz, set 8 MHz" : (old_mste & 1)
				? "was cache on, set off" : "was 8 MHz", old_rez < 0 ? 0
				: old_rez);	/* (stage 57: bit 0 = cache, bit 1 = 16 MHz,
				 * as HWCHECK found on a real Mega STE) */
	if (!strcmp (where, "start"))
	{
		log_auto ();
		atari_mfp_log ();	/* (stage 66) */
	}
	{ extern void atari_video_log (const char *); atari_video_log (where); }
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
