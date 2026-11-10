/* auio.c - UQM file layer for TOS: content pack + 8.3 host files.
 *
 * UQM.PAK layout (big-endian):
 *   "UQMP" u32 count u32 namesOffset u32 namesSize
 *   count x { u32 hash, u32 offset, u32 size }   sorted by hash
 *   names: NUL-separated virtual paths (only read for directory listings)
 *   file data
 * hash = FNV-1a over the lower-case path without a leading '/'.
 */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <mint/osbind.h>
#include "atari/auio.h"
#include "libs/log.h"

enum { K_PACK = 1, K_HOST = 2 };

struct uio_Repository { int dummy; };
struct uio_MountHandle { int dummy; };
struct uio_DirHandle { int kind; char path[160]; };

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
};
struct uio_Handle { uio_Stream *s; };

static struct uio_Repository the_repo;
static struct uio_MountHandle the_mount;

/* ------------------------------------------------------------ helpers */
static unsigned long
fnv (const char *s)
{
	unsigned long h = 2166136261UL;
	for (; *s; s++)
	{
		h ^= (unsigned char) *s;
		h *= 16777619UL;
	}
	return h;
}

/* join and normalise a virtual path: lower case, '/' separators, no
 * leading '/', '.' and '..' resolved */
static void
vjoin (char *out, int size, const char *base, const char *rel)
{
	char tmp[256];
	char *parts[32];
	int n = 0, i;
	char *p, *q;

	if (rel && (*rel == '/' || *rel == '\\'))
		base = "";
	snprintf (tmp, sizeof tmp, "%s/%s", base ? base : "", rel ? rel : "");
	for (p = tmp; *p; p++)
	{
		if (*p == '\\')
			*p = '/';
		*p = tolower ((unsigned char) *p);
	}
	p = tmp;
	while (*p)
	{
		while (*p == '/')
			p++;
		if (!*p)
			break;
		q = p;
		while (*q && *q != '/')
			q++;
		if (*q)
			*q++ = 0;
		if (!strcmp (p, ".") || !*p)
			;
		else if (!strcmp (p, ".."))
		{
			if (n)
				n--;
		}
		else if (n < 32)
			parts[n++] = p;
		p = q;
	}
	out[0] = 0;
	for (i = 0; i < n; i++)
	{
		if (i)
			strncat (out, "/", size - strlen (out) - 1);
		strncat (out, parts[i], size - strlen (out) - 1);
	}
}

/* 8.3-mangle one path component into out (upper case) */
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
		*o++ = toupper ((unsigned char) c);
	}
	if (dot && dot[1])
	{
		*o++ = '.';
		for (i = 1; dot[i] && i <= 3; i++)
			*o++ = toupper ((unsigned char) dot[i]);
	}
	*o = 0;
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
pack_find (const char *vpath)
{
	unsigned long h = fnv (vpath);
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

static long
pack_read (unsigned long off, void *buf, long n)
{
	long r;
	extern void asnd_poll (void);
	asnd_poll ();	/* (music read-ahead during loads) */
	if (pack_pos != (long) off)
	{
		Fseek (off, pack_fh, 0);
		pack_pos = off;
	}
	r = Fread (pack_fh, n, buf);
	if (r > 0)
		pack_pos += r;
	else
		pack_pos = -1;
	return r;
}

int
auio_pack_open (const char *packFile)
{
	unsigned char hdr[16];
	long i;
	pack_fh = Fopen (packFile, 0);
	if (pack_fh < 0)
	{
		log_add (log_Fatal, "Cannot open %s", packFile);
		return -1;
	}
	pack_pos = 0;
	if (Fread (pack_fh, 16, hdr) != 16 || memcmp (hdr, "UQMP", 4))
	{
		log_add (log_Fatal, "%s is not a UQM pack", packFile);
		return -1;
	}
	pack_pos = 16;
	memcpy (&pack_count, hdr + 4, 4);
	memcpy (&pack_names_off, hdr + 8, 4);
	memcpy (&pack_names_size, hdr + 12, 4);
	pack_ents = malloc (pack_count * sizeof (PackEnt));
	if (!pack_ents)
		return -1;
	if (pack_read (16, pack_ents, pack_count * sizeof (PackEnt))
			!= (long) (pack_count * sizeof (PackEnt)))
		return -1;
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
		vjoin (v, sizeof v, dir->path, path);
		e = pack_find (v);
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
		auio_hostpath (hp, sizeof hp, dir, path);
		fp = fopen (hp, mode);
		if (!fp)
			return NULL;
		s = calloc (1, sizeof *s);
		s->kind = K_HOST;
		s->fp = fp;
		s->unget = -1;
		return s;
	}
}

int
uio_fclose (uio_Stream *s)
{
	if (!s)
		return -1;
	if (s->kind == K_HOST)
		fclose (s->fp);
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

size_t
uio_fread (void *buf, size_t size, size_t nmemb, uio_Stream *s)
{
	unsigned long want = size * nmemb, got = 0;
	unsigned char *b = buf;
	if (s->kind == K_HOST)
		return fread (buf, size, nmemb, s->fp);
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
		return fgetc (s->fp);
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
	if (s->kind == K_HOST)
		return ungetc (c, s->fp);
	s->unget = c;
	return c;
}

char *
uio_fgets (char *buf, int size, uio_Stream *s)
{
	int i = 0, c = 0;
	if (s->kind == K_HOST)
		return fgets (buf, size, s->fp);
	while (i < size - 1)
	{
		c = uio_fgetc (s);
		if (c == EOF)
			break;
		buf[i++] = c;
		if (c == '\n')
			break;
	}
	buf[i] = 0;
	return (i == 0 && c == EOF) ? NULL : buf;
}

size_t
uio_fwrite (const void *buf, size_t size, size_t nmemb, uio_Stream *s)
{
	if (s->kind != K_HOST)
		return 0;
	return fwrite (buf, size, nmemb, s->fp);
}

int uio_fputc (int c, uio_Stream *s)
{ return s->kind == K_HOST ? fputc (c, s->fp) : EOF; }
int uio_fputs (const char *str, uio_Stream *s)
{ return s->kind == K_HOST ? fputs (str, s->fp) : EOF; }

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
		return fseek (s->fp, off, whence);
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
{ return s->kind == K_HOST ? ftell (s->fp) : (long) s->pos - (s->unget >= 0); }
int uio_fflush (uio_Stream *s) { return s->kind == K_HOST ? fflush (s->fp) : 0; }
int uio_feof (uio_Stream *s) { return s->kind == K_HOST ? feof (s->fp) : s->eof; }
int uio_ferror (uio_Stream *s) { return s->kind == K_HOST ? ferror (s->fp) : s->err; }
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
		long p = ftell (s->fp);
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
		vjoin (v, sizeof v, dir->path, path);
		if (!v[0])
		{
			st->st_mode = S_IFDIR | 0555;
			return 0;
		}
		e = pack_find (v);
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
	auio_hostpath (hp, sizeof hp, dir, name);
	return Dcreate (hp) ? -1 : 0;
}

void *
auio_load (uio_DirHandle *dir, const char *path, long *size)
{
	uio_Stream *s = uio_fopen (dir, path, "rb");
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
