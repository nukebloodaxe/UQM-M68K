/* Atari STE port (UQM-M68K): changed 2026 by Nuke Bloodaxe; see the git history. */
//Copyright Paul Reiche, Fred Ford. 1992-2002

/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#include "options.h"
#include "strintrn.h"
#include "libs/graphics/gfx_common.h"
#include "libs/reslib.h"
#include "libs/log.h"
#include "libs/memlib.h"


#define MAX_STRINGS 2048
#define POOL_SIZE 4096

static void
dword_convert (DWORD *dword_array, COUNT num_dwords)
{
	BYTE *p = (BYTE*)dword_array;

	do
	{
		*dword_array++ = MAKE_DWORD (
				MAKE_WORD (p[3], p[2]),
				MAKE_WORD (p[1], p[0])
				);
		p += 4;
	} while (--num_dwords);
}

static STRING
set_strtab_entry (STRING_TABLE_DESC *strtab, int index, const char *value,
		int len)
{
	STRING str = &strtab->strings[index];

	if (str->data)
	{
		HFree (str->data);
		str->data = NULL;
		str->length = 0;
	}
	if (len)
	{
		str->data = HMalloc (len);
		str->length = len;
		memcpy (str->data, value, len);
	}
	return str;
}

static void
copy_strings_to_strtab (STRING_TABLE_DESC *strtab, size_t firstIndex,
		size_t count, const char *data, const DWORD *lens)
{
	size_t stringI;
	const char *off = data;

	for (stringI = 0; stringI < count; stringI++)
	{
		set_strtab_entry(strtab, firstIndex + stringI,
				off, lens[stringI]);
		off += lens[stringI];
	}
}

#ifdef __ATARI__
/* (stage 43) the entries point into the parse buffer, which the table
 * then owns (FreeStringTable frees the pools, not the strings) */
static void
ste_point_strtab (STRING_TABLE_DESC *strtab, size_t firstIndex,
		size_t count, char *data, const DWORD *lens)
{
	size_t i;
	char *off = data;
	STRING str = &strtab->strings[firstIndex];
	for (i = 0; i < count; i++, str++)
	{
		str->length = lens[i];
		str->data = lens[i] ? off : NULL;
		off += lens[i];
	}
}
int ste_nostrpool = -1;	/* NOSTRPOOL.TST: a block and a copy a string */
#endif

// Check whether a buffer has a certain minimum size, and enlarge it
// if necessary.
// buf: pointer to the pointer to the buffer. May be NULL.
// curSize: pointer to the current size (multiple of 'increment')
// minSize: required minimum size
// increment: size to increment the buffer with if necessary
// On success, *buf and *curSize are updated. On failure, they are
// unchanged.
// returns FALSE if and only if the buffer needs to be enlarged but
// memory allocation failed.
static BOOLEAN
ensureBufSize (char **buf, size_t *curSize, size_t minSize, size_t increment)
{
	char *newBuf;
	size_t newSize;

	if (minSize <= *curSize)
	{
		// Buffer is large enough as it is.
		return TRUE;
	}

	newSize = ((minSize + (increment - 1)) / increment) * increment;
			// Smallest multiple of 'increment' larger or equal to minSize.
	newBuf = HRealloc (*buf, newSize);
	if (newBuf == NULL)
		return FALSE;

	// Success
	*buf = newBuf;
	*curSize = newSize;
	return TRUE;
}

#ifdef __ATARI__
/* (stage 21) a conversation's phrase and time-stamp files are read whole
 * and taken a line at a time from memory, with fgets' semantics (through
 * '\n', at most size - 1 characters, the buffer left alone at the end):
 * ~0.5 s of uio_fgets / uio_ftell at every conversation's start. The old
 * way with STROLD.TST (as the string tables). */
/* (a 4 KB window refilled from the stream: reading a whole file at once
 * needed a 56 KB block for the Melnorme - s08 ran out of memory) */
#define CV_WIN 4096
typedef struct { char *b; uio_Stream *f; long n, pos, left, used; } CvMem;

static void
cv_load (CvMem *m, uio_Stream *f, long len)
{
	m->f = f;
	m->n = m->pos = m->used = 0;
	m->left = len;
	m->b = len > 0 ? HMalloc (CV_WIN) : NULL;
}

static char *
cv_gets (char *buf, int size, CvMem *m)
{
	const char *p, *nl;
	long k;
	if (!m->b || size < 2)
		return NULL;
	if (m->n - m->pos < size - 1 && m->left > 0)
	{	/* keep the rest, refill behind it (a line is < 1024 bytes) */
		long keep = m->n - m->pos, want = CV_WIN - keep, got;
		if (keep)
			memmove (m->b, m->b + m->pos, keep);
		if (want > m->left)
			want = m->left;
		got = (long) uio_fread (m->b + keep, 1, want, m->f);
		if (got < 0)
			got = 0;
		m->left = got < want ? 0 : m->left - got;
		m->n = keep + got;
		m->pos = 0;
	}
	if (m->pos >= m->n)
		return NULL;
	p = m->b + m->pos;
	k = m->n - m->pos;
	if (k > size - 1)
		k = size - 1;
	nl = memchr (p, '\n', k);
	if (nl)
		k = nl - p + 1;
	memcpy (buf, p, k);
	buf[k] = '\0';
	m->pos += k;
	m->used += k;
	return buf;
}
#endif

void
_GetConversationData (const char *path, RESOURCE_DATA *resdata)
{
	unsigned long dataLen;
	void *result;
	int stringI;
	int path_len;
	int num_data_sets;
	DWORD opos;
	
	char *namedata = NULL;
			// Contains the names (indexes) of the dialogs.
	DWORD nlen[MAX_STRINGS];
			// Length of each of the names.
	DWORD NameOffs;
	size_t tot_name_size;

	char *strdata = NULL;
			// Contains the dialog strings.
	DWORD slen[MAX_STRINGS];
			// Length of each of the dialog strings.
	DWORD StringOffs;
	size_t tot_string_size;

	char *clipdata = NULL;
			// Contains the file names of the speech files.
	DWORD clen[MAX_STRINGS];
			// Length of each of the speech file names.
	DWORD ClipOffs;
	size_t tot_clip_size;

	char *ts_data = NULL;
			// Contains the timestamp data for synching the text with the
			// speech.
	DWORD tslen[MAX_STRINGS];
			// Length of each of the timestamp strings.
	DWORD TSOffs;
	size_t tot_ts_size = 0;

	char CurrentLine[1024];
	char paths[1024];
	char *clip_path;
	char *ts_path;

	uio_Stream *fp = NULL;
	uio_Stream *timestamp_fp = NULL;
#ifdef __ATARI__
	CvMem cvm = { NULL, NULL, 0, 0, 0, 0 }, cvt = { NULL, NULL, 0, 0, 0, 0 };
	int cv_on = 0;
#endif
	StringHashTable_HashTable *nameHashTable = NULL;
			// Hash table of string names (such as "GLAD_WHEN_YOU_COME_BACK")
			// to a STRING.

	/* Parse out the conversation components. */
	strncpy (paths, path, 1023);
	paths[1023] = '\0';
	clip_path = strchr (paths, ':');
	if (clip_path == NULL)
	{
		ts_path = NULL;
	}
	else
	{
		*clip_path = '\0';
		clip_path++;

		ts_path = strchr (clip_path, ':');
		if (ts_path != NULL)
		{
			*ts_path = '\0';
			ts_path++;
		}
	}

	fp = res_OpenResFile (contentDir, paths, "rb");
	if (fp == NULL)
	{
		log_add (log_Warning, "Warning: Can't open '%s'", paths);
		resdata->ptr = NULL;
		return;
	}

	dataLen = LengthResFile (fp);
	log_add (log_Info, "\t'%s' -- conversation phrases -- %lu bytes", paths,
			dataLen);
	if (clip_path)
		log_add (log_Info, "\t'%s' -- voice clip directory", clip_path);
	else
		log_add (log_Info, "\tNo associated voice clips");
	if (ts_path)
		log_add (log_Info, "\t'%s' -- timestamps", ts_path);
	else
		log_add (log_Info, "\tNo associated timestamp file");

	if (dataLen == 0)
	{
		log_add (log_Warning, "Warning: Trying to load empty file '%s'.",
				path);
		goto err;
	}
	
	tot_string_size = POOL_SIZE;
	strdata = HMalloc (tot_string_size);
	if (strdata == 0)
		goto err;
	
	tot_name_size = POOL_SIZE;
	namedata = HMalloc (tot_name_size);
	if (namedata == 0)
		goto err;
	
	tot_clip_size = POOL_SIZE;
	clipdata = HMalloc (tot_clip_size);
	if (clipdata == 0)
		goto err;
	ts_data = NULL;

#ifndef __ATARI__	/* (stage 86) made when a name is first looked up
			 * (strings.c GetStringByName - no caller in the game): a
			 * malloc and a hash a phrase, 40 ms of a talk's start */
	nameHashTable = StringHashTable_newHashTable(
			NULL, NULL, NULL, NULL, NULL, 0, 0.85, 0.9);
	if (nameHashTable == NULL)
		goto err;
#endif
	
	path_len = clip_path ? strlen (clip_path) : 0;

	if (ts_path)
	{
		timestamp_fp = uio_fopen (contentDir, ts_path, "rb");
		if (timestamp_fp != NULL)
		{
			tot_ts_size = POOL_SIZE;
			ts_data = HMalloc (tot_ts_size);
			if (ts_data == 0)
				goto err;
		}
	}
	
	opos = uio_ftell (fp);
#ifdef __ATARI__
	{
		extern int atari_flag_present (const char *);
		static int old_way = -1;
		if (old_way < 0)
			old_way = atari_flag_present ("STROLD.TST");
		cv_on = !old_way;
	}
	if (cv_on)
	{
		cv_load (&cvm, fp, (long) dataLen);
		if (timestamp_fp)
			cv_load (&cvt, timestamp_fp, (long) LengthResFile (timestamp_fp));
	}
#	define CV_GETS(b, n, f, m) (cv_on ? cv_gets (b, n, m) : uio_fgets (b, n, f))
#else
#	define CV_GETS(b, n, f, m) uio_fgets (b, n, f)
#endif
	stringI = -1;
	NameOffs = 0;
	StringOffs = 0;
	ClipOffs = 0;
	TSOffs = 0;
#ifdef __ATARI__
	{	/* (stage 29) the parse made by mkpack (<txt>.cvb): the same
		 * buffers as the loop below; NOCVB.TST: the text */
		extern void *auio_load (uio_DirHandle *, const char *, long *);
		extern int atari_flag_present (const char *);
		static int nocvb = -1;
		unsigned char *cb = NULL, *q, *e;
		long cn = 0;
		char cname[1040];
		if (nocvb < 0)
			nocvb = atari_flag_present ("NOCVB.TST");
		if (!nocvb && strlen (paths) < 1030)
		{
			strcpy (cname, paths);
			strcat (cname, ".cvb");
			cb = auio_load (contentDir, cname, &cn);
		}
		if (cb && cn >= 6 && !memcmp (cb, "CVB1", 4))
		{
			int cnt = (cb[4] << 8) | cb[5], k;
			e = cb + cn;
			{	/* the buffers and the name table at their sizes at once
				 * (the table grew from 4 entries, resized by doubles) */
				size_t tn = 0, tsz = 0, tc = 0;
				for (q = cb + 6, k = 0; k < cnt && q + 6 <= e; k++)
				{
					unsigned nl = (q[0] << 8) | q[1], sl = (q[2] << 8) | q[3],
							bl = (q[4] << 8) | q[5];
					tn += nl;
					tsz += sl;
					if (bl)
						tc += path_len + bl;
					q += 6 + nl + sl + bl;
				}
				if (!ensureBufSize (&namedata, &tot_name_size, tn, POOL_SIZE)
						|| !ensureBufSize (&strdata, &tot_string_size, tsz,
						POOL_SIZE) || !ensureBufSize (&clipdata, &tot_clip_size,
						tc, POOL_SIZE))
					goto err;
			}
			q = cb + 6;
			for (k = 0; k < cnt && q + 6 <= e; k++)
			{
				unsigned nl = (q[0] << 8) | q[1], sl = (q[2] << 8) | q[3],
						bl = (q[4] << 8) | q[5];
				const char *name = (const char *) q + 6, *txt = name + nl,
						*ts = txt + sl;
				q += 6 + nl + sl + bl;
				if (q > e)
					break;
				++stringI;
				if (!ensureBufSize (&namedata, &tot_name_size,
						NameOffs + nl, POOL_SIZE))
					goto err;
				memcpy (&namedata[NameOffs], name, nl);
				NameOffs += nl;
				nlen[stringI] = nl;
				slen[stringI] = sl;
				if (sl)
				{
					if (!ensureBufSize (&strdata, &tot_string_size,
							StringOffs + sl, POOL_SIZE))
						goto err;
					memcpy (&strdata[StringOffs], txt, sl);
					StringOffs += sl;
				}
				if (timestamp_fp)
				{	/* (as the loop below) */
					char TimeStampLine[1024];
					char *tsptr;
					BOOLEAN ts_ok = FALSE;
					CV_GETS (TimeStampLine, sizeof (TimeStampLine), timestamp_fp,
							&cvt);
					if (TimeStampLine[0] == '#')
					{
						tslen[stringI] = 0;
						/* (stage 86) "#(NAME) 3304,..." nearly always: no
						 * search; its blanks looked at one by one */
						if (nl > 1 && !memcmp (TimeStampLine + 2, name, nl - 1))
							tsptr = TimeStampLine + 2;
						else
							tsptr = strstr (TimeStampLine, name);
						if (tsptr)
						{
							int l;
							tsptr += nl;	/* (its length and 1) */
							ts_ok = TRUE;
							while (*tsptr == ' ' || *tsptr == '\t'
									|| *tsptr == '\r' || *tsptr == '\n')
								tsptr++;
							if (*tsptr)
							{
								l = strlen (tsptr) + 1;
								if (!ensureBufSize (&ts_data, &tot_ts_size, TSOffs + l,
										POOL_SIZE))
									goto err;
								memcpy (&ts_data[TSOffs], tsptr, l);
								TSOffs += l;
								tslen[stringI] = l;
							}
						}
					}
					if (!ts_ok)
					{
						log_add (log_Warning, "Invalid timestamp data "
								"for '%s'.  Disabling timestamps", name);
						HFree (ts_data);
						ts_data = NULL;
						uio_fclose (timestamp_fp);
						timestamp_fp = NULL;
						TSOffs = 0;
					}
				}
				clen[stringI] = 0;
				if (bl)
				{
					int l = path_len + (int) bl;
					if (!ensureBufSize (&clipdata, &tot_clip_size,
							ClipOffs + l, POOL_SIZE))
						goto err;
					if (clip_path)
						strcpy (&clipdata[ClipOffs], clip_path);
					memcpy (&clipdata[ClipOffs + path_len], ts, bl);
					ClipOffs += l;
					clen[stringI] = l;
				}
			}
			HFree (cb);
			goto cvb_done;
		}
		HFree (cb);
	}
#endif
	for (;;)
	{
		int l;

		if (CV_GETS (CurrentLine, sizeof (CurrentLine), fp, &cvm) == NULL)
		{
			// EOF or read error.
			break;
		}
	
		if (stringI >= MAX_STRINGS - 1)
		{
			// Too many strings.
			break;
		}

		if (CurrentLine[0] == '#')
		{
			// String header, of the following form:
			//     #(GLAD_WHEN_YOU_COME_BACK) commander-000.ogg
			char CopyLine[1024];
			char *name;
			char *ts;

			strcpy (CopyLine, CurrentLine);
			name = strtok (&CopyLine[1], "()");
			if (name)
			{
				if (stringI >= 0)
				{
					while (slen[stringI] > 1 &&
							(strdata[StringOffs - 2] == '\n' ||
							strdata[StringOffs - 2] == '\r'))
					{
						--slen[stringI];
						--StringOffs;
						strdata[StringOffs - 1] = '\0';
					}
				}

				slen[++stringI] = 0;

				// Store the string name.
				l = strlen (name) + 1;
				if (!ensureBufSize (&namedata, &tot_name_size,
						NameOffs + l, POOL_SIZE))
					goto err;
				strcpy (&namedata[NameOffs], name);
				NameOffs += l;
				nlen[stringI] = l;

				// now lets check for timestamp data
				if (timestamp_fp)
				{
					// We have a time stamp file.
					char TimeStampLine[1024];
					char *tsptr;
					BOOLEAN ts_ok = FALSE;
					CV_GETS (TimeStampLine, sizeof (TimeStampLine), timestamp_fp,
							&cvt);
					if (TimeStampLine[0] == '#')
					{
						// Line is of the following form:
						//     #(GIVE_FUEL_AGAIN) 3304,3255
						tslen[stringI] = 0;
						tsptr = strstr (TimeStampLine, name);
						if (tsptr)
						{
							tsptr += strlen(name) + 1;
							ts_ok = TRUE;
							while (! strcspn(tsptr," \t\r\n") && *tsptr)
								tsptr++;
							if (*tsptr)
							{
								l = strlen (tsptr) + 1;
								if (!ensureBufSize (&ts_data, &tot_ts_size, TSOffs + l,
										POOL_SIZE))
									goto err;

								strcpy (&ts_data[TSOffs], tsptr);
								TSOffs += l;
								tslen[stringI] = l;
							}
						}
					}
					if (!ts_ok)
					{
						// timestamp data is invalid, remove all of it
						log_add (log_Warning, "Invalid timestamp data "
								"for '%s'.  Disabling timestamps", name);
						HFree (ts_data);
						ts_data = NULL;
						uio_fclose (timestamp_fp);
						timestamp_fp = NULL;
						TSOffs = 0;
					}
				}
				clen[stringI] = 0;
				ts = strtok (NULL, " \t\r\n)");
				if (ts)
				{
					l = path_len + strlen (ts) + 1;
					if (!ensureBufSize (&clipdata, &tot_clip_size,
							ClipOffs + l, POOL_SIZE))
						goto err;

					if (clip_path)
						strcpy (&clipdata[ClipOffs], clip_path);
					strcpy (&clipdata[ClipOffs + path_len], ts);
					ClipOffs += l;
					clen[stringI] = l;
				}
			}
		}
		else if (stringI >= 0)
		{
			char *s;
			l = strlen (CurrentLine) + 1;

			if (!ensureBufSize (&strdata, &tot_string_size, StringOffs + l,
					POOL_SIZE))
				goto err;

			if (slen[stringI])
			{
				--slen[stringI];
				--StringOffs;
			}
			s = &strdata[StringOffs];
			slen[stringI] += l;
			StringOffs += l;

			strcpy (s, CurrentLine);
		}

#ifdef __ATARI__
		if (cv_on)
		{
			if (cvm.used >= (long) dataLen)
				break;
		}
		else
#endif
		if ((int)uio_ftell (fp) - (int)opos >= (int)dataLen)
			break;
	}
#ifdef __ATARI__
cvb_done:
#endif
#undef CV_GETS
	if (stringI >= 0)
	{
		while (slen[stringI] > 1 && (strdata[StringOffs - 2] == '\n'
				|| strdata[StringOffs - 2] == '\r'))
		{
			--slen[stringI];
			--StringOffs;
			strdata[StringOffs - 1] = '\0';
		}
	}

	if (timestamp_fp)
		uio_fclose (timestamp_fp);
#ifdef __ATARI__
	HFree (cvm.b);
	HFree (cvt.b);
	cvm.b = cvt.b = NULL;
	{	/* STRHASH.TST: a hash of the phrases parsed (as the tables) */
		extern int atari_flag_present (const char *);
		static int on = -1;
		if (on < 0)
			on = atari_flag_present ("STRHASH.TST");
		if (on)
		{
			unsigned long h = 5381;
			int k;
			DWORD o;
			for (k = 0; k <= stringI; k++)
				h = h * 33 ^ slen[k] ^ (clen[k] << 16);
			for (o = 0; o < StringOffs; o++)
				h = h * 33 ^ (unsigned char) strdata[o];
			for (o = 0; o < TSOffs; o++)
				h = h * 33 ^ (unsigned char) ts_data[o];
			for (o = 0; o < NameOffs; o++)	/* (stage 29: names, clips) */
				h = h * 33 ^ (unsigned char) namedata[o];
			for (o = 0; o < ClipOffs; o++)
				h = h * 33 ^ (unsigned char) clipdata[o];
			log_add (log_Info, "conv %d strings %lu bytes hash %08lx",
					stringI + 1, (unsigned long) StringOffs, h);
		}
	}
#endif

	result = NULL;
	num_data_sets = (ClipOffs ? 1 : 0) + (TSOffs ? 1 : 0) + 1;
	if (++stringI)
	{
		int flags = 0;
		int stringCount = stringI;

		if (ClipOffs)
			flags |= HAS_SOUND_CLIPS;
		if (TSOffs)
			flags |= HAS_TIMESTAMP;
		flags |= HAS_NAMEINDEX;

		result = AllocStringTable (stringCount, flags);
		if (result)
		{
			// Copy all the gatherered data in a STRING_TABLE
			STRING_TABLE_DESC *lpST = (STRING_TABLE) result;
			STRING str;
			stringI = 0;

#ifdef __ATARI__
			if (ste_nostrpool < 0)
			{
				extern int atari_flag_present (const char *);
				ste_nostrpool = atari_flag_present ("NOSTRPOOL.TST");
			}
			if (!ste_nostrpool)
			{	/* (stage 43) the parse buffers become the table's */
				ste_point_strtab (lpST, 0, stringCount, strdata, slen);
				ste_point_strtab (lpST, stringCount, stringCount, namedata,
						nlen);
				stringI = 2 * stringCount;
				if (lpST->flags & HAS_SOUND_CLIPS)
				{
					ste_point_strtab (lpST, stringI, stringCount, clipdata,
							clen);
					stringI += stringCount;
				}
				if (lpST->flags & HAS_TIMESTAMP)
					ste_point_strtab (lpST, stringI, stringCount, ts_data,
							tslen);
				lpST->pool[0] = strdata;
				lpST->pool[1] = namedata;
				lpST->pool[2] = (lpST->flags & HAS_SOUND_CLIPS)
						? clipdata : NULL;
				lpST->pool[3] = (lpST->flags & HAS_TIMESTAMP) ? ts_data : NULL;
				if (!lpST->pool[2] && clipdata)
					HFree (clipdata);
				if (!lpST->pool[3] && ts_data)
					HFree (ts_data);
				strdata = namedata = clipdata = ts_data = NULL;
				goto ste_pooled;
			}
#endif
			// Store the dialog string.
			copy_strings_to_strtab (
					lpST, stringI, stringCount, strdata, slen);
			stringI += stringCount;
			
			// Store the dialog names.
			copy_strings_to_strtab (
					lpST, stringI, stringCount, namedata, nlen);
			stringI += stringCount;
				
			// Store sound clip file names.
			if (lpST->flags & HAS_SOUND_CLIPS)
			{
				copy_strings_to_strtab (
						lpST, stringI, stringCount, clipdata, clen);
				stringI += stringCount;
			}

			// Store time stamp data.
			if (lpST->flags & HAS_TIMESTAMP)
			{
				copy_strings_to_strtab (
						lpST, stringI, stringCount, ts_data, tslen);
				//stringI += stringCount;
			}

#ifdef __ATARI__
ste_pooled:
#endif
			// Store the STRING in the hash table indexed by the dialog
			// name.
#ifndef __ATARI__
			str = &lpST->strings[stringCount];
			for (stringI = 0; stringI < stringCount; stringI++)
			{
				StringHashTable_add (nameHashTable, str[stringI].data,
						&str[stringI]);
			}
#else
			(void) str;
#endif

			lpST->nameIndex = nameHashTable;
		}
	}
	HFree (strdata);
	if (clipdata != NULL)
		HFree (clipdata);
	if (ts_data != NULL)
		HFree (ts_data);
#ifdef __ATARI__
	/* UQM 0.8.0 leaks (LeakSanitizer, stage 15): the name pool and the
	 * conversation file were never freed / closed on success (the PC
	 * kept an 84 KB inflate state per conversation; the STE its stream
	 * and buffer) */
	HFree (namedata);
	res_CloseResFile (fp);
#endif

	resdata->ptr = result;
	return;

err:
	if (nameHashTable != NULL)
		StringHashTable_deleteHashTable (nameHashTable);
	if (ts_data != NULL)
		HFree (ts_data);
	if (clipdata != NULL)
		HFree (clipdata);
	if (strdata != NULL)
		HFree (strdata);
#ifdef __ATARI__
	HFree (cvm.b);
	HFree (cvt.b);
#endif
	res_CloseResFile (fp);
	resdata->ptr = NULL;
}

void *
_GetStringData (uio_Stream *fp, DWORD length)
{
	void *result;

	int stringI;
	DWORD opos;
	DWORD slen[MAX_STRINGS];
	DWORD StringOffs;
	size_t tot_string_size;
	char CurrentLine[1024];
	char *strdata = NULL;

	tot_string_size = POOL_SIZE;
	strdata = HMalloc (tot_string_size);
	if (strdata == 0)
		goto err;

	opos = uio_ftell (fp);
	stringI = -1;
	StringOffs = 0;
#ifdef __ATARI__
	/* the same parse over the whole resource read at once (fgets, strcpy
	 * and strtok per line were ~1.6 s for the string tables at start-up):
	 * "lines" as fgets would return them (through '\n', at most 1023
	 * characters) */
	{
		extern int atari_flag_present (const char *);
		static int old_way = -1;
		if (old_way < 0)
			old_way = atari_flag_present ("STROLD.TST");
		if (old_way)
			goto atari_old_way;
	}
	{
		char *all = HMalloc (length + 1);
		const char *p, *end;
		long got;
		if (!all)
			goto err;
		got = (long) uio_fread (all, 1, length, fp);
		if ((size_t) got + (got >> 2) + POOL_SIZE > tot_string_size)
		{	/* room for it all at once (each realloc copies) */
			size_t want = (size_t) got + (got >> 2) + POOL_SIZE;
			char *nb = HRealloc (strdata, want);
			if (nb)
			{
				strdata = nb;
				tot_string_size = want;
			}
		}
		if (got < 0)
			got = 0;
		all[got] = 0;
		p = all;
		end = all + got;
		while (p < end)
		{
			const char *line = p, *q = p;
			long n = 0, len;
			const char *z = NULL;
			while (q < end && n < (long) sizeof (CurrentLine) - 1)
			{
				char ch = *q++;
				n++;
				if (ch == '\n')
					break;
				if (!ch && !z)
					z = q - 1;
			}
			len = q - line;
			p = q;
			if (z)	/* (a NUL in the text ends the line for strlen) */
				len = z - line;
			if (stringI >= MAX_STRINGS - 1)
				break;
			if (len && line[0] == '#')
			{	/* strtok (line + 1, "()") finds a token? */
				const char *t;
				int tok = 0;
				for (t = line + 1; t < line + len; t++)
					if (*t != '(' && *t != ')')
					{
						tok = 1;
						break;
					}
				if (tok)
				{
					if (stringI >= 0)
					{
						while (slen[stringI] > 1 &&
								(strdata[StringOffs - 2] == '\n' ||
								strdata[StringOffs - 2] == '\r'))
						{
							--slen[stringI];
							--StringOffs;
							strdata[StringOffs - 1] = '\0';
						}
					}
					slen[++stringI] = 0;
				}
			}
			else if (stringI >= 0)
			{
				int l = (int) len + 1;
				if (!ensureBufSize (&strdata, &tot_string_size, StringOffs + l,
						POOL_SIZE))
				{
					HFree (all);
					goto err;
				}
				if (slen[stringI])
				{
					--slen[stringI];
					--StringOffs;
				}
				memcpy (&strdata[StringOffs], line, len);
				strdata[StringOffs + len] = '\0';
				slen[stringI] += l;
				StringOffs += l;
			}
		}
		HFree (all);
	}
	if (0)
atari_old_way:
#endif
	for (;;)
	{
		int l;

		if (uio_fgets (CurrentLine, sizeof (CurrentLine), fp) == NULL)
		{
			// EOF or read error.
			break;
		}
	
		if (stringI >= MAX_STRINGS - 1)
		{
			// Too many strings.
			break;
		}

		if (CurrentLine[0] == '#')
		{
			char CopyLine[1024];
			char *s;

			strcpy (CopyLine, CurrentLine);
			s = strtok (&CopyLine[1], "()");
			if (s)
			{
				if (stringI >= 0)
				{
					while (slen[stringI] > 1 && 
							(strdata[StringOffs - 2] == '\n' ||
							strdata[StringOffs - 2] == '\r'))
					{
						--slen[stringI];
						--StringOffs;
						strdata[StringOffs - 1] = '\0';
					}
				}

				slen[++stringI] = 0;
			}
		}
		else if (stringI >= 0)
		{
			char *s;
			l = strlen (CurrentLine) + 1;

			if (!ensureBufSize (&strdata, &tot_string_size, StringOffs + l,
					POOL_SIZE))
				goto err;

			if (slen[stringI])
			{
				--slen[stringI];
				--StringOffs;
			}
			s = &strdata[StringOffs];
			slen[stringI] += l;
			StringOffs += l;

			strcpy (s, CurrentLine);
		}

		if ((int)uio_ftell (fp) - (int)opos >= (int)length)
			break;
	}
	if (stringI >= 0)
	{
		while (slen[stringI] > 1 && (strdata[StringOffs - 2] == '\n'
				|| strdata[StringOffs - 2] == '\r'))
		{
			--slen[stringI];
			--StringOffs;
			strdata[StringOffs - 1] = '\0';
		}
	}

#ifdef __ATARI__
	{	/* STRHASH.TST: a hash of each table parsed (STROLD.TST: the old
		 * per-line loop) - both ways must log the same */
		extern int atari_flag_present (const char *);
		static int on = -1;
		if (on < 0)
			on = atari_flag_present ("STRHASH.TST");
		if (on)
		{
			unsigned long h = 5381;
			int k;
			DWORD o;
			for (k = 0; k <= stringI; k++)
				h = h * 33 ^ slen[k];
			for (o = 0; o < StringOffs; o++)
				h = h * 33 ^ (unsigned char) strdata[o];
			log_add (log_Info, "strtab %d strings %lu bytes hash %08lx",
					stringI + 1, (unsigned long) StringOffs, h);
		}
	}
#endif
	result = NULL;
	if (++stringI)
	{
		int flags = 0;
		int stringCount = stringI;

		result = AllocStringTable (stringI, flags);
		if (result)
		{
			STRING_TABLE_DESC *lpST = (STRING_TABLE) result;
			copy_strings_to_strtab (lpST, 0, stringCount, strdata, slen);
		}
	}
	HFree (strdata);

	return result;

err:
	if (strdata != NULL)
		HFree (strdata);
	return 0;
}


void *
_GetBinaryTableData (uio_Stream *fp, DWORD length)
{
	void *result;
	result = GetResourceData (fp, length);

	if (result)
	{
		DWORD *fileData;
		STRING_TABLE lpST;

		fileData = (DWORD *)result;

		dword_convert (fileData, 1); /* Length */

		lpST = AllocStringTable (fileData[0], 0);
		if (lpST)
		{
			int i, size;
			BYTE *stringptr;

			size = lpST->size;

			dword_convert (fileData+1, size + 1);
			stringptr = (BYTE *)(fileData + 2 + size + fileData[1]);
			for (i = 0; i < size; i++)
			{
				set_strtab_entry (lpST, i, (char *)stringptr, fileData[2+i]);
				stringptr += fileData[2+i];
			}
		}
		HFree (result);
		result = lpST;
	}

	return result;
}

