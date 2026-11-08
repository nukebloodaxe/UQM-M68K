/* atrack.c - track player without speech: subtitles paced by text length.
 * Stage 1: minimal; pages are shown one at a time, callbacks fire when a
 * page starts. */
#include <stdlib.h>
#include <string.h>
#include "libs/sound/trackplayer.h"
#include "libs/timelib.h"
#include "libs/callback.h"

#define MAXPAGES 128
static UNICODE *pages[MAXPAGES];
static CallbackFunction cbs[MAXPAGES];
static int npages, cur = -1, playing;
static TimeCount page_start, page_len;

static TimeCount
page_time (const UNICODE *t)
{
	long n = t ? (long) strlen (t) : 0;
	long ms = 1000 + n * 50;	/* ~20 chars/s, as UQM's no-speech mode */
	return (TimeCount) (ms * ONE_SECOND / 1000);
}

static void
start_page (int i)
{
	cur = i;
	page_start = GetTimeCounter ();
	page_len = page_time (pages[i]);
	if (cbs[i])
		cbs[i] (0);
}

static void
advance (void)
{
	if (!playing || cur < 0)
		return;
	while (playing && GetTimeCounter () - page_start >= page_len)
	{
		if (cur + 1 < npages)
			start_page (cur + 1);
		else
			playing = 0;
	}
}

void
SpliceTrack (UNICODE *filespec, UNICODE *textspec, UNICODE *TimeStamp,
		CallbackFunction cb)
{
	(void) filespec; (void) TimeStamp;
	if (!textspec)
		return;
	/* split on blank-line page breaks the same way UQM's text does: one
	 * page per call is good enough for stage 1 */
	if (npages < MAXPAGES)
	{
		pages[npages] = strdup (textspec);
		cbs[npages] = cb;
		npages++;
	}
}

void SpliceMultiTrack (UNICODE *names[], UNICODE *text) { (void) names; SpliceTrack (NULL, text, NULL, NULL); }

void PlayTrack (void) { if (npages && !playing) { playing = 1; start_page (cur < 0 ? 0 : cur); } }

void
StopTrack (void)
{
	int i;
	for (i = 0; i < npages; i++)
		free (pages[i]);
	npages = 0;
	cur = -1;
	playing = 0;
}

void JumpTrack (void) { if (npages) { cur = npages - 1; playing = 0; } }
void PauseTrack (void) { playing = 0; }
void ResumeTrack (void) { if (npages && cur >= 0 && cur < npages) playing = 1; }
COUNT PlayingTrack (void) { advance (); return playing ? (COUNT) (cur + 1) : 0; }
void FastReverse_Smooth (void) { }
void FastForward_Smooth (void) { advance (); }
void FastReverse_Page (void) { if (cur > 0) start_page (cur - 1); }
void FastForward_Page (void) { if (cur + 1 < npages) start_page (cur + 1); else playing = 0; }
int GetTrackPosition (int in_units) { (void) in_units; return 0; }

SUBTITLE_REF GetFirstTrackSubtitle (void) { return npages ? (SUBTITLE_REF) (long) 1 : 0; }
SUBTITLE_REF GetNextTrackSubtitle (SUBTITLE_REF r)
{ long i = (long) r; return i < npages ? (SUBTITLE_REF) (i + 1) : 0; }
const UNICODE *GetTrackSubtitleText (SUBTITLE_REF r)
{ long i = (long) r; return (i >= 1 && i <= npages) ? pages[i - 1] : NULL; }
const UNICODE *GetTrackSubtitle (void)
{ advance (); return (cur >= 0 && cur < npages) ? pages[cur] : NULL; }
