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
/* asnd_dma.c - STE DMA-sound kernel.
 *
 * One 8-bit DMA stream at 12517 or 6258 Hz, mono or stereo (the sound pack
 * decides: tools/mkmusic.py RATE=, CH=), looping over a small ring. The VBL keeps the ring filled LEAD bytes ahead of the DMA's play
 * position (asnd_vbl, called from hw.s):
 *   music  = pre-rendered PCM streamed from MUSIC.PAK (tools/mkmusic.py):
 *            main code reads it in chunks into a second ring (asnd_poll),
 *            the VBL copies from there - no MOD replay on the 68000;
 *   effects = up to MAXMIX samples at the DMA rate (converted by
 *            tools/mkpack.py). Music is signed with |m| <= 58, an effect
 *            is stored as s + 34 with |s| <= 34: music and two effects
 *            are mixed four samples at a time by long adds that cannot
 *            carry between bytes (asnd.s); a third effect is added byte
 *            by byte with saturation.
 * Stereo: music is interleaved L R in the pack; an effect stays mono and
 * goes through a pan table (asnd.s asnd_smix*), so positional effects
 * cost nothing extra. Effects come from the sound pack at its rate (from
 * UQM.PAK, 12517 Hz mono, only without one).
 * Sound packs: MUSIC.PAK, MUSIC3DO.PAK (3DO music addon), MAINMENU.PAK
 * (stage 54: the main menu's tune, a drop-in); all must have
 * the rate and channels of the first one found.
 * No Timer A, no GEMDOS call in an interrupt. Without MUSIC.PAK the game
 * has effects only and a tune that does not loop "plays" for 3 seconds.
 */
#include <stdlib.h>
#include <string.h>
#include <mint/osbind.h>
#include "libs/log.h"
#include "atari/asound.h"
#include "adisk.h"

extern unsigned long asnd_dmapos (void);
extern void asnd_copy (signed char *d, const signed char *s, long n);
extern void asnd_copyhalf (signed char *d, const signed char *s, long n);
extern void asnd_copyvol (signed char *d, const signed char *s, long n,
		const signed char *tab);
extern void asnd_zero (signed char *d, long n);
extern void asnd_mix1 (signed char *d, const signed char *mus,
		const signed char *fx, long n);
extern void asnd_mix2 (signed char *d, const signed char *mus,
		const signed char *fx1, const signed char *fx2, long n);
extern void asnd_mixz1 (signed char *d, const signed char *fx, long n);
extern void asnd_mixz2 (signed char *d, const signed char *fx1,
		const signed char *fx2, long n);
extern void asnd_addsat (signed char *d, const signed char *s, long n);
extern void asnd_smix1 (signed char *d, const signed char *mus,
		const signed char *fx, long n, const short *tab);
extern void asnd_smix2 (signed char *d, const signed char *mus,
		const signed char *fx1, const signed char *fx2, long n,
		const short *tab1, const short *tab2);
extern void asnd_saddsat (signed char *d, const signed char *fx, long n,
		const short *tab);
extern void asnd_spk_add (signed char *d, const signed char *s, long n,
		long rep, const signed char *tab);
extern void asnd_spk_dbl (signed char *d, const signed char *s, long n,
		const signed char *tab);	/* (stage 95) */
extern void asnd_smooth (signed char *d, long n);
static unsigned char no_smooth;		/* NOSMOOTH.TST: each sample twice */
extern void asnd_spk_fast (signed char *d, const signed char *s, long n,
		long rep, const signed char *tab);
extern void asnd_dma_on (void *start, void *end, int mode);
extern void asnd_dma_off (void);
extern int atari_test_flag (const char *name);

#define TICKS_200 (*(volatile unsigned long *) 0x4baL)
/* (stage 38) disk reads and the raster timing: see "disk reads" below */
extern volatile unsigned long hw_shown, hw_cb_active;
/* (stage 88) atari_beam_win's */
unsigned long bw_waits, bw_starts, cb_wp0;
static unsigned long bw_ln[4], bw_lw[4];
static long (*bw_log)[4];	/* (stage 95) LOADLOG.TST: the loads over bands */
static int bw_logn;
extern volatile unsigned long hw_cb_wpo;
/* (stage 89) bw_note's, bw_aim's */
static short bw_lo[3] = {110 * 8, 115 * 8, 18 * 8},
		bw_hi[3] = {135 * 8, 135 * 8, 60 * 8};	/* x 8 */
static unsigned long bw_hist[3][10], bw_szn[4], bw_szl[4], bw_tight;
static unsigned short bw_seen[3];
static unsigned char bw_urgent;	/* this stream's ring is low */
static long bw_max = 32, bw_min = 4;	/* (stage 89) bw_load */
extern volatile unsigned char adisk_gap;
static unsigned char gap_off;	/* NOGAPRD.TST */
/* (stage 88) reads keep to the frame's free lines, at 50 Hz: a 60 Hz frame
 * has 50 fewer of them, too few to feed a talk's rings. Called at the start
 * and by atari_set_display. */
void
atari_gap_set (int hz60)
{
	(void) hz60;
	adisk_gap = !gap_off;
}
extern volatile long adisk_qpc, adisk_qlate;
extern volatile unsigned char hw_border_on;
extern void hw_hdsim (long bytes);
static unsigned long ar_dfr_n, ar_dfr_late;	/* (stage 68) */
int atari_slowhd;		/* SLOWHD.TST */
static unsigned char rd_nogate;	/* NORDGATE.TST */
static unsigned char rd_log;	/* RDLOG.TST: a line per stream read */
static unsigned char rd_nofit;	/* (stage 58) NORDFIT.TST: 4 KB reads as before */
static unsigned char rd_nopkw;	/* (stage 58) NOPKWAIT.TST: UQM.PAK reads at once */
static int rd_last_d, rd_last_best, rd_last_f;
static long rd_last_off;
unsigned long asnd_rd_n, asnd_rd_wait, asnd_rd_forced;
static unsigned long rd_slow;		/* 1/256 ("disk reads"; stage 60: ~7
					 * reads in 8 quicker, not the slowest) */
static unsigned long rd_smax;		/* (stage 60) the slowest read's */
static unsigned short sim_f, sim_jit, sim_k;	/* (stage 60) hd_sim */
extern void hw_hdsim_us (long);
/* (stage 60) SLOWHD / SLOWSTR: hold the interrupts as a read of n bytes
 * would on the modelled disk */
static void
hd_sim (long n)
{
	unsigned long us = (3500 + ((unsigned long) n >> 8) * 185) * sim_f >> 8;
	if (sim_jit && ++sim_k >= 37)
	{
		sim_k = 0;
		us += 12000;
	}
	hw_hdsim_us ((long) us);
}

/* (stage 60) the logical sector of the drive a file is on (BIOS Getbpb:
 * 512 bytes up to 32 MB partitions; a 60-120 MB sound pack is on a bigger
 * one - 2, 4 or 8 KB). GEMDOS reads a whole logical sector it is asked
 * for part of into its own buffer (a disk access of the sector's size,
 * then a copy) and whole ones straight into place: the streams read whole
 * logical sectors, at least 4 KB, ending on one - a driver call a read
 * instead of two or three (stage 38-59: 4 KB anywhere in the file) */
static long rd_units[16], rd_unit_test;	/* UNIT8K.TST: 8 KB */
static unsigned char rd_oldslow;	/* (stage 60) OLDSLOW.TST */
static unsigned char dd_chk;	/* (stage 61) DDCHK.TST: each own read compared */
static unsigned long dd_chk_n, dd_chk_bad;
/* (stage 62) own ACSI reads in the background (adisk_begin / adisk_check):
 * one at a time - the stream whose read it is, the ring position it
 * fills, its bytes and the pack's offset; the stream's generation at its
 * start (a tune's or a clip's change in between: its bytes dropped) */
static unsigned char ar_who;	/* 0 none, 1 music, 2 speech; (stage 86) into
		 * the memory they are held in: 3 the speech's, 4 the tune's */
#define WHO_M(w) ((w) == 1 || (w) == 4)
static unsigned char ar_nobg;	/* NOBGREAD.TST: each waited for (stage 61) */
static unsigned short ar_w, ar_gen, st_gen, sp_gen;
static long ar_n, ar_at, ar_l0;
static unsigned long ar_t0;
static unsigned long ar_nbg, ar_nwait, ar_fly, ar_flymax, ar_cpu, ar_redo;
static unsigned long ar_cmax, ar_wt;
static int ar_simr;	/* (SLOWACSI) */
static unsigned long pk_own_n;
unsigned long pk_own_kb, pk_own_t;
static unsigned long pk_own_late, pk_own_cmd;
static unsigned char sv_log;	/* STARVLOG.TST: a line at each starving (test) */
static unsigned long sv_last, sv_lastsp;
static unsigned char ar_sim;	/* SLOWACSI.TST: a real drive's time (test) */	/* (the waits: in 26 us) */
static long
rd_unit (const char *path)
{
	int d;
	long u = 512;
	if (path && path[0] && path[1] == ':')
		d = (path[0] & ~32) - 'A';
	else
		d = Dgetdrv ();
	if (d < 0 || d > 15)
		return 512;
	if (!rd_units[d])
	{
		extern void adisk_critic_on (void), adisk_critic_off (void);
		const _BPB *b;
		adisk_critic_on ();	/* (stage 62b: an error, never an alert) */
		b = (const _BPB *) Getbpb (d);
		adisk_critic_off ();
		if (b && (long) b > 0)
			u = b->recsiz;
		if (u < 512 || u > 8192 || (u & (u - 1)))
			u = 512;
		if (rd_unit_test)
			u = rd_unit_test;
		rd_units[d] = u;
		log_add (log_Info, "disk: drive %c: logical sectors of %ld bytes,"
				" clusters of %d", 'A' + d, u, b && (long) b > 0
				? b->clsiz : 0);
	}
	return rd_units[d];
}
#define UNIT_CHUNK(u) ((u) > CHUNK ? (u) : CHUNK)	/* a stream's read */
/* (stage 60) stream reads since the last report: time taken in display
 * lines (64 us) by size (up to 1 KB, 2 KB, more), late band splits each */
static unsigned short rd_th[3][8], rd_lh[6];
static unsigned long rd_tn, rd_n_learn;
static const short rd_tb[7] = { 25, 50, 75, 100, 150, 200, 313 };
extern volatile unsigned char hw_rd_busy;	/* (stage 57) hw.s */
static unsigned long rd_longest;	/* 26 us units */
static unsigned long rd_fit_n, rd_fit_small, rd_fit_big;	/* (stage 58) rd_fit */
/* (stage 58) late band splits (hw.s) while each kind of read ran, and
 * the bytes: which reads a real machine's streaks come from */
extern volatile long hw_cb_late, hw_tb_late;
static long rd_l0, pk_l0, rd_b0, pk_b0;
static unsigned long rd_blate, pk_blate;	/* lost borders (too late) */
static unsigned long rd_late, pk_late, pk_bytes, pk_big, rd_bytes;
unsigned long asnd_pk_n, asnd_pk_wait;	/* UQM.PAK reads (auio.c) */
int asnd_spk_any (void);
void asnd_spk_volume (int v);
static int sp_read (void);
static void ar_settle (void);	/* (stage 62) */
unsigned long atari_clock26 (void);
static int ar_poll (int wait);
static void set_rate (unsigned long rate, int st);

#define RING 4096		/* DMA ring, bytes (power of 2) */
#define SRING 32768L		/* music read-ahead ring (power of 2) */
#define CHUNK 4096L		/* one disk read */
#define NVOICE 5
#define MAXMIX 3		/* effects mixed at once */

static signed char dring[RING] __attribute__ ((aligned (4)));
volatile unsigned char asnd_on;	/* hw.s: call asnd_vbl */
static unsigned short lead;	/* bytes kept ahead of the play position */
static unsigned short wpos;	/* next byte to fill (VBL only) */
static unsigned long snd_rate;
static unsigned char snd_st;	/* stereo DMA */
static unsigned char fx_tab;	/* stereo + positional: effects stay mono and
				 * go through the pan tables; stereo without:
				 * stored L = R at load, mixed as mono bytes */
#define NPAN 5			/* pan positions, 2 = centre */
static short pantab[NPAN][69];	/* stereo: (L, R) of an effect byte */
static unsigned long fx_started, fx_refused, fx_mixed;	/* (stage 59) log */
static unsigned long fx_cut, fx_panb[5];	/* + bytes per pan (stage 59) */	/* voices stopped: their data was freed */
static unsigned char nosfx, snd_off;	/* NOSFX.TST, NOSOUND.TST */

/* effects: main code sets ptr/len, then len last; the VBL counts down */
static struct voice
{
	const signed char * volatile ptr;
	volatile long len;	/* bytes left, a multiple of 4; 0 = free */
	unsigned long start;	/* (order of starting: the oldest is dropped) */
	unsigned char pan;	/* 0..NPAN-1 (stereo only) */
} voice[NVOICE];
static unsigned long voice_seq;
static volatile unsigned char asnd_nvoice;	/* 0: no voice has a length */

/* music stream */
static signed char *sring;
static volatile unsigned short st_r;	/* VBL */
static volatile unsigned short st_w;	/* main */
static volatile unsigned char st_on, st_eof, st_pause, st_usevol;
/* (stage 55) the ring has been filled since the tune began: an empty ring
 * before that is the start's silence, not a starved fill (known issue 6b:
 * every "starved fill" a soak showed was a VBL during a tune's first
 * reads) */
static volatile unsigned char st_primed;
static signed char st_vol[256];
#define FXENT 0xffffffffUL	/* tune.loop of an effect entry */
struct tune { unsigned long hash, off, total, loop, once; };
/* (stage 54) MAINMENU.PAK: the optional main-menu tune (tools/mkmenumus.py,
 * content path "ste/mainmenu"; restart.c) */
#define NPACK 3
static struct spack
{
	long fh;
	struct tune *t;
	long n;
	long unit;	/* (stage 60) its drive's logical sector (rd_unit) */
	struct adisk_file *df;	/* (stage 61) read without the driver */
} pack[NPACK] = { { -1, 0, 0, 512, 0 }, { -1, 0, 0, 512, 0 },
		{ -1, 0, 0, 512, 0 } };
static const char *const pack_name[NPACK] = { "MUSIC.PAK", "MUSIC3DO.PAK",
		"MAINMENU.PAK" };
static long mus_fh = -1;	/* the streaming tune's pack */
/* (stage 73) MODULES.PAK (tools/mkmods.py): the content's .mod files,
 * played by amod.s (Iron Seed's replay, a mono mixer) into the music ring
 * in place of MUSIC.PAK's pre-rendered streams - the setup menu's "Music"
 * (config.atari_musmode): 0 Pack (MUSIC.PAK, streamed), 1 Modules (mixed
 * at the ring's rate), 2 Modules at 6 kHz (6258 Hz, each sample written
 * twice into a 12517 Hz ring: ~a third less CPU). Tunes it lacks (the 3DO
 * addon's) still stream. An entry: hash, offset, size, the first pass in
 * samples at 12517 Hz (play-once tunes; 0 none found), the gain 8.8. */
int atari_musmode;
static struct { long fh; struct tune *t; long n; struct adisk_file *df; } mpk
		= { -1, 0, 0, 0 };	/* (df: stage 85, own reads) */
static unsigned char st_mod, mod_half;	/* the tune is a module; 6 kHz */
static unsigned char *mod_file, *mod_reg;
static signed char mod_tmp[1024];	/* (a stereo ring: mono first) */
unsigned long asnd_mod_bytes, asnd_mod_ticks, asnd_mod_n, asnd_mod_fail;
extern long amod_region (void *base, long size);
extern long amod_init (const void *mod);
extern void amod_rate (long rate);
extern void amod_mix (signed char *d, long n);
extern void amod_mixh (signed char *d, long n);
extern void amod_stop (void);
extern void amod_gain (long g);
#define MOD_PAD 2600	/* amod.s: a sample's padding */
/* (stage 92) A module compiled by tools/mktiles.py: its rows as sums of
 * finished pieces of sound (atile.s: 1-3 % of the CPU for what the mixer
 * above takes 12-32), in MODULES.PAK as two entries more a module, for a
 * 12517 Hz and a 6258 Hz ring; loaded in blocks of 32 KB (a talk has 600 KB
 * free, 280 in one piece). tile_pick: the one the heap has room for, else
 * the module itself. NOTILES.TST: always the module. */
#define TILE_CH 32
#define TILE_BLK 32768L
#define TILE_HX12 0x5a7e1251UL
#define TILE_HX6 0x5a7e0625UL
extern long atile_init (unsigned char **chunk);
extern void atile_mix (signed char *d, long n), atile_mixh (signed char *d,
		long n);
static unsigned char st_tile;	/* what plays is a tile set */
static unsigned char *tl_ch[TILE_CH];
static unsigned long tl_n, tl_lost_n, tl_lost_t, tl_stream_n;
static unsigned char tl_lost, tl_deny;	/* asnd_tiles_drop */
static long tl_i;	/* the module they stand for */
static int tl_loop;
extern int adisk_free;
static unsigned char *mp_at (long off);
static void st_mix (long max);
static void asnd_poll_full (void *from);
static unsigned long mix_t, mix_until;	/* (stage 85) the last mix; none before */
static unsigned char mod_eager;	/* MODEAGER.TST: as before stage 85 */
/* (stage 85) the player waits for something drawn now: the module's mixing
 * stands back for 0.4 s, if the ring has 1.3 s and more */
void
asnd_mix_wait (void)
{
	mix_until = *(volatile unsigned long *) 0x4baL + 80;
}
/* (stage 74) Held whole: a tune that fits is read into RAM at its start
 * (st_hold) and a speech track's clips at theirs (sp_hold, per segment
 * sp_hoff) - large reads once, then no disk while they play (the reads'
 * DMA was DharkStar's flicker). Within HOLD_KEEP of the heap's largest
 * block left free, at most ST_HOLD_MAX / SP_HOLD_MAX; anything longer
 * streams as before. NOHOLD.TST: never. */
#define ST_HOLD_MAX (448L * 1024)	/* (stage 75: was 320, not kept to) */
#define SP_HOLD_MAX (256L * 1024)
#define HOLD_KEEP (192L * 1024)
static unsigned char *st_hold, *sp_hold;
static long *sp_hoff;
static unsigned char hold_off_tst, hold_tunes;
unsigned long hold_st_n, hold_st_kb, hold_st_no, hold_sp_n, hold_sp_kb,
		hold_sp_part, hold_sp_no, hold_fail, hold_chk_n, hold_chk_bad;
/* (stage 86) a hold is filled in the background while it plays already:
 * sp_hf / st_hf bytes are there, of sp_hn / st_end (HOLDSYNC.TST: read
 * whole first, as before - 0.6 s of a talk's start on a hard disk) */
static long sp_hf, sp_hn, st_hf;
static int sp_hi;	/* the segment sp_hf is in */
static unsigned char hold_sync;
static unsigned long hold_t0;
static void hold_bg (void);
static int hold_piece (int who, long max);
static unsigned char *mp_buf;	/* (stage 87) asnd_music_ahead */
static void tile_back (void), mod_free (void);
static long mp_i, mp_n, mp_got;
static long mp_v;	/* (stage 92) the entry read for the module mp_i, */
static unsigned char mp_tile;	/* a tile set: its blocks (mp_buf the first) */
static unsigned char *mp_ch[TILE_CH];
extern unsigned long mp_hits, mp_part;
static void hold_start (int who);
extern short am_pend;	/* (stage 86) amod.s */
extern void amod_prestep (long n);
static unsigned long pre_t;
static long sp_lo = 4096;	/* (stage 90) sp_read_g wants this much room */
static long mod_low = SRING / 4;	/* st_mix at once below it */
static unsigned short mod_pq, mod_ps;	/* bytes a 200 Hz tick: 2 x, 1.25 x */
static int hold_read (struct adisk_file *df, long fh, long off, long n,
		void *dst);
static long hold_room (long want, long cap);
static void *hold_alloc (long n);
#define MOD_MINMIX 1024	/* st_mix: not less a call (polls come often) */
static long st_unit = 512, sp_unit = 512;	/* (stage 60) rd_unit */
static struct adisk_file *st_df, *sp_df;	/* (stage 61) adisk.c */
static long st_pos, st_end, st_loop, st_fpos = -1;
static unsigned long st_base;
static int st_looping;
static int mplay, mloop;
static unsigned long mend, mlast, mstart;
static long mlen, mlog_n;	/* (stage 93: for the log) mlast: a tune played once is over by then */

/* speech stream (stage 16): clips of one race's pack, a list of segments
 * given by the track player (atrack.c); read by main code, added to the
 * mix by the VBL */
#define VRING 32768L		/* (power of 2) */
struct spk_seg { long off, len; };	/* off < 0: silence */
static signed char *vring;
static volatile unsigned short sp_r;	/* VBL */
static volatile unsigned short sp_w;	/* main */
static volatile unsigned char sp_on, sp_eof, sp_pause;
static volatile unsigned long sp_played;	/* speech bytes mixed (VBL) */
static unsigned char sp_rep = 1;	/* DMA bytes a speech byte */
static signed char sp_vol[256];
static short sp_gain = 256, st_gain = 256;	/* speech / music, of 256 */
static unsigned char sp_vol_set;
static const struct spk_seg *sp_seg;
static int sp_nseg, sp_iseg;
static long sp_segpos;		/* bytes of segment sp_iseg already read */
static long sp_fh = -1, sp_fpos = -1;
static struct tune *sp_t;
static long sp_n;
static unsigned long sp_rate;
static char sp_name[9];
volatile unsigned long asnd_spk_starved;

/* statistics / tests */
volatile unsigned long asnd_resyncs, asnd_starved, asnd_filled;
static signed char *cap;
static long cap_n, cap_max, cap_skip;
static unsigned char cap_roll, cap_wrapped;	/* (stage 50) CAPEND.TST */
static volatile unsigned char cap_go;	/* armed by the first tune */
static unsigned long poll_last, poll_gap;	/* longest stretch without */
static void *poll_gap_at, *poll_gap_from, *poll_prev; /* asnd_poll while streaming */

static void
fill (signed char *d, long n)
{
	int had_fx;	const signed char *ms = NULL;	/* music to mix from; NULL: silence */
	struct voice *va = NULL, *vb = NULL, *vc = NULL, *v;
	long off;
	if (st_on && !st_pause)
	{
		long r = st_r;
		long avail = ((unsigned short) (st_w - r) & (SRING - 1)) & ~3L;
		if (avail >= n && !st_usevol && SRING - r >= n)
		{	/* the usual case: straight from the read-ahead ring */
			ms = sring + r;
			st_r = (r + n) & (SRING - 1);
		}
		else
		{	/* ring wrap, volume table or the tune's end: into d first */
			long m = n < avail ? n : avail, left = m;
			signed char *dd = d;
			while (left)
			{
				long run = SRING - r;
				if (run > left)
					run = left;
				if (st_usevol && st_gain == 128)	/* (stage 92: speech) */
					asnd_copyhalf (dd, sring + r, run);
				else if (st_usevol)
					asnd_copyvol (dd, sring + r, run, st_vol);
				else
					asnd_copy (dd, sring + r, run);
				r = (r + run) & (SRING - 1);
				left -= run;
				dd += run;
			}
			st_r = r;
			if (m < n)
			{
				asnd_zero (d + m, n - m);
				if (st_eof)
					st_on = 0;	/* the tune is over */
				else if (st_primed)
					asnd_starved++;
			}
			ms = d;
		}
	}
	if (asnd_nvoice)
		for (v = voice; v < voice + NVOICE; v++)
			if (v->len)
			{
				if (!va)
					va = v;
				else if (!vb)
					vb = v;
				else
				{
					vc = v;
					break;
				}
			}
	had_fx = va != NULL;
	if (had_fx)
		fx_mixed += n;	/* (stage 59) for the log */
	for (off = 0; off < n; )
	{
		long seg = n - off;
		signed char *dd = d + off;
		const signed char *src = ms ? ms + off : NULL;
		if (va && !va->len)
			va = NULL;
		if (vb && !vb->len)
			vb = NULL;
		if (!va)
			va = vb, vb = NULL;
		{	/* stereo: a mono effect byte covers L and R */
			int sh = fx_tab;
			if (va && (va->len << sh) < seg)
				seg = va->len << sh;
			if (vb && (vb->len << sh) < seg)
				seg = vb->len << sh;
		}
		if (!va)
		{
			if (!src)
				asnd_zero (dd, seg);
			else if (src != dd)
				asnd_copy (dd, src, seg);
		}
		else if (fx_tab)
		{
			if (!src)
				asnd_zero (dd, seg), src = dd;
			fx_panb[va->pan] += seg;
			if (!vb)
				asnd_smix1 (dd, src, va->ptr, seg, pantab[va->pan]);
			else
			{
				asnd_smix2 (dd, src, va->ptr, vb->ptr, seg,
						pantab[va->pan], pantab[vb->pan]);
				vb->ptr += seg >> 1;
				vb->len -= seg >> 1;
			}
			va->ptr += seg >> 1;
			va->len -= seg >> 1;
		}
		else
		{
			if (!vb)
			{
				if (src)
					asnd_mix1 (dd, src, va->ptr, seg);
				else
					asnd_mixz1 (dd, va->ptr, seg);
			}
			else
			{
				if (src)
					asnd_mix2 (dd, src, va->ptr, vb->ptr, seg);
				else
					asnd_mixz2 (dd, va->ptr, vb->ptr, seg);
				vb->ptr += seg;
				vb->len -= seg;
			}
			va->ptr += seg;
			va->len -= seg;
		}
		off += seg;
	}
	if (vc && fx_tab)
	{
		long k = 2 * vc->len < n ? 2 * vc->len : n;
		asnd_saddsat (d, vc->ptr, k, pantab[vc->pan]);
		vc->ptr += k >> 1;
		vc->len -= k >> 1;
	}
	else if (vc)
	{
		long k = vc->len < n ? vc->len : n;
		asnd_addsat (d, vc->ptr, k);
		vc->ptr += k;
		vc->len -= k;
	}
	if (va || vb || vc)
	{	/* (count what is still playing) */
		int c = 0;
		for (v = voice; v < voice + NVOICE; v++)
			if (v->len)
				c++;
		asnd_nvoice = c;
	}
	if (sp_on && !sp_pause)
	{	/* speech on top */
		long r = sp_r, rep = sp_rep, want = n / rep;
		long avail = (unsigned short) (sp_w - r) & (VRING - 1);
		long m = want < avail ? want : avail, left = m;
		signed char *dd = d;
		while (left)
		{
			long run = VRING - r;
			if (run > left)
				run = left;
			/* (stage 17) music |m| <= 58 and speech |s| <= 96 at full
			 * level (sndconv.py, mkspeech.py): where their sum fits a
			 * byte and no effect was mixed in, plain adds */
			if (!had_fx && rep <= 2 && (58L * (st_usevol ? st_gain : 256)
					+ 96L * sp_gain) <= 126L * 256)
			{
				if (rep == 2 && !snd_st && !no_smooth)
					asnd_spk_dbl (dd, vring + r, run, sp_vol);
				else
					asnd_spk_fast (dd, vring + r, run, rep,
						rep == 1 && sp_gain >= 256 ? NULL : sp_vol);
			}
			else
				asnd_spk_add (dd, vring + r, run, rep, sp_vol);
			r = (r + run) & (VRING - 1);
			left -= run;
			dd += run * rep;
		}
		sp_r = r;
		sp_played += m;
		if (m < want)
		{
			if (sp_eof)
				sp_on = 0;	/* all said */
			else
				asnd_spk_starved++;
		}
	}
	if (cap_go && cap && cap_skip > 0)
		cap_skip -= n;	/* (CAPLATE.TST: the first 125 s not kept) */
	else if (cap_go && cap && cap_n + n <= cap_max)
	{
		memcpy (cap + cap_n, d, n);
		cap_n += n;
		if (cap_roll && cap_n == cap_max)
			cap_n = 0, cap_wrapped = 1;
	}
	else if (cap_go && cap && cap_roll)
	{	/* (stage 50) CAPEND.TST: the last cap_max bytes kept, a ring */
		long a = cap_max - cap_n;
		memcpy (cap + cap_n, d, a);
		memcpy (cap, d + a, n - a);
		cap_n = n - a;
		cap_wrapped = 1;
	}
	asnd_filled += n;
}

/* called by the VBL handler (hw.s) when asnd_on */
void
asnd_vbl (void)
{
	unsigned long play = asnd_dmapos () - (unsigned long) dring;
	long ahead, n;
	if (play >= RING)
		play = 0;
	ahead = (wpos - play) & (RING - 1);
	if (ahead > lead)
	{	/* the DMA got past us (a late VBL): start again just ahead */
		asnd_resyncs++;
		wpos = (play + 16) & (RING - 1) & ~3;
		ahead = 16;
	}
	n = (lead - ahead) & ~3L;
	while (n > 0)
	{
		long run = RING - wpos;
		if (run > n)
			run = n;
		fill (dring + wpos, run);
		wpos = (wpos + run) & (RING - 1);
		n -= run;
	}
}

/* ------------------------------------------------------------ set-up */
static void
set_rate (unsigned long rate, int st)
{
	int mode;
	if ((rate == snd_rate && st == snd_st) || snd_off)
		return;
	if (rate != 6258 && rate != 12517 && rate != 25033)
	{
		log_add (log_Warning, "sound: rate %lu not a DMA rate", rate);
		return;
	}
	if (snd_rate)
		log_add (log_Warning, "sound: rate %lu after %lu (rebuild UQM.PAK"
				" and MUSIC.PAK with the same RATE)", rate, snd_rate);
	asnd_on = 0;
	asnd_dma_off ();
	snd_rate = rate;
	snd_st = st;
	mode = (st ? 0 : 0x80) | (rate == 6258 ? 0 : rate == 12517 ? 1 : 2);
	lead = ((rate << st) / 25 + 15) & ~15;		/* two VBLs */
	memset (dring, 0, RING);
	wpos = lead;
	asnd_dma_on (dring, dring + RING, mode);
	asnd_on = 1;
	log_add (log_Info, "sound: DMA %lu Hz %s, lead %u bytes", rate,
			st ? "stereo" : "mono", lead);
}

void asnd_rate (unsigned long rate) { set_rate (rate, 0); }
int asnd_stereo (void) { return snd_st; }

/* pan tables: L and R gains per position (x 256), centre = mono level */
static void
make_pantab (void)
{
	static const short g[NPAN][2] = {
		{ 256, 77 }, { 256, 166 }, { 256, 256 }, { 166, 256 }, { 77, 256 }
	};
	int p, v;
	for (p = 0; p < NPAN; p++)
		for (v = 0; v < 69; v++)
		{
			int s = v - 34;
			int l = (s * g[p][0] + (s < 0 ? -128 : 128)) / 256 + 34;
			int r = (s * g[p][1] + (s < 0 ? -128 : 128)) / 256 + 34;
			pantab[p][v] = (short) ((l << 8) | r);
		}
}
unsigned long asnd_get_rate (void) { return snd_rate; }

/* the assembler loops against plain C, on every start */
static int
selftest (void)
{
	static signed char m[64], f1[64], f2[64], c[64], t[256];
	int i, k, bad = 0;
	/* xorshift16, ranges by mulu.w (the LCG and % went through
	 * __mulsi3/__umodsi3: ~1 s at every start) */
	unsigned short xr = 12345;
#define XR() (xr ^= xr << 7, xr ^= xr >> 9, xr ^= xr << 8, xr)
#define RANGE(n) ((int) (((unsigned long) (unsigned short) XR () * (unsigned short) (n)) >> 16))
	for (i = 0; i < 256; i++)
		t[i] = (signed char) i / 2;
	extern int atari_selftest_full (void);
	int full = atari_selftest_full ();
	for (k = 0; k < 96; k += full ? 1 : 3)	/* (3: every op, every size) */
	{
		int n = 4 + (k % 13) * 4, op = k % 8;
		for (i = 0; i < 64; i++)
		{
			m[i] = (k & 16) ? (XR () & 1 ? 58 : -58) : RANGE (117) - 58;
			f1[i] = (k & 16) ? (XR () & 1 ? 68 : 0) : RANGE (69);
			f2[i] = (k & 32) ? (XR () & 1 ? 68 : 0) : RANGE (69);
		}
		memcpy (c, m, 64);
		switch (op)
		{
		case 0: asnd_mix1 (c + 4, m + 4, f1, n); break;
		case 1: asnd_mix2 (c + 4, m + 4, f1, f2, n); break;
		case 2: asnd_mixz1 (c + 4, f1, n); break;
		case 3: asnd_mixz2 (c + 4, f1, f2, n); break;
		case 4: asnd_addsat (c + 4, f1, n); break;
		case 5: asnd_copy (c + 4, f2, n); break;
		case 6: if (k & 8)	/* (stage 92) */
					asnd_copyhalf (c + 4, m, n);
				else
					asnd_copyvol (c + 4, f2, n, t);
				break;
		case 7: asnd_mix1 (c + 4, c + 4, f1, n); break;	/* in place */
		}
		for (i = 0; i < 64; i++)
		{
			int want = m[i], j = i - 4, v;
			if (j >= 0 && j < n)
				switch (op)
				{
				case 0: case 7: want = m[i] + f1[j] - 34; break;
				case 1: want = m[i] + f1[j] + f2[j] - 68; break;
				case 2: want = f1[j] - 34; break;
				case 3: want = f1[j] + f2[j] - 68; break;
				case 4: v = m[i] + f1[j] - 34;
					want = v > 127 ? 127 : v < -128 ? -128 : v; break;
				case 5: want = f2[j]; break;
				case 6: want = k & 8 ? m[j] >> 1
						: t[(unsigned char) f2[j]]; break;
				}
			if (c[i] != (signed char) want)
				bad++;
		}
	}
	make_pantab ();
	for (k = 0; k < 60; k += full ? 1 : 4)
	{	/* stereo: fx bytes pre-doubled, n output bytes from n/2 */
		int n = 4 + (k % 7) * 8, op = k % 3, i2;
		const short *ta = pantab[k % NPAN], *tb = pantab[(k / 3) % NPAN];
		for (i = 0; i < 64; i++)
		{
			m[i] = RANGE (117) - 58;
			f1[i] = (signed char) (2 * RANGE (69));
			f2[i] = (signed char) (2 * RANGE (69));
		}
		memcpy (c, m, 64);
		switch (op)
		{
		case 0: asnd_smix1 (c + 4, m + 4, f1, n, ta); break;
		case 1: asnd_smix2 (c + 4, m + 4, f1, f2, n, ta, tb); break;
		case 2: asnd_saddsat (c + 4, f1, n, ta); break;
		}
		for (i = 0; i < 64; i++)
		{
			int want = m[i], j = i - 4, v;
			if (j >= 0 && j < n)
			{
				int sh = (j & 1) ? 0 : 8;
				i2 = (unsigned char) f1[j >> 1] >> 1;
				v = ((ta[i2] >> sh) & 255) - 34;
				if (op == 1)
					v += ((tb[(unsigned char) f2[j >> 1] >> 1] >> sh)
							& 255) - 34;
				want = m[i] + v;
				if (op == 2)
					want = want > 127 ? 127 : want < -128 ? -128 : want;
			}
			if (c[i] != (signed char) want)
				bad++;
		}
	}
	memset (c, 1, 64);
	asnd_zero (c + 8, 44);
	for (i = 0; i < 64; i++)
		if (c[i] != (i >= 8 && i < 52 ? 0 : 1))
			bad++;
#undef XR
#undef RANGE
	return bad;
}



void
asnd_init (void)
{
	unsigned char hdr[16];
	long i;
	{	/* (stage 62) UQM.PAK through own reads (after UQM.CFG is read) */
		extern void auio_pack_direct (void);
		auio_pack_direct ();
	}
	{	/* (stage 31: development runs only, see amain.c atari_dev_run) */
		extern int atari_dev_run (void);
		long t0 = *(volatile long *) 0x4baL;
		if (atari_dev_run ())
		{
			int bad = selftest ();
			log_add (log_Info, "sound: mixer self-test %d bad (%ld ticks)",
					bad, *(volatile long *) 0x4baL - t0);
		}
	}
	nosfx = atari_test_flag ("NOSFX.TST");
	rd_nogate = atari_test_flag ("NORDGATE.TST");
	hold_off_tst = atari_test_flag ("NOHOLD.TST");	/* (stage 74) */
	hold_sync = atari_test_flag ("HOLDSYNC.TST");	/* (stage 86) */
	gap_off = atari_test_flag ("NOGAPRD.TST");	/* (stage 88) */
	{
		extern volatile unsigned char hw_hz60;
		atari_gap_set (hw_hz60);
	}
	rd_log = atari_test_flag ("RDLOG.TST");
	rd_nofit = atari_test_flag ("NORDFIT.TST");
	rd_nopkw = atari_test_flag ("NOPKWAIT.TST");
	atari_slowhd = atari_test_flag ("SLOWHD.TST") ? 3	/* every read */
			: atari_test_flag ("SLOWSTR.TST") ? 1 : 0;	/* the streams' */
	/* (stage 60) a slower disk than HWCHECK's STE: x 1.5 / 2 / 3, and
	 * SLOWJIT.TST every 37th read 12 ms longer (a seek, a busy VBL) */
	sim_f = atari_test_flag ("SLOWX3.TST") ? 768 : atari_test_flag
			("SLOWX2.TST") ? 512 : atari_test_flag ("SLOWX15.TST") ? 384 : 256;
	sim_jit = atari_test_flag ("SLOWJIT.TST");
	rd_unit_test = atari_test_flag ("UNIT8K.TST") ? 8192 : 0;
	rd_oldslow = atari_test_flag ("OLDSLOW.TST");
	dd_chk = atari_test_flag ("DDCHK.TST");
	ar_nobg = atari_test_flag ("NOBGREAD.TST");
	ar_sim = atari_test_flag ("SLOWACSI.TST");
	sv_log = atari_test_flag ("STARVLOG.TST");
	if (atari_test_flag ("NOSOUND.TST"))
	{
		log_add (log_Info, "sound: off (NOSOUND.TST)");
		snd_off = 1;
		return;
	}
	{
		int k, first = -1;
		unsigned long rate0 = 0, ch0 = 0;
		char mdir[64], mpath[80];
		{	/* (stage 55) MUSIC.LOC: one line naming the folder of the
			 * sound packs (e.g. D:\UQMMUS - MUSIC.PAK is 30-120 MB and
			 * UQM.PAK 32 MB: a small partition cannot hold them all);
			 * each pack is looked for there first, then next to the
			 * program */
			long lh = Fopen ("MUSIC.LOC", 0), n = 0;
			if (lh >= 0)
			{
				n = Fread ((short) lh, sizeof mdir - 2, mdir);
				Fclose ((short) lh);
			}
			if (n < 0)
				n = 0;
			mdir[n] = '\0';
			n = strcspn (mdir, "\r\n");
			while (n > 0 && mdir[n - 1] == ' ')
				n--;
			if (n > 0 && mdir[n - 1] != '\\')
				mdir[n++] = '\\';
			mdir[n] = '\0';
			if (n)
				log_add (log_Info, "sound: MUSIC.LOC names %s", mdir);
		}
		for (k = 0; k < NPACK; k++)
		{
			long fh = -1;
			mpath[0] = '\0';
			if (mdir[0])
			{
				strcpy (mpath, mdir);
				strcat (mpath, pack_name[k]);
				fh = Fopen (mpath, 0);
			}
			if (fh < 0)
			{
				mpath[0] = '\0';
				fh = Fopen (pack_name[k], 0);
			}
			unsigned long rate, ch, n;
			struct tune *t;
			if (fh < 0)
				continue;
			if (Fread (fh, 16, hdr) != 16 || memcmp (hdr, "UQMS", 4))
			{
				Fclose (fh);
				continue;
			}
			memcpy (&rate, hdr + 4, 4);
			memcpy (&n, hdr + 8, 4);
			memcpy (&ch, hdr + 12, 4);
			ch = ch == 2 ? 2 : 1;
			if (first >= 0 && (rate != rate0 || ch != ch0))
			{
				log_add (log_Warning, "sound: %s is %lu Hz %s, %s is %lu"
						" Hz %s - not used (use one variant)",
						pack_name[k], rate, ch == 2 ? "stereo" : "mono",
						pack_name[first], rate0,
						ch0 == 2 ? "stereo" : "mono");
				Fclose (fh);
				continue;
			}
			t = malloc (n * sizeof *t);
			if (!t || Fread (fh, n * sizeof *t, t) != (long) (n * sizeof *t))
			{
				free (t);
				Fclose (fh);
				continue;
			}
			{	/* (stage 55) a pack shorter than its index says (an
				 * incomplete download): the tunes past its end stop
				 * early and those effects are silent - say so */
				unsigned long i, end = 0;
				long size = Fseek (0, fh, 2);
				for (i = 0; i < n; i++)
					if (t[i].off + t[i].total > end)
						end = t[i].off + t[i].total;
				if (size > 0)
				{	/* (stage 61) the streams read without the driver
					 * where the file is on an ACSI drive (adisk.c) */
					struct adisk_file *f = malloc (sizeof *f);
					if (f && adisk_map (mpath[0] ? mpath : pack_name[k], fh,
							(unsigned long) size, f))
						pack[k].df = f;
					else
						free (f);
				}
				if (size >= 0 && (unsigned long) size < end)
					log_add (log_Warning, "sound: %s is %ld bytes, its index"
							" needs %lu - an incomplete copy? (download it"
							" again)", pack_name[k], size, end);
			}
			pack[k].fh = fh;
			pack[k].t = t;
			pack[k].n = n;
			pack[k].unit = rd_unit (mpath[0] ? mpath : pack_name[k]);
			if (first < 0)
				first = k, rate0 = rate, ch0 = ch;
			log_add (log_Info, "sound: %s, %ld entries, %lu Hz %s",
					pack_name[k], (long) n, rate,
					ch == 2 ? "stereo" : "mono");
		}
		{	/* (stage 73) MODULES.PAK */
			long fh = -1;
			if (mdir[0])
			{
				strcpy (mpath, mdir);
				strcat (mpath, "MODULES.PAK");
				fh = Fopen (mpath, 0);
			}
			if (fh < 0)
				fh = Fopen ("MODULES.PAK", 0);
			if (fh >= 0)
			{
				unsigned long n;
				struct tune *t = NULL;
				if (Fread (fh, 16, hdr) == 16 && !memcmp (hdr, "UQMM", 4))
				{
					memcpy (&n, hdr + 8, 4);
					t = malloc (n * sizeof *t);
					if (t && Fread (fh, n * sizeof *t, t)
							!= (long) (n * sizeof *t))
					{
						free (t);
						t = NULL;
					}
				}
				if (t)
				{
					{	/* (stage 85) its own reads as the other packs: a
						 * module through a slow driver held the game (and
						 * the interrupts) ~0.3 s */
						long size = Fseek (0, (short) fh, 2);
						struct adisk_file *f = size > 0 ? malloc (sizeof *f)
								: NULL;
						Fseek (0, (short) fh, 0);
						if (f && !adisk_map (mdir[0] ? mpath : "MODULES.PAK",
								fh, (unsigned long) size, f))
						{
							free (f);
							f = NULL;
						}
						mpk.df = f;
					}
					mpk.fh = fh;
					mpk.t = t;
					mpk.n = (long) n;
					log_add (log_Info, "sound: MODULES.PAK, %ld entries;"
							" music from %s", (long) n, atari_musmode == 0
							? "MUSIC.PAK (setup: Music Pack)" : atari_musmode
							== 1 ? "the modules (setup: Music Modules)"
							: "the modules at 6 kHz (setup: Music Mod 6 kHz)");
				}
				else
					Fclose (fh);
			}
			else if (atari_musmode)
				log_add (log_Info, "sound: setup asks for the modules, but"
						" no MODULES.PAK - MUSIC.PAK");
		}
		if (first < 0 && !mpk.n)
			log_add (log_Info, "sound: no MUSIC.PAK - effects only");
		else if ((sring = malloc (SRING)) == NULL)
			log_add (log_Warning, "sound: no memory for the music ring");
		else if (first >= 0)
			set_rate (rate0, ch0 == 2);
		else
			set_rate (12517, 0);	/* (stage 73) the modules only */
	}
	no_smooth = atari_test_flag ("NOSMOOTH.TST");
	if (atari_test_flag ("BWALL.TST"))
		bw_max = 100000L;
	if (atari_test_flag ("LOADLOG.TST"))
		bw_log = malloc (200 * sizeof *bw_log);
	if (atari_test_flag ("SNDCAP.TST"))
	{	/* test: keep what goes to the DMA ring, written at exit */
		cap_max = 400000L;
		cap = malloc (cap_max);
		/* (stage 41) CAPLATE.TST: the capture starts 125 s after the
		 * first tune (the intro's tune ran out at 138 s) */
		if (atari_test_flag ("CAPLATE.TST"))
			cap_skip = 125L * snd_rate * (snd_st ? 2 : 1);
		/* (stage 50) CAPEND.TST: the last ~400 KB before the exit */
		if (atari_test_flag ("CAPEND.TST"))
			cap_roll = 1;
	}
	(void) i;
}

static struct tune *
pack_search (int k, unsigned long h, int fx)
{
	long lo = 0, hi = pack[k].n - 1;
	while (lo <= hi)
	{
		long mid = (lo + hi) >> 1;
		struct tune *t = pack[k].t + mid;
		if (t->hash == h)
			return (t->loop == FXENT) != !!fx ? NULL : t;
		if (t->hash < h)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	return NULL;
}

/* the entry of a content path in a pack, or NULL; fx: effects only, else
 * tunes only. (stage 20) Packs made by tools/mkmusic.py from stage 9 to
 * 19 carry UQM.PAK's djb2 hash instead of FNV-1a (mkmusic imported
 * mkpack's hash after it changed): such a pack is found by that hash
 * too, so a pack already built need not be built again. */
static struct tune *
pack_find (const char *path, int fx, int *pk)
{
	unsigned long h = 2166136261UL, hd = 5381;
	int k;
	if (*path == '/')
		path++;
	for (; *path; path++)
	{
		unsigned char c = *path;
		if (c >= 'A' && c <= 'Z')
			c += 32;
		h ^= c;	/* h *= 16777619 (2^24 + 0x193) without __mulsi3 */
		h = (h << 24) + (unsigned long) (unsigned short) h * 0x193U
				+ ((unsigned long) (unsigned short) (h >> 16) * 0x193U << 16);
		hd = ((hd << 5) + hd) ^ c;	/* h * 33 ^ c */
	}
	for (k = 0; k < NPACK; k++)
	{
		struct tune *t = pack_search (k, h, fx);
		if (!t)
			t = pack_search (k, hd, fx);
		if (t)
		{
			*pk = k;
			return t;
		}
	}
	return NULL;
}

/* can this addon be used (its sound pack is open)? */
int
asnd_addon_ok (const char *addon)
{
	if (!strcmp (addon, "3domusic"))
		return pack[1].fh >= 0 && sring;
	if (!strcmp (addon, "3dovoice"))
		return asnd_spk_any ();
	return 0;	/* remix, 3dovideo */
}

/* an effect from the sound pack, at the DMA rate (NULL: not there, use
 * UQM.PAK's): s + 34 bytes, padded to 4; asnd_fx_prepare still to do */
signed char *
asnd_fx_load_raw (const char *path, unsigned long *len)
{
	int k;
	struct tune *t = pack_find (path, 1, &k);
	signed char *d;
	unsigned long n;
	if (!t || snd_off)
		return NULL;
	n = t->total;
	d = malloc (n + 4);
	if (!d)
		return NULL;
	st_fpos = -1;	/* (the streaming position must be sought again) */
	if (Fseek (t->off, pack[k].fh, 0) != (long) t->off
			|| Fread (pack[k].fh, n, d) != (long) n)
	{
		free (d);
		return NULL;
	}
	while (n & 3)
		d[n++] = 34;
	*len = n;
	return d;
}

/* LMC1992 master volume (0..40 = -80..0 dB) through the Microwire; 40 is
 * left alone until something else is asked */
static int lmc_master = 40, lmc_set;
static void
mw_write (unsigned short v)
{
	volatile unsigned short *mask = (volatile unsigned short *) 0xffff8924L;
	volatile unsigned short *data = (volatile unsigned short *) 0xffff8922L;
	long guard;
	for (guard = 0; *mask != 0x07ff && guard < 20000; guard++)
		;	/* (the previous word still shifting out) */
	*mask = 0x07ff;
	*data = v;
	for (guard = 0; *mask == 0x07ff && guard < 200; guard++)
		;	/* (until the shift has started) */
}

void
asnd_master (int step)
{
	if (step < 0)
		step = 0;
	if (step > 40)
		step = 40;
	if (step == lmc_master || snd_off)
		return;
	lmc_master = step;
	lmc_set = 1;
	mw_write (0x4c0 | step);	/* %10 011 dddddd: master volume */
}

/* how stereo effects are kept (asound.c, from the Positional Sound
 * Effects option); 1 = the format changed: effects must be loaded again */
int
asnd_fx_mode (int positional)
{
	/* (stage 59) positional effects on a stereo pack: mixed in by the
	 * kernel (UQM.LOG counts them) yet silent in Steem SSE on DharkStar's
	 * and David's machines; the option is left alone, the effects are
	 * L = R unless POSITNL.TST is there */
	static signed char pos_ok = -1;
	int t;
	if (pos_ok < 0)
	{
		extern int atari_test_flag (const char *name);
		pos_ok = atari_test_flag ("POSITNL.TST") != 0;
	}
	if (snd_st && positional && !pos_ok)
	{
		static char told;
		if (!told)
			log_add (log_Info, "sound: Positional Sound Effects is on, but"
					" effects on a stereo pack are left and right alike"
					" (POSITNL.TST: positional)");
		told = 1;
		positional = 0;
	}
	t = snd_st && positional;
	if (t == fx_tab)
		return 0;
	{	/* (stage 59) a voice playing in the old format would go through
		 * the other mixer: positional reads its bytes as pan-table
		 * offsets (an odd one: address error in asnd_smix1 - David's
		 * crash on leaving Setup with the menu's click playing) */
		int i;
		for (i = 0; i < NVOICE; i++)
			voice[i].len = 0;
	}
	fx_tab = t;
	return 1;
}

/* (stage 59) the format effect data must be in now: 0 mono (s + 34),
 * 1 stereo L = R (every byte twice), 2 positional (2 * byte) */
int
asnd_fx_fmt (void)
{
	return !snd_st ? 0 : fx_tab ? 2 : 1;
}

/* (stage 59) effect data from format 1 or 2 to the current one, in place
 * where it shrinks; 0 if it cannot (no memory, or mono) */
int
asnd_fx_convert (signed char **pd, unsigned long *pn, int from)
{
	unsigned char *d = (unsigned char *) *pd, *q;
	unsigned long n = *pn, i;
	int to = asnd_fx_fmt ();
	if (from == to)
		return 1;
	if (from == 1 && to == 2)
	{
		n /= 2;
		for (i = 0; i < n; i++)
			d[i] = (unsigned char) (2 * d[2 * i]);
		*pn = (n + 3) & ~3UL;
		for (i = n; i < *pn; i++)
			d[i] = 68;
		return 1;
	}
	if (from == 2 && to == 1)
	{
		q = malloc (2 * n);
		if (!q)
			return 0;
		for (i = 0; i < n; i++)
			q[2 * i] = q[2 * i + 1] = (unsigned char) (d[i] >> 1);
		free (d);
		*pd = (signed char *) q;
		*pn = 2 * n;
		return 1;
	}
	return 0;
}

/* an effect sample just loaded (s + 34 bytes, n a multiple of 4), made
 * ready for the kernel: mono as it is; stereo + positional: 2 * byte
 * (pan-table offsets); stereo: every byte twice (L = R), so the mono
 * mixers do it at their cost. *d and *n may change. */
void
asnd_fx_prepare (signed char **pd, unsigned long *pn)
{
	signed char *d = *pd, *q;
	unsigned long n = *pn, i;
	if (!snd_st)
		return;
	if (fx_tab)
	{
		for (i = 0; i < n; i++)
			d[i] = (signed char) (2 * (unsigned char) d[i]);
		return;
	}
	q = malloc (2 * n);
	if (!q)
	{	/* (no memory: the first half, in place) */
		log_add (log_Warning, "sound: no memory for a stereo effect");
		n /= 2;
		n &= ~3UL;
		for (i = n; i-- > 0; )
			d[2 * i] = d[2 * i + 1] = d[i];
		*pn = 2 * n;
		return;
	}
	for (i = 0; i < n; i++)
		q[2 * i] = q[2 * i + 1] = d[i];
	free (d);
	*pd = q;
	*pn = 2 * n;
}

void
asnd_pan (int ch, int x)
{	/* x: pixels from the middle of the battle screen (UQM's position) */
	int p = x < -80 ? 0 : x < -24 ? 1 : x <= 24 ? 2 : x <= 80 ? 3 : 4;
	if (ch >= 0 && ch < NVOICE)
		voice[ch].pan = p;
}

static void
cap_write (void)
{
	long fh = Fcreate ("SNDCAP.RAW", 0);
	if (fh >= 0)
	{
		if (cap_wrapped)
		{	/* (CAPEND.TST) the ring unrolled: oldest first */
			long h = cap_n;
			Fwrite (fh, cap_max - h, cap + h);
			if (h)
				Fwrite (fh, h, cap);
			cap_n = cap_max;
		}
		else
			Fwrite (fh, cap_n, cap);
		Fclose (fh);
	}
	log_add (log_Info, "sound: capture written, %ld bytes; %lu resyncs,"
			" %lu starved fills; longest poll gap %lu ms (%p to %p)",
			cap_n, asnd_resyncs, asnd_starved, poll_gap * 5, poll_gap_from,
			poll_gap_at);
	cap = NULL;
}

void
asnd_exit (void)
{
	ar_settle ();	/* (stage 62) a read in flight ends first */
	asnd_on = 0;
	asnd_dma_off ();
	if (lmc_set)
		mw_write (0x4c0 | 40);	/* (0 dB again for the desktop) */
	if (cap && cap_n)
		cap_write ();
	log_add (log_Info, "sound: %lu bytes played, %lu resyncs, %lu starved"
			" fills", asnd_filled, asnd_resyncs, asnd_starved);
	log_add (log_Info, "sound: effects %lu started, %lu refused, %lu bytes"
			" with an effect mixed in; %s effects", fx_started, fx_refused,
			fx_mixed, !snd_st ? "mono" : fx_tab ? "positional"
			: "stereo L = R");
	asnd_rd_report ("the end");
	log_add (log_Info, "disk: own ACSI reads %lu (%lu sectors), %lu errors%s",
			adisk_reads, adisk_secs, adisk_errs, "");
	{	/* (stage 65) */
		extern unsigned long hw_cb_early;
		extern unsigned long hw_cb_nomg;
		extern unsigned short hw_cb_mgmin;
				if (hw_cb_early)	/* (stage 70: every split that can) */
			log_add (log_Info, "bands: %lu splits fired a line early, Timer B"
					" armed for the next at once", hw_cb_early);
		extern volatile unsigned long hw_ln_fr, hw_ln_n, hw_ln_late;
		extern volatile short cb_lnmin;	/* (stage 85) */
		extern volatile unsigned long hw_cb_nmbl;	/* (stage 84) */
		extern volatile unsigned short hw_cb_nmln;
		if (hw_ln_fr)
			log_add (log_Info, "bands: %lu frames with lean splits (timed by"
					" Timer B's clock): %lu, %lu late; the least margin at the"
					" first look %d bytes", hw_ln_fr, hw_ln_n, hw_ln_late,
					-cb_lnmin);
		if (hw_cb_mgmin != 0x7fff || hw_cb_nomg)	/* (not at 50Hz 200) */
			log_add (log_Info, "bands: margin at the split's first look: the"
					" least %u bytes before its line's end (~%u cycles); %lu"
					" first looks at or past it (%lu below the border; the"
					" last at line %u)", hw_cb_mgmin == 0x7fff ? 0
					: hw_cb_mgmin, hw_cb_mgmin == 0x7fff ? 0
					: hw_cb_mgmin * 4u, hw_cb_nomg, hw_cb_nmbl, hw_cb_nmln);
		if (hold_st_n + hold_st_no + hold_sp_n + hold_sp_no)
			log_add (log_Info, "sound: held whole in RAM (no disk while they"
					" play): tunes %lu (%lu KB), streamed %lu; speech tracks"
					" %lu (%lu KB, %lu of them in part), streamed %lu; read"
					" errors %lu", hold_st_n, hold_st_kb, hold_st_no, hold_sp_n,
					hold_sp_kb, hold_sp_part, hold_sp_no, hold_fail);
		if (hold_chk_n)
			log_add (log_Info, "disk: DDCHK: %lu held reads compared with"
					" GEMDOS's, %lu differ", hold_chk_n, hold_chk_bad);
		if (asnd_mod_n)
		{	/* (stage 73) the module replay's cost: its share of the
			 * time its sound lasts */
			unsigned long secs10 = asnd_mod_bytes * 10
					/ (snd_rate * (snd_st ? 2 : 1));
			log_add (log_Info, "sound: module files read ahead %lu, in part %lu",
				mp_hits, mp_part);
		if (tl_n || tl_lost_n)
			log_add (log_Info, "sound: %lu of the modules as tiles, %lu from"
					" the sound pack for want of room, %lu tunes"
					" stopped for memory", tl_n, tl_stream_n, tl_lost_n);
		log_add (log_Info, "sound: modules played %lu (failed %lu), %lu.%lu"
					" s of sound mixed in %lu ms: %lu %% of the CPU while one"
					" plays%s", asnd_mod_n, asnd_mod_fail, secs10 / 10,
					secs10 % 10, asnd_mod_ticks * 5, secs10 ? asnd_mod_ticks
					* 5 / secs10 : 0, mod_half ? " (6 kHz)" : "");
		}
		{	/* (stage 72) the first looks' margins */
			extern unsigned long hw_cb_mghist[6];
			log_add (log_Info, "bands: frames by their least first-look margin"
					" (bytes before the line's end; under 32 the splits"
					" chain): under 16 %lu,"
					" 16-31 %lu, 32-63 %lu, 64-127 %lu, 128-255 %lu, 256+ %lu",
					hw_cb_mghist[0], hw_cb_mghist[1], hw_cb_mghist[2],
					hw_cb_mghist[3], hw_cb_mghist[4], hw_cb_mghist[5]);
		}
		{	/* (stage 72) keyboard / joystick bytes lost */
			extern unsigned long hw_acia_ovr, hw_acia_cpoll;
			log_add (log_Info, "input: keyboard ACIA overruns %lu (each: keys"
					" and sticks let go, the IKBD asked for the sticks);"
					" bytes read by the band chain %lu", hw_acia_ovr,
					hw_acia_cpoll);
			{	/* (stage 98) */
				extern unsigned long hw_acia_stuck, hw_joy_asked,
						hw_joy0_mouse;
				extern volatile unsigned char hw_joy0_ok;
				log_add (log_Info, "input: the ACIAs' line found low with no"
						" interrupt %lu times (served by hand); a held stick"
						" asked about %lu times; the mouse port: %lu times two"
						" opposite contacts (a mouse), now taken for %s",
						hw_acia_stuck, hw_joy_asked, hw_joy0_mouse,
						hw_joy0_ok ? "no stick" : "a stick");
			}
		}
		{	/* (stage 71) chained splits: a slowed CPU seen */
			extern unsigned long hw_cb_chained, hw_cb_chfr, hw_cb_chlate;
			extern unsigned short hw_cb_chmin;
			if (hw_cb_chained || hw_cb_chfr)
				log_add (log_Info, "bands: CPU slowed at a first look: %lu"
						" frames chained their splits, %lu splits reached"
						" by the chain (polled, no interrupt), %lu of them late;"
						" the chain's least slack %u bytes (~%u cycles)",
						hw_cb_chfr, hw_cb_chained, hw_cb_chlate,
						hw_cb_chmin == 0x7fff ? 0 : hw_cb_chmin,
						hw_cb_chmin == 0x7fff ? 0 : hw_cb_chmin * 4u);
		}
		{	/* (stage 67) */
			extern unsigned long hw_cb_skip, adisk_lst, adisk_lmv, adisk_tst,
					adisk_tmv;
			{	/* (stage 69) */
				extern unsigned long hw_cb_wp[4];
				extern unsigned short hw_cb_wpmax;
				log_add (log_Info, "bands: on-time splits whose colours went in"
						" after the line's pixels began: %lu up to 6 px, %lu up to"
						" 22, %lu up to 62, %lu more (the most %u px); %lu of them"
						" with an own read in flight", hw_cb_wp[0], hw_cb_wp[1],
						hw_cb_wp[2], hw_cb_wp[3], hw_cb_wpmax * 2u, hw_cb_wpo);
			}
			if (ar_dfr_n || ar_dfr_late)
				log_add (log_Info, "disk: own reads held for the band chain's end"
						" %lu polls, started anyway after 40 ms %lu times", ar_dfr_n,
						ar_dfr_late);
			log_add (log_Info, "disk: reads kept to the frame's free lines: %ld"
					" commands, %ld begun by a poll after 80 ms; %lu requests"
					" at once, %lu waited; %lu had no room for all of theirs",
					adisk_qpc, adisk_qlate, bw_starts, bw_waits, bw_tight);
			{	/* (stage 89) the drive, as measured */
				int c;
				for (c = 0; c < 3; c++)
					log_add (log_Info, "disk: the drive: %s answered after (lines"
							" <40 <60 <80 <100 <120 <140 <160 <200 <300 more) %lu"
							" %lu %lu %lu %lu %lu %lu %lu %lu %lu; taken as %d-%d",
							c == 2 ? "reads that go on" : c ? "streams" : "loads", bw_hist[c][0], bw_hist[c][1],
							bw_hist[c][2], bw_hist[c][3], bw_hist[c][4],
							bw_hist[c][5], bw_hist[c][6], bw_hist[c][7],
							bw_hist[c][8], bw_hist[c][9], bw_lo[c] >> 3,
							bw_hi[c] >> 3);
				{
					extern long adisk_glitch;
					if (adisk_glitch)	/* (stage 92) */
						log_add (log_Info, "disk: %ld end signals in the middle"
								" of a read that were none: not stopped there",
								adisk_glitch);
				}
				{
					extern long adisk_noint, adisk_syncs, adisk_nosync;
					if (adisk_syncs)
						log_add (log_Info, "disk: the drive asked again after a"
								" command without a proper end %ld times (%ld in"
								" vain); %ld reads whole without its end signal",
								adisk_syncs, adisk_nosync, adisk_noint);
				}
				{
					extern long adisk_late, adisk_latem;
					if (adisk_late)
						log_add (log_Info, "disk: the drive's end signal came"
								" late %ld times (the drive saving what was"
								" written), %ld ms at most", adisk_late,
								adisk_latem * 5);
				}
				log_add (log_Info, "disk: the drive: lines from command to end:"
						" up to 4 KB %lu (%lu reads), 8 KB %lu (%lu), 32 KB %lu"
						" (%lu), more %lu (%lu)",
						bw_szl[0] / (bw_szn[0] + !bw_szn[0]), bw_szn[0],
						bw_szl[1] / (bw_szn[1] + !bw_szn[1]), bw_szn[1],
						bw_szl[2] / (bw_szn[2] + !bw_szn[2]), bw_szn[2],
						bw_szl[3] / (bw_szn[3] + !bw_szn[3]), bw_szn[3]);
			}
			while (bw_log && bw_logn > 0)
				bw_logn--, log_add (log_Info, "load: at %ld, %ld bytes, %ld late"
						" colours, VBL %ld", bw_log[bw_logn][0], bw_log[bw_logn][1],
						bw_log[bw_logn][2], bw_log[bw_logn][3]);
			log_add (log_Info, "disk: UQM.PAK reads with bands on display (and"
					" their colours in late): talks %lu (%lu), else up to 2 KB"
					" %lu (%lu), 8 KB %lu (%lu), more %lu (%lu)", bw_ln[0],
					bw_lw[0], bw_ln[1], bw_lw[1], bw_ln[2], bw_lw[2], bw_ln[3],
					bw_lw[3]);
			if (hw_cb_skip)
				log_add (log_Info, "bands: %lu splits skipped (their line already"
						" past after a long hold)", hw_cb_skip);
			if (adisk_tst || adisk_tmv)
				log_add (log_Info, "disk: the CPU waiting for own reads: %lu loops"
						" a tick with the DMA's counter standing (%lu ticks), %lu"
						" while it moved (%lu ticks) - the DMA's bus use leaves the"
						" CPU %lu%%", adisk_tst ? adisk_lst / adisk_tst : 0,
						adisk_tst, adisk_tmv ? adisk_lmv / adisk_tmv : 0, adisk_tmv,
						adisk_tst && adisk_tmv && adisk_lst ? (unsigned long)
						((adisk_lmv * 100.0 / adisk_tmv) / ((double) adisk_lst
						/ adisk_tst)) : 0);
		}
	}
	{	/* (stage 64) */
		extern unsigned long adisk_dbit;
		if (adisk_dbit)
			log_add (log_Info, "disk: %lu own reads complete (the DMA's address"
					" counter at the end) with the DMA status's error bit low -"
					" taken as read", adisk_dbit);
	}
	if (adisk_reads)	/* (stage 62) */
	{
		unsigned long k = ar_nbg + ar_nwait ? ar_nbg + ar_nwait : 1;
		log_add (log_Info, "disk: own reads in the background %lu, waited"
				" for %lu (a tune's or a clip's start%s), %lu straight into"
				" the ring, %lu redone through GEMDOS", ar_nbg, ar_nwait,
				ar_nobg ? ", NOBGREAD.TST: all" : "", adisk_direct, ar_redo);
		log_add (log_Info, "disk: own reads' CPU time %lu ms (%lu us a read:"
				" command %lu us at most, copies), waits for their end %lu ms;"
				" in flight %lu us a read (%lu ms at most); GEMDOS / BIOS calls"
				" that waited for one %lu", ar_cpu * 26 / 1000, ar_cpu * 26 / k,
				ar_cmax * 26, ar_wt * 26 / 1000, ar_fly * 26 / k,
				ar_flymax * 26 / 1000, adisk_gwaits);
	}
	{
		extern void auio_pack_log (void);
		auio_pack_log ();
	}
	if (pk_own_n)	/* (stage 62) */
		log_add (log_Info, "disk: UQM.PAK's own reads %lu (%lu KB, %lu"
				" commands, %lu ms with the sound's polls), late band splits"
				" during them %lu", pk_own_n, pk_own_kb >> 10, pk_own_cmd,
				pk_own_t * 26 / 1000, pk_own_late);
	if (dd_chk)
		log_add (log_Info, "disk: DDCHK: %lu reads compared with GEMDOS's,"
				" %lu differ", dd_chk_n, dd_chk_bad);
	log_add (log_Info, "disk: reads %lu ms at most, %lu.%02lu x the real STE's"
			" (Iron Seed's HWCHECK) at the end (7 in 8 reads quicker; the"
			" slowest %lu.%02lu x)", rd_longest * 26 / 1000,
			rd_slow >> 8, (rd_slow & 255) * 100 >> 8, rd_smax >> 8,
			(rd_smax & 255) * 100 >> 8);
	log_add (log_Info, "disk: late band splits during UQM.PAK reads %lu (%lu"
			" KB, %lu reads over 16 KB), during stream reads %lu (%lu KB);"
			" bottom borders lost %lu / %lu", pk_late, pk_bytes >> 10, pk_big,
			rd_late, rd_bytes >> 10, pk_blate, rd_blate);
	log_add (log_Info, "disk: %lu UQM.PAK reads (%lu waited for a safe moment);"
			" sound: %lu stream reads, %lu polls waited, %lu read at once (ring"
			" at half), %lu made smaller to fit the bands' gap, %lu fit"
			" nowhere (%lu of them 8 KB)%s%s", asnd_pk_n, asnd_pk_wait, asnd_rd_n,
			asnd_rd_wait, asnd_rd_forced, rd_fit_small, rd_fit_n, rd_fit_big,
			rd_nogate ? " (NORDGATE)" : "",
			atari_slowhd ? (atari_slowhd & 2 ? " (SLOWHD: reads hold the interrupts)" : " (SLOWSTR: stream reads hold the interrupts)") : "");
	{	/* (stage 49) plangen.c: orbit entries with UQM.PAK's _orbt record */
		extern long atari_orbt_hits, atari_orbt_miss;
		if (atari_orbt_hits || atari_orbt_miss)
			log_add (log_Info, "orbit table: %ld of %ld orbit entries from "
					"UQM.PAK", atari_orbt_hits, atari_orbt_hits
					+ atari_orbt_miss);
	}
}

/* (stage 59) the effect counters, at battle start / end and on exit */
void
asnd_fx_log (const char *where)
{
	log_add (log_Info, "sound: effects at %s: %lu started, %lu refused, %lu"
			" bytes with an effect mixed in, %lu cut (data freed); %s"
			" effects", where, fx_started, fx_refused, fx_mixed, fx_cut,
			!snd_st ? "mono" : fx_tab ? "positional" : "stereo L = R");
	if (fx_tab)
		log_add (log_Info, "sound: positional effect bytes by pan, left to"
				" right: %lu %lu %lu %lu %lu", fx_panb[0], fx_panb[1],
				fx_panb[2], fx_panb[3], fx_panb[4]);
}

void
asnd_log (void)
{
	if (snd_rate)
	{
		log_add (log_Info, "sound: %lu bytes played, %lu resyncs, %lu"
				" starved fills (speech %lu); longest poll gap %lu ms (%p to"
				" %p)", asnd_filled, asnd_resyncs, asnd_starved,
				asnd_spk_starved, poll_gap * 5, poll_gap_from, poll_gap_at);
		poll_gap = 0;	/* (stage 55: the longest since the last line) */
		log_add (log_Info, "sound: effects %lu started, %lu refused, %lu"
				" bytes with an effect mixed in; %s effects", fx_started,
				fx_refused, fx_mixed, !snd_st ? "mono" : fx_tab
				? "positional" : "stereo L = R");
	}
}

/* ------------------------------------------------------------ effects */
void
asnd_play (int ch, const signed char *data, unsigned long len,
		unsigned long rate)
{
	int i, n = 0, old = -1;
	(void) rate;
	if (!asnd_on || nosfx || ch < 0 || ch >= NVOICE)
	{
		if (fx_refused++ < 20)
			log_add (log_Warning, "sound: effect refused (sound %s, %s,"
					" channel %d)", asnd_on ? "on" : "off", nosfx ? "NOSFX"
					: "effects allowed", ch);
		return;
	}
	voice[ch].len = 0;
	len &= ~3UL;
	if (!len || !data)
	{
		if (fx_refused++ < 20)
			log_add (log_Warning, "sound: effect refused (channel %d: %s)",
					ch, data ? "no length" : "no data");
		return;
	}
	fx_started++;
	for (i = 0; i < NVOICE; i++)
		if (voice[i].len)
		{
			n++;
			if (old < 0 || (long) (voice[i].start - voice[old].start) < 0)
				old = i;
		}
	if (n >= MAXMIX)
		voice[old].len = 0;	/* the oldest makes room */
	voice[ch].ptr = data;
	voice[ch].start = ++voice_seq;
	voice[ch].pan = 2;
	voice[ch].len = len;
	asnd_nvoice = 1;	/* (the VBL counts again) */
}

void asnd_stop (int ch) { if (ch >= 0 && ch < NVOICE) voice[ch].len = 0; }
int asnd_playing (int ch) { return ch >= 0 && ch < NVOICE && voice[ch].len != 0; }
void asnd_volume (int ch, int vol) { (void) ch; (void) vol; }

/* a sample is about to be freed */
void
asnd_forget_data (const signed char *data, unsigned long len)
{
	int i;
	for (i = 0; i < NVOICE; i++)
	{
		const signed char *p = voice[i].ptr;
		if (voice[i].len && p >= data && p <= data + len)
		{
			voice[i].len = 0;
			if (fx_cut++ < 20)
				log_add (log_Warning, "sound: effect on channel %d stopped:"
						" its data was freed while it played", i);
		}
	}
}

/* ------------------------------------------------------------ music */
/* (stage 41) MODs that loop by themselves: the order list ends with a
 * backward position jump (Bxx). The PC's MikMod decoder is opened with
 * loop = 1 (modaud.c), so such a tune never ends, even played "once"
 * (PlayMusic (..., FALSE, ...)): the slideshows play their tune that way.
 * The pack's "once" end (libopenmpt's first pass) stopped the intro's
 * tune 138 s in, at the "skeleton of one starship" slide. Of the tunes
 * played once only these two loop by themselves (tools/modflow.py lists
 * every MOD's end; the comm tunes in its list are played looped anyway). */
static const char *const self_loop[] = {
	"base/cutscene/intro/introx.mod",
	"base/cutscene/ending/victoryf.mod",
};
#define TUNE_SELFLOOP 0x01000000L	/* handle bit: plays looped always */

/* tune handle for a content path ("base/battle/battle.mod"): pack << 16 +
 * index + 1 (+ TUNE_SELFLOOP), 0 = not in MUSIC.PAK */
#define TUNE_MOD 0x02000000L	/* (stage 73) handle bit: MODULES.PAK's */

long
asnd_tune_find (const char *path)
{
	int k;
	unsigned i;
	long h;
	struct tune *t = NULL;
	if (atari_musmode && mpk.n)
	{	/* (stage 73) the module, when the setup asks for them */
		unsigned long hd = 2166136261UL;	/* FNV-1a, as pack_find */
		const char *q = *path == '/' ? path + 1 : path;
		long lo = 0, hi = mpk.n - 1;
		for (; *q; q++)
		{
			unsigned char c = *q;
			if (c >= 'A' && c <= 'Z')
				c += 32;
			hd ^= c;
			hd = (hd << 24) + (unsigned long) (unsigned short) hd * 0x193U
					+ ((unsigned long) (unsigned short) (hd >> 16) * 0x193U
					<< 16);
		}
		while (lo <= hi)
		{
			long mid = (lo + hi) >> 1;
			if (mpk.t[mid].hash == hd)
			{
				h = TUNE_MOD + mid + 1;
				for (i = 0; i < sizeof self_loop / sizeof self_loop[0]; i++)
					if (!strcmp (path, self_loop[i]))
						h |= TUNE_SELFLOOP;
				return h;
			}
			if (mpk.t[mid].hash < hd)
				lo = mid + 1;
			else
				hi = mid - 1;
		}
	}
	t = pack_find (path, 0, &k);
	if (!t)
		return 0;
	h = ((long) k << 16) + (t - pack[k].t) + 1;
	for (i = 0; i < sizeof self_loop / sizeof self_loop[0]; i++)
		if (!strcmp (path, self_loop[i]))
			h |= TUNE_SELFLOOP;
	return h;
}

/* ------------------------------------------------------------ disk reads
 * (stage 38) and the raster timing. On a real STE a hard disk read holds
 * the interrupt mask for up to ~5 lines at a time (Iron Seed's HWCHECK,
 * Project ref-hwcheck-measurements.md: 80-98 % of Timer B interrupts late
 * while a read runs) - the bottom border's Timer B has ~2.7 lines of
 * slack, a raster band split less. Hatari's and Steem's GEMDOS drives are
 * instant, so this never shows there; SLOWHD.TST makes Hatari hold the
 * mask after each read as such a driver would (hw.s hw_hdsim).
 * The streams (music, speech: 4 KB chunks from main code's polls, several
 * times a frame) therefore start a read only when the next border switch
 * and band split are far enough away (rd_need) - unless their ring is
 * down to half (then at once: never a gap in the sound for this).
 * Loading (UQM.PAK reads) is not held back: the screen is not changing
 * much then and loading time counts more. NORDGATE.TST: reads at once. */
extern volatile unsigned char hw_hz60;	/* (stage 40) 60 Hz frames */
extern volatile long hw_vofs;
extern volatile short hw_vis_lines;
#define FRAME_LINES (hw_hz60 ? 263 : 313)	/* 50 Hz (PAL) / 60 Hz lines */

/* How long a read takes is measured (rd_clock: 26 us units) and kept as
 * a factor of the model below - the real STE's reads in Iron Seed's
 * HWCHECK: 16 KB in 15 ms, 64 KB in 50 ms = 3.5 ms + 0.72 us a byte. 256
 * = as that disk; up at once to the slowest read seen, down 1/32 a read.
 * Hatari's and Steem's GEMDOS drives take next to nothing: the factor
 * stays near 0 there, the margin is the 16 lines of the poll itself, and
 * nothing waits. */

static unsigned long
rd_clock (void)
{	/* Timer C counts 192 .. 1 per 200 Hz tick (TOS's set-up, also ours) */
	unsigned long t;
	unsigned char c;
	do
	{
		t = TICKS_200;
		c = *(volatile unsigned char *) 0xfffffa23L;
	} while (t != TICKS_200);
	return t * 192 + (192 - c);
}

unsigned long atari_clock26 (void) { return rd_clock (); }	/* (stage 62) */

static unsigned long
rd_model_us (long n)
{
	return 3500 + ((unsigned long) n >> 8) * 185;
}

/* lines a read of n bytes is expected to take, with the poll's margin;
 * 0 = under 3 ms: a fast drive (an emulator's: Hatari's reads make the
 * factor ~0.1-0.3, a 4 KB read ~2 ms at most; the real STE's took 6.5),
 * never worth a wait */
static int
rd_need (long n)
{
	unsigned long us = (rd_model_us (n) >> 4) * rd_slow >> 4;
	if (us < 3000)
		return 0;
	if (us > 60000)
		us = 60000;
	return (int) (us >> 6) + 16;
}

static void
rd_learn (unsigned long t0, long n)
{
	unsigned long d = rd_clock () - t0, s;
	if (d > 200 * 192)
		return;		/* (a second or more: the clock was held) */
	if (d > rd_longest)
		rd_longest = d;
	s = (d * 26 << 4) / (rd_model_us (n) >> 4);	/* 1/256 */
	if (s > 2048)
		s = 2048;
	if (s > rd_smax)
		rd_smax = s;
	/* (stage 60) up 1/16 for a slower read, down 1/112 for a quicker one:
	 * it settles where ~7 reads in 8 are quicker. Stage 38-59 went up at
	 * once to the slowest read seen and down 1/32 a read: one slow read
	 * (a VBL of 10-15 ms in it, a seek) held the gate at that for ~100
	 * reads - a real STE's log ended at 3.23 x, and then not even 1 KB
	 * "fit" a 200-line picture's gap: every stream read went at the gap's
	 * start whatever its size */
	if (rd_oldslow)
	{	/* OLDSLOW.TST: stage 38-59's estimate, for comparison */
		if (s > rd_slow)
			rd_slow = s;
		else
			rd_slow -= rd_slow >> 5;
	}
	else if (!rd_slow || (s > rd_slow + (rd_slow >> 1) && rd_n_learn < 4))
		rd_slow = s;	/* (the first reads: start from them) */
	else if (s > rd_slow)
		rd_slow += (rd_slow >> 4) + 1;
	else
		rd_slow -= (rd_slow + 111) / 112;
	rd_n_learn++;
}

/* (stage 60) a stream read's time and the late band splits during it */
static void
rd_note (unsigned long d, long n, long late)
{
	int c = n <= 1024 ? 0 : n <= 2048 ? 1 : 2, k;
	unsigned long l = d * 13 >> 5;	/* 26 us units -> lines */
	for (k = 0; k < 7 && l >= (unsigned long) rd_tb[k]; k++)
		;
	rd_th[c][k]++;
	k = late <= 2 ? (int) late : late <= 5 ? 3 : late <= 10 ? 4 : 5;
	rd_lh[k < 0 ? 0 : k]++;
	rd_tn++;
}

/* (stage 60) UQM.LOG: the stream reads since the last report (Alt+Help's
 * mark, the end) */
void
asnd_rd_report (const char *where)
{
	char b[3][48];
	int c, k;
	if (!rd_tn)
		return;
	for (c = 0; c < 3; c++)
	{
		char *p = b[c];
		for (k = 0; k < 8; k++)
			p += sprintf (p, "%s%u", k ? " " : "", rd_th[c][k]);
	}
	log_add (log_Info, "disk: %lu stream reads up to %s; display lines each"
			" took (<25 <50 <75 <100 <150 <200 <313 more) 1 KB %s, 2 KB %s,"
			" 4 KB %s; late band splits each (0 1 2 3-5 6-10 11+) %u %u %u %u"
			" %u %u; the gate's factor %lu.%02lu (slowest %lu.%02lu)", rd_tn,
			where, b[0], b[1], b[2], rd_lh[0], rd_lh[1], rd_lh[2], rd_lh[3],
			rd_lh[4], rd_lh[5], rd_slow >> 8, (rd_slow & 255) * 100 >> 8,
			rd_smax >> 8, (rd_smax & 255) * 100 >> 8);
	memset (rd_th, 0, sizeof rd_th);
	memset (rd_lh, 0, sizeof rd_lh);
	rd_tn = 0;
}

/* lines from display line d to the next start of display line x */
static int
rd_gap (int d, int x)
{
	int g = x - d;
	return g < 0 ? g + FRAME_LINES : g;
}

/* (stage 58) the timing-critical Timer Bs of a frame, in display lines (a
 * split's fires at its line L - 2), in order; the count. Only splits the
 * chain makes: a line above the display (view offset: set by the VBL) or
 * below its end (200 lines: hw.s stops the chain there) is no interrupt -
 * stage 38-57 counted them, and a 200-line picture's bands below line 200
 * left no stretch long enough: every stream read waited for its ring to
 * be half empty, then read at once, anywhere (a real STE's log: 69 of 402) */
static int
rd_points (int *x)
{
	const unsigned char *t = (const unsigned char *) hw_cb_active;
	int n = 0, k, vis = hw_vis_lines;
	if (t)
	{
		int m = *(const unsigned short *) t;
		for (t += 2, k = 0; k < m && n < 46; k++, t += 40)
		{
			int l = *(const short *) (t + 4);
			if (l <= 0)
				continue;
			if (l > vis)
				break;
			l -= 2;
			if (hw_border_on && l > 196 && (!n || x[n - 1] < 196))
				x[n++] = 196;
			x[n++] = l;
		}
	}
	if (hw_border_on && (!n || x[n - 1] < 196))
		x[n++] = 196;	/* Timer B for the border (hw.s) */
	return n;
}

/* the longest stretch of a frame without such an interrupt (lines) */
static int
rd_gmax (const int *x, int n)
{
	int k, g;
	if (!n)
		return FRAME_LINES;
	g = x[0] + FRAME_LINES - x[n - 1];
	for (k = 1; k < n; k++)
		if (x[k] - x[k - 1] > g)
			g = x[k] - x[k - 1];
	return g;
}

/* 1 = a read started now, of need lines, ends before the next timing-
 * critical interrupt - or, where no stretch of the frame between two of
 * them is that long, now is the start of the longest one (the read then
 * runs over the fewest splits: just after the border, the next frame's
 * first bands) */
/* (stage 58) where the beam is while the video counter stands still (the
 * borders): stage 38's gate took every moment after the display for line
 * 209 and every moment before it for line -1, so 4 KB reads started late
 * in the bottom border or in the top one and ran over the first bands.
 * hw.s notes the frame timer (MFP Timer A, 12288 Hz, free-running) at
 * each on-time band split and at the border's switch: display line, VBL.
 * The line now is that one plus the ticks since (1.27 lines a tick), in
 * the frame's cyclic lines (display line 0 .. FRAME_LINES - 1: the borders
 * after the display's end). -1: no anchor this frame (or the timer off:
 * NOFPCHK.TST) */
extern volatile unsigned char hw_an_ta, hw_fp_on;
extern volatile short hw_an_line;
extern volatile long hw_an_vbl, hw_vbl_count;
static int
rd_anchor (int top)
{
	unsigned t;
	int d;
	long v = hw_vbl_count - hw_an_vbl;
	if (!hw_fp_on || !hw_an_vbl || v > 1 || (v == 1 && !top))
		return -1;
	t = (unsigned char) (hw_an_ta - *(volatile unsigned char *) 0xfffffa1fL);
	d = hw_an_line + (int) ((t * (hw_hz60 ? 164u : 163u)) >> 7);
	return d >= FRAME_LINES ? d - FRAME_LINES : d;
}

/* (stage 89) Where a read's bytes land. DharkStar's logs: a drive answers
 * a command after ~6-9 ms (100-140 display lines), then brings a sector in
 * ~5 lines, and only these cost the CPU (it runs at ~53 % meanwhile, a
 * band split then goes in up to two lines late, a lean one a whole line).
 * Stage 88 took it for an answer at once and slow bytes: it began its
 * pieces where the frame's work ends, and they came in over the next
 * frame's bands. Now the command goes out so much earlier that the bytes
 * land between the frame's last timed work and the next frame's first.
 * The answer's time is measured at each read's end (adisk.s ad_end): its
 * low and high twentieths, apart for loads (0: often the next sectors) and
 * the streams (1). */
#define BW_RATE 5	/* display lines a sector */

static void
bw_note (long cnt, int cls)
{
	extern volatile unsigned char adisk_ta0, adisk_ta1, adisk_tok;
	extern volatile long adisk_hz0, adisk_hz1;
	static const short lim[9] = {40, 60, 80, 100, 120, 140, 160, 200, 300};
	long t, hz;
	int l, i, s;
	if (!adisk_tok || !hw_fp_on || adisk_hz1 - adisk_hz0 > 100)
		return;
	adisk_tok = 0;
	t = (unsigned char) (adisk_ta0 - adisk_ta1);
	hz = (adisk_hz1 - adisk_hz0) * 61;
	while (t + 128 < hz)
		t += 256;
	l = (int) (t * 163 >> 7);
	i = cnt <= 8 ? 0 : cnt <= 16 ? 1 : cnt <= 64 ? 2 : 3;
	bw_szn[i]++;
	bw_szl[i] += l;
	l -= (int) cnt * BW_RATE;
	if (l < 0)
		l = 0;
	for (i = 0; i < 9 && l >= lim[i]; i++)
		;
	bw_hist[cls][i]++;
	/* (stage 92) DharkStar's drive answers one load in ten in 40-60 lines,
	 * the others in 120-140: one of those opened the range to "48-141" for
	 * tens of reads, and nothing fitted a frame's free lines. A quick one
	 * is left out where the range is a slow one's (its bytes come early,
	 * over the picture's last bands: that one read) - unless four come in a
	 * row, a drive that is quick from now on. Not for the reads that go on
	 * (cls 2): both are usual there. */
	{
		static unsigned char quick[3];
		if (cls != 2 && l < 90)
		{
			if (bw_hi[cls] > 110 * 8 && quick[cls] < 4)
			{
				quick[cls]++;
				if (bw_lo[cls] < 90 * 8)
					bw_lo[cls] = 100 * 8;
				return;
			}
		}
		else
		{
			quick[cls] = 0;
			if (cls != 2 && bw_lo[cls] < 90 * 8)
				bw_lo[cls] = (l - 8) * 8;
		}
	}
	l *= 8;
	s = bw_seen[cls] < 16 ? 4 : 1;	/* (quicker at first) */
	if (bw_seen[cls] < 16)
		bw_seen[cls]++;
	bw_hi[cls] += l > bw_hi[cls] ? 38 * s : -2 * s;
	bw_lo[cls] += l < bw_lo[cls] ? -38 * s : 2 * s;
	if (bw_hi[cls] > 240 * 8)
		bw_hi[cls] = 240 * 8;
	if (bw_lo[cls] < 0)
		bw_lo[cls] = 0;
	if (bw_lo[cls] > bw_hi[cls])
		bw_lo[cls] = bw_hi[cls];
}

/* the lines with no timed work: *w0 .. *w1 (past the frame's end), 0 = none
 * anywhere */
static int
bw_lines (int *w0, int *w1)
{
	const short *tab = (const short *) hw_cb_active;
	int n = 0, a = 0, b = 0;
	if (!hw_fp_on)
		return 0;
	if (tab)
	{	/* entries of 40 bytes: address, line (hw.s CB_LINE) */
		n = *tab++;
		while (n > 0 && tab[2] <= 0)
			tab += 20, n--;
		if (n > 0)
			a = tab[2] - 3, b = tab[(n - 1) * 20 + 2] + 1;
	}
	if (n <= 0)
	{
		if (!hw_border_on)
			return 0;
		*w0 = 206, *w1 = FRAME_LINES + 190;	/* the switch alone */
		return 1;
	}
	*w1 = FRAME_LINES + a;
	*w0 = b;
	if (hw_border_on && b < 202)
	{	/* never over the switch (a border lost is 40 black lines): the
		 * larger side of it */
		if (190 - b > *w1 - 206)
			*w1 = 190;
		else
			*w0 = 206;
	}
	return 1;
}

/* (stage 90) DharkStar's drive answers a read that goes straight on from the
 * last one in 20-60 lines, any other in ~130: two classes for the loads (0,
 * 2), the streams mostly the second (1) */
static unsigned long bw_next, bw_nt;
static unsigned char bw_sc = 1;	/* the stream read being begun */

static int
bw_class (unsigned long lba, int cls)
{
	return lba && lba == bw_next && TICKS_200 - bw_nt <= 8 ? 2 : cls;
}

void
atari_beam_lba (unsigned long lba, long cnt)	/* (adisk.c: this read) */
{
	bw_sc = bw_class (lba, 1);
	(void) cnt;
}

void
atari_beam_end (unsigned long next)	/* (adisk.c: a read ended) */
{
	bw_next = next;
	bw_nt = TICKS_200;
}

/* where to begin a read of cnt sectors: the lines *from .. *to (from < to,
 * to may be past the frame's end), 0 = anywhere (nothing timed on the
 * screen). *room = lines free in all */
static int
bw_aim (long cnt, int cls, int *from, int *to, int *room)
{
	int w0, w1, f, t, lo = bw_lo[cls] >> 3, hi = bw_hi[cls] >> 3,
			d = (int) cnt * BW_RATE;
	if (!bw_lines (&w0, &w1))
		return 0;
	*room = w1 - w0;
	f = w0 - lo;
	t = w1 - hi - d;
	if (t < f + 4)
	{	/* no room for all of it: the middle */
		f = (f + t) / 2 - 2;
		t = f + 4;
		bw_tight++;
	}
	while (f < 0)
		f += FRAME_LINES, t += FRAME_LINES;
	if (hw_border_on && f > 178 && f < 203)
	{	/* (a quick drive) the command's own bytes, ~11 lines, not over
		 * the switch */
		f = 203;
		if (t < f + 4)
			t = f + 4;
	}
	*from = f;
	*to = t;
	return 1;
}

/* the sectors of one read that end inside the free lines, 0 = any number */
static int
bw_cap (int cls)
{
	int f, t, room, p;
	if (!adisk_gap || !bw_aim (1, cls, &f, &t, &room))
		return 0;
	p = (room - ((bw_hi[cls] - bw_lo[cls]) >> 3) - 12) / BW_RATE;
	return p < bw_min ? (int) bw_min : p;
}

/* (adisk_begin: a stream's read, at most max sectors) */
int
atari_beam_cap (int max)
{
	int p = bw_cap (1);
	return p && p < max ? p : max;
}

/* a stream's read of want sectors: *now = want: begin here, 0 = at the
 * split adisk_fln (hw.s dsk_spl) */
long
atari_beam_win (long *now, long want)
{
	extern volatile short adisk_fln;
	const short *tab = (const short *) hw_cb_active;
	int f, t, room, p, n, x, k;
	*now = want;
	if (!bw_aim (want, bw_sc, &f, &t, &room) || bw_urgent)
	{
		bw_starts++;
		return want;
	}
	p = rd_anchor (1);
	if (p >= 0)
	{
		if (p < f)
			p += FRAME_LINES;
		if (p >= f && p <= t)
		{
			bw_starts++;
			return want;
		}
	}
	bw_waits++;
	*now = 0;
	x = (f + t) / 2;
	while (x >= FRAME_LINES)
		x -= FRAME_LINES;
	adisk_fln = -1;
	if (!tab)
		return want;
	n = *tab++;
	while (n > 0 && tab[2] <= 0)
		tab += 20, n--;
	if (hw_border_on && x >= 200 && (n <= 0
			|| x - 200 <= FRAME_LINES + tab[2] - x))
		return want;	/* (nearer the switch than the first split) */
	if (x >= 200)
		x = 0;
	for (k = 0; k < n && tab[2] <= x; k++)
		tab += 20;
	if (!k)
		k = 1;
	if (n > 0)
		adisk_fln = n - k;
	return want;
}

/* a load over bands, or (stage 90) with the border open: at most this many
 * sectors now, and the beam is where they may begin: their bytes end before
 * the next timed work. As many as the lines from here on take - a load that
 * goes on from its last read is answered in 20-60 lines, so one read a frame
 * keeps most of the drive's speed. 0 = whole and at once */
static long
bw_load (long want, long all, int cls)
{
	int w0, w1, lo = bw_lo[cls] >> 3, hi = bw_hi[cls] >> 3, f, l, p, k, need,
			max;
	unsigned long t0;
	const short *tab = (const short *) hw_cb_active;
	if (!adisk_gap || !bw_lines (&w0, &w1))
		return 0;
	if (tab && *tab >= 4 && w1 - w0 < 130 && all > bw_max)
		return 0;
	f = w0 - lo;
	l = w1 - hi;	/* (the last line for the first sector's end) */
	if (hw_border_on && f > 178 && f < 203)
		f = 203;
	max = (l - f) / BW_RATE;
	need = want < 8 ? (int) want : 8;
	if (need > max)
		need = max;
	if (need < 2)
	{	/* (the answers spread too far: around the middle) */
		need = want < 8 ? (int) want : 8;
		f = l = (f + l - need * BW_RATE) / 2;
		l += need * BW_RATE + 6;
		bw_tight++;
	}
	while (f < 0)
		f += FRAME_LINES, l += FRAME_LINES;
	t0 = TICKS_200;
	for (;;)
	{
		p = rd_anchor (1);
		if (p >= 0)
		{
			if (p < f)
				p += FRAME_LINES;
			k = (l - p) / BW_RATE;
			if (p >= f && k >= need)
				break;
		}
		if (TICKS_200 - t0 >= 6)
		{
			k = need;
			break;
		}
	}
	return want < k ? want : k;
}

static int
rd_safe (int need)
{
	unsigned long c;
	long off;
	int d, f, best = 999, n, k, x[48], gmax;
	if (rd_nogate || !need)
		return 1;
	c = ((unsigned long) *(volatile unsigned char *) 0xffff8205L << 16)
			| ((unsigned) *(volatile unsigned char *) 0xffff8207L << 8)
			| *(volatile unsigned char *) 0xffff8209L;
	off = (long) (c - hw_shown - hw_vofs);
	if (off < 0 || off > 240L * 160)
		return 0;	/* (a flip's reload in progress: ask again later) */
	f = -1;
	if (off > 0 && off < hw_vis_lines * 160L)
		d = (int) ((unsigned long) off / 160u);
	else if ((f = rd_anchor (off == 0)) >= 0)
	{	/* a border: by the frame timer since the last anchor */
		d = f;
		if (off && d < hw_vis_lines)
			d = hw_vis_lines;	/* (the display has ended) */
		else if (d > 0 && d < hw_vis_lines)
			d = -1;			/* (not yet begun: the top border) */
	}
	else if (off == 0)
		d = -1;		/* the top border: display line 0 is next */
	else
		d = hw_vis_lines + 9;	/* after the display: the top border is near */
	n = rd_points (x);
	if (!n)
		return 1;
	gmax = rd_gmax (x, n);
	for (k = 0; k < n; k++)
	{
		int g = rd_gap (d, x[k]);
		if (g < best)
			best = g;
	}
	rd_last_d = d;
	rd_last_best = best;
	if (need > gmax - 16)
	{	/* it cannot fit between the splits: start it where the longest
		 * stretch begins (it runs over the fewest) - (stage 58) but
		 * never so that it reaches the next border's Timer B (a lost
		 * border is a black bottom for a frame, a late band edge a few
		 * lines; started after the last band split below the border,
		 * 60 Hz: line ~222, a slow drive's read reached the next one -
		 * Hatari: 12 -> 85 lost borders); a read too long for that too
		 * goes right after the border's switch (the next 16 lines: it
		 * then ends as late as it can) */
		int whole = need;
		need = gmax - 16 > 8 ? gmax - 16 : 8;
		if (hw_border_on)
		{
			if (d >= 196 && d < 200)
				return 0;
			if (whole < FRAME_LINES - 28 && rd_gap (d, 196) < whole + 24)
				return 0;
			if (best >= need)
				return 1;
			k = rd_gap (d, 200);
			return k == 0 || k >= FRAME_LINES - 16;
		}
	}
	rd_last_f = f;
	rd_last_off = off;
	return best >= need;
}

/* (stage 58) how much a stream should read now: the most of n (whole
 * 512-byte sectors, at least 1 KB) whose read fits the frame's longest
 * stretch without a timing-critical interrupt, with room to start it (a
 * poll comes once or twice a frame: a spin for the stretch's start was
 * tried - in Hatari the VBL's sound fill takes a 240-line picture's gap
 * start, and a read longer than the gap gains nothing from it). A slow drive's 4 KB read (HWCHECK's STE:
 * ~6.5 ms, 100 lines) does not fit a banded picture's gap at all (50 Hz:
 * 73 lines of border, 113 at 200 lines) and ran over the next frame's
 * first bands; 1-2 KB reads do, more often. Where even 1 KB does not
 * fit, n as before (fewer reads, each started at the gap's start). */
static long
rd_fit (long n, long unit, long space)
{
	int x[48], k, room, lo;
	long m;
	if (rd_nogate || !rd_need (n) || rd_nofit)
		return n;
	k = rd_points (x);
	if (!k)
		return n;
	if (rd_oldslow)
	{	/* (OLDSLOW.TST: stage 58's sizes) */
		room = rd_gmax (x, k) - 24;
		if (rd_need (n) <= room)
			return n;
		for (m = n >> 1; m >= 1024; m >>= 1)
			if (rd_need (m) <= room)
			{
				rd_fit_small++;
				return m;
			}
		rd_fit_n++;
		return n;
	}
	/* (stage 60) the most whole sectors that fit the frame's longest
	 * stretch (512 bytes at least, not 1 KB; a logical sector at least -
	 * less is the same disk access), with 16 lines for the poll, not 24
	 * (rd_need has 16 more). Where even the least does not fit, 8 KB if
	 * the ring has room: a read runs past the stretch by its time less the
	 * stretch, so when a read's own set-up is longer than the stretch,
	 * fewer and longer reads run past fewer times (where the set-up fits,
	 * the smallest read that fits is the least past: none) */
	room = rd_gmax (x, k) - 16;
	if (rd_need (n) <= room)
		return n;
	lo = unit > 512 ? (int) unit : 512;
	for (m = (n - 1) & -(long) lo; m >= lo; m -= lo)
		if (rd_need (m) <= room)
		{
			rd_fit_small++;
			return m;
		}
	rd_fit_n++;
	if (rd_need (lo) - 16 > room + 16 && space >= 8192L)
	{
		rd_fit_big++;
		return 8192L;
	}
	return n;
}

/* a stream may read now? (held is the bytes its ring still has to play) */
static int
rd_may (long held, long ring, long n)
{
	if (rd_safe (rd_need (n)))
		return 1;
	if (held >= ring / 2)
	{
		asnd_rd_wait++;
		return 0;
	}
	asnd_rd_forced++;
	return 1;
}

/* wait (spinning, ~20 ms at most) for a moment rd_safe likes: the reads
 * at a tune's or a speech clip's start, which cannot wait for a poll */
static int
rd_wait (long n)
{
	unsigned long t0 = TICKS_200;
	int need = rd_need (n), w = 0;
	if (rd_nogate || !need)
		return 0;	/* (a fast drive: no reason to wait) */
	while (!rd_safe (need) && TICKS_200 - t0 < 4)
		w = 1;
	return w;
}

/* (auio.c) a read of UQM.PAK: waits as the streams' first reads do, while
 * the measured reads are slow enough to matter (never on emulators); the
 * time it takes teaches rd_slow. Reads over 16 KB just go (they cannot
 * fit between two borders on a real disk anyway). */
unsigned long
atari_rd_begin (long n)
{
	asnd_pk_n++;
	if (n <= 16384L && !rd_nopkw)
	{	/* (stage 58) a read that can end before the next border's
		 * Timer B waits up to 1.5 frames for a moment rd_safe likes (a
		 * frame was often not enough: its window can be a few lines, and
		 * the VBL's own work can take them); one that cannot (longer than
		 * a frame on this drive) loses a border wherever it starts: at
		 * once */
		int need = rd_need (n);
		if (need && need < FRAME_LINES - 4)
		{
			unsigned long t0 = TICKS_200;
			int w = 0;
			while (!rd_safe (need) && TICKS_200 - t0 < 6)
				w = 1;
			if (w)
				asnd_pk_wait++;
		}
	}
	hw_rd_busy = 1;	/* (stage 57) late Timer Bs counted apart (hw.s) */
	pk_l0 = hw_cb_late;
	pk_b0 = hw_tb_late;
	return rd_clock ();
}
void
atari_rd_end (unsigned long t0, long n)
{
	if (atari_slowhd & 2)
		hd_sim (n);
	hw_rd_busy = 0;
	pk_late += hw_cb_late - pk_l0;
	pk_blate += hw_tb_late - pk_b0;
	pk_bytes += n;
	if (n > 16384L)
		pk_big++;
	rd_learn (t0, n);
}

static long
rd_fread (long fh, long n, void *buf)
{
	long r;
	unsigned long t0;
	if (rd_log)
	{	/* (a log line is a GEMDOS write: it disturbs the timing itself) */
		extern volatile long hw_vbl_count;
		int ok = rd_safe (rd_need (n));
		log_add (log_Info, "rd: VBL %ld line %d next %d need %d anchor %d off %ld%s",
				hw_vbl_count, rd_last_d, rd_last_best, rd_need (n), rd_last_f, rd_last_off,
				ok ? "" : " (not safe)");
	}
	t0 = rd_clock ();
	hw_rd_busy = 1;	/* (stage 57) */
	rd_l0 = hw_cb_late;
	rd_b0 = hw_tb_late;
	r = Fread ((short) fh, n, buf);
	asnd_rd_n++;
	if (atari_slowhd & 1)
		hd_sim (n);
	hw_rd_busy = 0;
	rd_late += hw_cb_late - rd_l0;
	rd_blate += hw_tb_late - rd_b0;
	rd_bytes += n;
	rd_note (rd_clock () - t0, n, hw_cb_late - rd_l0);
	rd_learn (t0, n);
	return r;
}

/* (stage 62) the stream's bytes, read: the ring's write position on */
static void
st_commit (unsigned short w, long n)
{
	st_pos += n;
	st_fpos = -1;
	st_w = (w + n) & (SRING - 1);
	if (st_pos >= st_end)
	{
		if (st_looping)
			st_pos = st_loop;
		else
			st_eof = 1;
	}
}
static void
sp_commit (unsigned short w, long n)
{
	sp_segpos += n;
	sp_fpos = -1;
	sp_w = (w + n) & (VRING - 1);
}

/* (stage 82) own read failures: strikes, forgiven one a AR_GOODS good
 * reads (ar_poll) */
#define AR_GOODS 32
static int ar_fails, ar_goods;
static long ar_fails_all;
/* (stage 62) the own read in flight: ended? (wait: wait for its end) - its
 * bytes go to their stream (if it is still the same tune / clip). An
 * error: that stream reads through GEMDOS from now on, this chunk too.
 * 1 = none in flight now */
extern long adisk_cut (void);
/* (stage 90) the ring that stream who fills has under 0.16 s left (stage 88:
 * 0.65, and a talk's first reads all went out over its bands): the wait for
 * a read's line is a frame at most */
static int
ar_low (int who)
{
	return who == 1 ? ((unsigned short) (st_w - st_r) & (SRING - 1)) < SRING / 16
			: who == 2 || who == 3
			? ((unsigned short) (sp_w - sp_r) & (VRING - 1)) < VRING / 32 : 0;
}

static int
ar_poll (int wait)
{
	int r, who;
	long n, fh;
	unsigned long t, c;
	signed char *dst;
	if (!ar_who)
		return 1;
	t = rd_clock ();
	if (ar_simr)
	{	/* (SLOWACSI.TST: ended before, held back until its time) */
		r = ar_simr;
		ar_simr = 0;
	}
	else if ((r = adisk_check (wait)) == 1)
		return 0;
	if (r == 2)
		bw_note ((ar_n + 511) >> 9, bw_sc);	/* (stage 89) */
	if (ar_sim)
	{	/* (SLOWACSI.TST) the bytes are not "there" before a real drive's
		 * time for them: Iron Seed's HWCHECK STE, 3.5 ms + 0.72 us a byte
		 * (Hatari's ACSI ends at once) - the stage 61 way waits for it */
		unsigned long need = rd_model_us (ar_n) / 26;
		while (rd_clock () - ar_t0 < need)
			if (!wait)
			{
				ar_simr = r;	/* (ended: held back) */
				return 0;
			}
	}
	who = ar_who;
	ar_who = 0;
	n = ar_n;
	if (wait)
	{	/* (the CPU waited for the read's end) */
		c = rd_clock ();
		ar_wt += c - t;
		t = c;
	}
	c = t - ar_t0;
	ar_fly += c;
	if (c > ar_flymax)
		ar_flymax = c;
	asnd_rd_n++;
	rd_late += hw_cb_late - ar_l0;
	rd_bytes += n;
	rd_note (c, n, hw_cb_late - ar_l0);
	if (who != 5 && (WHO_M (who) ? ar_gen != st_gen : ar_gen != sp_gen))
		return 1;	/* (the tune / clip changed: dropped) */
	dst = who == 5 ? (signed char *) mp_at (mp_got)
			: who == 3 ? (signed char *) sp_hold + sp_hf
			: who == 4 ? (signed char *) st_hold + st_hf
			: (who == 1 ? sring : vring) + ar_w;
	fh = who == 5 ? mpk.fh : WHO_M (who) ? mus_fh : sp_fh;
	if (r == 2 && aq_bounce_t (&c))
		ar_cpu += c;	/* (the bounce buffer's copy) */
	if (r == 2 && dd_chk)
	{	/* (test) the same bytes through GEMDOS */
		char *tb = malloc (n);
		if (tb)
		{
			dd_chk_n++;
			if (Fseek (ar_at, (short) fh, 0) != ar_at || Fread ((short) fh,
					n, tb) != n || memcmp (tb, dst, n))
				dd_chk_bad++;
			free (tb);
		}
	}
	if (r == 2 && ar_fails && ++ar_goods >= AR_GOODS)
	{	/* (stage 82) a strike forgiven after AR_GOODS good reads */
		ar_goods = 0;
		ar_fails--;
	}
	if (r != 2)
	{	/* this chunk through GEMDOS; (stage 65) the stream too from now
		 * on after the third failure (one slow read - a disk spinning
		 * up - no longer ends the own reads for good); (stage 82) three
		 * strikes close together: DharkStar's SD4ST missed the end of a
		 * read four times in ~700 (the same few sectors in both his
		 * runs, each fine through GEMDOS), and the third, a minute
		 * after the first two, sent his music through the driver for
		 * the rest of the run - its reads hold the interrupts (the
		 * late band splits marked "d") */
		int fails;
		struct adisk_file *df = who == 5 ? mpk.df : WHO_M (who) ? st_df
				: sp_df;
		ar_goods = 0;
		fails = ++ar_fails;
		ar_fails_all++;
		if (fails >= 3)
		{
			log_add (log_Warning, "disk: own ACSI read failed (%d close"
					" together, %ld in all) - the %s"
					" reads through GEMDOS from now on", fails, ar_fails_all, who == 5 ? "module"
					: WHO_M (who) ? "music" : "speech");
			if (df)
				df->n = 0;
			if (WHO_M (who))
				st_df = NULL;
		}
		else
			log_add (log_Warning, "disk: own ACSI read failed (%d close"
					" together, %ld in all) - this"
					" %s chunk through GEMDOS", fails, ar_fails_all, who == 5 ? "module"
					: WHO_M (who) ? "music" : "speech");
		ar_redo++;
		if (Fseek (ar_at, (short) fh, 0) != ar_at || rd_fread (fh, n, dst)
				!= n)
		{
			if (who == 1)
			{
				st_eof = 1;
				return 1;
			}
			memset (dst, 0, n);
		}
	}
	if (who == 1)
		st_commit (ar_w, n);
	else if (who == 3)
		sp_hf += n;
	else if (who == 4)
		st_hf += n;
	else if (who == 5)
		mp_got += n;
	else
		sp_commit (ar_w, n);
	return 1;
}

/* (stage 62) wait for a read in flight and let it land */
static void
ar_settle (void)
{
	extern long adisk_cut (void);
	if (!ar_who)
		return;
	/* (stage 88) only the piece running now is waited for, the rest left
	 * for later; all of it where its ring is less than half full */
	if (ar_who > 2 || (ar_who == 1
			? ((unsigned short) (st_w - st_r) & (SRING - 1)) >= SRING / 2
			: ((unsigned short) (sp_w - sp_r) & (VRING - 1)) >= VRING / 2))
	{
		long n = adisk_cut ();
		if (!n)
		{
			ar_who = 0;
			return;
		}
		ar_n = n;
	}
	ar_poll (1);
}

/* (stage 68) DharkStar's stage 67 log: while the DMA brings data in, the
 * CPU runs at 51 % (adisk_wait's measure), and nearly every late split
 * left was "o" - an own read in flight - and a line late: the read had
 * started in the middle of the frame's band chain, after the splits ahead
 * had been armed without stage 65's extra line. So a background read (and
 * a load's command) starts only when no band split is left in this frame
 * (cb_left 0: past the chain, or no bands): the next VBL then sees it in
 * flight and arms every split early. At most 8 ticks (40 ms) of waiting,
 * then it starts anyway (a poll that only ever came mid-chain; 15 ms let
 * a third of Hatari's background reads through so). (Tried and dropped:
 * moving the split already counting a line earlier at a read's start -
 * Hatari made splits late with it.) */
static unsigned long ar_dfr_t;
/* (stage 85) bg: a stream's background read also waits for this frame's
 * border switch: started at the chain's end, a few lines above it, its DMA
 * took the bus from a handler the VBL had not armed two lines early (the
 * VBL sees only a read already running) - most of the borders still lost
 * in a conversation. The bytes are for seconds from now. */
static int
ar_chain_busy (int bg)
{
	extern volatile unsigned short cb_left;
	extern volatile long hw_tb_ok, hw_tb_late, hw_tb_wrong, tb_seen;
	extern volatile unsigned char hw_border_on;
	unsigned long now;
	if (adisk_gap)
		return 0;	/* (stage 88: adisk.s starts it in its place) */
	if (!cb_left && !(bg && hw_border_on
			&& hw_tb_ok + hw_tb_late + hw_tb_wrong == tb_seen))
	{
		ar_dfr_t = 0;
		return 0;
	}
	now = *(volatile unsigned long *) 0x4baL;
	if (!ar_dfr_t)
		ar_dfr_t = now | 1;
	if (now - ar_dfr_t < (bg ? 24 : 8))	/* (stage 85: 120 ms) */
	{
		ar_dfr_n++;
		return 1;
	}
	ar_dfr_late++;
	ar_dfr_t = 0;
	return 0;
}

static void
ar_chain_wait (void)	/* (stage 68) a load's command: the same, waited */
{
	while (ar_chain_busy (0))
		;
}

/* (stage 62) start an own read of n bytes at the pack's offset at into
 * ring + w for stream who (1 music, 2 speech); wait: until it ends (a
 * tune's or a clip's start, NOBGREAD.TST). 1 = started (or done), 0 =
 * the DMA chip held elsewhere (flock): the caller reads through GEMDOS;
 * -1 = refused (the stream then reads through GEMDOS) */
static int
ar_start (int who, struct adisk_file *f, long at, long n, signed char *ring,
		unsigned short w, int wait)
{
	unsigned long t0 = rd_clock (), c;
	long m;
	bw_urgent = ar_low (who);
	m = who == 5 ? adisk_begin_n (f, (unsigned long) at, n, ring + w, 128)
			: adisk_begin (f, (unsigned long) at, n, ring + w);	/* (3, 4:
			 * ring = the hold's next byte, w 0) */
	if (m == -4)
		return 0;
	if (m < 0)
	{
		log_add (log_Warning, "disk: own ACSI read refused - the %s reads"
				" through GEMDOS from now on", WHO_M (who) ? "music" : "speech");
		f->n = 0;
		if (WHO_M (who))
			st_df = NULL;
		return -1;
	}
	ar_who = (unsigned char) who;
	ar_w = w;
	ar_n = m;
	ar_at = at;
	ar_gen = WHO_M (who) ? st_gen : sp_gen;
	ar_t0 = t0;
	ar_l0 = hw_cb_late;
	c = rd_clock () - t0;	/* the command's bytes, the CPU's part */
	ar_cpu += c;
	if (c > ar_cmax)
		ar_cmax = c;
	if (wait || ar_nobg)
	{
		ar_nwait++;
		ar_poll (1);
	}
	else
		ar_nbg++;
	return 1;
}

/* (stage 62) UQM.PAK through the game's own reads (auio.c pack_read_raw):
 * a stream's read in flight lands first; up to 64 KB a command, straight
 * into place where the bytes start a sector at an even address (else 8.5
 * KB at a time through the bounce buffer); the sound polled between
 * commands every 32 KB (a slow drive's long loads ran the music's ring
 * dry: ICD's driver in Hatari, a conversation's start 6.8 s without a
 * poll). n = done, -1 = an error (logged; the caller reads it through
 * GEMDOS) */
long
atari_pk_dread (struct adisk_file *f, unsigned long off, void *buf, long n)
{
	long done = 0, since = 0;
	unsigned long t0 = rd_clock ();
	long l0 = hw_cb_late;
	extern int adisk_free;
	int talk = 0, bands = hw_cb_active != 0, cls = 0;
	unsigned long wp0 = hw_cb_wpo;
	adisk_free = 1;
	hw_rd_busy = 1;	/* (late Timer Bs counted apart: there should be none) */
	while (done < n)
	{
		long m;
		unsigned long tc;
		ar_settle ();
		if (!done || !since)
			ar_chain_wait ();	/* (stage 68) */
		tc = rd_clock ();
		{
			long k = (n - done + 511) >> 9;
			extern unsigned long adisk_lba (const struct adisk_file *,
					unsigned long);
			cls = bw_class (adisk_lba (f, off + done), 0);	/* (stage 90) */
			k = bw_load (k > 128 ? 128 : k, k, cls);
			if (k)
				hw_rd_busy = 0, talk = 1;	/* (stage 89) */
			m = adisk_begin_n (f, off + done, n - done, (char *) buf + done,
					k && k < 128 ? (int) k : 128);
		}
		if (m <= 0 || adisk_check (1) != 2)
		{
			hw_rd_busy = 0;
			adisk_free = 0;
			return -1;
		}
		bw_note ((m + 511) >> 9, cls);
		pk_own_cmd++;
		if (ar_sim)	/* (SLOWACSI.TST: a real drive's time) */
			while (rd_clock () - tc < rd_model_us (m) / 26)
				;
		done += m;
		since += m;
		if (since >= 32768L && done < n)
		{
			int fr = adisk_free;
			hw_rd_busy = 0;
			adisk_free = 0;
			asnd_poll ();
			adisk_free = fr;
			hw_rd_busy = !talk;
			since = 0;
		}
	}
	hw_rd_busy = 0;
	adisk_free = 0;
	if (bands)
	{	/* (stage 88) loads over bands: how many, and what they cost them */
		int i = talk ? 0 : n <= 2048 ? 1 : n <= 8192 ? 2 : 3;
		bw_ln[i]++;
		bw_lw[i] += hw_cb_wpo - wp0;
		if (bw_log && bw_logn < 200)
		{
			long *q = bw_log[bw_logn++];
			q[0] = off, q[1] = n, q[2] = hw_cb_wpo - wp0, q[3] = hw_vbl_count;
		}
	}
	pk_own_n++;
	pk_own_kb += (unsigned long) n;	/* (bytes: >> 10 in the log) */
	pk_own_late += hw_cb_late - l0;
	pk_own_t += rd_clock () - t0;
	return n;
}

/* (stage 62) the music's next chunk read without the driver: started and
 * left running (a poll), or waited for (gated 0: a tune's start). Up to 8
 * KB, ending on a 512-byte sector of the pack: once in step the sectors go
 * straight into the ring. 0 = nothing done */
static int
st_aread (int gated)
{
	long used, n, w, at, e;
	int r;
	if (ar_who && !ar_poll (!gated))
		return 0;	/* (one in flight still: the next poll) */
	if (!st_on || st_eof || !st_df)
		return 0;
	w = st_w;
	used = (unsigned short) (w - st_r) & (SRING - 1);
	n = (SRING - 4 - used) & ~511L;
	if (n > 8192)
		n = 8192;
	if (n < 8192)	/* (stage 89: was 4096 - twice the commands) */
		return 0;
	at = (long) (st_base + st_pos);
	e = (at + n) & -512L;
	if (e > at)
		n = e - at;
	if (n > st_end - st_pos)
		n = st_end - st_pos;
	if (n > SRING - w)
		n = SRING - w;
	if (n <= 0)
	{
		st_commit ((unsigned short) w, 0);
		return 1;
	}
	if (gated && ar_chain_busy (1))
		return 0;	/* (stage 68: after the frame's band chain) */
	r = ar_start (1, st_df, at, n, sring, (unsigned short) w, !gated);
	if (r > 0)
		return 1;
	/* the DMA chip held, or refused: this one through GEMDOS */
	if (Fseek (at, mus_fh, 0) != at || rd_fread (mus_fh, n, sring + w) != n)
	{
		st_eof = 1;
		return 0;
	}
	st_commit ((unsigned short) w, n);
	return 1;
}

/* read the next chunk of the tune into the ring; 0 = nothing done. gated:
 * a poll (rd_may decides), else at once (a tune's start fills the ring) */
static int
st_read_g (int gated)
{
	long used, n, w, r;
	if (!st_on || st_eof)
		return 0;
	if (st_hold)
	{	/* (stage 74) held whole: from RAM, as much as the ring takes */
		w = st_w;
		used = (unsigned short) (w - st_r) & (SRING - 1);
		n = SRING - 4 - used;
		if (n > st_end - st_pos)
			n = st_end - st_pos;
		if (n > SRING - w)
			n = SRING - w;
		if (ar_who == 4)
			ar_poll (0);
		if (st_pos + n > st_hf && st_hf < st_end)
		{	/* (stage 86) not there yet: what is; none: the next piece
			 * at once, if it cannot wait */
			while (st_pos >= st_hf && st_hf < st_end && (!gated
					|| (!ar_who && used < SRING / 8)))
				hold_piece (4, 8192);
			if (n > st_hf - st_pos)
				n = st_hf - st_pos;
			if (n <= 0)
				return 0;
		}
		n &= ~3L;
		if (n > 0)
		{
			memcpy (sring + w, st_hold + st_pos, n);
			st_pos += n;
			st_w = (w + n) & (SRING - 1);
		}
		if (st_pos >= st_end)
		{
			if (st_looping)
				st_pos = st_loop;
			else
				st_eof = 1;
		}
		return n > 0;
	}
	if (st_df)
		return st_aread (gated);	/* (stage 62) */
	w = st_w;
	used = (unsigned short) (w - st_r) & (SRING - 1);
	n = UNIT_CHUNK (st_unit);
	if (SRING - 4 - used < n)
		return 0;
	if (gated)	/* (stage 58) a size that fits the raster timing */
		n = rd_fit (n, st_unit, SRING - 4 - used);
	{	/* ending on a logical sector of the pack (whole sectors: no
		 * partial-sector buffering in GEMDOS once in step; stage 60: the
		 * full reads too, and the drive's logical sector) */
		long at = (long) (st_base + st_pos), e = (at + n) & -st_unit;
		if (e > at)
			n = e - at;
	}
	if (gated && !rd_may (used, SRING, n))
		return 0;
	if (n > st_end - st_pos)
		n = st_end - st_pos;
	if (n > SRING - w)
		n = SRING - w;
	if (n > 0)
	{
		if (st_fpos != (long) (st_base + st_pos))
			Fseek (st_base + st_pos, mus_fh, 0);
		r = rd_fread (mus_fh, n, sring + w);
		if (r != n)
		{	/* read error: end the tune */
			st_fpos = -1;
			st_eof = 1;
			return 0;
		}
		st_pos += n;
		st_fpos = st_base + st_pos;
		st_w = (w + n) & (SRING - 1);
	}
	if (st_pos >= st_end)
	{
		if (st_looping)
			st_pos = st_loop;
		else
			st_eof = 1;
	}
	return 1;
}
static int st_read (void) { return st_read_g (0); }

/* ------------------------------------------------------------ speech */

static char sp_dir[64] = "SPEECH\\";

/* SPEECH\ next to the program, or the folder named in SPEECH.LOC (one
 * line, e.g. D:\UQMSPCH - the packs are large) */
static void
spk_dir (void)
{
	static unsigned char done;
	long fh, n;
	if (done)
		return;
	done = 1;
	fh = Fopen ("SPEECH.LOC", 0);
	if (fh < 0)
		return;
	n = Fread (fh, sizeof sp_dir - 2, sp_dir);
	Fclose (fh);
	if (n <= 0)
	{
		strcpy (sp_dir, "SPEECH\\");
		return;
	}
	sp_dir[n] = '\0';
	n = strcspn (sp_dir, "\r\n");
	while (n > 0 && sp_dir[n - 1] == ' ')
		n--;
	if (n > 0 && sp_dir[n - 1] != '\\')
		sp_dir[n++] = '\\';
	sp_dir[n] = '\0';
}

/* is there any speech pack? (the 3dovoice addon is used if so) */
int
asnd_spk_any (void)
{
	char pat[80];
	if (snd_off)
		return 0;
	spk_dir ();
	strcpy (pat, sp_dir);
	strcat (pat, "*.SPK");
	return Fsfirst (pat, 0) == 0;
}

static unsigned long
path_hash (const char *path)
{
	unsigned long h = 2166136261UL;
	if (*path == '/')
		path++;
	for (; *path; path++)
	{
		unsigned char c = *path;
		if (c >= 'A' && c <= 'Z')
			c += 32;
		h ^= c;
		h = (h << 24) + (unsigned long) (unsigned short) h * 0x193U
				+ ((unsigned long) (unsigned short) (h >> 16) * 0x193U << 16);
	}
	return h;
}

void
asnd_spk_stop (void)
{
	sp_on = 0;
	sp_seg = NULL;
	sp_gen++;	/* (stage 62) a read in flight: its bytes dropped */
	if (ar_who == 3)
		ar_settle ();	/* (stage 86: before its memory goes) */
	sp_hf = sp_hn = 0;
	free (sp_hold);	/* (stage 74) */
	free (sp_hoff);
	sp_hold = NULL;
	sp_hoff = NULL;
}

/* conversation over: the pack, its table and the ring go */
void
asnd_spk_close (void)
{
	asnd_spk_stop ();
	if (ar_who == 2)
		ar_settle ();	/* (stage 62: before the ring goes) */
	if (sp_fh >= 0)
		Fclose (sp_fh);
	sp_fh = -1;
	free (sp_df);
	sp_df = NULL;
	free (sp_t);
	sp_t = NULL;
	sp_n = 0;
	free (vring);
	vring = NULL;
	sp_name[0] = '\0';
}

/* the pack of this clip's race (addons/3dovoice/<race>/clip.ogg ->
 * <RACE: 8 letters>.SPK) open and usable: 1 */
int
asnd_spk_open (const char *path)
{
	const char *p = strstr (path, "3dovoice/");
	char name[9], file[80];
	unsigned char hdr[16];
	unsigned long rate, n, ch;
	int i;
	if (!p || snd_off)
		return 0;
	p += 9;
	for (i = 0; i < 8 && p[i] && p[i] != '/'; i++)
		name[i] = (p[i] >= 'a' && p[i] <= 'z') ? p[i] - 32 : p[i];
	name[i] = '\0';
	if (sp_fh >= 0 && !strcmp (name, sp_name))
		return 1;
	asnd_spk_close ();
	spk_dir ();
	strcpy (file, sp_dir);
	strcat (file, name);
	strcat (file, ".SPK");
	sp_fh = Fopen (file, 0);
	if (sp_fh < 0)
	{
		sp_fh = -1;
		log_add (log_Info, "speech: no %s - subtitles only", file);
		return 0;
	}
	sp_unit = rd_unit (file);
	ar_settle ();	/* (stage 62: the map's own reads need the DMA chip) */
	{	/* (stage 61) */
		long size = Fseek (0, sp_fh, 2);
		free (sp_df);
		sp_df = malloc (sizeof *sp_df);
		if (sp_df && (size <= 0 || !adisk_map (file, sp_fh, (unsigned long)
				size, sp_df)))
		{
			free (sp_df);
			sp_df = NULL;
		}
		Fseek (0, sp_fh, 0);
		sp_fpos = -1;
	}
	if (Fread (sp_fh, 16, hdr) != 16 || memcmp (hdr, "UQMS", 4))
		goto bad;
	memcpy (&rate, hdr + 4, 4);
	memcpy (&n, hdr + 8, 4);
	memcpy (&ch, hdr + 12, 4);
	if (ch != 1 || n == 0 || n > 4096)
		goto bad;
	if (!snd_rate)
		set_rate (rate, 0);	/* (no sound pack, no effect yet) */
	if (rate == snd_rate)
		sp_rep = 1;
	else if (rate * 2 >= snd_rate - 2 && rate * 2 <= snd_rate + 2)
		sp_rep = 2;
	else
	{
		log_add (log_Warning, "speech: %s is %lu Hz, the sound pack %lu Hz"
				" - not used (a speech pack must have the sound pack's"
				" rate or half of it)", file, rate, snd_rate);
		goto bad2;
	}
	if (snd_st)
		sp_rep <<= 1;
	sp_t = malloc (n * sizeof *sp_t);
	vring = malloc (VRING);
	if (!sp_t || !vring
			|| Fread (sp_fh, n * sizeof *sp_t, sp_t) != (long) (n * sizeof *sp_t))
		goto bad;
	if (!sp_vol_set)
		asnd_spk_volume (256);
	sp_n = n;
	sp_rate = rate;
	sp_fpos = -1;
	strcpy (sp_name, name);
	log_add (log_Info, "speech: %s, %lu clips, %lu Hz", file, n, rate);
	return 1;
bad:
	log_add (log_Warning, "speech: %s cannot be used", file);
bad2:
	asnd_spk_close ();
	return 0;
}

unsigned long asnd_spk_rate (void) { return sp_rate ? sp_rate : 12517; }

int
asnd_spk_clip (const char *path, unsigned long *off, unsigned long *bytes)
{
	unsigned long h = path_hash (path);
	long lo = 0, hi = sp_n - 1;
	while (lo <= hi)
	{
		long mid = (lo + hi) >> 1;
		struct tune *t = sp_t + mid;
		if (t->hash == h)
		{
			*off = t->off;
			*bytes = t->total & ~3UL;
			return 1;
		}
		if (t->hash < h)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	return 0;
}

/* the next chunk of speech into its ring; 0 = nothing done (gated: as
 * st_read_g) */
static int
sp_read_g (int gated)
{
	long used, n, w, ch, lo;
	const struct spk_seg *s;
	int dd;
	if (!sp_on || sp_eof || !sp_seg)
		return 0;
	if (ar_who && !ar_poll (!gated && !sp_hold) && !sp_hold)
		return 0;	/* (stage 62: an own read in flight - the next poll;
					 * stage 86: from the hold it needs no DMA) */
	if (!sp_on || sp_eof || !sp_seg)
		return 0;
	while (sp_iseg < sp_nseg && sp_segpos >= sp_seg[sp_iseg].len)
		sp_iseg++, sp_segpos = 0;
	if (sp_iseg >= sp_nseg)
	{
		sp_eof = 1;
		return 0;
	}
	s = sp_seg + sp_iseg;
	dd = sp_df && sp_df->n && s->off >= 0;
	ch = lo = UNIT_CHUNK (sp_unit);
	if (dd)
	{	/* (stage 62) in the background: 4-8 KB */
		ch = 8192;
		/* (stage 89: 8 KB, for fewer commands; stage 90: 4 KB from a hold
		 * in RAM as before - and asnd_poll's quick way out goes by the
		 * same figure: with 4 KB there and 8 KB here every poll of the
		 * time between was a full one while a module played) */
		lo = sp_hoff && sp_hoff[sp_iseg] >= 0 ? 4096 : 8192;
		sp_lo = lo;
	}
	w = sp_w;
	used = (unsigned short) (w - sp_r) & (VRING - 1);
	n = VRING - 4 - used;
	if (n < lo && n < s->len - sp_segpos)
		return 0;
	if (n > ch)
		n = ch;
	if (n > s->len - sp_segpos)
		n = s->len - sp_segpos;
	if (n > VRING - w)
		n = VRING - w;
	if (s->off < 0)
		memset (vring + w, 0, n);
	else if (sp_hoff && sp_hoff[sp_iseg] >= 0)	/* (stage 74) held */
	{
		long p = sp_hoff[sp_iseg] + sp_segpos;
		if (p + n > sp_hf && sp_hf < sp_hn)
		{	/* (stage 86) as st_read_g's */
			while (p >= sp_hf && sp_hf < sp_hn && (!gated
					|| (!ar_who && used < VRING / 8)))
				hold_piece (3, 8192);
			if (n > sp_hf - p)
				n = (sp_hf - p) & ~3L;
			if (n <= 0)
				return 0;
		}
		memcpy (vring + w, sp_hold + p, n);
	}
	else if (ar_who)
		return 0;	/* (stage 86: past the held clips, a read in flight) */
	else if (dd)
	{	/* (stage 62) without the driver, in the background: ending on a
		 * 512-byte sector of the pack (then straight into the ring) */
		long at = s->off + sp_segpos, e = (at + n) & -512L;
		int r;
		if (e > at)
			n = e - at;
		if (gated && ar_chain_busy (1))
			return 0;	/* (stage 68: after the frame's band chain) */
		r = ar_start (2, sp_df, at, n, vring, (unsigned short) w, !gated);
		if (r > 0)
			return 1;	/* (sp_commit: when it lands) */
		if (Fseek (at, sp_fh, 0) != at || rd_fread (sp_fh, n, vring + w) != n)
			memset (vring + w, 0, n);
		sp_fpos = -1;
	}
	else
	{
		long at = s->off + sp_segpos;
		long e;
		if (gated)	/* (stage 58) as the music's */
		{
			n = rd_fit (n, sp_unit, VRING - 4 - used);
			if (n > s->len - sp_segpos)
				n = s->len - sp_segpos;
			if (n > VRING - w)
				n = VRING - w;
		}
		e = (at + n) & -sp_unit;	/* (stage 60: always) */
		if (e > at)
			n = e - at;
		if (gated && !rd_may (used, VRING, n))
			return 0;
		if (sp_fpos != at)
			Fseek (at, sp_fh, 0);
		if (rd_fread (sp_fh, n, vring + w) != n)
		{	/* read error: the rest is silence */
			sp_fpos = -1;
			memset (vring + w, 0, n);
		}
		else
			sp_fpos = at + n;
	}
	sp_segpos += n;
	sp_w = (w + n) & (VRING - 1);
	return 1;
}
static int sp_read (void) { return sp_read_g (0); }

/* play segments first.. of s[0..n-1] (s stays the caller's until
 * asnd_spk_stop), skipping the first skip bytes of s[first] */
void
asnd_spk_play (const struct spk_seg *s, int n, int first, unsigned long skip)
{
	int k;
	sp_on = 0;
	sp_gen++;
	if (ar_who == 2 || ar_who == 3)
		ar_settle ();	/* (stage 62: the last clip's read, dropped) */
	if (!vring || sp_fh < 0 || !asnd_on)
	{
		sp_seg = NULL;
		return;
	}
	sp_hf = sp_hn = 0;
	free (sp_hold);		/* (stage 74) the last track's */
	free (sp_hoff);
	sp_hold = NULL;
	sp_hoff = NULL;
	{	/* (stage 74) the track's clips from the first played, in order,
		 * as many as fit - read at once, then no disk for them */
		long tot = 0, room;
		int i, held = 0;
		for (i = first; i < n; i++)
			if (s[i].off >= 0)
				tot += s[i].len;
		room = tot ? hold_room (tot, SP_HOLD_MAX) : 0;
		if (room > 0 && (sp_hoff = malloc (n * sizeof *sp_hoff)) != NULL)
		{
			long at = 0;
			for (i = 0; i < n; i++)
				sp_hoff[i] = -1;
			for (i = first; i < n; i++)
				if (s[i].off >= 0 && at + s[i].len <= room)
					sp_hoff[i] = at, at += s[i].len;
				else if (s[i].off >= 0)
					break;	/* (the rest streams, in order) */
			sp_hold = at ? hold_alloc (at) : NULL;
			if (sp_hold)
			{
				sp_hf = 0;
				sp_hn = at;
				sp_hi = first;
				sp_seg = s;	/* (hold_next's) */
				sp_nseg = n;
				hold_start (3);
				sp_fpos = -1;
			}
			if (sp_hold)
			{
				held = 1;
				hold_sp_n++;
				hold_sp_kb += at >> 10;
				if (at < tot)
					hold_sp_part++;
			}
			else
			{
				free (sp_hoff);
				sp_hoff = NULL;
			}
		}
		if (!held && tot)
			hold_sp_no++;
	}
	sp_seg = s;
	sp_nseg = n;
	sp_iseg = first;
	sp_segpos = (long) skip;
	sp_r = sp_w = 0;
	sp_eof = 0;
	sp_pause = 0;
	sp_played = 0;
	cap_go = 1;
	sp_on = 1;
	(void) k;
	/* the ring full to start with (2.5 s at 12517 Hz) - on a slow drive
	 * (stage 38) half, each read waiting for a safe moment: the comm loop
	 * polls unevenly - 8 KB starved once */
	for (;;)
	{
		long used = (unsigned short) (sp_w - sp_r) & (VRING - 1);
		int dd = sp_df && sp_df->n;
		if (sp_hold && sp_hf < sp_hn && used >= VRING / 4)
			break;	/* (stage 86: the hold's next reads are quicker than
					 * it plays) */
		if ((dd || (!rd_nogate && rd_need (CHUNK))) && used >= VRING / 2)
			break;	/* (stage 62: own reads - the rest in the background) */
		if (!dd)
			rd_wait (CHUNK);
		if (!sp_read ())
			break;
	}
	if (sp_df && sp_df->n)
		sp_read_g (1);	/* (stage 62) the next one running */
	hold_bg ();	/* (stage 86) */
}

void asnd_spk_pause (int on) { sp_pause = on; }
unsigned long asnd_spk_played (void) { return sp_played; }

/* (stage 18) the comm oscilloscope: n speech samples, every step'th, from
 * the next ones the VBL will mix (a frame or two from being heard). 0 =
 * no speech playing or not that much read ahead. */
int
asnd_spk_scope (signed char *out, int n, int step)
{
	unsigned short r, avail;
	if (!sp_on || sp_pause || !vring || n <= 0)
		return 0;
	r = sp_r;
	avail = (unsigned short) (sp_w - r) & (VRING - 1);
	if ((long) n * step > avail)
		return 0;
	while (n--)
	{
		*out++ = vring[r];
		r = (r + step) & (VRING - 1);
	}
	return 1;
}
int asnd_spk_active (void) { return sp_on; }

/* v: 0..256 */
void
asnd_spk_volume (int v)
{
	int i;
	if (v > 256)
		v = 256;
	if (v < 0)
		v = 0;
	for (i = 0; i < 256; i++)
		sp_vol[i] = (signed char) (((signed char) i * v) >> 8);
	sp_gain = v;
	sp_vol_set = 1;
}

/* main code, often: keeps the music ring topped up (one read a call) */
void
asnd_poll (void)
{
	/* (stage 86) a module: a second poll in the same 5 ms has nothing to do
	 * - no time has passed for the mixer, no stream or hold wants a read */
	if (st_mod && st_primed && TICKS_200 == poll_last && !sv_log && !cap
			&& st_on && ((unsigned short) (st_w - st_r) & (SRING - 1)) >= mod_low
			&& !(sp_on && !sp_eof && (sp_hf < sp_hn || VRING - 4
			- ((unsigned short) (sp_w - sp_r) & (VRING - 1)) >= sp_lo)))
		return;
	/* (stage 77) a module playing, no speech: most polls (a dozen or more
	 * a frame) find the ring too full for st_mix's least - out at once,
	 * before the full poll's register saves (asnd_poll_full: the whole
	 * poll was ~830 cycles, ~2.5 % of a conversation) */
	if (st_mod && !am_pend && !sp_on && !ar_who && !sv_log && !cap && st_on && !st_eof)
	{
		long n = SRING - 4 - ((unsigned short) (st_w - st_r) & (SRING - 1));
		if (n < MOD_MINMIX && (st_looping || st_end - st_pos > n))
		{
			unsigned long t = TICKS_200;
			if (poll_last && t - poll_last > poll_gap)
			{
				poll_gap = t - poll_last;
				poll_gap_at = __builtin_return_address (0);
				poll_gap_from = poll_prev;
			}
			poll_last = t;
			poll_prev = __builtin_return_address (0);
			return;
		}
	}
	asnd_poll_full (__builtin_return_address (0));
}

static void __attribute__ ((noinline))
asnd_poll_full (void *from)
{
	int spfirst = 0;
	if (tl_lost)	/* (stage 92) */
		tile_back ();
	if (sv_log && (asnd_starved != sv_last || asnd_spk_starved != sv_lastsp))
	{	/* (stage 62, test) where the rings ran dry: the poll gap before */
		extern volatile long hw_vbl_count;
		log_add (log_Info, "sound: starved music %lu speech %lu at VBL %ld;"
				" since the last poll %lu ms (from %p), the tune %s, the"
				" read in flight %d", asnd_starved - sv_last,
				asnd_spk_starved - sv_lastsp, hw_vbl_count, (TICKS_200
				- poll_last) * 5, poll_prev, st_primed ? "primed" : "starting",
				ar_who);
		sv_last = asnd_starved;
		sv_lastsp = asnd_spk_starved;
	}
	if (ar_who)
		ar_poll (0);	/* (stage 62) an own read ended: its bytes land */
	if (sp_on && !sp_eof && st_on && !st_eof && vring && sring)
	{	/* (stage 62) one own read at a time: the emptier ring first */
		long su = (unsigned short) (st_w - st_r) & (SRING - 1);
		long vu = (unsigned short) (sp_w - sp_r) & (VRING - 1);
		spfirst = vu * sp_rep < su;
		if (spfirst)
			sp_read_g (1);
	}
	if (st_on && !st_eof)
	{
		unsigned long t = TICKS_200;
		if (poll_last && t - poll_last > poll_gap)
		{
			poll_gap = t - poll_last;
			poll_gap_at = from;
			poll_gap_from = poll_prev;
		}
		poll_last = t;
		poll_prev = from;
		if (st_mod)	/* (stage 73) a module: mixed, a little a poll */
		{
			/* (stage 85) not more than it needs, not while the player
			 * waits. The ring holds 2.6 s; it was filled up at every poll
			 * - in the middle of a subtitle page's drawing too, which the
			 * mixer (a third of the CPU) made a third longer. Now from 0.65
			 * s ahead on the mixing keeps to the clock: the time since
			 * the last, and a quarter more until the ring is full; none
			 * of it for 0.4 s after asnd_mix_wait (comm.c: a new page) */
			long used = (unsigned short) (st_w - st_r) & (SRING - 1);
			long m = 4096;
			/* (stage 86) from 0.3 s ahead on, not 0.65: at a tune's
			 * start the ring grows at twice the clock's pace - it was
			 * filled to 0.65 s in one go, 0.2 s of a talk's first frame */
			long low = mod_low;	/* (mod_start: once a tune) */
			if (used >= low && !mod_eager)
			{
				unsigned long e = t - mix_t;
				if (used >= SRING / 2 && (long) (mix_until - t) > 0)
					m = 0;
				else
				{
					/* (stage 86) below 0.65 s: twice the clock's pace, but
					 * for 2 s after the start; polls far apart (a load):
					 * all of 0.33 s, more may not come soon */
					int grow = used < SRING / 4;
					if (grow && e >= 25 && !hold_tunes)	/* (not in a talk) */
						m = 4096;
					else
					{
						if (e > 80)
							e = 80;
						m = (long) ((unsigned short) e * (unsigned long) (grow
								&& (long) (t - pre_t) >= 0 ? mod_pq : mod_ps));
						if (m > 2048)
							m = 2048;
					}
				}
			}
			else if (used >= SRING / 2)
				m = 1024;
			if (m >= MOD_MINMIX)
			{
				st_mix (m);
				mix_t = t;
			}
			/* (stage 86) the samples' scaled copies, 1 KB each 20 ms */
			if (am_pend && (long) (t - pre_t) >= 4 && used >= low
					&& (long) (mix_until - t) <= 0)
			{
				amod_prestep (1024);
				pre_t = t;
			}
		}
		else
			st_read_g (1);
	}
	else
		poll_last = 0;
	if (sp_on && !sp_eof && !spfirst)
		sp_read_g (1);	/* (after a music read: only if still safe) */
	hold_bg ();	/* (stage 86) */
	if (cap && !cap_roll && cap_n > cap_max - RING)
		cap_write ();	/* (SNDCAP.TST: the buffer is full) */
}

/* (stage 74) tunes are held whole only in a conversation (comm.c: from
 * its window's bands to its end) - elsewhere memory is wanted (the arena,
 * planets). At its end a held tune goes back to streaming where it is
 * (st_pos: st_read_g and st_aread read the pack from there). */
void
asnd_hold_tunes (int on)
{
	hold_tunes = on;
	if (!on && st_hold)
	{
		if (ar_who == 4)
			ar_settle ();	/* (stage 86) */
		free (st_hold);
		st_hold = NULL;
		st_fpos = -1;
	}
}

/* (stage 74) how much of want may be held whole (0: none): within the
 * cap, and HOLD_KEEP of the heap's largest block left */
static long
hold_room (long want, long cap)
{
	extern long atari_heap_free (long *largest);
	long big, fr, keep;
	if (hold_off_tst || want <= 0)
		return 0;
	fr = atari_heap_free (&big);
	/* (stage 90) what is free outside the largest block counts as left
	 * over too, all but 64 KB of it: the alien's frames in RAM had pushed
	 * the speech of a talk with a module out to the disk */
	keep = HOLD_KEEP - (fr - big);
	big -= keep < 64 * 1024L ? 64 * 1024L : keep;
	if (big > fr - 200 * 1024L)
		big = fr - 200 * 1024L;
	if (cap > big)
		cap = big;
	if (cap <= 0)
		return 0;
	return want < cap ? want : cap;
}

/* (stage 74) a hold's memory at the top of the heap's largest block (a
 * filler below it while it is taken, then freed): the conversation's own
 * small blocks go below, and the hold's space joins the block again when
 * it is freed - taken from the bottom it split the block for good (557 ->
 * 422 KB after the conversations) */
static void *hold_alloc (long n);
static unsigned char *
mp_at (long off)
{
	return mp_tile ? mp_ch[off >> 15] + (off & (TILE_BLK - 1)) : mp_buf + off;
}
static void
tile_free (unsigned char **c)
{
	int k;
	for (k = 0; k < TILE_CH; k++)
	{
		free (c[k]);
		c[k] = NULL;
	}
}
/* blocks for n bytes: 0 = no room */
static int
tile_alloc (unsigned char **c, long n)
{
	int k;
	for (k = 0; n > 0; k++, n -= TILE_BLK)
		if (k >= TILE_CH || (c[k] = hold_alloc (n > TILE_BLK ? TILE_BLK : n))
				== NULL)
		{
			tile_free (c);
			return 0;
		}
	return 1;
}
static long
mpk_find (unsigned long hd)
{
	long lo = 0, hi = mpk.n - 1;
	while (lo <= hi)
	{
		long mid = (lo + hi) >> 1;
		if (mpk.t[mid].hash == hd)
			return mid;
		if (mpk.t[mid].hash < hd)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	return -1;
}
/* the entry to play for module i: the full rate's tiles, the half rate's or
 * the module itself. A set no larger than what the live mixer takes (the
 * file and its samples again, padded: about twice the file) always, if it
 * fits; a larger one only where so much stays free as mktiles.py wrote into
 * its entry: a talk's tune 340 KB (230 at half rate; its pictures, bands and
 * held speech take ~250), any other 430 (an orbit and a landing: s01_luna
 * ran out of memory with 230) */
/* (stage 98) The module itself mixed live is the last choice now: the STE
 * takes the nearest sample where libopenmpt and mktiles.py interpolate, and
 * what that adds to the tune - tones folded back from above, in no key -
 * stands only 11-19 dB under it (tiles and the pack: 30 and more):
 * DharkStar's "crackling and interference", with Modules in the whole intro,
 * whose tiles do not fit, and worse at 6 kHz. So a tune whose tiles do not
 * fit is streamed from MUSIC.PAK if it is there (STREAM_IT). With Modules
 * the half rate's tiles come after the pack. TILEOLD.TST: as before. */
#define STREAM_IT (-1L)
static struct tune *pack_search (int k, unsigned long h, int fx);
static signed char tile_old = -1;
static long
mod_in_pack (long i)	/* its handle in a sound pack, or 0 */
{
	int k;
	for (k = 0; k < NPACK; k++)
	{
		struct tune *t = pack_search (k, mpk.t[i].hash, 0);
		if (t)
			return ((long) k << 16) + (t - pack[k].t) + 1;
	}
	return 0;
}
static long
tile_pick (long i)
{
	extern int atari_flag_present (const char *);
	extern long atari_heap_free (long *largest);
	static signed char off = -1;
	long fr, v;
	int k;
	if (off < 0)
		off = atari_flag_present ("NOTILES.TST") != 0;
	if (tile_old < 0)
		tile_old = atari_flag_present ("TILEOLD.TST") != 0;
	if (off)
		return i;
	if (tl_deny)
		return tile_old || !mod_in_pack (i) ? i : STREAM_IT;
	fr = atari_heap_free (NULL);
	for (k = atari_musmode == 1 && snd_rate > 9000 ? 0 : 1; k < 2; k++)
	{
		long n, keep;
		if (k && atari_musmode == 1 && !tile_old && mod_in_pack (i))
			return STREAM_IT;
		v = mpk_find (mpk.t[i].hash ^ (k ? TILE_HX6 : TILE_HX12));
		if (v < 0)
			continue;
		n = fr - (long) mpk.t[v].total;
		keep = (long) mpk.t[v].once;
		if (!k && keep == 340 && !tile_old)
			keep = 300;	/* (a talk takes ~250) */
		if (n >= keep * 1024L || (n >= 128 * 1024L
				&& mpk.t[v].total <= 2 * mpk.t[i].total))
			return v;
	}
	return tile_old || !mod_in_pack (i) ? i : STREAM_IT;
}

/* memory ran out (amain.c atari_squeeze, the last thing it asks): the tiles
 * or the module that play go, the module comes back by tile_back when there
 * is room. The tune is silent till then - it was a bus error, or a landing
 * on a black surface (stage 91, the Moon with Modules) */
int
asnd_tiles_drop (void)
{
	if (!st_mod || !st_on)
		return 0;
	st_on = 0;
	mod_free ();
	tl_lost = 1;
	tl_lost_t = TICKS_200;
	tl_lost_n++;
	return 1;
}
static int mod_start (long i, int loop);
static void
tile_back (void)
{
	extern long atari_heap_free (long *largest);
	long big;
	if (TICKS_200 - tl_lost_t < 200 || hw_rd_busy || ar_who || adisk_free)
		return;
	tl_lost_t = TICKS_200;
	atari_heap_free (&big);
	if (big < 2 * (long) mpk.t[tl_i].total + 64 * 1024L)
		return;
	tl_lost = 0;
	tl_deny = 1;
	asnd_music_play (NULL, TUNE_MOD + tl_i + 1, tl_loop);	/* (stage 98:
				 * from the pack, if it is there; was mod_start) */
	tl_deny = 0;
}

static void *
hold_alloc (long n)
{
	extern long atari_heap_free (long *largest);
	long big;
	void *fill = NULL, *p;
	atari_heap_free (&big);
	if (big - n > 1024)
		fill = malloc (big - n - 512);
	p = malloc (n);
	free (fill);
	return p;
}

/* (stage 74) n bytes at off of a pack into dst: by own ACSI reads where
 * the file is mapped (no interrupt hold), else GEMDOS; 1 done */
static int
hold_read (struct adisk_file *df, long fh, long off, long n, void *dst)
{
	if (df && df->n)
	{
		ar_settle ();	/* (one read at a time on the DMA chip) */
		if (!adisk_read (df, (unsigned long) off, n, dst))
		{
			if (dd_chk)
			{	/* DDCHK.TST: the same bytes through GEMDOS */
				unsigned char *g = malloc (n);
				if (g && Fseek (off, fh, 0) == off && rd_fread (fh, n, g) == n)
				{
					hold_chk_n++;
					if (memcmp (g, dst, n))
					{
						long k = 0, last = 0, nd = 0;
						while (k < n && g[k] == ((unsigned char *) dst)[k])
							k++;
						for (last = n - 1; last > k
								&& g[last] == ((unsigned char *) dst)[last]; last--)
							;
						for (nd = 0; k + nd <= last; nd++)
							;
						hold_chk_bad++;
						log_add (log_Warning, "disk: DDCHK: held read at %ld,"
								" %ld bytes: differs from byte %ld to %ld",
								off, n, k, last);
					}
				}
				free (g);
			}
			return 1;
		}
	}
	if (Fseek (off, fh, 0) != off)
		return 0;
	return rd_fread (fh, n, dst) == n;
}

/* (stage 86) a hold's next bytes: where in the pack, n of them (clips
 * next to each other in the pack as one), at most max and ending on a
 * sector of it (the next then goes straight into place); 0 = it is full */
static long
hold_next (int who, long max, long *at)
{
	long n, e;
	if (who == 4)
	{
		n = st_end - st_hf;
		*at = (long) st_base + st_hf;
	}
	else
	{
		int i;
		if (sp_hf >= sp_hn)
			return 0;
		while (sp_hoff[sp_hi] < 0 || sp_hf >= sp_hoff[sp_hi] + sp_seg[sp_hi].len)
			sp_hi++;
		n = sp_hoff[sp_hi] + sp_seg[sp_hi].len - sp_hf;
		*at = sp_seg[sp_hi].off + sp_hf - sp_hoff[sp_hi];
		for (i = sp_hi + 1; n < max && i < sp_nseg && sp_hoff[i] == sp_hf + n
				&& sp_seg[i].off == *at + n; i++)
			n += sp_seg[i].len;
	}
	if (n > max)
		n = max;
	e = (*at + n) & -512L;
	if (e > *at)
		n = e - *at;
	return n;
}

/* the next piece at once (one in flight lands first: that one then) */
static int
hold_piece (int who, long max)
{
	long at, n;
	unsigned char *d;
	if (ar_who)
	{
		int w = ar_who;
		ar_settle ();
		if (w == who)
			return 1;
	}
	n = hold_next (who, max, &at);
	if (n <= 0)
		return 0;
	d = who == 4 ? st_hold + st_hf : sp_hold + sp_hf;
	if (!hold_read (who == 4 ? st_df : sp_df, who == 4 ? mus_fh : sp_fh, at,
			n, d))
	{
		hold_fail++;
		memset (d, 0, n);
	}
	if (who == 4)
		st_hf += n, st_fpos = -1;
	else
		sp_hf += n, sp_fpos = -1;
	return 1;
}

/* (stage 87) a module's file read in the background before it is played:
 * at LoadMusic's time a talk's window, bands and text (or a system's
 * planets) are still to be made - mod_start then finds it here, or reads
 * the rest. At the top of the largest block, as a hold. NOMODAHEAD.TST:
 * read at its start, as before. */
unsigned long mp_hits, mp_part;	/* there whole, or not */
int asnd_ahead_tiles (void) { return mp_tile; }
int
asnd_ahead_drop (void)
{
	if (!mp_buf)
		return 0;
	if (ar_who == 5)
		ar_settle ();
	if (mp_tile)
		tile_free (mp_ch);
	else
		free (mp_buf);
	mp_buf = NULL;
	mp_tile = 0;
	return 1;
}
void
asnd_music_ahead (unsigned long h)
{
	extern long atari_heap_free (long *largest);
	extern int atari_flag_present (const char *);
	static signed char off = -1;
	long i = (long) (h & 0xffff) - 1, big;
	static unsigned char old_ahead;	/* AHEADOLD.TST: the fault, to hear it */
	if (off < 0)
	{
		off = atari_flag_present ("NOMODAHEAD.TST") != 0;
		old_ahead = atari_flag_present ("AHEADOLD.TST") != 0;
	}
	asnd_ahead_drop ();
	if (off || ar_nobg || !(h & TUNE_MOD) || !sring || !asnd_on || !mpk.df
			|| !mpk.df->n || i < 0 || i >= mpk.n)
		return;
	{	/* (stage 86) the tune that plays gives its memory back before this
		 * one starts: what is free now is the least */
		long v = tile_pick (i);
		if (v == STREAM_IT)
			return;
		mp_i = i;
		mp_v = v;
		mp_n = (long) mpk.t[v].total;
		mp_got = 0;
		if (v != i)
		{
			if (tile_alloc (mp_ch, mp_n))
				mp_tile = 1, mp_buf = mp_ch[0];
		}
		else
		{
			atari_heap_free (&big);
			if (big < mp_n + 160 * 1024L)
				return;
			mp_buf = hold_alloc (mp_n);
		}
		i = v;
	}
	if (mp_tile && !hw_cb_active)
	{	/* (stage 92) no picture's bands to disturb now, and there will be
		 * when the tune starts: all of it at once (~30 ms a block) */
		for (;;)
		{
			long m;
			/* (stage 98) The poll below may have begun the next block by
			 * itself (hold_bg): landed here, before the sums. It landed
			 * inside atari_pk_dread - the block was read twice, mp_got moved
			 * on twice, and the block after it never read: from stage 92
			 * on 32 KB of every set read ahead were whatever had been in
			 * that memory, heard each time one of its tiles came round
			 * (DharkStar: crackling with Modules, worse at 6 kHz, none with
			 * the Pack) */
			if (!old_ahead)
				ar_settle ();
			if (mp_got >= mp_n)
				break;
			m = TILE_BLK - (mp_got & (TILE_BLK - 1));
			if (m > mp_n - mp_got)
				m = mp_n - mp_got;
			if (atari_pk_dread (mpk.df, mpk.t[i].off + mp_got, mp_at (mp_got),
					m) != m)
				break;
			mp_got += m;
			asnd_poll ();
		}
		return;
	}
	/* to the pack's next sector at once: from there on 64 KB a read,
	 * straight into place (a longer one than the streams': nothing polls
	 * for 0.1 s at a time while a screen is made) */
	big = -(long) mpk.t[i].off & 511;
	if (mp_buf && big && big < mp_n && atari_pk_dread (mpk.df, mpk.t[i].off,
			mp_buf, big) == big)
		mp_got = big;
	{	/* (hold_bg waits for this frame's border: < 20 ms, once) */
		unsigned long t = TICKS_200;
		while (mp_buf && ar_who != 5 && mp_got < mp_n && TICKS_200 - t < 5)
			hold_bg ();
	}
}

/* a hold's start: whole at once without own reads, else nothing yet */
static void
hold_start (int who)
{
	struct adisk_file *f = who == 4 ? st_df : sp_df;
	if (hold_sync || ar_nobg || !f || !f->n)
		while (hold_piece (who, 0x7ffffe00L))
			;
	else
		hold_piece (who, 8192);	/* (0.65 s of it: before it plays) */
	hold_t0 = TICKS_200;
}

/* a poll's end: the next 16 KB of a hold in the background */
static void
hold_bg (void)
{
	int who = sp_on && sp_hold && sp_hf < sp_hn ? 3
			: st_on && st_hold && st_hf < st_end ? 4
			: mp_buf && mp_got < mp_n ? 5 : 0;
	struct adisk_file *f = who == 5 ? mpk.df : who == 4 ? st_df : sp_df;
	long at, n;
	if (!who || ar_who || !f || !f->n)
		return;
	/* (0.4 s after its start: a talk's first frame draws a page and the
	 * whole alien, and the DMA would take a third of the CPU meanwhile;
	 * the ring has 0.65 s) */
	if (who == 3 && TICKS_200 - hold_t0 < 80 && ((unsigned short) (sp_w - sp_r)
			& (VRING - 1)) > VRING / 12)
		return;
	if (ar_chain_busy (1))
		return;
	if (who == 5)
	{	/* (stage 87) to a sector's end of the pack, as hold_next */
		long e;
		at = (long) mpk.t[mp_v].off + mp_got;
		n = mp_n - mp_got > 65536L ? 65536L : mp_n - mp_got;
		if (mp_tile && n > TILE_BLK - (mp_got & (TILE_BLK - 1)))
			n = TILE_BLK - (mp_got & (TILE_BLK - 1));	/* (a block) */
		e = (at + n) & -512L;
		if (e > at)
			n = e - at;
		ar_start (5, f, at, n, (signed char *) mp_at (mp_got), 0, 0);
		return;
	}
	n = hold_next (who, 16384, &at);
	if (n > 0)
		ar_start (who, f, at, n, (signed char *) (who == 4 ? st_hold + st_hf
				: sp_hold + sp_hf), 0, 0);
}

/* (stage 73) the module's memory back */
static void
mod_free (void)
{
	amod_stop ();
	st_mod = 0;
	free (mod_file);
	free (mod_reg);
	mod_file = mod_reg = NULL;
	if (st_tile)
		tile_free (tl_ch);
	st_tile = 0;
}

/* (stage 73) up to max bytes of the module into the music ring (its free
 * space but 4, 4-byte steps); the play-once end as st_read_g's */
static void
st_mix (long max)
{
	long used = (unsigned short) (st_w - st_r) & (SRING - 1);
	long n = SRING - 4 - used, w = st_w;
	unsigned long t0 = TICKS_200;
	if (n > max)
		n = max;
	if (n < MOD_MINMIX && (st_looping || st_end - st_pos > n))
		return;	/* a few bytes a call cost the voices' set-up each */
	if (!st_looping && n > st_end - st_pos)
		n = st_end - st_pos;
	n &= st_tile ? ~15L : ~3L;	/* (whole longs of tiles, each sample 1,
								 * 2 or 4 bytes of the ring) */
	while (n > 0)
	{
		long k = n < SRING - w ? n : SRING - w;
		if (st_tile && !snd_st)
		{	/* (stage 92) */
			if (mod_half)
				atile_mixh ((signed char *) sring + w, k);
			else
				atile_mix ((signed char *) sring + w, k);
		}
		else if (snd_st)
		{	/* stereo ring: mono, then each sample both sides */
			long j, m = k / 2;
			if (m > (long) sizeof mod_tmp)
				m = sizeof mod_tmp;
			k = m * 2;
			if (st_tile)
			{
				if (mod_half)
					atile_mixh (mod_tmp, m);
				else
					atile_mix (mod_tmp, m);
			}
			else if (mod_half)
				amod_mixh (mod_tmp, m);
			else
				amod_mix (mod_tmp, m);
			for (j = 0; j < m; j++)
				sring[w + 2 * j] = sring[w + 2 * j + 1] = mod_tmp[j];
		}
		else if (mod_half)
			amod_mixh ((signed char *) sring + w, k);
		else
			amod_mix ((signed char *) sring + w, k);
		if (mod_half && !snd_st && !no_smooth && !((w | k) & 7))
			asnd_smooth (sring + w, k);	/* (stage 95) */
		w = (w + k) & (SRING - 1);
		st_w = w;
		st_pos += k;
		n -= k;
		asnd_mod_bytes += k;
	}
	asnd_mod_ticks += TICKS_200 - t0;
	if (st_looping)
		st_pos = 0;
	else if (st_end - st_pos < 16)
		/* (stage 93) not "none left": pieces are whole longs (tiles: 16
		 * bytes), and a tune 2 bytes longer than those never ended - 15 of
		 * the modules, since stage 73. A battle waits for the winner's */
		st_eof = 1;
}

/* (stage 92) the tile set v (tile_pick), read ahead or now: 1 = ready */
static int
tile_start (long v, int ahead)
{
	struct tune *t = mpk.t + v;
	long got = 0, n = (long) t->total;
	int k;
	if (ahead)
	{
		if (ar_who)
			ar_settle ();
		got = mp_got;
		for (k = 0; k < TILE_CH; k++)
			tl_ch[k] = mp_ch[k], mp_ch[k] = NULL;
		mp_buf = NULL;
		mp_tile = 0;
		if (got >= n)
			mp_hits++;
		else
			mp_part++;
	}
	else
	{
		asnd_ahead_drop ();
		if (!tile_alloc (tl_ch, n))
			return 0;
	}
	while (got < n)
	{
		long o = got & (TILE_BLK - 1), m = TILE_BLK - o;
		unsigned char *d = tl_ch[got >> 15] + o;
		if (m > n - got)
			m = n - got;
		if (!(mpk.df && mpk.df->n && atari_pk_dread (mpk.df, t->off + got, d,
				m) == m) && !(Fseek (t->off + got, mpk.fh, 0)
				== (long) (t->off + got) && Fread (mpk.fh, m, d) == m))
			break;
		got += m;
	}
	if (got < n || !atile_init (tl_ch))
	{
		tile_free (tl_ch);
		if (asnd_mod_fail++ < 10)
			log_add (log_Warning, "sound: tiles %ld not loaded", v);
		return 0;
	}
	st_tile = 1;
	mod_half = snd_rate > 9000 && !*(unsigned short *) (tl_ch[0] + 4);
	if (atari_flag_present ("TILECHK.TST"))
	{	/* (stage 98) every byte against GEMDOS's */
		unsigned char *b = malloc (1024);
		long o, j, bad = 0, runs = 0, prev = -2;
		for (o = 0; b && o < n; o += 1024)
		{
			long m = n - o < 1024 ? n - o : 1024;
			const unsigned char *q = tl_ch[o >> 15] + (o & (TILE_BLK - 1));
			Fseek (t->off + o, mpk.fh, 0);
			Fread (mpk.fh, m, b);
			for (j = 0; j < m; j++)
				if (b[j] != q[j])
				{
					if (o + j != prev + 1 && runs++ < 12)
						log_add (log_Info, "TILECHK: tune %ld: differs from"
								" %ld on (block %ld + %ld): %02x, the pack %02x",
								v, o + j, (o + j) >> 15, (o + j) & 32767, q[j],
								b[j]);
					prev = o + j;
					bad++;
				}
		}
		free (b);
		log_add (log_Info, "TILECHK: tune %ld, %ld bytes (%s): %ld differ in"
				" %ld places", v, n, ahead ? "ahead" : "now", bad, runs);
	}
	mod_eager = 0;
	if (tl_n++ < 3)
	{	/* (stage 98) their bytes' sum as longs: tools/tilesum.py has what it
		 * should be - did the disk's reads bring them whole? */
		unsigned long sum = 0;
		long o;
		for (o = 0; o < n; o += TILE_BLK)
		{
			const unsigned long *q = (const unsigned long *) tl_ch[o >> 15];
			long c = (n - o > TILE_BLK ? TILE_BLK : n - o) >> 4;
			for (; c > 0; c--, q += 4)
				sum += q[0] + q[1] + q[2] + q[3];
		}
		log_add (log_Info, "sound: tune %ld: %ld KB of tiles at %d Hz, sum"
				" %08lx", v, n >> 10, *(unsigned short *) (tl_ch[0] + 4)
				? 12517 : 6258, sum);
	}
	asnd_mod_n++;
	return 1;
}

/* (stage 73) a module tune's start: the file read whole, its samples
 * padded into a region (amod.s), the ring primed for ~0.5 s; 0 failed */
static int
mod_start (long i, int loop)
{
	struct tune *t = mpk.t + i;
	long reg;
	long once = (long) t->loop;
	long got = 0, v;
	mod_free ();
	tl_i = i;
	tl_loop = loop;
	v = mp_buf && mp_i == i ? mp_v : tile_pick (i);
	if (v != i && v >= 0)
	{	/* (stage 92) compiled: its tiles, no replay */
		if (tile_start (v, mp_buf && mp_i == i))
		{
			once = (long) mpk.t[v].loop << (mod_half + (snd_st != 0));
			once &= ~15L;
			goto play;
		}
	}
	if (mp_buf && mp_tile)
		asnd_ahead_drop ();
	if (mp_buf && mp_i == i)
	{	/* (stage 87) read ahead: what is there of it */
		if (ar_who)
			ar_settle ();
		mod_file = mp_buf;
		mp_buf = NULL;
		got = mp_got;
		if (got >= (long) t->total)
			mp_hits++;
		else
			mp_part++;
	}
	else
	{
		asnd_ahead_drop ();
		mod_file = malloc (t->total);
	}
	/* (stage 77) the region as the file needs it (amod_size: its samples'
	 * mixing copies, no pad for an empty one - stage 73 gave each of the
	 * 31 a pad and the region the whole file's size besides) and, while
	 * the heap has room for them and 64 KB more, the copies scaled for
	 * each sample's own volume (am_chunk mixes those without the volume
	 * table: ~27 % of the mixer) - read first, the sizes are in its
	 * header. NOMODPRE.TST: never the scaled copies. */
	if (mod_file && (got >= (long) t->total
			|| (mpk.df && mpk.df->n && atari_pk_dread (mpk.df, t->off + got,
			mod_file + got, t->total - got) == (long) t->total - got)
			|| (Fseek (t->off, mpk.fh, 0) == (long) t->off
			&& Fread (mpk.fh, t->total, mod_file) == (long) t->total)))
	{
		extern char am_nopre;
		extern long amod_size (const void *mod, long pre);
		extern long atari_heap_free (long *largest);
		extern int atari_flag_present (const char *);
		static signed char npre = -1;
		long big = 0, raw = amod_size (mod_file, 0),
				pre = amod_size (mod_file, 1);
		if (npre < 0)
			npre = atari_flag_present ("NOMODPRE.TST") ? 1 : 0;
		atari_heap_free (&big);
		am_nopre = npre || big < pre + 40 * 1024L;	/* (stage 90: 64) */
		reg = am_nopre ? raw : pre;
		mod_reg = malloc (reg);
		if (!mod_reg && !am_nopre)
		{
			am_nopre = 1;
			reg = raw;
			mod_reg = malloc (reg);
		}
		if (mod_reg && asnd_mod_n < 3)
			log_add (log_Info, "sound: module %ld: region %ld KB (%s)", i,
					reg >> 10, am_nopre ? "no scaled copies"
					: "with the scaled copies");
		if (!mod_reg && asnd_mod_fail++ < 10)
			log_add (log_Warning, "sound: module %ld not loaded (no memory)",
					i);
	}
	else if (asnd_mod_fail++ < 10)
		log_add (log_Warning, "sound: module %ld not loaded (%s)", i,
				mod_file ? "a read error" : "no memory");
	if (!mod_file || !mod_reg)
	{
		mod_free ();
		return 0;
	}
	amod_region (mod_reg, reg);
	amod_gain ((long) t->once);
	{	/* (stage 76) NOMODPR.TST: the voices mixed one at a time */
		extern char am_nopair;
		extern int atari_flag_present (const char *);
		static signed char np = -1;
		if (np < 0)
			np = atari_flag_present ("NOMODPR.TST") ? 1 : 0;
		am_nopair = np;
	}
	mod_eager = atari_flag_present ("MODEAGER.TST");
	mod_half = atari_musmode == 2 && snd_rate > 9000;
	amod_rate (mod_half ? 6258 : snd_rate);
	if (amod_init (mod_file) < 0)
	{
		if (asnd_mod_fail++ < 10)
			log_add (log_Warning, "sound: module %ld not playable", i);
		mod_free ();
		return 0;
	}
	asnd_mod_n++;
	once = (snd_rate > 9000 ? once : once / 2) * (snd_st ? 2 : 1);
play:
	st_mod = 1;
	st_r = st_w = 0;
	st_eof = 0;
	st_pause = 0;
	st_pos = 0;
	st_df = NULL;
	st_looping = loop || !once;
	st_loop = 0;
	st_end = st_looping ? 0x7fffffffL : once;
	cap_go = 1;
	st_primed = 0;
	st_on = 1;
	while (mod_eager && am_pend)
		amod_prestep (1L << 20);
	{	/* (stage 86) asnd_poll_full's figures */
		unsigned long b = snd_rate * (snd_st ? 2 : 1);
		mod_low = b * 3 / 10;
		if (mod_low > SRING / 4)
			mod_low = SRING / 4;
		mod_pq = b / 100;
		mod_ps = b / 160;
	}
	/* ~0.5 s; (stage 87) not in a talk 0.8 s: what loads next (a system's
	 * first frames) polls late, and the ring ran dry */
	st_mix ((long) (hold_tunes ? snd_rate / 2 : snd_rate * 4 / 5)
			* (snd_st ? 2 : 1));
	mix_t = TICKS_200;
	pre_t = mix_t + 400;	/* (the scaled copies: 2 s from now on - what
							 * starts with the tune, a talk, first) */
	st_primed = 1;
	return 1;
}

static void
set_mlast (void)
{
	unsigned long s = st_looping ? 0 : (unsigned long) st_end
			/ ((unsigned long) snd_rate * (snd_st ? 2 : 1) / 10);	/* 0.1 s */
	mstart = TICKS_200;
	mlen = s;
	mlast = mstart + s * 25 + 600;
}

void
asnd_music_play (const unsigned char *m, unsigned long l, int loop)
{
	long h = (long) l;	/* tune handle (asound.c) */
	int k = (h >> 16) & 0xff;
	long i = (h & 0xffff) - 1;
	struct tune *t;
	(void) m;
	st_on = 0;
	tl_lost = 0;
	st_gen++;
	if (WHO_M (ar_who))
		ar_settle ();	/* (stage 62: the last tune's read, dropped) */
	if (h & TUNE_SELFLOOP)
		loop = 1;	/* (as MikMod: the MOD's own jump back) */
	mplay = 1;
	mloop = loop;
	mend = TICKS_200 + 3 * 200;
	free (st_hold);		/* (stage 74) the last tune's */
	st_hold = NULL;
	if (h & TUNE_MOD && !(mp_buf && mp_i == i) && i >= 0 && i < mpk.n)
	{	/* (stage 98) its memory back first: what is free decides */
		if (st_mod || mod_file)
			mod_free ();
		if (tile_pick (i) == STREAM_IT)
		{
			if (tl_stream_n++ < 6)
				log_add (log_Info, "sound: tune %ld: no room for its tiles -"
						" from the sound pack", i);
			h = mod_in_pack (i) | (h & TUNE_SELFLOOP);
			k = (h >> 16) & 0xff;
			i = (h & 0xffff) - 1;
		}
	}
	if (h & TUNE_MOD)
	{	/* (stage 73) a module */
		if (sring && asnd_on && mod_start ((h & 0xffff) - 1, loop))
		{
			mend = 0;
			set_mlast ();
		}
		return;
	}
	asnd_ahead_drop ();	/* (stage 87) */
	if (st_mod || mod_file)
		mod_free ();
	free (st_hold);		/* (stage 74) */
	st_hold = NULL;
	if (h <= 0 || k >= NPACK || i < 0 || i >= pack[k].n || !asnd_on
			|| !sring)
		return;
	t = pack[k].t + i;
	if (mus_fh != pack[k].fh)
		st_fpos = -1;
	mus_fh = pack[k].fh;
	st_unit = pack[k].unit;
	st_df = pack[k].df && pack[k].df->n ? pack[k].df : NULL;
	st_r = st_w = 0;
	st_eof = 0;
	st_pause = 0;
	st_base = t->off;
	st_pos = 0;
	st_looping = loop;
	st_loop = t->loop;
	st_end = loop ? t->total : t->once;
	if (st_loop >= st_end)
		st_looping = 0;
	cap_go = 1;
	st_primed = 0;
	if (hold_tunes && st_end > 0 && hold_room (st_end, ST_HOLD_MAX) == st_end)
	{	/* (stage 74) the whole tune at once, then no disk (stage 75: only
		 * if all of it fits - a part was room enough to take all of it,
		 * past the cap and the HOLD_KEEP left) */
		st_hold = hold_alloc (st_end);
		st_hf = 0;
		if (st_hold)
			hold_start (4);
		if (st_hold)
			hold_st_n++, hold_st_kb += st_end >> 10;
		st_fpos = -1;	/* (a GEMDOS read moved the file) */
	}
	else if (hold_tunes)
		hold_st_no++;
	st_on = 1;	/* (the ring is empty: the VBL plays silence) */
	if (rd_log)
	{
		extern volatile long hw_vbl_count;
		log_add (log_Info, "rd: tune %ld (pack %d) starts at VBL %ld, loop %d",
				i, k, hw_vbl_count, loop);
	}
	{	/* the read-ahead ring filled for ~1 s of the tune: the game may
		 * not poll for a while (battle start: ~0.65 s). (Stage 38) Each
		 * read waits for a moment that is safe for the raster timing (on a
		 * real hard disk: the whole ring was 8 reads, ~50 ms, two borders);
		 * the polls fill the rest. A fast drive (emulators) or
		 * NORDGATE.TST: the whole ring at once, as before. */
		long want = (long) (snd_rate * (snd_st ? 2 : 1));	/* 1 s */
		want = (want + CHUNK - 1) & ~(CHUNK - 1);
		if (want < 2 * CHUNK)
			want = 2 * CHUNK;
		if (st_df)
			;	/* (stage 62) own reads: ~1 s now, the rest in the
				 * background (no driver: no safe moment to wait for) */
		else if (rd_nogate || !rd_need (CHUNK) || want > SRING - CHUNK)
			want = SRING;	/* (a fast drive: the whole ring, as before) */
		for (;;)
		{
			long used = (unsigned short) (st_w - st_r) & (SRING - 1);
			if (used >= want)
				break;
			if (!st_df)
				rd_wait (CHUNK);
			if (!st_read ())
				break;
		}
		if (st_df)
			st_read_g (1);	/* (stage 62) the next one running */
		hold_bg ();	/* (stage 86) */
	}
	st_primed = 1;
	mend = 0;
	set_mlast ();
}

void
asnd_music_stop (void)
{
	st_on = 0;
	tl_lost = 0;
	mplay = 0;
	st_gen++;
	if (ar_who == 4)
		ar_settle ();	/* (stage 86) */
	if (st_mod)
		mod_free ();
	free (st_hold);
	st_hold = NULL;
}

int
asnd_music_playing (void)
{
	/* (the seeded benchmark keeps its never-ending ditty, so that no
	 * ship pick or load falls into its timed frames; CPU2.TST runs on) */
	extern int atari_bench, atari_bench_cpu2;
	if (mplay && !mloop && (!atari_bench || atari_bench_cpu2))
	{
		/* (stage 93) or its length and a quarter, and 3 s, are over: a
		 * battle must not hang on it whatever the sound does */
		if (mend ? (long) (TICKS_200 - mend) >= 0 : !st_on
				|| (long) (TICKS_200 - mlast) >= 0)
		{
			if (!mend && st_on)
			{
				log_add (log_Warning, "sound: a tune played once was not over"
						" in its time (%ld of %ld): stopped", st_pos, st_end);
				st_on = 0;
			}
			if (mlog_n++ < 30)
				log_add (log_Info, "sound: a tune played once (%ld.%ld s, %s)"
						" over after %lu.%lu s", mlen / 10, mlen % 10,
						st_mod ? st_tile ? "tiles" : "live" : "pack",
						(TICKS_200 - mstart) / 200,
						(TICKS_200 - mstart) % 200 / 20);
			mplay = 0;
		}
	}
	return mplay;
}

void
asnd_music_pause (int on)
{
	static unsigned long at;
	if (on && !st_pause)
		at = TICKS_200;
	else if (!on && st_pause)
		mlast += TICKS_200 - at;	/* (stage 93) */
	st_pause = on;
}

/* v: 0..256, 256 = full (asound.c scales UQM's volume: NORMAL_VOLUME and
 * the music volume option at 100 % give 256) */
void
asnd_music_volume (int v)
{
	int i;
	static int cur = 256;
	if (v >= 256)
	{
		st_usevol = 0;
		cur = 256;
		return;
	}
	if (v < 0)
		v = 0;
	if (v != cur)
	{	/* (stage 21) i * v by accumulation: a fade rebuilt the table at
		 * every step with 256 __mulsi3 calls */
		long acc = 0;
		for (i = 0; i < 128; i++, acc += v)
			st_vol[i] = (signed char) (acc >> 8);
		for (i = 128, acc = -128L * v; i < 256; i++, acc += v)
			st_vol[i] = (signed char) (acc >> 8);
	}
	cur = v;
	st_gain = v;
	st_usevol = 1;
}

/* (stage 93, test: autoplay's "tunes") every module of lo..hi seconds played
 * once, from MODULES.PAK or MUSIC.PAK as the setup says: does
 * asnd_music_playing () say 0 when it should? Stage 92's tile sets played
 * once never ended, and a battle waits for the winner's tune */
void
asnd_tunes_test (long lo, long hi)
{
	extern volatile unsigned long asnd_starved;
	long i, n = 0, bad = 0;
	int k = atari_musmode ? -1 : 0;
	long cnt = k < 0 ? mpk.n : pack[0].n;
	for (i = 0; i < cnt; i++)
	{
		struct tune *t = (k < 0 ? mpk.t : pack[0].t) + i;
		unsigned long t0, want, got, sv, u;
		if (k < 0 ? (mpk_find (t->hash ^ TILE_HX6) < 0)
				!= (mpk_find (t->hash ^ TILE_HX12) < 0) : t->loop == FXENT)
			continue;	/* (a tile set itself; an effect) */
		want = (k < 0 ? t->loop : t->once) / (k < 0 ? 125
				: (unsigned long) snd_rate * (snd_st ? 2 : 1) / 100);	/* 10 ms */
		if ((long) want < lo * 100 || (long) want > hi * 100)
			continue;
		sv = asnd_starved;
		asnd_music_play (NULL, (k < 0 ? TUNE_MOD : 0) + i + 1, 0);
		t0 = TICKS_200;
		do
		{	/* a poll a frame, as a battle's */
			u = TICKS_200;
			while (TICKS_200 - u < 4)
				;
			asnd_poll ();
			got = (TICKS_200 - t0) / 2;
		} while (asnd_music_playing () && got < want + want / 50 + 300);
		n++;
		if (asnd_music_playing () || got + 100 + want / 50 < want
				|| asnd_starved - sv > 2)
			bad++;
		log_add (log_Info, "TUNE %ld %08lx %s: %lu.%02lu s, ended after"
				" %lu.%02lu, starved %lu, pos %ld of %ld%s", i, t->hash,
				st_tile ? mod_half ? "tiles 6" : "tiles 12" : st_mod
				? "module" : "-", want / 100, want % 100, got / 100, got % 100,
				asnd_starved - sv, st_pos, st_end, asnd_music_playing ()
				? " NEVER ENDS" : "");
		asnd_music_stop ();
	}
	log_add (log_Info, "TUNES: %ld played once, %ld bad", n, bad);
}
