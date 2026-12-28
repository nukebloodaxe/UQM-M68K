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
/* adisk.c - (stage 61) the streams' own disk reads. The music and speech
 * packs are read all the time; through GEMDOS each read goes to the hard
 * disk driver, which holds the interrupt mask while it works - on a real
 * STE that is what made the raster bands streak (a log: 96 % of the late
 * splits during a disk read). A file on an ACSI drive (UltraSatan,
 * ACSI2STM, GigaFile, an ICD / Link adaptor, the Mega STE's internal
 * disk) can be read without the driver: adisk.s sends the READ command
 * and lets the DMA chip move the data with the interrupts left alone.
 *
 * What this needs to know, and how it finds out - nothing is assumed:
 * - which ACSI target and where on it the file's partition starts: the
 *   driver's PUN_INFO ($516: AHDI's, also HDDriver's and others') names
 *   them; else every target's partition tables (Atari's and the PC's) are
 *   tried. Either way the partition's first sector, read here, must equal
 *   its boot sector as GEMDOS's BIOS (Rwabs) reads it;
 * - the file's clusters: the partition's FAT and directories, read here,
 *   the path walked from the root (the folder GEMDOS has current);
 * - and then the file itself: blocks at its start, middle and end read
 *   both ways (GEMDOS, here) must be equal, byte for byte.
 * Anything else - not an ACSI drive (a GEMDOS-level device, a USB stick,
 * an emulator's GEMDOS drive), a check failing, a fragmented file beyond
 * ADISK_RUNS runs - and the file is read through GEMDOS as before.
 * UQM.LOG says which, and why. Only reads: nothing here writes a sector.
 * UQM.CFG `atari_direct_disk = BOOLEAN:false` (or NODIRECT.TST) turns it
 * off; ACSITEST.TST (development) maps the packs on ACSI target 0's first
 * partition by the same name from its root, for Hatari's --acsi image while
 * the game runs from its GEMDOS drive. */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <mint/osbind.h>
#include "libs/log.h"
#include "libs/reslib.h"
#include "atari.h"
#include "adisk.h"

extern long adisk_cmd (long target, long lba, long count, void *buf);
/* (stage 62) adisk.s: the read in the background */
extern long adisk_start (long target, long lba, long count, void *buf);
extern long adisk_poll (void), adisk_wait (void);
extern void adisk_guard (void);
extern void adisk_critic_on (void), adisk_critic_off (void);	/* (stage 62b) */
extern volatile unsigned char adisk_state;
/* (stage 88) reads in the frame's free lines (adisk.s adisk_req) */
extern long adisk_req (int target, long lba, long count, void *buf, long win,
		long now);
extern long adisk_cancel (void);
extern volatile long adisk_qtmo;
extern volatile unsigned char adisk_gap;
static char aq_stream;
int adisk_free;	/* this one at once and whole (a long load under bands) */
extern long atari_beam_win (long *now, long want);	/* asnd_dma.c */
extern volatile long adisk_res, adisk_tmo;

#define PUN_PTR (*(unsigned char **) 0x516L)

int atari_direct_disk = 1;
static unsigned char *bb;
static unsigned long fat_cs = ~0UL;
static unsigned char *fat_c;	/* bb's last 1 KB (adisk_read drops it) */	/* bounce buffer: ADISK_MAXSEC sectors + 1 */
static int dd_off = -1;		/* -1 not decided, 0 on, 1 off */
static int dd_test, dd_quiet;	/* (quiet: the scan of absent targets) */		/* ACSITEST.TST */
unsigned long adisk_reads, adisk_errs, adisk_secs;
extern unsigned long adisk_end, adisk_got, adisk_dbit;
extern unsigned short adisk_dst;
static int fat_err;	/* (stage 64) fat_next: a sector would not read */

/* (stage 64) a failed command's words: -3 says how short the DMA fell */
static const char *
aerr (long r, long n)
{
	static char b[96];
	if (r > 0)	/* (stage 92: how far it came) */
		snprintf (b, sizeof b, "status %ld, %ld of %ld bytes there (DMA"
				" status $%02x)", r,
				(long) ((adisk_got - adisk_end + n * 512) & 0xffffff),
				n * 512, adisk_dst & 0xff);
	else if (r == -3)
		snprintf (b, sizeof b, "DMA short: %ld of %ld bytes (DMA status $%02x)",
				(long) ((adisk_got - adisk_end + n * 512) & 0xffffff),
				n * 512, adisk_dst & 0xff);
	else if (r == -2)
		snprintf (b, sizeof b, "no end -2, %ld bytes short",
				(long) ((adisk_end - adisk_got) & 0xffffff));	/* (stage 88) */
	else
		snprintf (b, sizeof b, "%s %ld", r == -1 ? "no answer" : "busy", r);
	return b;
}
unsigned long adisk_direct;	/* (stage 62) reads straight into place */

/* a drive's place: target, the partition's first physical sector, its
 * layout (in 512-byte physical sectors) */
struct part
{
	signed char state;	/* 0 not looked at, 1 found, -1 not ACSI */
	unsigned char target, fat16, spl;	/* spl: physical sectors a logical */
	unsigned long start;
	unsigned long fat, root, data;	/* physical sectors from start */
	unsigned long rootsec;		/* the root directory's sectors */
	unsigned long clus;		/* physical sectors a cluster */
	unsigned long nclus;
};
static struct part parts[17];	/* A..P, and [16] = ACSITEST's */

static unsigned le16 (const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned long le32 (const unsigned char *p)
{ return le16 (p) | (unsigned long) le16 (p + 2) << 16; }
static unsigned long be32 (const unsigned char *p)
{ return (unsigned long) p[0] << 24 | (unsigned long) p[1] << 16 | p[2] << 8 | p[3]; }

/* (stage 64) sectors a command may ask for: 255, or 1 once a drive has
 * brought fewer bytes than asked for several sectors and all of them one
 * at a time (DharkStar's STE: every 2-sector read "DMA error", the
 * 1-sector ones fine - which of the two it was, his next log says) */
static long adisk_cap = 255;

static long
phys (int target, unsigned long lba, int n, void *buf)
{
	long r;
	if (n > adisk_cap)
	{
		int k;
		for (k = 0; k < n; k++)
			if ((r = phys (target, lba + k, 1, (char *) buf + k * 512L)) != 0)
				return r;
		return 0;
	}
	r = adisk_cmd (target, (long) lba, n, buf);
	if (r == -3 && n > 1 && adisk_cap > 1)
	{	/* short: the same sectors one at a time */
		int k;
		long r1 = 0;
		if (++adisk_errs <= 8 && !dd_quiet)
			log_add (log_Info, "disk: ACSI target %d, sector %lu x %d: %s -"
					" trying them one at a time", target, lba, n, aerr (r, n));
		for (k = 0; k < n && !r1; k++)
			r1 = adisk_cmd (target, (long) (lba + k), 1, (char *) buf + k * 512L);
		if (!r1)
		{
			adisk_cap = 1;
			log_add (log_Info, "disk: ACSI target %d brings one sector a command"
					" but not %d: own reads one sector a command from now on",
					target, n);
			return 0;
		}
		r = r1;
	}
	if (r && ++adisk_errs <= 8 && !dd_quiet)
		log_add (log_Info, "disk: ACSI target %d, sector %lu x %d: %s",
				target, lba, n, aerr (r, n));
	return r;
}

static int
dd_init (void)
{
	if (dd_off < 0)
	{
		extern int atari_test_flag (const char *);
		dd_off = 1;
		dd_test = atari_test_flag ("ACSITEST.TST");
		{	/* (stage 64) multi-sector reads come back short */
			extern unsigned char adisk_tshort;
			adisk_tshort = atari_test_flag ("SHORTDMA.TST") != 0;
		}
		if (res_IsBoolean ("config.atari_direct_disk"))
			atari_direct_disk = res_GetBoolean ("config.atari_direct_disk");
		if (atari_test_flag ("NODIRECT.TST"))
			log_add (log_Info, "disk: own ACSI reads off (NODIRECT.TST)");
		else if (!atari_direct_disk)
			log_add (log_Info, "disk: own ACSI reads off (UQM.CFG)");
		else if ((bb = malloc ((ADISK_MAXSEC + 1) * 512L)) == NULL)
			log_add (log_Warning, "disk: no memory for own ACSI reads");
		else
		{
			fat_c = bb + (ADISK_MAXSEC - 1) * 512L;
			dd_off = 0;
		}
	}
	return !dd_off;
}

/* the boot sector's layout (bytes per logical sector may be 512 .. 8192:
 * TOS's big partitions) */
static int
bpb (struct part *p, const unsigned char *b)
{
	unsigned bps = le16 (b + 11), spc = b[13], res = le16 (b + 14),
			nf = b[16], ents = le16 (b + 17), fsz = le16 (b + 22);
	unsigned long tot = le16 (b + 19), dsec;
	if (!tot)
		tot = le32 (b + 32);
	if (bps < 512 || bps > 16384 || (bps & (bps - 1)) || !spc || !nf
			|| !fsz || !tot)
		return 0;
	p->spl = bps / 512;
	p->fat = (unsigned long) res * p->spl;
	p->root = p->fat + (unsigned long) nf * fsz * p->spl;
	dsec = ((unsigned long) ents * 32 + bps - 1) / bps;
	p->rootsec = dsec * p->spl;
	p->data = p->root + p->rootsec;
	p->clus = (unsigned long) spc * p->spl;
	p->nclus = (tot - res - (unsigned long) nf * fsz - dsec) / spc;
	p->fat16 = p->nclus >= 4085;
	return p->nclus > 0;
}

/* the partitions' first sectors on a target: Atari's root sector (4
 * entries at $1C6: flag, "GEM"/"BGM", start, size) and a PC table (4 at
 * $1BE, $55AA) */
static int
starts (int target, unsigned long *s)
{
	unsigned char *b = bb;
	int n = 0, k;
	if (phys (target, 0, 1, b))
		return 0;
	for (k = 0; k < 4; k++)
	{
		const unsigned char *e = b + 0x1c6 + 12 * k;
		if ((e[0] & 1) && (!memcmp (e + 1, "GEM", 3) || !memcmp (e + 1, "BGM", 3)))
			s[n++] = be32 (e + 4);
	}
	if (b[510] == 0x55 && b[511] == 0xaa)
		for (k = 0; k < 4; k++)
		{
			const unsigned char *e = b + 0x1be + 16 * k;
			if (e[4] && e[4] != 5 && e[4] != 0xf && le32 (e + 8))
				s[n++] = le32 (e + 8);
		}
	return n;
}

/* where is drive d? its boot sector (Rwabs, logical sector 0) compared
 * with each candidate's first physical sector */
static int
locate (int d)
{
	struct part *p = &parts[d];
	unsigned char *b, *ref;
	unsigned long s[8];
	int t, n, k;
	const char *how = "the driver's PUN_INFO";
	if (p->state)
		return p->state > 0;
	p->state = -1;
	if (d < 2)
		return 0;	/* (stage 62b) a floppy: never ACSI, never asked */
	if (d < 16)
	{	/* (stage 62b) no hard disk driver: TOS's own disk routines in
		 * hdv_rw ($476, in ROM) - no drive is an ACSI partition, and
		 * asking the BIOS about one ends in TOS's critical error
		 * handler (a GEM alert behind the game's screen: Steem's
		 * GEMDOS-level drives hung at the sigil) */
		unsigned long rw = *(volatile unsigned long *) 0x476L;
		if (rw >= 0xe00000UL && rw < 0x1000000UL)
		{
			log_add (log_Info, "disk: no hard disk driver (TOS's own disk"
					" routines) - drive %c: read through GEMDOS", 'A' + d);
			return 0;
		}
		log_add (log_Info, "disk: drive %c: asking the BIOS for its boot"
				" sector", 'A' + d);
	}
	{	/* (Rwabs reads a whole logical sector: up to 8 KB, 16 KB) */
		long rs = 512;
		if (d < 16)
		{
			const short *g;
			adisk_critic_on ();
			g = (const short *) Getbpb (d);
			adisk_critic_off ();
			if (g && (long) g > 0 && g[0] > 512 && g[0] <= 16384)
				rs = g[0];
		}
		ref = malloc (rs);
	}
	if (!ref)
		return 0;
	b = bb;
	if (d == 16)
	{	/* ACSITEST: target 0's first partition */
		if ((n = starts (0, s)) > 0 && !phys (0, s[0], 1, b) && bpb (p, b))
		{
			p->target = 0;
			p->start = s[0];
			p->state = 1;
		}
		free (ref);
		return p->state > 0;
	}
	adisk_critic_on ();
	k = Rwabs (0, ref, 1, 0, d) < 0 && Rwabs (0, ref, 1, 0, d) < 0;
	adisk_critic_off ();
	if (k)
	{
		log_add (log_Info, "disk: drive %c: has no BIOS sectors (a GEMDOS-level"
				" drive) - read through GEMDOS", 'A' + d);
		free (ref);
		return 0;
	}
	{	/* the driver's table first */
		const unsigned char *pi = PUN_PTR;
		if (pi && !((long) pi & 1) && d < 16)
		{
			unsigned short puns = *(const unsigned short *) pi;
			unsigned char u = pi[2 + d];
			const unsigned long *ps = (const unsigned long *) (pi + 18);
			if (puns && puns <= 16 && !(u & 0x80) && !(u & 8)
					&& !phys (u & 7, ps[d], 1, b) && !memcmp (b, ref, 512))
			{
				p->target = u & 7;
				p->start = ps[d];
				p->state = 1;
			}
		}
	}
	if (p->state < 0)
		how = "the partition tables";
	for (t = 0; p->state < 0 && t < 8; t++)
	{
		dd_quiet = 1;
		n = starts (t, s);
		dd_quiet = 0;
		for (k = 0; k < n; k++)
			if (!phys (t, s[k], 1, b) && !memcmp (b, ref, 512))
			{
				p->target = t;
				p->start = s[k];
				p->state = 1;
				break;
			}
	}
	if (p->state > 0 && !bpb (p, ref))
		p->state = -1;
	free (ref);
	if (p->state > 0)
		log_add (log_Info, "disk: drive %c: is ACSI target %d, its partition"
				" from sector %lu (%u-byte logical sectors, FAT%d; by %s)",
				'A' + d, p->target, p->start, p->spl * 512, p->fat16 ? 16
				: 12, how);
	else
		log_add (log_Info, "disk: drive %c: not found on the ACSI bus (read"
				" through GEMDOS)", 'A' + d);
	return p->state > 0;
}

/* the FAT entry of cluster c (cached physical sectors) */
static long
fat_next (struct part *p, unsigned long c)
{
	unsigned long off = p->fat16 ? c * 2 : c * 3 / 2, sec = off >> 9;
	unsigned v;
	if (fat_cs != p->start + p->fat + sec)
	{
		if (phys (p->target, p->start + p->fat + sec, 2, fat_c))
		{
			fat_err = 1;
			return -1;
		}
		fat_cs = p->start + p->fat + sec;
	}
	off &= 511;
	v = le16 (fat_c + off);
	if (!p->fat16)
	{
		v = (c & 1) ? v >> 4 : v & 0xfff;
		if (v >= 0xff8)
			return 0;
	}
	else if (v >= 0xfff8)
		return 0;
	if (v < 2 || v >= p->nclus + 2)
		return -1;
	return v;
}

/* name (one path part) in 8.3 directory form */
static void
dosname (const char *s, int n, char *o)
{
	int i = 0, k;
	memset (o, ' ', 11);
	for (k = 0; k < n && s[k] != '.' && i < 8; k++)
		o[i++] = (s[k] >= 'a' && s[k] <= 'z') ? s[k] - 32 : s[k];
	while (k < n && s[k] != '.')
		k++;
	for (k++, i = 8; k < n && i < 11; k++)
		o[i++] = (s[k] >= 'a' && s[k] <= 'z') ? s[k] - 32 : s[k];
}

/* look name up in a directory (cluster c, 0 = the root): its first
 * cluster and size; 0 = not found */
static int
dir_find (struct part *p, unsigned long c, const char *name, unsigned long *fc,
		unsigned long *size, int *isdir)
{
	unsigned long sec, left;
	long cc = c;
	unsigned char *b = bb;
	if (!c)
	{
		sec = p->start + p->root;
		left = p->rootsec;
	}
	else
	{
		sec = p->start + p->data + (c - 2) * p->clus;
		left = p->clus;
	}
	for (;;)
	{
		int k;
		if (!left)
		{
			if (!c || (cc = fat_next (p, cc)) <= 0)
				return 0;
			sec = p->start + p->data + (cc - 2) * p->clus;
			left = p->clus;
		}
		if (phys (p->target, sec, 1, b))
			return 0;
		for (k = 0; k < 512; k += 32)
		{
			const unsigned char *e = b + k;
			if (!e[0])
				return 0;
			if (e[0] == 0xe5 || (e[11] & 8))
				continue;
			if (!memcmp (e, name, 11))
			{
				*fc = le16 (e + 26);
				*size = le32 (e + 28);
				*isdir = (e[11] & 0x10) != 0;
				return 1;
			}
		}
		sec++;
		left--;
	}
}

/* the file's runs of clusters */
static int
runs (struct part *p, unsigned long c, unsigned long size, struct adisk_file *f)
{
	unsigned long need = (size + 511) >> 9, got = 0;
	f->n = 0;
	while (got < need)
	{
		unsigned long first = c, k = 1;
		long nx;
		if (c < 2)
			return 0;
		if (p->fat16)
		{	/* (stage 86) a run in one go a FAT sector: a speech pack's 10-20
			 * MB in one piece took ~50 ms, a call an entry, at every talk's
			 * start. An entry is taken only if it is the next cluster (and
			 * one there is); anything else is the loop's below */
			unsigned long km = (need - got + p->clus - 1) / p->clus;
			unsigned long top = p->nclus + 1;
			while (k < km && c < top && fat_next (p, c) == (long) c + 1)
			{
				const unsigned char *e = fat_c + ((c * 2) & 511);
				const unsigned char *z = fat_c + 512;
				unsigned short w = (unsigned short) (c + 1);
				while (k < km && c < top && e < z
						&& e[0] == (unsigned char) w && e[1] == w >> 8)
					e += 2, w++, c++, k++;
			}
		}
		while (got + k * p->clus < need && (nx = fat_next (p, c)) == (long) c + 1)
			c++, k++;
		if (f->n >= ADISK_RUNS)
			return 0;
		f->r[f->n].fsec = got;
		f->r[f->n].psec = p->start + p->data + (first - 2) * p->clus;
		f->r[f->n].n = k * p->clus;
		f->n++;
		got += k * p->clus;
		if (got < need)
		{
			nx = fat_next (p, c);
			if (nx <= 0)
				return 0;
			c = nx;
		}
	}
	return 1;
}

/* read n bytes at off of a mapped file into dst; 0 = done */
long
adisk_read (const struct adisk_file *f, unsigned long off, long n, void *dst)
{
	unsigned char *d = dst;
	fat_cs = ~0UL;	/* (bb's last 1 KB holds the FAT cache) */
	while (n > 0)
	{
		unsigned long s = off >> 9, skip = off & 511;
		int i;
		long m, cnt, r;
		for (i = 0; i < f->n && s >= f->r[i].fsec + f->r[i].n; i++)
			;
		if (i >= f->n || s < f->r[i].fsec)
			return -1;
		cnt = (long) ((skip + n + 511) >> 9);
		if (cnt > ADISK_MAXSEC)
			cnt = ADISK_MAXSEC;
		if (cnt > (long) (f->r[i].fsec + f->r[i].n - s))
			cnt = (long) (f->r[i].fsec + f->r[i].n - s);
		r = phys (f->target, f->r[i].psec + (s - f->r[i].fsec), (int) cnt, bb);
		if (r)
			return r;
		adisk_reads++;
		adisk_secs += cnt;
		m = cnt * 512 - (long) skip;
		if (m > n)
			m = n;
		memcpy (d, bb + skip, m);
		d += m;
		off += m;
		n -= m;
	}
	return 0;
}

/* (stage 62) the read in the background: one at a time (one DMA chip).
 * Its sectors go straight into place where the bytes asked for start a
 * sector of the file at an even address (a stream's ring, once in step:
 * no copy), else into the bounce buffer, copied when it ends. */
static struct
{
	unsigned char on, bounce;
	unsigned short skip;
	unsigned char *dst;
	long n;
	int target;
	unsigned long lba;
	long cnt;	/* (stage 64) sectors asked for */
} aq;
static unsigned long aq_copy_t;
extern unsigned long atari_clock26 (void);	/* asnd_dma.c rd_clock */

/* (stage 90) the disk's sector for the file's byte off, 0 = not mapped */
unsigned long
adisk_lba (const struct adisk_file *f, unsigned long off)
{
	unsigned long s = off >> 9;
	int i;
	for (i = 0; i < f->n && s >= f->r[i].fsec + f->r[i].n; i++)
		;
	return i >= f->n || s < f->r[i].fsec ? 0
			: f->r[i].psec + (s - f->r[i].fsec);
}

/* start a read of at most n bytes at off into dst: the bytes it will
 * bring (n or fewer: one run of the file, 32 sectors straight into place,
 * ADISK_MAXSEC through the bounce buffer), -4 = the DMA chip is held
 * (flock: try GEMDOS), -1 = refused (logged) */
long
adisk_begin_n (const struct adisk_file *f, unsigned long off, long n,
		void *dst, int maxsec)
{
	unsigned long s = off >> 9, skip = off & 511, left;
	int i;
	long cnt, m, r;
	if (aq.on || n <= 0)
		return -4;
	for (i = 0; i < f->n && s >= f->r[i].fsec + f->r[i].n; i++)
		;
	if (i >= f->n || s < f->r[i].fsec)
		return -1;
	left = f->r[i].fsec + f->r[i].n - s;
	if (!skip && !((unsigned long) dst & 1) && n >= 512)
	{
		cnt = n >> 9;
		if (cnt > maxsec)
			cnt = maxsec;
		aq.bounce = 0;
	}
	else
	{
		cnt = (long) ((skip + n + 511) >> 9);
		if (cnt > ADISK_MAXSEC)
			cnt = ADISK_MAXSEC;
		aq.bounce = 1;
	}
	if (cnt > (long) left)
		cnt = (long) left;
	if (cnt > adisk_cap)
		cnt = adisk_cap;	/* (stage 64) */
	m = cnt * 512 - (long) skip;
	if (m > n)
		m = n;
	fat_cs = ~0UL;	/* (bb's last 1 KB holds the FAT cache) */
	adisk_guard ();
	aq.target = f->target;
	aq.lba = f->r[i].psec + (s - f->r[i].fsec);
	{
		long now = 255, win = 255;
		adisk_qtmo = 400;
		{ extern void atari_beam_lba (unsigned long, long);
		  atari_beam_lba (aq.lba, cnt); }	/* (stage 90) */
		if (adisk_gap && !adisk_free)
			win = atari_beam_win (&now, cnt);
		if (aq_stream)
			adisk_qtmo = 120;	/* (adisk_begin's: a stream) */
		r = adisk_req (f->target, (long) aq.lba, cnt, aq.bounce ? bb
				: (unsigned char *) dst, win, now);
	}
	if (r)
	{
		if (r != -4 && ++adisk_errs <= 8)
			log_add (log_Info, "disk: ACSI target %d, sector %lu x %ld: %s",
					aq.target, aq.lba, cnt, aerr (r, cnt));
		return r == -4 ? -4 : -1;
	}
	aq.on = 1;
	aq.cnt = cnt;
	aq.skip = (unsigned short) skip;
	aq.dst = dst;
	aq.n = m;
	adisk_reads++;
	adisk_secs += cnt;
	if (!aq.bounce)
		adisk_direct++;
	return m;
}

long
adisk_begin (const struct adisk_file *f, unsigned long off, long n, void *dst)
{
	/* (stage 85) a stream's 16 KB at most: 0.6 s to its end, not 2 s -
	 * good ones take ~25 ms on DharkStar's STE, and one whose end never
	 * comes held up whatever wanted the disk next. (A pack's read keeps
	 * the 2 s: one failure sends the pack through GEMDOS for good.) */
	extern int atari_beam_cap (int max);	/* (stage 89) */
	long r;
	aq_stream = 1;
	r = adisk_begin_n (f, off, n, dst, atari_beam_cap (32));
	aq_stream = 0;
	return r;
}

/* (stage 88) the read begun ends with the piece running now: the bytes it
 * will have brought (0: none of it ran, it is over) */
long
adisk_cut (void)
{
	long left, got;
	if (!aq.on)
		return 0;
	left = adisk_cancel ();
	if (left)
	{
		aq.cnt -= left;
		got = aq.cnt * 512 - (long) aq.skip;
		if (got <= 0)
		{
			aq.on = 0;
			adisk_state = 0;
			return 0;
		}
		if (aq.n > got)
			aq.n = got;
	}
	return aq.n;
}

/* the read started by adisk_begin: 0 = none, 1 = still running (wait 0),
 * 2 = ended, its bytes in place, -1 = ended with an error (logged) */
int
adisk_check (int wait)
{
	long r;
	if (!aq.on)
		return 0;
	r = wait ? adisk_wait () : adisk_poll ();
	if (r == 1 || r == 3)	/* (3: stage 88, a piece waits for its lines) */
		return 1;
	aq.on = 0;
	r = adisk_res;
	adisk_state = 0;
	{ extern void atari_beam_end (unsigned long);
	  atari_beam_end (r ? 0 : aq.lba + aq.cnt); }	/* (stage 90) */
	if (r)
	{	/* (stage 92) once more by our own way first. It went to GEMDOS at
		 * once, and TOS wrote its waiting sector (the log, a saved game)
		 * before that read: the first thing the drive heard after failing.
		 * The log's line only after the read is good again. Not where the
		 * drive never ended (-2: seconds) or many sectors would not do */
		char w[96];
		long r2 = r;
		strcpy (w, aerr (r, aq.cnt));
		if (r != -2 && r != -4 && aq.cnt <= adisk_cap && adisk_errs < 32)
			r2 = adisk_cmd (aq.target, (long) aq.lba, aq.cnt,
					aq.bounce ? bb : aq.dst);
		if (++adisk_errs <= 8)
			log_add (log_Info, "disk: ACSI target %d, sector %lu x %ld: %s%s",
					aq.target, aq.lba, aq.cnt, w,	/* (stage 68: x n) */
					r2 ? "" : " - read again: good");
		if (r2)
			return -1;
	}
	if (aq.bounce)
	{
		unsigned long t = atari_clock26 ();
		memcpy (aq.dst, bb + aq.skip, aq.n);
		aq_copy_t = atari_clock26 () - t;
	}
	else
		aq_copy_t = 0;
	return 2;
}

/* (stage 62) the last ended read's copy out of the bounce buffer: 1 and
 * its time (26 us units) if it had one */
int
aq_bounce_t (unsigned long *t)
{
	*t = aq_copy_t;
	return aq_copy_t != 0;
}

/* compare a block read both ways */
static int
same (long fh, const struct adisk_file *f, unsigned long off, long n, char *tmp)
{
	if (Fseek ((long) off, (short) fh, 0) != (long) off || Fread ((short) fh, n,
			tmp) != n)
		return 0;
	if (adisk_read (f, off, n, tmp + n))
		return 0;
	return !memcmp (tmp, tmp + n, n);
}

/* (stage 62) the file at path on drive d (path without its drive) */
static int
map_on (const char *path, int d, long fh, unsigned long size,
		struct adisk_file *f)
{
	char full[160], nm[11], *tmp;
	const char *q;
	int ok = 0;
	struct part *p;
	unsigned long c = 0, fsz = 0;
	int isdir = 1;
	f->n = 0;
	if (d < 0 || d > 15)
		return 0;
	if (dd_test)
	{	/* (Hatari: the packs also on ACSI target 0, in its root) */
		const char *s = strrchr (path, '\\');
		d = 16;
		snprintf (full, sizeof full, "\\%s", s ? s + 1 : path);
		if ((s = strstr (path, "SPEECH\\")) != NULL)
			snprintf (full, sizeof full, "\\%s", s);
	}
	else if (path[0] == '\\')
		snprintf (full, sizeof full, "%s", path);
	else
	{
		char cur[128];
		if (Dgetpath (cur, d + 1) < 0)
			return 0;
		snprintf (full, sizeof full, "%s\\%s", cur, path);
	}
	if (!locate (d))
		return 0;
	p = &parts[d];
	for (q = full; *q; )
	{
		const char *e;
		while (*q == '\\')
			q++;
		if (!*q)
			break;
		e = strchr (q, '\\');
		if (!e)
			e = q + strlen (q);
		if (!isdir)
			goto no;
		if (e - q == 1 && q[0] == '.')
		{
			q = e;
			continue;
		}
		dosname (q, (int) (e - q), nm);
		if (!dir_find (p, c, nm, &c, &fsz, &isdir))
			goto no;
		q = e;
	}
	if (isdir || fsz != size)
		goto no;
	f->target = p->target;
	fat_err = 0;
	if (!runs (p, c, size, f))
	{
		if (fat_err)	/* (stage 64: was reported as too many pieces) */
			log_add (log_Info, "disk: %s: its FAT would not read here -"
					" read through GEMDOS", full);
		else
			log_add (log_Info, "disk: %s in more than %d pieces on the disk -"
					" read through GEMDOS", full, ADISK_RUNS);
		f->n = 0;
		return 0;
	}
	if ((tmp = malloc (4096)) != NULL)
	{	/* the proof: the start, the middle, the end, both ways */
		unsigned long mid = (size / 2) & ~511UL, end = size > 2048 ? size
				- 2048 : 0;
		long ln = size < 2048 ? (long) size : 2048;
		ok = same (fh, f, 0, ln, tmp) && same (fh, f, mid, size - mid < 2048
				? (long) (size - mid) : 2048, tmp) && same (fh, f, end,
				(long) (size - end), tmp);
		free (tmp);
	}
	if (!ok)
	{
		log_add (log_Warning, "disk: %s read here differs from GEMDOS's -"
				" read through GEMDOS", full);
		f->n = 0;
		return 0;
	}
	log_add (log_Info, "disk: %s read without the driver: ACSI target %d,"
			" %d run%s", full, f->target, f->n, f->n == 1 ? "" : "s");
	return 1;
no:
	log_add (log_Info, "disk: %s not found on drive %c's FAT - read through"
			" GEMDOS", full, d < 16 ? 'A' + d : '*');
	f->n = 0;
	return 0;
}

/* map an open file (path as it was opened, fh GEMDOS's handle, size its
 * length): 1 = f can be read with adisk_read / adisk_begin. The handle's
 * position is left anywhere - the caller seeks before its next Fread.
 * (Stage 62) A path without a drive: the current drive's first, then
 * where that is a floppy, every hard disk drive TOS knows (_drvbits) -
 * Dgetdrv is not always the drive a relative path opens on (TOS 1.62, a
 * program started from the AUTO folder: A: after Dsetdrv (2), its files
 * opened on C:); the byte-for-byte proof tells which. */
int
adisk_map (const char *path, long fh, unsigned long size, struct adisk_file *f)
{
	int d0, d;
	unsigned long bits;
	f->n = 0;
	if (!dd_init () || !size)
		return 0;
	if (path[0] && path[1] == ':')
		return map_on (path + 2, (path[0] & ~32) - 'A', fh, size, f);
	d0 = Dgetdrv ();
	if (map_on (path, d0, fh, size, f) || dd_test || d0 >= 2)
		return f->n != 0;	/* (a hard disk said: no other is tried - a
					 * drive not on ACSI costs a bus scan) */
	bits = *(volatile unsigned long *) 0x4c2L;	/* _drvbits */
	for (d = 2; d < 16; d++)
		if (d != d0 && (bits >> d & 1) && map_on (path, d, fh, size, f))
		{
			log_add (log_Info, "disk: (%s found on %c:, the current drive"
					" said %c:)", path, 'A' + d, 'A' + d0);
			return 1;
		}
	return 0;
}
