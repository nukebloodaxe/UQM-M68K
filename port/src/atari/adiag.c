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

/* adiag.c - (stage 57) display diagnostics for real hardware.
 *
 * Players with real STEs and Mega STEs reported unstable pictures, streaks
 * and black screens that Hatari and Steem never show. The CPU cannot see
 * the monitor, but it can see everything the machine itself does to the
 * picture; hw.s counts it every frame:
 *   - whether the bottom border really opened (a Timer B check 39 display
 *     lines below line 199: those lines exist only if it did), and whether
 *     those lines were 160 bytes long;
 *   - each frame's length, timed by the MFP's Timer A (a 50 Hz frame is
 *     246 ticks, a 60 Hz one 205): a frame of another length is what makes
 *     a monitor roll or a scaler blank while it syncs again;
 *   - the video registers (resolution, rate, line offset, fine scroll)
 *     changed behind the game's back (an accessory, a driver);
 *   - how late the border's and the bands' Timer B interrupts arrived, and
 *     whether a disk read was running then (a hard disk driver holds the
 *     interrupt mask).
 * Lines in UQM.LOG ("video:") at start, at each screen change where
 * something went wrong or a minute has passed (so a reset does not lose
 * them: TOS writes each line at once), at Alt+Help (the player's mark: "it
 * looked wrong just now") and at the end. README.TXT asks testers for the
 * log; HANDOFF "Reading a real machine's UQM.LOG" explains each figure.
 */

#include <string.h>
#include <stdio.h>
#include <mint/osbind.h>
#include <mint/basepage.h>
#include "libs/log.h"

extern volatile long hw_vbl_count;
extern volatile long hw_tb_ok, hw_tb_late, hw_tb_wrong, hw_tb_rearm;
extern volatile long hw_tb_sh[3], hw_tb_lrd, hw_tb_lnrd;
extern volatile short hw_tb_pmin, hw_tb_pmax;
extern volatile long hw_tb_pslow;
extern volatile long hw_bc_ok, hw_bc_late, hw_bc_odd, hw_bc_oddv, hw_bc_oddw,
		hw_bc_miss, hw_bc_mfirst, hw_bc_mlast, hw_bc_skip, hw_bc_dmax;
extern volatile long hw_fp_ok, hw_fp_short, hw_fp_long, hw_fp_ring[16];
extern volatile short hw_fp_min, hw_fp_max, hw_fp_exp;
extern volatile unsigned char hw_fp_ri, hw_fp_off, hw_bc_off, hw_cb_nowait,
		hw_cb_nochain,	/* (stage 71) */
		hw_nopoll_acia;	/* (stage 72) */
extern unsigned short cb_chain_mg;	/* (stage 72) */
extern volatile long hw_rw_res, hw_rw_sync, hw_rw_lw, hw_rw_hs, hw_rw_when;
extern volatile unsigned short hw_rw_last;
extern volatile long hw_cb_splits, hw_cb_late, hw_cb_lrd, hw_cb_lwhen,
		hw_cb_tmo;
extern volatile unsigned short hw_cb_lmax;
extern volatile long hw_vbl_lmax, hw_vbl_lwhen, hw_vbl_lcnt;
extern volatile unsigned char hw_old_sync, hw_hz60, hw_200, hw_border_on;
extern volatile short hw_vis_lines;
extern volatile long hw_flip_torn;
extern long atari_t0;
extern long atari_mch;
extern int atari_blitter;
extern int atari_lines200, atari_hz60, atari_safe_display;
extern int atari_flag_present (const char *);

static void cb_lhist_log (void);

/* the counters at the last line written: a line gives what changed */
static struct
{
	long vbl, t, tb_ok, tb_late, tb_wrong, bc_ok, bc_late, bc_odd, bc_miss,
			bc_skip, fp_ok, fp_short, fp_long, rw, cb_splits, cb_late,
			cb_lrd, tb_lrd, sh2, vlcnt, bt_n, bt_arm, bc_miss2;
	int marks;
} last;

static long
secs (void)
{
	return (*(volatile long *) 0x4baL - atari_t0) / 200;
}

static long
rw_total (void)
{
	return hw_rw_res + hw_rw_sync + hw_rw_lw + hw_rw_hs;
}

/* (once, at start) what the machine and the desktop were, and what the
 * game shows */
void
atari_video_start (void)
{
	typedef struct { unsigned short os_entry, os_version; long reseth,
			os_beg, os_end, os_rsv1, os_magic; long os_date;
			unsigned short os_conf, os_dosdate; } OSH;
	OSH *os = *(OSH **) 0x4f2L;
	os = (OSH *) os->os_beg;
	log_add (log_Info, "video: desktop at %d Hz (%s), TOS %x %s country %d;"
			" the game shows %d Hz, %d lines%s%s", (hw_old_sync & 2) ? 50 : 60,
			(hw_old_sync & 1) ? "external sync" : "internal sync",
			(unsigned) os->os_version, (os->os_conf & 1) ? "PAL" : "NTSC",
			os->os_conf >> 1, hw_hz60 ? 60 : 50, hw_vis_lines,
			hw_200 ? " (no overscan: the bottom border is not opened)"
			: " (the bottom border opened every frame)",
			atari_safe_display ? "; Alternate held at start: safe display" : "");
	{
		extern volatile short hw_bsh;
		if (hw_bsh)
			log_add (log_Info, "video: the border switch shifted %d x 2"
					" cycles (UQM.CFG atari_border_shift)", hw_bsh);
	}
	log_add (log_Info, "video: checks on - the border's lines below 199%s,"
			" each frame's length%s (Timer A), the video registers; Alt+Help"
			" writes a mark here", hw_bc_off ? " (off: NOBCHK.TST)" : "",
			hw_fp_off ? " (off: NOFPCHK.TST)" : "");
	last.vbl = hw_vbl_count;
	last.t = secs ();
}

/* (stage 63) the code the late band splits interrupted (hw.s's ring of the
 * stacked PCs and SRs): the ones since the last call, PC and the IPL the
 * code ran at - a PC right after a held mask points at the code that held
 * it. UQM.PRG.map names them (tools/addr2sym.sh). */
void
atari_cb_lpc_log (const char *where)
{
	extern volatile unsigned long hw_cb_lpc[32];
	extern volatile unsigned short hw_cb_lsr[32];
	extern volatile unsigned short hw_cb_lpi;
	extern volatile unsigned short hw_cb_lby[32];	/* (stage 67) */
	extern volatile unsigned char hw_cb_lfl[32];
	static unsigned short done;
	char b[1200];
	unsigned short end = hw_cb_lpi, i;
	int n = 0;
	long text = (long) _base->p_tbase;
	if (end == done)
		return;
	i = (unsigned short) (end - done) > 32 ? end - 32 : done;
	for (; i != end && n < 1100; i++)
		n += sprintf (b + n, " %lx/%d/%u%s%s%s", hw_cb_lpc[i & 31] - text,
				(hw_cb_lsr[i & 31] >> 8) & 7, hw_cb_lby[i & 31],
				hw_cb_lfl[i & 31] & 1 ? "o" : "", hw_cb_lfl[i & 31] & 2
				? "d" : "", hw_cb_lfl[i & 31] & 4 ? "b" : "");
	b[n] = 0;
	log_add (log_Info, "bands: late splits at %s interrupted (text offset /"
			" IPL / bytes late, o own read d driver read b BLiTTER; last %u):%s", where, (unsigned) (end - done) > 32 ? 32
			: (unsigned) (end - done), b);
	done = end;
}

/* one line of what happened since the last one; quiet when all was well
 * unless a minute has passed or force */
static void
video_line (const char *where, int force)
{
	long t = secs (), frames = hw_vbl_count - last.vbl;
	long bmiss = hw_bc_miss - last.bc_miss, bodd = hw_bc_odd - last.bc_odd;
	long fbad = (hw_fp_short - last.fp_short) + (hw_fp_long - last.fp_long);
	long tlate = hw_tb_late - last.tb_late, tw = hw_tb_wrong - last.tb_wrong;
	long rw = rw_total () - last.rw, cl = hw_cb_late - last.cb_late;
	long vl = hw_vbl_lcnt - last.vlcnt;
	int bad = bmiss || bodd || fbad || tlate || tw || rw || cl || vl;
	if (!force && !bad && t - last.t < 60)
		return;
	if (!frames && !force)
		return;
	log_add (log_Info, "video at %s (t %ld s, VBL %ld): %ld frames; border"
			" opened %ld, NOT %ld, odd %ld, unchecked %ld, Timer B late %ld"
			" (%ld in a disk read), other screen %ld; frame length off %ld"
			" (short %ld, long %ld); registers changed %ld; band splits %ld,"
			" late %ld (%ld in a disk read); VBLs 8+ lines late %ld",
			where, t, hw_vbl_count, frames,
			(hw_bc_ok + hw_bc_late) - (last.bc_ok + last.bc_late), bmiss,
			bodd, hw_bc_skip - last.bc_skip, tlate, hw_tb_lrd - last.tb_lrd,
			tw, fbad, hw_fp_short - last.fp_short,
			hw_fp_long - last.fp_long, rw, hw_cb_splits - last.cb_splits,
			cl, hw_cb_lrd - last.cb_lrd, vl);
	if (cl)
		atari_cb_lpc_log (where);
	{	/* (stage 82) the border switches timed by Timer D (a DMA or a
		 * slowed CPU), and lost borders that turned it on */
		extern volatile long hw_bt_n, hw_bt_arm;
		if (hw_bt_n != last.bt_n)
			log_add (log_Info, "border at %s: %ld switches timed by Timer"
					" D (DMA / slow CPU), turned on %ld times by a lost or"
					" slow switch", where, hw_bt_n - last.bt_n,
					hw_bt_arm - last.bt_arm);
		last.bt_n = hw_bt_n;
		last.bt_arm = hw_bt_arm;
	}
	last.vbl = hw_vbl_count;
	last.t = t;
	last.tb_ok = hw_tb_ok;
	last.tb_late = hw_tb_late;
	last.tb_wrong = hw_tb_wrong;
	last.bc_ok = hw_bc_ok;
	last.bc_late = hw_bc_late;
	last.bc_odd = hw_bc_odd;
	last.bc_miss = hw_bc_miss;
	last.bc_skip = hw_bc_skip;
	last.fp_ok = hw_fp_ok;
	last.fp_short = hw_fp_short;
	last.fp_long = hw_fp_long;
	last.rw = rw_total ();
	last.cb_splits = hw_cb_splits;
	last.cb_late = hw_cb_late;
	last.cb_lrd = hw_cb_lrd;
	last.tb_lrd = hw_tb_lrd;
	last.vlcnt = hw_vbl_lcnt;
}

/* at each screen change (atari_heap_log: the game writes there anyway, the
 * screen is still or black) */
void
atari_video_log (const char *where)
{
	video_line (where, 0);
}

static void
fp_ring_log (void)
{
	int i, k, n = 0;
	char b[160], *p = b;
	b[0] = 0;
	for (i = 0; i < 8; i++)
	{
		k = ((hw_fp_ri + i) & 7) * 2;
		if (!hw_fp_ring[k])
			continue;
		p += snprintf (p, sizeof b - (p - b), " VBL %ld: %d", hw_fp_ring[k],
				(int) (hw_fp_ring[k + 1] >> 16));
		n++;
		if (p - b > (long) sizeof b - 24)
			break;
	}
	if (n)
		log_add (log_Info, "video: the last frames of another length (Timer"
				" A ticks, %d expected):%s", hw_fp_exp, b);
}

/* Alt+Help (ainput.c): the player saw something wrong just now */
void
atari_video_mark (void)
{
	extern void log_flush_held (void);
	last.marks++;
	log_add (log_Info, "video: MARK %d (Alt+Help) at t %ld s, VBL %ld",
			last.marks, secs (), hw_vbl_count);
	video_line ("the mark", 1);
	fp_ring_log ();
	{
		extern void asnd_rd_report (const char *);
		char w[16];
		snprintf (w, sizeof w, "MARK %d", last.marks);
		asnd_rd_report (w);	/* (stage 60) */
	}
	log_flush_held ();
}

/* the whole run (atari_shutdown) */
void
atari_video_total (void)
{
	video_line ("the end", 1);
	log_add (log_Info, "video total: %ld frames at %d Hz, %d lines; bottom"
			" border opened %ld (%ld with the check's interrupt 2+ lines late,"
			" at most %ld), NOT opened %ld (first at VBL %ld, last %ld), odd"
			" %ld (last: the counter %ld bytes off at VBL %ld), not checked"
			" %ld",
			hw_vbl_count, hw_hz60 ? 60 : 50, hw_vis_lines,
			hw_bc_ok + hw_bc_late, hw_bc_late, hw_bc_dmax, hw_bc_miss,
			hw_bc_mfirst, hw_bc_mlast, hw_bc_odd, hw_bc_oddv, hw_bc_oddw,
			hw_bc_skip);
	{	/* (stage 84) the frames whose border interrupt never came */
		extern volatile long hw_tb_none, hw_tb_nwhen;
		log_add (log_Info, "video total: %ld frames without the border's"
				" interrupt (last at VBL %ld; 1-2 at a change of screen"
				" are normal)", hw_tb_none, hw_tb_nwhen);
	}
	log_add (log_Info, "video total: border Timer B with 2+ lines to spare"
			" %ld, 1-2 lines %ld, under 1 line %ld, too late %ld (%ld in a"
			" disk read, %ld not), other screen %ld, early %ld; the switch"
			" %d-%d bytes past its sync point", hw_tb_sh[0], hw_tb_sh[1],
			hw_tb_sh[2], hw_tb_late, hw_tb_lrd, hw_tb_lnrd, hw_tb_wrong,
			hw_tb_rearm, hw_tb_ok ? hw_tb_pmin : 0, hw_tb_pmax);
	log_add (log_Info, "video total: frame lengths (Timer A, %d ticks"
			" expected) %ld as expected, %ld short, %ld long, %d-%d ticks",
			hw_fp_exp, hw_fp_ok, hw_fp_short, hw_fp_long,
			hw_fp_min == 0x7fff ? 0 : hw_fp_min, hw_fp_max);
	fp_ring_log ();
	log_add (log_Info, "video total: registers changed behind the game"
			" resolution %ld, rate %ld, line offset %ld, fine scroll %ld"
			" (last: register %d value %d at VBL %ld)", hw_rw_res, hw_rw_sync,
			hw_rw_lw, hw_rw_hs, hw_rw_last >> 8, hw_rw_last & 255,
			hw_rw_when);
	log_add (log_Info, "video total: band splits %ld, late %ld (%ld in a"
			" disk read), latest %u bytes into its line (VBL %ld), given up"
			" %ld; VBLs 8+ lines late %ld (latest %ld lines, VBL %ld); Alt+Help"
			" marks %d", hw_cb_splits, hw_cb_late, hw_cb_lrd, hw_cb_lmax,
			hw_cb_lwhen, hw_cb_tmo,
			hw_vbl_lcnt, hw_vbl_lmax / 160, hw_vbl_lwhen, last.marks);
	cb_lhist_log ();
}

/* (stage 58) which splits were late: the count by the chain's splits
 * left (hw.s hw_cb_lhist; 1 = the frame's last), at the end */
static void
cb_lhist_log (void)
{
	extern volatile short hw_cb_lhist[72];
	char b[300];
	int i, n = 0;
	for (i = 0; i < 72 && n < 280; i++)
		if (hw_cb_lhist[i])
			n += sprintf (b + n, " %d:%d", i, hw_cb_lhist[i]);
	b[n] = 0;
	if (n)
		log_add (log_Info, "video total: late band splits by splits left in"
				" the frame (1 = the last):%s", b);
}

/* test hooks, read once before hw_init */
void
atari_video_flags (void)
{
	hw_bc_off = atari_flag_present ("NOBCHK.TST");
	hw_fp_off = atari_flag_present ("NOFPCHK.TST");
	hw_cb_nowait = atari_flag_present ("NOCBWAIT.TST");
	hw_cb_nochain = atari_flag_present ("NOCHAIN.TST");	/* (stage 71) */
	hw_nopoll_acia = atari_flag_present ("NOACIAPOLL.TST");	/* (stage 72) */
	{	/* (stage 82) the border switch by Timer D: always / never */
		extern volatile char hw_bt_force, hw_bt_off;
		hw_bt_force = atari_flag_present ("BTIMED.TST");
		hw_bt_off = atari_flag_present ("NOBTIMED.TST");
	}
	{ extern volatile unsigned char hw_ln_dis;	/* (stage 85) */
	  hw_ln_dis = atari_flag_present ("NOLEANB.TST"); }
	if (atari_flag_present ("CHAIN.TST"))	/* (stage 72) chain always */
		cb_chain_mg = 0x7fff;
}

/* (stage 57) UQM.LOG -> UQMOLD.LOG before the new log is opened */
long
atari_keep_old_log (void)
{
	(void) Fdelete ("UQMOLD.LOG");
	return Frename (0, "UQM.LOG", "UQMOLD.LOG");
}

/* (stage 86) COMMTIME.TST: a conversation's start and end step by step -
 * each atari_ct (name) notes the 200 Hz clock and the pack bytes read so
 * far; atari_ct (NULL) writes them into UQM.LOG */
#define CT_N 80
static struct { const char *s; unsigned long t, b, w; } *ct_m;
extern unsigned long pk_own_kb, pk_own_t;	/* bytes, 26 us */
static int ct_on = -1, ct_n;
void
atari_ct (const char *s)
{
	extern int atari_flag_present (const char *name);
	int i;
	if (!ct_on)
		return;
	if (ct_on < 0)
	{
		ct_on = atari_flag_present ("COMMTIME.TST") != 0;
		if (ct_on && !(ct_m = malloc (CT_N * sizeof *ct_m)))
			ct_on = 0;
		if (!ct_on)
			return;
	}
	if (s)
	{
		if (ct_n < CT_N)
		{
			ct_m[ct_n].s = s;
			ct_m[ct_n].b = pk_own_kb;
			ct_m[ct_n].w = pk_own_t;
			ct_m[ct_n++].t = *(volatile unsigned long *) 0x4baL;
		}
		return;
	}
	for (i = 1; i < ct_n; i++)
		log_add (log_Info, "ct: %6lu %5lu ms to %s (pack: %lu bytes, %lu ms)",
				(ct_m[i].t - ct_m[0].t) * 5, (ct_m[i].t - ct_m[i - 1].t) * 5,
				ct_m[i].s, ct_m[i].b - ct_m[i - 1].b,
				(ct_m[i].w - ct_m[i - 1].w) * 26 / 1000);
	ct_n = 0;
}
