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
/* auio.c - UQM file layer for TOS: content pack + 8.3 host files.
 *
 * UQM.PAK layout (big-endian):
 *   "UQMP" u32 count u32 namesOffset u32 namesSize
 *   count x { u32 hash, u32 offset, u32 size }   sorted by hash
 *   names: NUL-separated virtual paths (only read for directory listings)
 *   file data
 * hash = h * 33 ^ c from 5381 (djb2, xor variant) over the lower-case path
 * without a leading '/' ("UQP2"; "UQMP" packs had FNV-1a: ~15k cycles a
 * lookup on the 68000).
 */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <mint/osbind.h>
#include <stdio.h>
#include "atari/auio.h"
#include "atari/adisk.h"
#include "libs/log.h"
extern int atari_flag_present (const char *name);	/* amain.c */

enum { K_PACK = 1, K_HOST = 2 };

struct uio_Repository { int dummy; };
struct uio_MountHandle { int dummy; };
struct uio_DirHandle { int kind; char path[160];
		unsigned long h; short plen, hv; };	/* phash (path), lazily */

typedef struct { unsigned long hash, offset, size; } PackEnt;

static long pack_fh = -1;
static PackEnt *pack_ents;
static long pack_count;
static unsigned long pack_names_off, pack_names_size;
static long pack_pos = -1;	/* current GEMDOS file position */

#define SBUF 1024
struct uio_Stream {
	int kind;
	/* pack */
	unsigned long start, size, pos;
	unsigned char *buf;
	unsigned long bufstart, buflen;
	/* host */
	FILE *fp;
	int eof, err;
	int unget;
	/* (stage 44) a host file opened only to read or only to write goes
	 * through hb (HBUF bytes): the save game's read_8 / write_8 were one
	 * GEMDOS Fread / Fwrite a byte (~2200 at a load: ~0.5 s in Hatari,
	 * more on a real disk). hmode 'r': hb[hpos..hlen) is read ahead of
	 * the program; 'w': hb[0..hlen) waits to be written; 0: no buffer
	 * (r+, w+, a+; NOHOSTBUF.TST) */
	int hmode;
	unsigned char *hb;
	long hpos, hlen;
};
#define HBUF 2048
static int hostbuf_off = -1;
struct uio_Handle { uio_Stream *s; };

static struct uio_Repository the_repo;
static struct uio_MountHandle the_mount;

/* ------------------------------------------------------------ helpers */
static unsigned long
phash (const char *s)
{	/* h = h * 33 ^ c: a shift and two adds a character */
	unsigned long h = 5381;
	unsigned char c;
	while ((c = (unsigned char) *s++) != 0)
		h = ((h << 5) + h) ^ c;
	return h;
}

/* vjoin's common case: no upper case, backslashes, '.' or '..'
 * components, empty components or leading '/': base + '/' + rel copied.
 * Returns 0 (nothing decided) otherwise. */
static int
vjoin_simple (char *out, int size, const char *base, const char *rel)
{
	char *o = out, *e = out + (size - 1 < 255 ? size - 1 : 255);
	char prev = '/', c;
	int k;
	if (!rel || !*rel)
		return 0;
	for (k = 0; k < 2; k++)
	{
		const char *s = k ? rel : base;
		if (!s || !*s)
			continue;
		if (k && o != out)
		{
			if (o >= e)
				return 0;
			*o++ = '/';
			prev = '/';
		}
		while ((c = *s++) != 0)
		{
			if (c == '\\' || (c >= 'A' && c <= 'Z') || o >= e
					|| ((c == '.' || c == '/') && prev == '/'))
				return 0;
			*o++ = c;
			prev = c;
		}
		if (prev == '/')
			return 0;
	}
	*o = 0;
	return 1;
}

/* join and normalise a virtual path: lower case, '/' separators, no
 * leading '/', '.' and '..' resolved. (One pass; the same result as
 * snprintf "%s/%s" truncated to 255, split, rejoined with strncat.) */
static void
vjoin (char *out, int size, const char *base, const char *rel)
{
	char buf[256], comp[256];
	short start[32];
	int n = 0, len = 0, cl = 0, total = 0, pass;
	const char *s;
	if (vjoin_simple (out, size, base, rel))
		return;
	if (rel && (*rel == '/' || *rel == '\\'))
		base = "";
	for (pass = 0; pass < 3; pass++)
	{
		s = pass == 0 ? (base ? base : "") : pass == 1 ? "/" : (rel ? rel : "");
		for (;; s++)
		{
			char c = *s;
			int end = !c || total >= 255;
			if (end && pass < 2 && total < 255)
				break;	/* (next source; a component may go on) */
			if (!end)
				total++;
			if (!end && c != '/' && c != '\\')
			{
				if (c >= 'A' && c <= 'Z')
					c += 'a' - 'A';
				comp[cl++] = c;
				continue;
			}
			/* a component ends */
			if (cl == 0 || (cl == 1 && comp[0] == '.'))
				;
			else if (cl == 2 && comp[0] == '.' && comp[1] == '.')
			{
				if (n)
				{
					n--;
					len = n ? start[n] - 1 : 0;
				}
			}
			else if (n < 32)
			{
				if (n)
					buf[len++] = '/';
				start[n++] = len;
				memcpy (buf + len, comp, cl);
				len += cl;
			}
			cl = 0;
			if (end)
				break;
		}
		if (total >= 255)
			break;
	}
	if (len > size - 1)
		len = size - 1;
	memcpy (out, buf, len);
	out[len] = 0;
}

/* 8.3-mangle one path component into out (upper case) */
/* (stage 44) libcmini's toupper (a-z only) without the call */
#define UP(c) ((c) >= 'a' && (c) <= 'z' ? (c) - 'a' + 'A' : (c))
static void
mangle83 (char *out, const char *comp)
{
	const char *dot = strrchr (comp, '.');
	int i, n;
	char *o = out;
	n = dot ? (int) (dot - comp) : (int) strlen (comp);
	for (i = 0; i < n && i < 8; i++)
	{
		char c = comp[i];
		if (c == ' ' || c == '-')
			c = '_';
		*o++ = UP ((unsigned char) c);
	}
	if (dot && dot[1])
	{
		*o++ = '.';
		for (i = 1; dot[i] && i <= 3; i++)
			*o++ = UP ((unsigned char) dot[i]);
	}
	*o = 0;
}

int auio_hostpath (char *out, int outsize, uio_DirHandle *dir,
		const char *name);

/* (stage 36) the names in one host directory, listed once (the saves':
 * the load / save screen tries all 50 slots, each a Fsfirst and an fopen
 * that fail on a hard disk - ~0.5 s at every opening). Dropped at any
 * write, delete, rename or new directory. DIRCACHE0.TST: not used. */
#define DC_MAX 128
static struct
{
	char vdir[200];
	short valid, n, full;
	char name[DC_MAX][14];
} dcache;
static signed char dcache_off = -1;

static void
dcache_drop (void)
{
	dcache.valid = 0;
}

/* 1 if dir/name (a plain name) is certainly not there; 0 if it may be */
static int
dcache_absent (uio_DirHandle *dir, const char *name)
{
	char m[16];
	int i;
	if (dcache_off < 0)
	{
		extern int atari_flag_present (const char *);
		dcache_off = atari_flag_present ("DIRCACHE0.TST");
	}
	if (dcache_off || strchr (name, '/') || !*name
			|| strlen (dir->path) >= sizeof dcache.vdir)
		return 0;
	if (!dcache.valid || strcmp (dcache.vdir, dir->path))
	{
		char hp[220];
		_DTA dta, *old = Fgetdta ();
		int r, l;
		strcpy (dcache.vdir, dir->path);
		dcache.n = dcache.full = 0;
		auio_hostpath (hp, 200, dir, "");
		l = strlen (hp);
		strcpy (hp + l, l ? "\\*.*" : "*.*");
		Fsetdta (&dta);
		for (r = Fsfirst (hp, 0x16); !r; r = Fsnext ())
		{
			if (dcache.n == DC_MAX)
			{
				dcache.full = 1;
				break;
			}
			strncpy (dcache.name[dcache.n], dta.dta_name, 13);
			dcache.name[dcache.n++][13] = 0;
		}
		Fsetdta (old);
		dcache.valid = 1;
	}
	if (dcache.full)
		return 0;
	mangle83 (m, name);
	for (i = 0; i < dcache.n; i++)
	{
		const char *a = dcache.name[i], *b = m;
		while (*a && UP ((unsigned char) *a) == *b)
			a++, b++;
		if (!*a && !*b)
			return 0;
	}
	return 1;
}

/* (stage 79) gameopt.c's slot list: 1 if dir/name certainly cannot be
 * opened for reading (uio_fopen would say ENOENT at once) */
int
atari_file_absent (uio_DirHandle *dir, const char *name)
{
	return dir && dir->kind != K_PACK && dcache_absent (dir, name);
}

int
auio_hostpath (char *out, int outsize, uio_DirHandle *dir, const char *name)
{
	char v[256];
	char *p, *q;
	vjoin (v, sizeof v, dir ? dir->path : "", name);
	out[0] = 0;
	p = v;
	while (*p)
	{
		char comp[64], m[16];
		int len;
		q = strchr (p, '/');
		len = q ? (int) (q - p) : (int) strlen (p);
		if (len > 63)
			len = 63;
		memcpy (comp, p, len);
		comp[len] = 0;
		mangle83 (m, comp);
		if (out[0])
			strncat (out, "\\", outsize - strlen (out) - 1);
		strncat (out, m, outsize - strlen (out) - 1);
		if (!q)
			break;
		p = q + 1;
	}
	return 0;
}

static PackEnt *
pack_lookup (unsigned long h)
{
	long lo = 0, hi = pack_count - 1;
	while (lo <= hi)
	{
		long mid = (lo + hi) >> 1;
		if (pack_ents[mid].hash == h)
			return &pack_ents[mid];
		if (pack_ents[mid].hash < h)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	return NULL;
}

static PackEnt *
pack_find (const char *vpath)
{
	return pack_lookup (phash (vpath));
}

/* the entry for vjoin (dir->path, rel) without joining: the hash goes on
 * from the directory's (djb2 streams) over rel, when vjoin would copy rel
 * unchanged. *decided = 0: not that case, use vjoin + pack_find. */
static PackEnt *
pack_find_rel (uio_DirHandle *dir, const char *rel, int *decided)
{
	unsigned long h;
	char prev = '/', c;
	int len;
	*decided = 0;
	if (!rel || !*rel)
		return NULL;
	if (!dir->hv)
	{
		dir->h = phash (dir->path);
		dir->plen = (short) strlen (dir->path);
		dir->hv = 1;
	}
	h = dir->h;
	len = dir->plen;
	if (len)
	{
		h = ((h << 5) + h) ^ '/';
		len++;
	}
	{	/* (stage 25) the character tests by a table: half the cycles */
		static const unsigned char cls[256] = { ['\\'] = 1,
				['A' ... 'Z'] = 1, ['.'] = 2, ['/'] = 2 };
		const unsigned char *s = (const unsigned char *) rel;
		unsigned short u, pv = '/';
		static int c_way = -1;
		extern long apath_hash (const unsigned char *, unsigned long *,
				const unsigned char *);	/* amisc.s */
		if (c_way < 0)
			c_way = atari_flag_present ("PATHC.TST");
		if (!c_way)
		{	/* (stage 26) the loop in assembler */
			long n = apath_hash (s, &h, cls);
			if (n < 0)
				return NULL;
			prev = (char) s[n - 1];
			len += (int) n;
		}
		else
		{
			while ((u = *s++) != 0)
			{
				if (cls[u] && (cls[u] == 1 || pv == '/'))
					return NULL;
				h = ((h << 5) + h) ^ u;
				pv = u;
			}
			prev = (char) pv;
			len += (int) (s - (const unsigned char *) rel) - 1;
		}
	}
	if (prev == '/' || len >= 255)
		return NULL;
	*decided = 1;
	return pack_lookup (h);
}

/* reads of small files go through an 8 KB window of the pack (fonts,
 * .ani, string tables: hundreds of files side by side; one GEMDOS read -
 * on a real disk one seek - instead of one each) */
#define PC_SIZE 8192L
static unsigned char pc_buf[PC_SIZE] __attribute__ ((aligned (4)));	/* (stage 62: own reads straight in) */
static unsigned long pc_off;
static long pc_len;
/* (stage 92) under bands 6 KB: 8 KB are a sector or three more than end in
 * a frame's free lines (asnd_dma.c bw_load), the rest was a second read,
 * over the picture */
extern volatile long hw_cb_active;
#define PC_WIN (hw_cb_active ? 6144L : PC_SIZE)

/* (stage 62) UQM.PAK read without the hard disk driver (adisk.c), mapped
 * at the sound's start (UQM.CFG read by then); NOPKDIRECT.TST: not */
static struct adisk_file *pk_df;
static char pk_name[96];
static unsigned long pk_size;
static unsigned char pk_chk;	/* DDCHK.TST: each own read compared */
static unsigned long pk_chk_n, pk_chk_bad;

void
auio_pack_direct (void)
{
	extern int atari_flag_present (const char *name);
	long size;
	if (pk_df || pack_fh < 0)
		return;
	if (atari_flag_present ("NOPKDIRECT.TST"))
	{
		log_add (log_Info, "disk: UQM.PAK through GEMDOS (NOPKDIRECT.TST)");
		return;
	}
	pk_chk = atari_flag_present ("DDCHK.TST");	/* (asnd_dma.c asks too:
						 * atari_test_flag answers once) */
	size = Fseek (0, (short) pack_fh, 2);
	pack_pos = -1;
	if (size <= 0 || (pk_df = malloc (sizeof *pk_df)) == NULL)
		return;
	if (!adisk_map (pk_name, pack_fh, (unsigned long) size, pk_df))
	{
		free (pk_df);
		pk_df = NULL;
		return;
	}
	pk_size = (unsigned long) size;
}

/* (stage 62) DDCHK.TST's count for UQM.LOG */
void
auio_pack_log (void)
{
	if (pk_chk_n)
		log_add (log_Info, "disk: DDCHK: %lu UQM.PAK reads compared with"
				" GEMDOS's, %lu differ", pk_chk_n, pk_chk_bad);
}

/* (stage 90) a stretch of the pack held in RAM: reads inside it need no
 * disk. auio_pack_keep (off, n): 1 = held (one at a time; n 0 lets it go) */
static char *pk_kp;
static unsigned long pk_ko;
static long pk_kn;

static long
pack_read_raw (unsigned long off, void *buf, long n)
{
	long r;
	if (pk_kn && off >= pk_ko && n > 0 && off + n <= pk_ko + pk_kn)
	{
		memcpy (buf, pk_kp + (off - pk_ko), n);
		return n;
	}
	if (pk_df && pk_df->n && n > 0 && off < pk_size)
	{	/* (stage 62) the game's own read: the interrupts left on */
		long m = (unsigned long) n > pk_size - off ? (long) (pk_size - off) : n;
		if (atari_pk_dread (pk_df, off, buf, m) == m)
		{
			if (pk_chk)
			{	/* (test) the same bytes through GEMDOS */
				char *t = malloc (m);
				if (t)
				{
					pk_chk_n++;
					long g = -2, k = -1, k2 = 0;
					int busy = 0;
					if (Fseek (off, pack_fh, 0) == (long) off
							&& (g = Fread (pack_fh, m, t)) == m)
					{
						for (k = 0; k < m && t[k] == ((char *) buf)[k]; k++)
							;
						busy = *(volatile unsigned char *) 0xffff8a3cL;
						if (k < m)	/* (and once more: still?) */
							for (k2 = k; k2 < m && t[k2]
									== ((char *) buf)[k2]; k2++)
								;
					}
					if (g != m || k < m)
					{
						pk_chk_bad++;
						if (pk_chk_bad <= 4)
							log_add (log_Warning, "disk: DDCHK: UQM.PAK at %lu,"
									" %ld bytes into %p: GEMDOS %ld, first"
									" difference at %ld (own %02x GEMDOS"
									" %02x), again %ld; BLiTTER $%02x",
									off, m, buf, g, k, k >= 0 && k < m
									? ((unsigned char *) buf)[k] : 0,
									k >= 0 && k < m ? (unsigned char) t[k]
									: 0, k2, busy);
					}
					free (t);
					pack_pos = -1;
				}
			}
			return m;
		}
		{	/* (stage 85) this read through GEMDOS; the pack for good only
			 * after the third (the streams' rule: one read in ~1500 never
			 * ends on DharkStar's STE, and its driver takes ~6 times as
			 * long for everything after it) */
			static int fails;
			if (++fails < 3)
				log_add (log_Warning, "disk: own ACSI read of UQM.PAK"
						" failed (%d) - this one through GEMDOS", fails);
			else
			{
				log_add (log_Warning, "disk: own ACSI read of UQM.PAK"
						" failed - through GEMDOS from now on");
				pk_df->n = 0;
			}
		}
	}
	if (pack_pos != (long) off)
	{
		Fseek (off, pack_fh, 0);
		pack_pos = off;
	}
	{	/* (stage 38) timed, and on a slow disk started where the raster
		 * timing allows (asnd_dma.c "disk reads") */
		extern unsigned long atari_rd_begin (long);
		extern void atari_rd_end (unsigned long, long);
		unsigned long t0 = atari_rd_begin (n);
		r = Fread (pack_fh, n, buf);
		atari_rd_end (t0, n);
	}
	if (r > 0)
		pack_pos += r;
	else
		pack_pos = -1;
	return r;
}

static long
pack_read (unsigned long off, void *buf, long n)
{
	extern void asnd_poll (void);
	asnd_poll ();	/* (music read-ahead during loads) */
	if (n >= PC_SIZE / 2 || n <= 0 || (pk_kn && off >= pk_ko
			&& off + n <= pk_ko + pk_kn))
		return pack_read_raw (off, buf, n);
	if (pc_len <= 0 || off < pc_off || off + n > pc_off + pc_len)
	{
		unsigned long a = off & ~511UL;	/* (sector aligned) */
		pc_len = pack_read_raw (a, pc_buf, off + n > a + PC_WIN
				? PC_SIZE : PC_WIN);
		pc_off = a;
		if (pc_len <= 0 || off >= pc_off + pc_len)
		{
			pc_len = 0;
			return -1;
		}
	}
	if (off + n > pc_off + pc_len)
		n = pc_off + pc_len - off;	/* (end of the pack) */
	memcpy (buf, pc_buf + (off - pc_off), n);
	return n;
}

extern void atari_set_fatal (const char *);

int
auio_pack_open (const char *packFile)
{
	unsigned char hdr[16];
	long i;
	pack_fh = Fopen (packFile, 0);
	snprintf (pk_name, sizeof pk_name, "%s", packFile);
	if (pack_fh < 0)
	{
		log_add (log_Fatal, "Cannot open %s", packFile);
		atari_set_fatal ("UQM.PAK cannot be opened.");
		return -1;
	}
	pack_pos = 0;
	if (Fread (pack_fh, 16, hdr) != 16 || memcmp (hdr, "UQP2", 4))
	{
		log_add (log_Fatal, "%s is not a UQM pack%s", packFile,
				memcmp (hdr, "UQMP", 4) ? "" : " of this version"
				" (rebuild it with tools/mkpack.py)");
		atari_set_fatal ("UQM.PAK is not this version's pack:\r\n"
				" copy the UQM.PAK that came with\r\n this UQM.PRG.");
		return -1;
	}
	pack_pos = 16;
	memcpy (&pack_count, hdr + 4, 4);
	memcpy (&pack_names_off, hdr + 8, 4);
	memcpy (&pack_names_size, hdr + 12, 4);
	pack_ents = pack_count > 0 && pack_count < 100000L
			? malloc (pack_count * sizeof (PackEnt)) : NULL;
	if (!pack_ents || pack_read (16, pack_ents, pack_count
			* sizeof (PackEnt)) != (long) (pack_count * sizeof (PackEnt)))
	{
		log_add (log_Fatal, "%s is damaged (its index cannot be read):"
				" copy it again", packFile);
		atari_set_fatal ("UQM.PAK is damaged: copy it again.");
		return -1;
	}
	{	/* (stage 55) a pack shorter than its index says - an incomplete
		 * copy or download - would fail at some later screen: stop now
		 * with the reason on the screen */
		unsigned long end = pack_names_off + pack_names_size;
		long size = Fseek (0, (short) pack_fh, 2);
		for (i = 0; i < pack_count; i++)
			if (pack_ents[i].offset + (pack_ents[i].size & 0x7fffffffUL)
					> end)	/* (bit 31: a directory listing) */
				end = pack_ents[i].offset + (pack_ents[i].size
						& 0x7fffffffUL);
		pack_pos = -1;	/* (pack_read seeks again) */
		if (size >= 0 && (unsigned long) size < end)
		{
			log_add (log_Fatal, "%s is incomplete: %ld of %lu bytes."
					" Copy it again.", packFile, size, end);
			atari_set_fatal ("UQM.PAK is incomplete (shorter than\r\n"
					" its index says): copy or download\r\n it again.");
			return -1;
		}
	}
	for (i = 1; i < pack_count; i++)
		if (pack_ents[i].hash < pack_ents[i - 1].hash)
			log_add (log_Warning, "pack index not sorted");
	log_add (log_Info, "Pack %s: %ld files", packFile, pack_count);
	return 0;
}

/* ------------------------------------------------------------ repo */
void uio_init (void) { }
void uio_unInit (void) { }
uio_Repository *uio_openRepository (int flags) { (void) flags; return &the_repo; }
void uio_closeRepository (uio_Repository *r) { (void) r; }

uio_MountHandle *
uio_mountDir (uio_Repository *destRep, const char *mountPoint,
		uio_FileSystemID fsType, uio_DirHandle *sourceDir,
		const char *sourcePath, const char *inPath,
		uio_AutoMount **autoMount, int flags, uio_MountHandle *relative)
{
	(void) destRep; (void) mountPoint; (void) fsType; (void) sourceDir;
	(void) sourcePath; (void) inPath; (void) autoMount; (void) flags;
	(void) relative;
	return &the_mount;
}
uio_MountHandle *
uio_transplantDir (const char *mountPoint, uio_DirHandle *sourceDir,
		int flags, uio_MountHandle *relative)
{
	(void) mountPoint; (void) sourceDir; (void) flags; (void) relative;
	return NULL;
}
int uio_unmountDir (uio_MountHandle *m) { (void) m; return 0; }

/* Virtual roots: "/" and anything below is the pack, except paths that
 * start with "@host" which are GEMDOS (used by the Atari options code). */
uio_DirHandle *
uio_openDir (uio_Repository *repo, const char *path, int flags)
{
	uio_DirHandle *d = calloc (1, sizeof *d);
	(void) repo; (void) flags;
	if (!strncmp (path, "@host", 5))
	{
		d->kind = K_HOST;
		vjoin (d->path, sizeof d->path, "", path + 5);
	}
	else
	{
		d->kind = K_PACK;
		vjoin (d->path, sizeof d->path, "", path);
		if (d->path[0] && !strcmp (d->path, "packages"))
		{
			free (d);
			return NULL;
		}
	}
	return d;
}

uio_DirHandle *
uio_openDirRelative (uio_DirHandle *base, const char *path, int flags)
{
	uio_DirHandle *d;
	(void) flags;
	if (!base)
		return NULL;
	d = calloc (1, sizeof *d);
	d->kind = base->kind;
	vjoin (d->path, sizeof d->path, base->path, path);
	if (d->kind == K_HOST)
	{	/* make sure it exists */
		char hp[160];
		auio_hostpath (hp, sizeof hp, d, "");
		if (hp[0])
			Dcreate (hp);
	}
	return d;
}

int uio_closeDir (uio_DirHandle *d) { free (d); return 0; }

/* ------------------------------------------------------------ dir lists */
/* UQM only uses regexes of the form "\\.([zZ][iI][pP]|...)$" or
 * "\\.[rR][mM][pP]$": turn them into case-insensitive suffix lists
 * (the GNU regex code trips the 68000 with odd-aligned bit-fields). */
static int
regex_suffix_match (const char *name, const char *pat)
{
	char suf[8];
	const char *p = pat;
	size_t ln = strlen (name);
	while (*p)
	{
		int n = 0;
		while (*p && *p != '[')
			p++;
		while (*p == '[' && n < 7)
		{	/* "[rR]" -> 'r' */
			suf[n++] = tolower ((unsigned char) p[1]);
			while (*p && *p != ']')
				p++;
			if (*p)
				p++;
		}
		suf[n] = 0;
		if (n && ln > (size_t) n && name[ln - n - 1] == '.'
				&& !strcasecmp (name + ln - n, suf))
			return 1;
		while (*p && *p != '[')
			p++;
	}
	return 0;
}

static int
name_match (const char *name, const char *pattern, match_MatchType t,
		void *re)
{
	size_t ln = strlen (name), lp = strlen (pattern);
	switch (t)
	{
		case match_MATCH_LITERAL: return !strcmp (name, pattern);
		case match_MATCH_PREFIX: return !strncmp (name, pattern, lp);
		case match_MATCH_SUFFIX:
			return ln >= lp && !strcmp (name + ln - lp, pattern);
		case match_MATCH_SUBSTRING: return strstr (name, pattern) != NULL;
		case match_MATCH_REGEX: (void) re; return regex_suffix_match (name, pattern);
	}
	return 0;
}

static void
dl_add (uio_DirList *dl, int *cap, const char *name)
{
	if (dl->numNames == *cap)
	{
		*cap = *cap ? *cap * 2 : 16;
		dl->names = realloc (dl->names, *cap * sizeof (char *));
	}
	dl->names[dl->numNames++] = strdup (name);
}

uio_DirList *
uio_getDirList (uio_DirHandle *dir, const char *path, const char *pattern,
		match_MatchType matchType)
{
	uio_DirList *dl = calloc (1, sizeof *dl);
	int cap = 0;
	void *pre = NULL;
	char vdir[256];

	if (!dir)
		return dl;
	vjoin (vdir, sizeof vdir, dir->path, path);

	if (dir->kind == K_PACK)
	{
		unsigned long off = pack_names_off, size = pack_names_size;
		char *names;
		unsigned long i = 0;
		if (vdir[0])
		{
			PackEnt *e = pack_find (vdir);
			if (!e || !(e->size & 0x80000000UL))
				return dl;
			off = e->offset;
			size = e->size & 0x7fffffffUL;
		}
		names = malloc (size + 1);
		if (names && pack_read (off, names, size) == (long) size)
		{
			while (i < size)
			{
				char *n = names + i;
				size_t l = strlen (n);
				if (l && name_match (n, pattern, matchType, pre))
					dl_add (dl, &cap, n);
				i += l + 1;
			}
		}
		free (names);
	}
	else if (dir->kind == K_HOST)
	{
		char hp[200];
		_DTA dta, *old = Fgetdta ();
		uio_DirHandle tmp = *dir;
		strcpy (tmp.path, vdir);
		auio_hostpath (hp, sizeof hp - 8, &tmp, "");
		strcat (hp, hp[0] ? "\\*.*" : "*.*");
		Fsetdta (&dta);
		if (Fsfirst (hp, 0x10) == 0)
		{
			do
			{
				char lower[16];
				int k;
				if (dta.dta_name[0] == '.')
					continue;
				for (k = 0; dta.dta_name[k] && k < 15; k++)
					lower[k] = tolower ((unsigned char) dta.dta_name[k]);
				lower[k] = 0;
				if (name_match (lower, pattern, matchType, pre))
					dl_add (dl, &cap, lower);
			} while (Fsnext () == 0);
		}
		Fsetdta (old);
	}
	return dl;
}

void
uio_DirList_free (uio_DirList *dl)
{
	int i;
	if (!dl)
		return;
	for (i = 0; i < dl->numNames; i++)
		free ((void *) dl->names[i]);
	free (dl->names);
	free (dl);
}

/* ------------------------------------------------------------ streams */
uio_Stream *
uio_fopen (uio_DirHandle *dir, const char *path, const char *mode)
{
	uio_Stream *s;
	if (!dir)
		return NULL;
	if (dir->kind == K_PACK)
	{
		char v[256];
		PackEnt *e;
		if (strchr (mode, 'w') || strchr (mode, 'a'))
			return NULL;
		int ok;
		e = pack_find_rel (dir, path, &ok);
		if (!ok)
		{
			vjoin (v, sizeof v, dir->path, path);
			e = pack_find (v);
		}
		if (!e || (e->size & 0x80000000UL))
		{
			errno = ENOENT;
			return NULL;
		}
		s = calloc (1, sizeof *s);
		s->kind = K_PACK;
		s->start = e->offset;
		s->size = e->size;
		s->unget = -1;
		return s;
	}
	else
	{
		char hp[200];
		FILE *fp;
		if (strchr (mode, 'w') || strchr (mode, 'a') || strchr (mode, '+'))
			dcache_drop ();
		else if (dcache_absent (dir, path))
		{
			errno = ENOENT;
			return NULL;
		}
		auio_hostpath (hp, sizeof hp, dir, path);
		fp = fopen (hp, mode);
		if (!fp)
			return NULL;
		s = calloc (1, sizeof *s);
		s->kind = K_HOST;
		s->fp = fp;
		s->unget = -1;
		if (hostbuf_off < 0)
			hostbuf_off = atari_flag_present ("NOHOSTBUF.TST");
		if (!hostbuf_off && !strchr (mode, '+'))
			s->hmode = strchr (mode, 'r') ? 'r' : 'w';
		return s;
	}
}

/* (stage 44) the host buffer: hb made at its first use (no buffer if
 * malloc fails: the stream goes on unbuffered) */
static int
host_hb (uio_Stream *s)
{
	if (!s->hb)
	{
		s->hb = malloc (HBUF);
		if (!s->hb)
		{
			s->hmode = 0;
			return 0;
		}
	}
	return 1;
}

/* write out what waits in hb; -1 on an error */
static int
host_flush (uio_Stream *s)
{
	if (s->hmode == 'w' && s->hlen > 0)
	{
		long n = s->hlen;
		s->hlen = 0;
		if ((long) fwrite (s->hb, 1, n, s->fp) != n)
		{
			s->err = 1;
			return -1;
		}
	}
	return 0;
}

/* read the next HBUF bytes into hb; the bytes there */
static long
host_fill (uio_Stream *s)
{
	long n;
	s->hpos = s->hlen = 0;
	if (!host_hb (s))
		return -1;
	{	/* (timed as the pack's reads: asnd_dma.c "disk reads") */
		extern unsigned long atari_rd_begin (long);
		extern void atari_rd_end (unsigned long, long);
		unsigned long t0 = atari_rd_begin (HBUF);
		n = (long) fread (s->hb, 1, HBUF, s->fp);
		atari_rd_end (t0, n);
	}
	if (n < 0)
		n = 0;
	s->hlen = n;
	return n;
}

/* the program's position in a buffered host stream */
static long
host_tell (uio_Stream *s)
{
	long p = ftell (s->fp);
	if (p < 0)
		return p;
	if (s->hmode == 'r')
		return p - (s->hlen - s->hpos) - (s->unget >= 0);
	if (s->hmode == 'w')
		return p + s->hlen;
	return p;
}

int
uio_fclose (uio_Stream *s)
{
	if (!s)
		return -1;
	if (s->kind == K_HOST)
	{
		host_flush (s);
		fclose (s->fp);
		free (s->hb);
	}
	free (s->buf);
	free (s);
	return 0;
}

/* make sure the byte at s->pos is in the buffer; return bytes available */
static long
fillbuf (uio_Stream *s)
{
	long n;
	if (s->pos >= s->size)
		return 0;
	if (s->buf && s->pos >= s->bufstart && s->pos < s->bufstart + s->buflen)
		return s->bufstart + s->buflen - s->pos;
	if (!s->buf)
		s->buf = malloc (SBUF);
	n = s->size - s->pos;
	if (n > SBUF)
		n = SBUF;
	n = pack_read (s->start + s->pos, s->buf, n);
	if (n <= 0)
	{
		s->err = 1;
		return 0;
	}
	s->bufstart = s->pos;
	s->buflen = n;
	return n;
}

static size_t __attribute__ ((noinline)) uio_fread_any (void *buf, size_t size, size_t nmemb,
		uio_Stream *s);

/* (stage 44) a few bytes from a stream's buffer without the general
 * path's multiply, divide and memcpy (~1.8k cycles a call: the save
 * game's read_8 is ~2200 calls a load) */
size_t
uio_fread (void *buf, size_t size, size_t nmemb, uio_Stream *s)
{
	if (size == 1 && nmemb <= 8 && s->unget < 0)
	{
		const unsigned char *p = NULL;
		if (s->kind == K_HOST)
		{
			if (s->hmode == 'r' && (long) nmemb <= s->hlen - s->hpos)
			{
				p = s->hb + s->hpos;
				s->hpos += nmemb;
			}
		}
		else if (s->buf && s->pos >= s->bufstart
				&& s->pos + nmemb <= s->bufstart + s->buflen)
		{
			p = s->buf + (s->pos - s->bufstart);
			s->pos += nmemb;
		}
		if (p)
		{
			unsigned char *b = buf;
			size_t k = nmemb;
			while (k--)
				*b++ = *p++;
			return nmemb;
		}
	}
	return uio_fread_any (buf, size, nmemb, s);
}

static size_t
uio_fread_any (void *buf, size_t size, size_t nmemb, uio_Stream *s)
{
	unsigned long want = size * nmemb, got = 0;
	unsigned char *b = buf;
	if (s->kind == K_HOST)
	{
		if (s->hmode != 'r')
		{
			host_flush (s);
			return fread (buf, size, nmemb, s->fp);
		}
		if (!size)
			return 0;
		if (s->unget >= 0 && want)
		{
			*b++ = s->unget;
			s->unget = -1;
			got++;
		}
		while (got < want)
		{
			long avail = s->hlen - s->hpos;
			unsigned long n = want - got;
			if (avail <= 0)
			{
				if (n >= HBUF)
				{	/* big read: straight from the file */
					long r;
					extern unsigned long atari_rd_begin (long);
					extern void atari_rd_end (unsigned long, long);
					unsigned long t0 = atari_rd_begin (n);
					r = (long) fread (b + got, 1, n, s->fp);
					atari_rd_end (t0, r);
					if (r > 0)
						got += r;
					if (r < (long) n)
						s->eof = 1;
					break;
				}
				if (host_fill (s) <= 0)
				{
					if (s->hmode != 'r')	/* (no buffer: unbuffered) */
						return (got + fread (b + got, 1, n, s->fp)) / size;
					s->eof = 1;
					break;
				}
				avail = s->hlen;
			}
			if ((unsigned long) avail > n)
				avail = n;
			memcpy (b + got, s->hb + s->hpos, avail);
			s->hpos += avail;
			got += avail;
		}
		return got / size;
	}
	if (s->unget >= 0 && want)
	{
		*b++ = s->unget;
		s->unget = -1;
		got++;
	}
	while (got < want)
	{
		unsigned long left = want - got;
		long avail;
		if (s->pos >= s->size)
		{
			s->eof = 1;
			break;
		}
		if (left >= SBUF)
		{	/* big read: straight from the file */
			unsigned long n = s->size - s->pos;
			long r;
			if (n > left)
				n = left;
			r = pack_read (s->start + s->pos, b + got, n);
			if (r <= 0)
			{
				s->err = 1;
				break;
			}
			s->pos += r;
			got += r;
			continue;
		}
		avail = fillbuf (s);
		if (avail <= 0)
			break;
		if ((unsigned long) avail > left)
			avail = left;
		memcpy (b + got, s->buf + (s->pos - s->bufstart), avail);
		s->pos += avail;
		got += avail;
	}
	return size ? got / size : 0;
}

int
uio_fgetc (uio_Stream *s)
{
	if (s->kind == K_HOST)
	{
		if (s->hmode != 'r')
		{
			host_flush (s);
			return fgetc (s->fp);
		}
		if (s->unget >= 0)
		{
			int c = s->unget;
			s->unget = -1;
			return c;
		}
		if (s->hpos >= s->hlen && host_fill (s) <= 0)
		{
			if (s->hmode != 'r')
				return fgetc (s->fp);
			s->eof = 1;
			return EOF;
		}
		return s->hb[s->hpos++];
	}
	if (s->unget >= 0)
	{
		int c = s->unget;
		s->unget = -1;
		return c;
	}
	if (fillbuf (s) <= 0)
	{
		s->eof = 1;
		return EOF;
	}
	return s->buf[s->pos++ - s->bufstart];
}

int
uio_ungetc (int c, uio_Stream *s)
{
	if (s->kind == K_HOST && s->hmode != 'r')
	{
		host_flush (s);
		return ungetc (c, s->fp);
	}
	if (c == EOF)
		return EOF;
	s->eof = 0;
	s->unget = (unsigned char) c;
	return c;
}

char *
uio_fgets (char *buf, int size, uio_Stream *s)
{
	int i = 0, c = 0;
	if (s->kind == K_HOST)
	{
		if (s->hmode != 'r')
		{
			host_flush (s);
			return fgets (buf, size, s->fp);
		}
		while (i < size - 1)
		{
			c = uio_fgetc (s);
			if (c == EOF)
				break;
			buf[i++] = c;
			if (c == '\n')
				break;
		}
		goto done;
	}
	if (s->unget >= 0 && i < size - 1)
	{
		c = s->unget;
		s->unget = -1;
		buf[i++] = c;
		if (c == '\n')
			goto done;
	}
	while (i < size - 1)
	{	/* a run from the buffer at a time (was fillbuf per byte) */
		long avail = fillbuf (s), k;
		const unsigned char *p;
		if (avail <= 0)
		{
			s->eof = 1;
			c = EOF;
			break;
		}
		if (avail > size - 1 - i)
			avail = size - 1 - i;
		p = s->buf + (s->pos - s->bufstart);
		for (k = 0; k < avail; )
		{
			c = p[k++];
			buf[i++] = c;
			if (c == '\n')
				break;
		}
		s->pos += k;
		if (c == '\n')
			break;
	}
done:
	buf[i] = 0;
	return (i == 0 && c == EOF) ? NULL : buf;
}

size_t
uio_fwrite (const void *buf, size_t size, size_t nmemb, uio_Stream *s)
{
	unsigned long n;
	if (size == 1 && nmemb <= 8 && s->hmode == 'w' && s->hb
			&& s->hlen + (long) nmemb <= HBUF)
	{	/* (stage 44) a few bytes: no multiply or memcpy call */
		const unsigned char *b = buf;
		unsigned char *o = s->hb + s->hlen;
		size_t k = nmemb;
		s->hlen += nmemb;
		while (k--)
			*o++ = *b++;
		return nmemb;
	}
	n = size * nmemb;
	if (s->kind != K_HOST)
		return 0;
	if (s->hmode != 'w' || !host_hb (s))
		return fwrite (buf, size, nmemb, s->fp);
	if (!n)
		return 0;
	if (s->hlen + n > HBUF && host_flush (s) < 0)
		return 0;
	if (n >= HBUF)
		return fwrite (buf, size, nmemb, s->fp);
	memcpy (s->hb + s->hlen, buf, n);
	s->hlen += n;
	return nmemb;
}

int uio_fputc (int c, uio_Stream *s)
{
	unsigned char b = (unsigned char) c;
	if (s->kind != K_HOST)
		return EOF;
	if (s->hmode != 'w')
		return fputc (c, s->fp);
	return uio_fwrite (&b, 1, 1, s) == 1 ? b : EOF;
}
int uio_fputs (const char *str, uio_Stream *s)
{
	if (s->kind != K_HOST)
		return EOF;
	if (s->hmode != 'w')
		return fputs (str, s->fp);
	{
		size_t n = strlen (str);
		return uio_fwrite (str, 1, n, s) == n ? (int) n : EOF;
	}
}

int
uio_vfprintf (uio_Stream *s, const char *fmt, va_list ap)
{
	char tmp[512];
	int n = vsnprintf (tmp, sizeof tmp, fmt, ap);
	uio_fputs (tmp, s);
	return n;
}

int
uio_fprintf (uio_Stream *s, const char *fmt, ...)
{
	va_list ap;
	int n;
	va_start (ap, fmt);
	n = uio_vfprintf (s, fmt, ap);
	va_end (ap);
	return n;
}

int
uio_fseek (uio_Stream *s, long off, int whence)
{
	long np;
	if (s->kind == K_HOST)
	{
		if (s->hmode == 'w' && host_flush (s) < 0)
			return -1;
		if (s->hmode == 'r')
		{	/* from the program's position; the buffer is dropped */
			if (whence == SEEK_CUR)
			{
				off += host_tell (s);
				whence = SEEK_SET;
			}
			s->hpos = s->hlen = 0;
			s->unget = -1;
			s->eof = 0;
		}
		return fseek (s->fp, off, whence);
	}
	s->unget = -1;
	if (whence == SEEK_SET)
		np = off;
	else if (whence == SEEK_CUR)
		np = s->pos + off;
	else
		np = s->size + off;
	if (np < 0)
		return -1;
	s->pos = np;
	s->eof = 0;
	return 0;
}

long uio_ftell (uio_Stream *s)
{ return s->kind == K_HOST ? host_tell (s) : (long) s->pos - (s->unget >= 0); }
int uio_fflush (uio_Stream *s)
{
	if (s->kind != K_HOST)
		return 0;
	if (host_flush (s) < 0)
		return EOF;
	return fflush (s->fp);
}
int uio_feof (uio_Stream *s)
{ return s->kind == K_HOST && s->hmode != 'r' ? feof (s->fp) : s->eof; }
int uio_ferror (uio_Stream *s)
{ return s->kind == K_HOST ? (s->err || ferror (s->fp)) : s->err; }
void uio_clearerr (uio_Stream *s) { s->eof = s->err = 0; }

uio_Handle *
uio_streamHandle (uio_Stream *s)
{
	static struct uio_Handle h;
	h.s = s;
	return &h;
}

/* ------------------------------------------------------------ handles */
uio_Handle *
uio_open (uio_DirHandle *dir, const char *file, int flags, mode_t mode)
{
	uio_Handle *h;
	uio_Stream *s;
	const char *m = (flags & 3) == 0 ? "rb" : ((flags & 0x200) ? "wb" : "r+b");
	(void) mode;
	s = uio_fopen (dir, file, m);
	if (!s)
		return NULL;
	h = malloc (sizeof *h);
	h->s = s;
	return h;
}
int uio_close (uio_Handle *h) { uio_fclose (h->s); free (h); return 0; }
ssize_t uio_read (uio_Handle *h, void *b, size_t n) { return uio_fread (b, 1, n, h->s); }
ssize_t uio_write (uio_Handle *h, const void *b, size_t n) { return uio_fwrite (b, 1, n, h->s); }

int
uio_fstat (uio_Handle *h, struct stat *st)
{
	uio_Stream *s = h->s;
	memset (st, 0, sizeof *st);
	st->st_mode = S_IFREG | 0644;
	if (s->kind == K_PACK)
		st->st_size = s->size;
	else
	{
		long p;
		host_flush (s);
		p = ftell (s->fp);
		fseek (s->fp, 0, SEEK_END);
		st->st_size = ftell (s->fp);
		fseek (s->fp, p, SEEK_SET);
	}
	return 0;
}

int
uio_stat (uio_DirHandle *dir, const char *path, struct stat *st)
{
	memset (st, 0, sizeof *st);
	if (!dir)
		return -1;
	if (dir->kind == K_PACK)
	{
		char v[256];
		PackEnt *e;
		int ok;
		e = pack_find_rel (dir, path, &ok);
		if (!ok)
		{
			vjoin (v, sizeof v, dir->path, path);
			if (!v[0])
			{
				st->st_mode = S_IFDIR | 0555;
				return 0;
			}
			e = pack_find (v);
		}
		if (!e)
		{
			errno = ENOENT;
			return -1;
		}
		if (e->size & 0x80000000UL)
		{
			st->st_mode = S_IFDIR | 0555;
			st->st_size = 0;
		}
		else
		{
			st->st_mode = S_IFREG | 0444;
			st->st_size = e->size;
		}
		return 0;
	}
	else
	{
		char hp[200];
		_DTA dta, *old = Fgetdta ();
		int r;
		if (dcache_absent (dir, path))
		{
			errno = ENOENT;
			return -1;
		}
		auio_hostpath (hp, sizeof hp, dir, path);
		Fsetdta (&dta);
		r = Fsfirst (hp, 0x10);
		Fsetdta (old);
		if (r)
		{
			errno = ENOENT;
			return -1;
		}
		st->st_mode = (dta.dta_attribute & 0x10) ? S_IFDIR | 0755
				: S_IFREG | 0644;
		st->st_size = dta.dta_size;
		return 0;
	}
}

int
uio_unlink (uio_DirHandle *dir, const char *path)
{
	char hp[200];
	if (!dir || dir->kind != K_HOST)
		return -1;
	dcache_drop ();
	auio_hostpath (hp, sizeof hp, dir, path);
	return Fdelete (hp) ? -1 : 0;
}

int
uio_mkdir (uio_DirHandle *dir, const char *name, mode_t mode)
{
	char hp[200];
	(void) mode;
	if (!dir || dir->kind != K_HOST)
		return -1;
	dcache_drop ();
	auio_hostpath (hp, sizeof hp, dir, name);
	return Dcreate (hp) ? -1 : 0;
}

/* (stage 23) a pack file's place, and reads from it: a big image is read
 * straight into its index array (file buffer + array were two blocks of
 * its size - the encounter's 55 KB star background could not be loaded
 * late in a session). Returns the size, -1 if not a pack file. */
long
auio_pack_locate (uio_DirHandle *dir, const char *path, unsigned long *off)
{
	PackEnt *e;
	int ok;
	if (!dir || dir->kind != K_PACK)
		return -1;
	e = pack_find_rel (dir, path, &ok);
	if (!ok)
	{
		char v[256];
		vjoin (v, sizeof v, dir->path, path);
		e = pack_find (v);
	}
	if (!e || (e->size & 0x80000000UL))
		return -1;
	*off = e->offset;
	return (long) e->size;
}

long
auio_pack_read (unsigned long off, void *buf, long n)
{
	return pack_read (off, buf, n);
}

/* (stage 47) a read past the window (an image file's header and palette
 * when its indices come straight from the file next: a window refill
 * would read 8 KB of the image only to copy the indices out of it) */
long
auio_pack_read_raw (unsigned long off, void *buf, long n)
{
	extern void asnd_poll (void);
	asnd_poll ();
	if (n > 0 && pc_len > 0 && off >= pc_off && off + n <= pc_off + pc_len)
	{
		memcpy (buf, pc_buf + (off - pc_off), n);
		return n;
	}
	return pack_read_raw (off, buf, n);
}

/* (stage 50) off .. off + n in place in the pack's window (refilled for
 * it if need be, as pack_read would): the caller reads it there instead
 * of copying it out - until the next pack read. NULL: not through the
 * window (n of 4 KB or more, or a read failed). */
const unsigned char *
auio_pack_peek (unsigned long off, long n)
{
	extern void asnd_poll (void);
	asnd_poll ();	/* (as pack_read: music read-ahead during loads) */
	if (n >= PC_SIZE / 2 || n <= 0)
		return NULL;
	if (pc_len <= 0 || off < pc_off || off + n > pc_off + pc_len)
	{
		unsigned long a = off & ~511UL;
		pc_len = pack_read_raw (a, pc_buf, off + n > a + PC_WIN
				? PC_SIZE : PC_WIN);
		pc_off = a;
		if (pc_len <= 0 || off + n > pc_off + pc_len)
		{
			pc_len = 0;
			return NULL;
		}
	}
	return pc_buf + (off - pc_off);
}

/* (stage 90) from outside the heap's largest block if it fits there; from
 * that one only where room more is left in it */
/* memory ran out (amain.c atari_squeeze) */
int
auio_keep_drop (void)
{
	if (!pk_kp)
		return 0;
	free (pk_kp);
	pk_kp = NULL;
	pk_kn = 0;
	return 1;
}

int
auio_pack_keep (unsigned long off, long n, long room)
{
	extern long atari_heap_free (long *largest);
	void *fill;
	long big;
	if (pk_kp)
		free (pk_kp);
	pk_kp = NULL;
	pk_kn = 0;
	if (n <= 0)
		return 0;
	atari_heap_free (&big);
	/* (stage 92) room < 0: at the largest block's top, what is made while
	 * it is held goes below and the block is whole again after it */
	if (room < 0)
	{
		if (big < n + 400 * 1024L)
			return 0;
		fill = malloc (big - n - 512);
	}
	else
		fill = malloc (big - 64);
	{	/* (stage 92) this one may fail: nothing is to be given up for it
		 * (with the heap in one piece it always failed, and the talk's
		 * tune just read ahead was dropped) */
		extern int (*volatile __malloc_squeeze) (void);	/* (volatile: gcc
				 * takes malloc for one that reads no variable) */
		int (*q) (void) = __malloc_squeeze;
		__malloc_squeeze = NULL;
		pk_kp = malloc (n);
		__malloc_squeeze = q;
	}
	free (fill);
	if (!pk_kp && big >= n + room)
		pk_kp = malloc (n);
	if (!pk_kp)
		return 0;
	if (pack_read_raw (off, pk_kp, n) != n)
	{
		free (pk_kp);
		pk_kp = NULL;
		return 0;
	}
	pk_ko = off;
	pk_kn = n;
	return 1;
}

/* (stage 92) The files read while the title picture is up (tools/mkhot.py:
 * 176, 6 bytes to 60 KB each, from all over the pack), side by side at its
 * end: read whole before the picture comes, and held till the main menu has
 * its own. One at a time they were ~150 reads with a seek each under its
 * bands - ~10 s, and 2645 of the 2754 late colours of DharkStar's stage 91
 * Pack log (Modules 2726 of 2809). on 0 lets it go. NOHOT.TST: as before */
void
auio_pack_hot (int on)
{
	extern int atari_flag_present (const char *);
	static unsigned long off;
	static char held;
	unsigned long t[3];
	long size;
	if (!on)
	{
		if (held && pk_kn && pk_ko == off)
			auio_keep_drop ();
		held = 0;
		return;
	}
	if (pack_fh < 0 || atari_flag_present ("NOHOT.TST"))
		return;
	size = Fseek (0, (short) pack_fh, 2);
	pack_pos = -1;
	if (size < 512 || pack_read_raw (size - 512, pc_buf, 512) != 512)
		return;
	pc_len = 0;
	memcpy (t, pc_buf + 500, 12);
	if (t[0] != 0x55514854UL || t[1] >= (unsigned long) size
			|| t[2] > (unsigned long) size - t[1])
	{
		log_add (log_Info, "pack: no stretch of start files (an older"
				" UQM.PAK): more flicker on the title picture");
		return;
	}
	off = t[1];
	held = auio_pack_keep (off, t[2], -1);
	log_add (log_Info, "pack: the start's files, %lu KB: %s", t[2] >> 10,
			held ? "held" : "no memory");
}

/* (stage 47) the pack's window holds all of off .. off + n */
int
auio_pack_in_window (unsigned long off, long n)
{
	return pc_len > 0 && off >= pc_off && off + n <= pc_off + pc_len;
}

/* (stage 47) a read into its final place (an image's indices, planes):
 * from the window when it holds all of it (a copy is cheaper than the
 * disk), else straight from the file when it is 1 KB or more - not a
 * window refill and a copy */
long
auio_pack_read_in (unsigned long off, void *buf, long n)
{
	if (n >= 1024 && (pc_len <= 0 || off < pc_off
			|| off + n > pc_off + pc_len))
	{
		extern void asnd_poll (void);
		asnd_poll ();
		return pack_read_raw (off, buf, n);
	}
	return pack_read (off, buf, n);
}

void *
auio_load (uio_DirHandle *dir, const char *path, long *size)
{
	uio_Stream *s;
	if (dir && dir->kind == K_PACK)
	{	/* straight from the pack: no stream, no stream buffer (two
		 * mallocs, two frees and a copy less per file - fonts are
		 * hundreds of tiny files) */
		PackEnt *e;
		int ok;
		unsigned char *b;
		long n;
		e = pack_find_rel (dir, path, &ok);
		if (!ok)
		{
			char v[256];
			vjoin (v, sizeof v, dir->path, path);
			e = pack_find (v);
		}
		if (!e || (e->size & 0x80000000UL))
			return NULL;
		n = (long) e->size;
		b = malloc (n + 1);
		if (!b)
			return NULL;
		if (pack_read (e->offset, b, n) != n)
		{
			free (b);
			return NULL;
		}
		b[n] = 0;
		if (size)
			*size = n;
		return b;
	}
	s = uio_fopen (dir, path, "rb");
	struct stat st;
	void *buf;
	if (!s)
		return NULL;
	uio_fstat (uio_streamHandle (s), &st);
	buf = malloc (st.st_size + 1);
	if (buf)
	{
		if ((long) uio_fread (buf, 1, st.st_size, s) != st.st_size)
		{
			free (buf);
			buf = NULL;
		}
		else
			((char *) buf)[st.st_size] = 0;
	}
	uio_fclose (s);
	if (size)
		*size = st.st_size;
	return buf;
}
