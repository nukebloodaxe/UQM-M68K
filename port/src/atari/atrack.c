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
/* atrack.c - the track player (conversation speech + subtitles).
 * Stage 16: UQM's trackplayer.c logic (pages, timestamps, tags, seeking)
 * without its sound decoders and stream thread.
 *
 * The same file is the Linux oracle's libs/sound/trackplayer.c (branch
 * "oracle": copy it there after a change), so the two builds pace
 * conversations alike. Without speech a track "plays" by the game clock
 * (GetTimeCounter: the virtual clock under autoplay), each page for the
 * time the PC gives it when a voice file is missing (80 ms a character,
 * at least 1 s, or the .ts time stamps). On the STE with a speech pack
 * (SPEECH\<RACE>.SPK, tools/mkspeech.py) the clips are streamed by the
 * sound kernel (asnd_dma.c "speech") and the position is what it has
 * played.
 * Everything runs in the game thread: tags (callbacks, the subtitle
 * change) fire when the player is polled (PlayingTrack, GetTrackSubtitle,
 * GetTrackPosition).
 */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "libs/sound/trackplayer.h"
#include "libs/timelib.h"
#include "libs/callback.h"
#include "libs/memlib.h"
#include "libs/log.h"

#ifdef __ATARI__
extern int autoplay_vtime;
extern int asnd_spk_open (const char *clip_path);
extern int asnd_spk_clip (const char *clip_path, unsigned long *off,
		unsigned long *bytes);
extern unsigned long asnd_spk_rate (void);
struct spk_seg { long off, len; };	/* off < 0: silence */
extern void asnd_spk_play (const struct spk_seg *s, int n, int first,
		unsigned long skip);
extern void asnd_spk_stop (void);
extern void asnd_spk_pause (int on);
extern unsigned long asnd_spk_played (void);
extern int asnd_spk_active (void);
#include "uqm/setup.h"	/* usingSpeech */
#endif

#define TEXT_SPEED 80
#define MAX_PAGES 50

typedef struct tchunk
{
	struct tchunk *next;
	long start, len;	/* ms from the start of the track list */
	long foff, flen;	/* speech: where in the pack (bytes); foff < 0: none */
	UNICODE *text;
	CallbackFunction cb;
	unsigned char tag_me;
	int track_num;
} TChunk;

static TChunk *head, *tail, *last_sub;
static TChunk *cur_chunk, *cur_sub;
static int track_count, no_page_break;
static long tracks_len;		/* game time units */
static TimeCount start_time;	/* the clock when the track was at 0 */
static long pause_pos;
static unsigned char paused;
static unsigned char speech;	/* this list plays through the kernel */
#ifdef __ATARI__
static struct spk_seg *segs;
static int nsegs;
static long spk_base;		/* ms: the track position of the last seek */
#endif

static long
units (long ms)
{	/* ms -> game time units (ONE_SECOND = 840: 21 / 25) */
	/* (stage 18) 840 / 1000 = 21 / 25 exactly, in 32 bits (to ~28 hours):
	 * the 64-bit divide was ~16000 cycles, several a frame in a talk */
#if ONE_SECOND == 840
	return ms * 21 / 25;
#else
	return (long) (((long long) ms * ONE_SECOND) / 1000);
#endif
}

static long chunk_end (const TChunk *c) { return units (c->start + c->len); }

static TChunk *
find_next_page (TChunk *c)
{
	if (!c)
		return NULL;
	for (c = c->next; c && !c->tag_me; c = c->next)
		;
	return c;
}

static TChunk *
find_prev_page (TChunk *c)
{
	TChunk *p, *last_valid = head;
	if (c == head)
		return c;
	for (p = head; p && p != c; p = p->next)
		if (p->tag_me)
			last_valid = p;
	return last_valid;
}

#ifdef __ATARI__
static unsigned char spk_log;	/* SPKLOG.TST: pages as they start */
static long track_pos (void);
extern int atari_flag_present (const char *name);
#endif

static void
do_tag (TChunk *c)
{
	if (c->cb)
		c->cb (0);
	cur_sub = c;
#ifdef __ATARI__
	if (spk_log)
		log_add (log_Info, "track: page at %ld ms (pos %ld), track %d, %ld ms"
				" long%s: %.24s", c->start, track_pos () * 25 / 21,
				c->track_num, c->len, c->foff >= 0 ? ", speech" : "",
				c->text ? c->text : "-");
#endif
}

/* ------------------------------------------------- the stream's clock */

#ifdef __ATARI__
static void
spk_start (TChunk *c, long ms_in)
{	/* the kernel plays from ms_in into chunk c */
	TChunk *p;
	int n = 0, first = 0;
	unsigned long rate = asnd_spk_rate ();
	asnd_spk_stop ();
	free (segs);
	for (p = head; p; p = p->next)
		n++;
	segs = malloc ((n ? n : 1) * sizeof *segs);
	nsegs = 0;
	if (!segs)
	{
		speech = 0;
		return;
	}
	for (p = head; p; p = p->next, nsegs++)
	{
		if (p == c)
			first = nsegs;
		segs[nsegs].off = p->foff;
		segs[nsegs].len = p->flen;
	}
	spk_base = c->start + ms_in;
	asnd_spk_play (segs, nsegs, first,
			(unsigned long) (((long long) ms_in * rate) / 1000) & ~3UL);
}
#endif

static long
track_pos (void)
{
	long pos;
	if (paused)
		return pause_pos;
#ifdef __ATARI__
	if (speech)
	{
		if (!asnd_spk_active ())
			return tracks_len + 1;	/* all played */
		{	/* samples -> ms without 64 bits: the same floor */
			/* (stage 19) kept while the count stands: it moves at a
			 * VBL, this is asked ~4 times a frame (three divides) */
			static unsigned long l_pl = ~0UL, l_rt;
			static long l_base, l_pos;
			unsigned long pl = asnd_spk_played (), rt = asnd_spk_rate ();
			/* (stage 77) the ms count carried from the last one (pl *
			 * 1000 = l_ms * rt + l_r): a few VBLs' samples on is one
			 * divu, not three 32-bit divides; else the full sum */
			static unsigned long l_ms, l_r;
			if (pl == l_pl && rt == l_rt && spk_base == l_base)
				pos = l_pos;
			else
			{
				unsigned long d = pl - l_pl;
				if (rt == l_rt && l_pl != ~0UL && pl > l_pl && d < 4000
						&& rt >= 1000 && rt < 65536)
				{	/* d * 1000 + l_r < 4 000 000 + rt: the quotient
					 * < 4100 for rt >= 1000 - fits divu.w */
					unsigned long a = d * 1000u + l_r;
					__asm__ ("divu.w %1,%0" : "+d" (a)
							: "d" ((unsigned short) rt) : "cc");
					l_ms += (unsigned short) a;
					l_r = a >> 16;
				}
				else
				{
					l_ms = pl / rt * 1000 + pl % rt * 1000 / rt;
					l_r = pl * 1000 - l_ms * rt;	/* (mod 2^32: the
								 * true remainder < rt) */
				}
				pos = units (spk_base + (long) l_ms);
				l_pl = pl;
				l_rt = rt;
				l_base = spk_base;
				l_pos = pos;
			}
		}
		return pos > tracks_len ? tracks_len : pos;
	}
#endif
	pos = (long) (GetTimeCounter () - start_time);
	return pos < 0 ? 0 : pos;
}

/* chunks that have ended since the last look: on to the next ones */
static void
advance (void)
{
	long pos;
	if (!cur_chunk || paused)
		return;
	pos = track_pos ();
	{	/* (stage 76) the current chunk's end kept (units' divide, ~1000
		 * cycles, at every look - several a frame) */
		static const TChunk *e_c;
		static long e_start, e_len, e_end;
		if (cur_chunk && (cur_chunk != e_c || cur_chunk->start != e_start
				|| cur_chunk->len != e_len))
		{
			e_c = cur_chunk;
			e_start = cur_chunk->start;
			e_len = cur_chunk->len;
			e_end = chunk_end (cur_chunk);
		}
		if (cur_chunk && pos < e_end)
			return;
	}
	while (cur_chunk && pos >= chunk_end (cur_chunk))
	{
		cur_chunk = cur_chunk->next;
		if (!cur_chunk)
		{	/* the stream's end */
			cur_sub = NULL;
			break;
		}
		if (cur_chunk->tag_me)
			do_tag (cur_chunk);
	}
}

/* play from chunk c on (PlayStream with rewind + OnStreamStart) */
static void
stream_start (TChunk *c)
{
	cur_chunk = c;
	paused = 0;
	start_time = GetTimeCounter () - (TimeCount) units (c->start);
#ifdef __ATARI__
	if (speech)
		spk_start (c, 0);
#endif
	if (c->tag_me)
		do_tag (c);
}

static void
stream_stop (void)
{
#ifdef __ATARI__
	if (speech)
		asnd_spk_stop ();
#endif
	paused = 0;
}

static void
seek_track (long offset)
{
	TChunk *c, *last_tag = NULL;
	if (!head)
		return;
	if (offset < 0)
		offset = 0;
	else if (offset > tracks_len)
		offset = tracks_len + 1;
	start_time = GetTimeCounter () - (TimeCount) offset;
	if (paused)
		pause_pos = offset;
	for (c = head; c && offset >= chunk_end (c); c = c->next)
		if (c->tag_me)
			last_tag = c;
	if (c)
	{
		cur_chunk = c;
#ifdef __ATARI__
		if (speech)
		{
			long ms = (long) (((long long) offset * 1000) / ONE_SECOND)
					- c->start;
			spk_start (c, ms < 0 ? 0 : ms);
			if (paused)
				asnd_spk_pause (1);
		}
#endif
		if (c->tag_me)
			last_tag = c;
		if (last_tag)
			do_tag (last_tag);
	}
	else
	{	/* beyond all tracks */
		stream_stop ();
		cur_chunk = NULL;
		cur_sub = NULL;
	}
}

/* --------------------------------------------------------- the API */

void
JumpTrack (void)
{
	if (!head)
		return;
	seek_track (tracks_len + 1);
}

void
PlayTrack (void)
{
	if (!head)
		return;
	tracks_len = chunk_end (tail);
	stream_start (head);
}

void
PauseTrack (void)
{
	if (!head || paused)
		return;
	advance ();
	pause_pos = track_pos ();
	paused = 1;
#ifdef __ATARI__
	if (speech)
		asnd_spk_pause (1);
#endif
}

void
ResumeTrack (void)
{
	if (!head || !cur_chunk || !paused)
		return;
	start_time = GetTimeCounter () - (TimeCount) pause_pos;
	paused = 0;
#ifdef __ATARI__
	if (speech)
		asnd_spk_pause (0);
#endif
}

COUNT
PlayingTrack (void)
{
	if (!head)
		return 0;
	advance ();
	return cur_chunk ? (COUNT) (cur_chunk->track_num + 1) : 0;
}

void
StopTrack (void)
{
	TChunk *c, *n;
	stream_stop ();
#ifdef __ATARI__
	free (segs);
	segs = NULL;
	nsegs = 0;
#endif
	track_count = 0;
	tracks_len = 0;
	cur_chunk = NULL;
	cur_sub = NULL;
	for (c = head; c; c = n)
	{
		n = c->next;
		HFree (c->text);
		HFree (c);
	}
	head = tail = last_sub = NULL;
	speech = 0;
	no_page_break = 0;
}

static int
GetTimeStamps (UNICODE *TimeStamps, long *time_stamps, int max)
{
	int pos;
	int num = 0;

	while (*TimeStamps && (pos = strcspn (TimeStamps, ",\r\n")))
	{
		UNICODE valStr[32];
		unsigned long val;

		if (pos > 31)
			pos = 31;
		memcpy (valStr, TimeStamps, pos);
		valStr[pos] = '\0';
		val = strtoul (valStr, NULL, 10);
		if (val && num < max)
		{
			*time_stamps = (long) val;
			num++;
			time_stamps++;
		}
		TimeStamps += strcspn (TimeStamps, ",\r\n");
		TimeStamps += strspn (TimeStamps, ",\r\n");
	}
	return num;
}

#ifndef STE_TALKCHK	/* (comm.c's test build calls it) */
static
#endif
int
SplitSubPages (UNICODE *text, UNICODE *pages[], long timestamp[], int size)
{
	int lead_ellips = 0;
	int page;

	for (page = 0; page < size && *text != '\0'; ++page)
	{
		int aft_ellips;
		int pos;

		/* seek to EOL */
		pos = strcspn (text, "\r\n");
		/* text continues on the next page: "..." unless punctuation */
		aft_ellips = 3 * (text[pos] != '\0' && pos > 0 &&
				!ispunct ((unsigned char) text[pos - 1])
				&& !isspace ((unsigned char) text[pos - 1]));
		pages[page] = HMalloc (sizeof (UNICODE) *
				(lead_ellips + pos + aft_ellips + 1));
		if (lead_ellips)
			strcpy (pages[page], "..");
		memcpy (pages[page] + lead_ellips, text, pos);
		pages[page][lead_ellips + pos] = '\0';
		if (aft_ellips)
			strcpy (pages[page] + lead_ellips + pos, "...");
		timestamp[page] = (long) pos * TEXT_SPEED;
		if (timestamp[page] < 1000)
			timestamp[page] = 1000;
		lead_ellips = aft_ellips ? 2 : 0;
		text += pos;
		text += strspn (text, "\r\n");
	}
	return page;
}

static void
append_text (TChunk *c, const UNICODE *t)
{
	size_t l1 = strlen (c->text), l2 = strlen (t);
	c->text = HRealloc (c->text, l1 + l2 + 1);
	strcpy (c->text + l1, t);
}

/* SoundDecoder_Load (name, start, run) as a chunk: the part of the clip
 * from start_ms, run_ms long (run_ms <= 0: to its end); without the clip
 * |run_ms| of silence. NULL when it cannot be made (the PC: no decoder). */
static TChunk *
new_chunk (const UNICODE *name, unsigned long start_ms, long run_ms)
{
	TChunk *c;
	long len = -1, foff = -1, flen = 0;
#ifdef __ATARI__
	unsigned long off, bytes;
	if (speech && name && asnd_spk_clip (name, &off, &bytes))
	{
		unsigned long rate = asnd_spk_rate ();
		/* a part that goes on where the last one ended starts at that
		 * very byte (start_ms is rounded: a few bytes would repeat) */
		static unsigned long next_b;
		unsigned long sb = start_ms ? next_b : 0;
		unsigned long nb;
		if (sb > bytes)
			sb = bytes;
		nb = bytes - sb;
		if (run_ms > 0)
		{
			unsigned long rb = (unsigned long) (((long long) run_ms * rate)
					/ 1000) & ~3UL;
			if (rb < nb)
				nb = rb;
		}
		next_b = sb + nb;
		foff = (long) (off + sb);
		flen = (long) nb;
		len = (long) (((long long) nb * 1000) / rate);
	}
#else
	(void) name; (void) start_ms;
#endif
	if (len < 0)
	{	/* the PC's null decoder */
		if (!run_ms)
			return NULL;
		len = run_ms < 0 ? -run_ms : run_ms;
#ifdef __ATARI__
		if (speech)	/* silence through the kernel, in step */
			flen = (long) (((long long) len * asnd_spk_rate ()) / 1000) & ~3L;
#endif
	}
	c = HCalloc (sizeof *c);
	c->len = len;
	c->foff = foff;
	c->flen = flen;
	c->start = tail ? tail->start + tail->len : 0;
	if (tail)
		tail->next = c;
	else
		head = c;
	tail = c;
	return c;
}

static UNICODE last_track_name[128];
static unsigned long dec_offset;

void
SpliceMultiTrack (UNICODE *TrackNames[], UNICODE *TrackText)
{
#define MAX_MULTI_TRACKS 20
	int tracks;

	if (!TrackText)
		return;
	if (!head || !tail || !last_sub || !last_sub->text)
	{
		log_add (log_Warning, "SpliceMultiTrack(): Cannot be called before"
				" SpliceTrack()");
		return;
	}
	for (tracks = 0; *TrackNames && tracks < MAX_MULTI_TRACKS;
			TrackNames++, tracks++)
	{
		TChunk *c = new_chunk (*TrackNames, 0, -3 * TEXT_SPEED);
		if (c)
			c->track_num = track_count - 1;
		else
			tracks--;
	}
	if (tracks == 0)
		return;
	append_text (last_sub, TrackText);
	no_page_break = 1;
}

void
SpliceTrack (UNICODE *TrackName, UNICODE *TrackText, UNICODE *TimeStamp,
		CallbackFunction cb)
{
	UNICODE *pages[MAX_PAGES];
	long time_stamps[MAX_PAGES];
	int num_pages;
	int page;

	if (!TrackText)
		return;

	if (!TrackName)
	{	/* a piece of subtitles appended to the last track */
		if (track_count == 0 || !last_sub || !last_sub->text)
		{
			log_add (log_Warning, "SpliceTrack(): Tried to append a"
					" subtitle, but no current track");
			return;
		}
		num_pages = SplitSubPages (TrackText, pages, time_stamps, MAX_PAGES);
		if (num_pages == 0)
			return;
		/* the last page's stamp is a suggested value */
		time_stamps[num_pages - 1] = -time_stamps[num_pages - 1];

		append_text (last_sub, pages[0]);
		HFree (pages[0]);

		for (page = 1; page < num_pages; ++page)
		{
			TChunk *next_sub = find_next_page (last_sub);
			if (next_sub)
			{	/* made by the previous call: fill in the subtitle */
				HFree (next_sub->text);
				next_sub->text = pages[page];
				last_sub = next_sub;
			}
			else
			{
				TChunk *c = new_chunk (last_track_name, dec_offset,
						time_stamps[page]);
				if (!c)
				{
					for (; page < num_pages; ++page)
						HFree (pages[page]);
					break;
				}
				dec_offset += (unsigned long) c->len;
				c->tag_me = 1;
				c->track_num = track_count - 1;
				c->text = pages[page];
				c->cb = cb;
				last_sub = c;
			}
		}
	}
	else
	{	/* a new track */
		int num_timestamps = 0;

		strncpy (last_track_name, TrackName, sizeof last_track_name - 1);
		last_track_name[sizeof last_track_name - 1] = '\0';

		num_pages = SplitSubPages (TrackText, pages, time_stamps, MAX_PAGES);
		if (num_pages == 0)
			return;
		time_stamps[num_pages - 1] = -time_stamps[num_pages - 1];

#ifdef __ATARI__
		if (!head)	/* the first track of a list decides */
		{
			speech = usingSpeech && !autoplay_vtime
					&& asnd_spk_open (TrackName);
			spk_log = atari_flag_present ("SPKLOG.TST");
		}
#endif
		if (no_page_break && track_count)
		{
			append_text (last_sub, pages[0]);
			HFree (pages[0]);
			pages[0] = NULL;
		}
		else
			track_count++;

		if (TimeStamp)
		{
			num_timestamps = GetTimeStamps (TimeStamp, time_stamps,
					MAX_PAGES - 1) + 1;
			if (num_timestamps > num_pages)
			{	/* more subtitles will most likely be appended */
				time_stamps[num_timestamps - 1] = -100000;
			}
		}
		else
			num_timestamps = num_pages;

		dec_offset = 0;
		for (page = 0; page < num_timestamps; ++page)
		{
			TChunk *c = new_chunk (TrackName, dec_offset, time_stamps[page]);
			if (!c)
				break;
			dec_offset += (unsigned long) c->len;
			c->track_num = track_count - 1;
			if (!no_page_break)
			{
				c->tag_me = 1;
				if (page < num_pages)
				{
					c->text = pages[page];
					pages[page] = NULL;
					last_sub = c;
				}
				c->cb = cb;
			}
			no_page_break = 0;
		}
		for (page = 0; page < num_pages; ++page)
			HFree (pages[page]);	/* (pages without a chunk) */
	}
}

static long
current_pos (void)
{
	long pos = track_pos ();
	if (pos < 0)
		pos = 0;
	else if (pos > tracks_len)
		pos = tracks_len;
	return pos;
}

void
FastReverse_Smooth (void)
{
	if (!head)
		return;
	advance ();
	seek_track (current_pos () - ACCEL_SCROLL_SPEED);
}

void
FastForward_Smooth (void)
{
	if (!head)
		return;
	advance ();
	seek_track (current_pos () + ACCEL_SCROLL_SPEED);
}

void
FastReverse_Page (void)
{
	TChunk *prev;
	if (!head)
		return;
	advance ();
	prev = find_prev_page (cur_sub);
	if (prev)
	{
		cur_sub = prev;
		stream_start (prev);
	}
}

void
FastForward_Page (void)
{
	TChunk *next;
	if (!head)
		return;
	advance ();
	next = find_next_page (cur_sub);
	if (next)
	{
		cur_sub = next;
		stream_start (next);
	}
	else
		seek_track (tracks_len + 1);
}

int
GetTrackPosition (int in_units)
{
	if (!head || tracks_len == 0)
		return 0;
	advance ();
	{	/* (stage 76) a slider's width times a position: 32 bits do
		 * while the product fits (the 64-bit divide was ~6600 cycles,
		 * DrawSlider every animation step); the same answer kept while
		 * the position stands */
		static long l_pos = -1, l_len;
		static int l_units, l_r;
		long pos = current_pos ();
		if (pos == l_pos && tracks_len == l_len && in_units == l_units)
			return l_r;
		l_pos = pos;
		l_len = tracks_len;
		l_units = in_units;
		if ((unsigned) in_units < 512 && (unsigned long) pos < (1UL << 22))
			l_r = (int) ((unsigned long) (in_units * pos)
					/ (unsigned long) tracks_len);
		else
			l_r = (int) (((long long) in_units * pos) / tracks_len);
		return l_r;
	}
}

SUBTITLE_REF GetFirstTrackSubtitle (void) { return (SUBTITLE_REF) head; }

SUBTITLE_REF
GetNextTrackSubtitle (SUBTITLE_REF LastRef)
{
	if (!LastRef)
		return NULL;
	return (SUBTITLE_REF) find_next_page ((TChunk *) LastRef);
}

const UNICODE *
GetTrackSubtitleText (SUBTITLE_REF SubRef)
{
	if (!SubRef)
		return NULL;
	return ((TChunk *) SubRef)->text;
}

const UNICODE *
GetTrackSubtitle (void)
{
	if (!head)
		return NULL;
	advance ();
	return cur_sub ? cur_sub->text : NULL;
}

/* (stage 86) the text of the page after the one showing (comm.c draws it
 * ahead of time); NULL: none, nothing playing, or the track is past the
 * page now already (any look at its position can move it on) */
const UNICODE *
atari_next_subtitle (const UNICODE *now)
{
	TChunk *c = cur_sub && cur_sub->text == now ? find_next_page (cur_sub)
			: NULL;
	return c ? c->text : NULL;
}
