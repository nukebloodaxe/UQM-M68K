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
/* auio.h - minimal replacement for UQM's uio virtual file system on TOS.
 *
 * Two kinds of directory: PACK (read-only game content in UQM.PAK, looked
 * up by a hash of the lower-case virtual path) and HOST (GEMDOS 8.3 files
 * relative to the game folder: config, saves, melee teams).
 */
#ifndef ATARI_AUIO_H_
#define ATARI_AUIO_H_

#include <stdio.h>
#include <stdarg.h>
#include <sys/types.h>
#include <sys/stat.h>
#include "types.h"

typedef bool uio_bool;
typedef unsigned char uio_uint8;
typedef signed char uio_sint8;
typedef unsigned short uio_uint16;
typedef signed short uio_sint16;
typedef unsigned int uio_uint32;
typedef signed int uio_sint32;
typedef unsigned long uio_uintptr;

typedef enum {
	match_MATCH_LITERAL = 0,
	match_MATCH_PREFIX,
	match_MATCH_SUFFIX,
	match_MATCH_SUBSTRING,
	match_MATCH_REGEX,
} match_MatchType;

typedef enum {
	uio_FSTYPE_STDIO = 1,
	uio_FSTYPE_ZIP,
} uio_FileSystemID;

typedef enum {
	uio_MOUNT_BOTTOM = (0 << 2),
	uio_MOUNT_TOP =    (1 << 2),
	uio_MOUNT_BELOW = (2 << 2),
	uio_MOUNT_ABOVE =  (3 << 2)
} uio_MountLocation;
#define uio_MOUNT_RDONLY (1 << 1)

typedef struct uio_Repository uio_Repository;
typedef struct uio_MountHandle uio_MountHandle;
typedef struct uio_DirHandle uio_DirHandle;
typedef struct uio_Handle uio_Handle;
typedef struct uio_Stream uio_Stream;
typedef struct uio_AutoMount {
	const char *pattern;
	match_MatchType matchType;
	uio_FileSystemID fileSystemID;
	int mountFlags;
} uio_AutoMount;

typedef struct uio_DirList {
	const char **names;
	int numNames;
	char *buffer;
} uio_DirList;

void uio_init (void);
void uio_unInit (void);
uio_Repository *uio_openRepository (int flags);
void uio_closeRepository (uio_Repository *);
uio_MountHandle *uio_mountDir (uio_Repository *destRep,
		const char *mountPoint, uio_FileSystemID fsType,
		uio_DirHandle *sourceDir, const char *sourcePath,
		const char *inPath, uio_AutoMount **autoMount, int flags,
		uio_MountHandle *relative);
uio_MountHandle *uio_transplantDir (const char *mountPoint,
		uio_DirHandle *sourceDir, int flags, uio_MountHandle *relative);
int uio_unmountDir (uio_MountHandle *);

uio_DirHandle *uio_openDir (uio_Repository *, const char *path, int flags);
uio_DirHandle *uio_openDirRelative (uio_DirHandle *base, const char *path,
		int flags);
int uio_closeDir (uio_DirHandle *);
uio_DirList *uio_getDirList (uio_DirHandle *dirHandle, const char *path,
		const char *pattern, match_MatchType matchType);
void uio_DirList_free (uio_DirList *);

uio_Handle *uio_open (uio_DirHandle *dir, const char *file, int flags,
		mode_t mode);
int uio_close (uio_Handle *);
ssize_t uio_read (uio_Handle *, void *buf, size_t count);
ssize_t uio_write (uio_Handle *, const void *buf, size_t count);
int uio_fstat (uio_Handle *, struct stat *);
int uio_stat (uio_DirHandle *dir, const char *path, struct stat *);
int uio_unlink (uio_DirHandle *dir, const char *path);
int uio_mkdir (uio_DirHandle *dir, const char *name, mode_t mode);

uio_Stream *uio_fopen (uio_DirHandle *dir, const char *path,
		const char *mode);
int uio_fclose (uio_Stream *);
size_t uio_fread (void *buf, size_t size, size_t nmemb, uio_Stream *);
size_t uio_fwrite (const void *buf, size_t size, size_t nmemb, uio_Stream *);
char *uio_fgets (char *buf, int size, uio_Stream *);
int uio_fgetc (uio_Stream *);
#define uio_getc uio_fgetc
int uio_ungetc (int c, uio_Stream *);
int uio_fputc (int c, uio_Stream *);
#define uio_putc uio_fputc
int uio_fputs (const char *s, uio_Stream *);
int uio_fprintf (uio_Stream *, const char *format, ...);
int uio_vfprintf (uio_Stream *, const char *format, va_list);
int uio_fseek (uio_Stream *, long offset, int whence);
long uio_ftell (uio_Stream *);
int uio_fflush (uio_Stream *);
int uio_feof (uio_Stream *);
int uio_ferror (uio_Stream *);
void uio_clearerr (uio_Stream *);
uio_Handle *uio_streamHandle (uio_Stream *);

/* Atari extras */
int auio_pack_open (const char *packFile);
/* Read a whole content file into a malloc'ed buffer (NULL on error) */
void *auio_load (uio_DirHandle *dir, const char *path, long *size);
/* host path of a HOST dir + name, 8.3-mangled */
int auio_hostpath (char *out, int outsize, uio_DirHandle *dir,
		const char *name);

#endif
