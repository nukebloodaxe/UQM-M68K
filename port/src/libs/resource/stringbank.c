/* Atari STE port (UQM-M68K): changed 2026 by Nuke Bloodaxe; see the git history. */
/*  stringbank.c, Copyright (c) 2005 Michael C. Martin */

/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope thta it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  Se the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stringbank.h"

typedef stringbank chunk;

#ifdef __ATARI__
/* (Atari STE port, stage 83) a hash index of the bank's strings.
 * StringBank_AddOrFindString searched every string already in the bank
 * byte by byte: the setup menu's ~9 KB of text in some hundreds of strings
 * took ~5.5 s on an 8 MHz STE every time Setup was opened (init_widgets).
 * The index holds the first copy of each string, as the search found it:
 * the same pointers come back. */
typedef struct
{
	unsigned int size, used;	/* size a power of 2 */
	const char **slot;
} sb_index;

/* the length and the first 24 characters: equal hashes are told apart by
 * strcmp (16-bit arithmetic: cheap on the 68000) */
static unsigned int
sb_hash (const char *s)
{
	unsigned short h = 5381;
	const char *e = s + 24;
	while (*s && s < e)
		h = (unsigned short) ((h << 5) + h) ^ (unsigned char) *s++;
	while (*s)
		s++;
	return (unsigned short) (h + (unsigned short) (s - e) * 31);
}

static const char *
sb_find (sb_index *x, const char *str, unsigned int h)
{
	unsigned int i = h & (x->size - 1);
	while (x->slot[i])
	{
		if (!strcmp (x->slot[i], str))
			return x->slot[i];
		i = (i + 1) & (x->size - 1);
	}
	return NULL;
}

static void
sb_put (sb_index *x, const char *str, unsigned int h)
{
	unsigned int i = h & (x->size - 1);
	while (x->slot[i])
	{
		if (!strcmp (x->slot[i], str))
			return;		/* the first copy stays */
		i = (i + 1) & (x->size - 1);
	}
	x->slot[i] = str;
	x->used++;
}

/* the index, made (from the strings already in the bank) or grown */
static sb_index *
sb_index_of (stringbank *bank)
{
	sb_index *x = bank->index;
	if (x && x->used * 2 < x->size)
		return x;
	{
		unsigned int size = x ? x->size * 2 : 256;
		const char **slot = calloc (size, sizeof *slot);
		stringbank *c;
		if (!slot)
			return x && x->used + 1 < x->size ? x : NULL;
		if (!x)
		{
			x = malloc (sizeof *x);
			if (!x)
			{
				free (slot);
				return NULL;
			}
			bank->index = x;
		}
		else
			free (x->slot);
		x->size = size;
		x->used = 0;
		x->slot = slot;
		for (c = bank; c; c = c->next)
		{	/* in the bank's order: the first copies */
			int i = 0;
			while (i < c->len)
			{
				sb_put (x, c->data + i, sb_hash (c->data + i));
				while (c->data[i])
					i++;
				i++;
			}
		}
		return x;
	}
}
#endif

static stringbank *
add_chunk (stringbank *bank)
{
	stringbank *n = malloc (sizeof (stringbank));
	n->len = 0;
	n->next = NULL;
#ifdef __ATARI__
	n->index = NULL;
#endif
	if (bank)
	{
		while (bank->next)
			bank = bank->next;
		bank->next = n;
	}
	return n;
}

stringbank *
StringBank_Create (void)
{
	return add_chunk (NULL);
}

void
StringBank_Free (stringbank *bank)
{
	if (bank)
	{
		StringBank_Free (bank->next);
#ifdef __ATARI__
		if (bank->index)
		{
			free (((sb_index *) bank->index)->slot);
			free (bank->index);
		}
#endif
		free (bank);
	}
}

const char *
StringBank_AddString (stringbank *bank, const char *str)
{
	unsigned int len = strlen (str) + 1;
	stringbank *x = bank;
	if (len > STRBANK_CHUNK_SIZE)
		return NULL;
	while (x) {
		unsigned int remaining = STRBANK_CHUNK_SIZE - x->len;
		if (len < remaining) {
			char *result = x->data + x->len;
			strcpy (result, str);
			x->len += len;
#ifdef __ATARI__
			if (bank->index)
				sb_put (bank->index, result, sb_hash (result));
#endif
			return result;
		}
		x = x->next;
	}
	/* No room in any currently existing chunk */
	x = add_chunk (bank);
	strcpy (x->data, str);
	x->len += len;
#ifdef __ATARI__
	if (bank->index)
		sb_put (bank->index, x->data, sb_hash (x->data));
#endif
	return x->data;
}

const char *
StringBank_AddOrFindString (stringbank *bank, const char *str)
{
	unsigned int len = strlen (str) + 1;
	stringbank *x = bank;
	if (len > STRBANK_CHUNK_SIZE)
		return NULL;
#ifdef __ATARI__
	{	/* (stage 83) by the index */
		sb_index *ix = sb_index_of (bank);
		if (ix)
		{
			const char *f = sb_find (ix, str, sb_hash (str));
			return f ? f : StringBank_AddString (bank, str);
		}
	}
#endif
	while (x) {
		int i = 0;
		while (i < x->len) {
			if (!strcmp (x->data + i, str))
				return x->data + i;
			while (x->data[i]) i++;
			i++;
		}
		x = x->next;
	}
	/* We didn't find it, so add it */
	return StringBank_AddString (bank, str);
}

static char buffer[STRBANK_CHUNK_SIZE];

const char *
StringBank_AddSubstring (stringbank *bank, const char *str, unsigned int n)
{
	unsigned int len = strlen (str);
	if (n > len)
	{
		return StringBank_AddString (bank, str);
	}
	if (n >= STRBANK_CHUNK_SIZE)
	{
		return NULL;
	}
	strncpy (buffer, str, n);
	buffer[n] = '\0';
	return StringBank_AddString(bank, buffer);
}

const char *
StringBank_AddOrFindSubstring (stringbank *bank, const char *str, unsigned int n)
{
#ifdef __ATARI__
	/* (stage 83) only whether the string is shorter than n: SplitString
	 * passed the rest of a long text, measured whole for every line */
	unsigned int len = 0;
	while (len <= n && str[len])
		len++;
#else
	unsigned int len = strlen (str);
#endif
	if (n > len)
	{
		return StringBank_AddOrFindString (bank, str);
	}
	if (n >= STRBANK_CHUNK_SIZE)
	{
		return NULL;
	}
	strncpy (buffer, str, n);
	buffer[n] = '\0';
	return StringBank_AddOrFindString(bank, buffer);
}

int
SplitString (const char *s, char splitchar, int n, const char **result, stringbank *bank)
{
        int i;
        const char *index = s;

        for (i = 0; i < n-1; i++)
        {
                const char *next;
                int len;

                next = strchr (index, splitchar);
                if (!next)
                {
                        break;
                }

                len = next - index;
                result[i] = StringBank_AddOrFindSubstring (bank, index, len);
                index = next+1;
        }
        result[i] = StringBank_AddOrFindString (bank, index);
        return i+1;
}

#ifdef SB_DEBUG

void
StringBank_Dump (stringbank *bank, FILE *s)
{
	stringbank *x = bank;
	while (x) {
		int i = 0;
		while (i < x->len) {
			fprintf (s, "\"%s\"\n", x->data + i);
			while (x->data[i]) i++;
			i++;
		}
		x = x->next;
	}
}

#endif
