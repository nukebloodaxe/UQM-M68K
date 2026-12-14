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
/* adisk.h - (stage 61) the streams' own ACSI reads (adisk.c) */
#ifndef ATARI_ADISK_H
#define ATARI_ADISK_H

#define ADISK_RUNS 48		/* a file in more pieces: through GEMDOS */
#define ADISK_MAXSEC 17		/* sectors a read (8 KB + one) */

struct adisk_file
{
	short n;		/* runs; 0 = not mapped (GEMDOS) */
	unsigned char target;
	struct
	{
		unsigned long fsec;	/* the file's 512-byte sector */
		unsigned long psec;	/* the target's sector */
		unsigned long n;
	} r[ADISK_RUNS];
};

extern int atari_direct_disk;	/* UQM.CFG atari_direct_disk */
extern unsigned long adisk_reads, adisk_errs, adisk_secs;
int adisk_map (const char *path, long fh, unsigned long size,
		struct adisk_file *f);
long adisk_read (const struct adisk_file *f, unsigned long off, long n,
		void *dst);
/* (stage 62) in the background */
extern unsigned long adisk_direct, adisk_gwaits;
long adisk_begin (const struct adisk_file *f, unsigned long off, long n,
		void *dst);
int adisk_check (int wait);
long adisk_begin_n (const struct adisk_file *f, unsigned long off, long n,
		void *dst, int maxsec);
long atari_pk_dread (struct adisk_file *f, unsigned long off, void *buf,
		long n);	/* (asnd_dma.c) UQM.PAK's own reads */
int aq_bounce_t (unsigned long *t);

#endif
