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

#define COMM_INTERNAL
#include "comm.h"

#include "build.h"
#include "commanim.h"
#include "commglue.h"
#include "controls.h"
#include "colors.h"
#include "sis.h"
#include "units.h"
#include "encount.h"
#include "starmap.h"
#include "endian_uqm.h"
#include "gamestr.h"
#include "options.h"
#include "oscill.h"
#include "save.h"
#include "settings.h"
#include "setup.h"
#include "sounds.h"
#include "nameref.h"
#include "uqmdebug.h"
#include "libs/graphics/gfx_common.h"
#include "libs/inplib.h"
#include "libs/sound/sound.h"
#include "libs/sound/trackplayer.h"
#include "libs/log.h"

#include <ctype.h>
#include "uqm/autoplay.h"

#define MAX_RESPONSES 8
#define BACKGROUND_VOL (usingSpeech ? (NORMAL_VOLUME / 2) : NORMAL_VOLUME)
#define FOREGROUND_VOL NORMAL_VOLUME

// Oscilloscope frame rate
// Should be <= COMM_ANIM_RATE
// XXX: was 32 picked experimentally?
#define OSCILLOSCOPE_RATE   (ONE_SECOND / 32)

// Maximum comm animation frame rate (actual execution rate)
// A gfx frame is not always produced during an execution frame,
// and several animations are combined into one gfx frame.
// The rate was originally 120fps which allowed for more animation
// precision which is ultimately wasted on the human eye anyway.
// The highest known stable animation rate is 40fps, so that's what we use.
#define COMM_ANIM_RATE   (ONE_SECOND / 40)

static CONTEXT AnimContext;

LOCDATA CommData;
UNICODE shared_phrase_buf[2048];

static BOOLEAN TalkingFinished;
static CommIntroMode curIntroMode = CIM_DEFAULT;
static TimeCount fadeTime;

typedef struct response_entry
{
	RESPONSE_REF response_ref;
	TEXT response_text;
	RESPONSE_FUNC response_func;
} RESPONSE_ENTRY;

typedef struct encounter_state
{
	BOOLEAN (*InputFunc) (struct encounter_state *pES);

	COUNT Initialized;
	TimeCount NextTime; // framerate control
	BYTE num_responses;
	BYTE cur_response;
	BYTE top_response;
	RESPONSE_ENTRY response_list[MAX_RESPONSES];

	UNICODE phrase_buf[1024];
} ENCOUNTER_STATE;

static ENCOUNTER_STATE *pCurInputState;

static BOOLEAN clear_subtitles;
static TEXT SubtitleText;
static const UNICODE *last_subtitle;

static CONTEXT TextCacheContext;
static FRAME TextCacheFrame;


#ifdef __ATARI__
FONT ste_PlayerFont;	/* (stage 24) loaded once, setup.c */
#endif
RECT CommWndRect = {
	// default values; actually inited by HailAlien()
	{SIS_ORG_X, SIS_ORG_Y},
	{0, 0}
};

static unsigned char ste_ct_fr;
extern void atari_ct (const char *);	/* (stage 86) */
#define CT(x) atari_ct (x)
static void ClearSubtitles (void);
static void CheckSubtitles (void);
static void RedrawSubtitles (void);


static COORD add_text (int status, TEXT *pTextIn);
#ifndef __ATARI__
#define RESP_BOTTOM SIS_SCREEN_HEIGHT
#endif
#ifdef __ATARI__
/* (stage 17) The subtitle is a text cache frame the size of the alien
 * window, stamped over it again after every animation step (a masked
 * 243 x 107 blit: 43 ms). Here: only its rows (ste_sub_y0 .. y1, set
 * when the text is drawn into the cache), and only when the animation
 * drew into those rows (UpdateAnimations). */
static COORD ste_sub_y0, ste_sub_y1;	/* y1 <= y0: no subtitle up */
/* (stage 60) the rows of the comm window and of the responses' area that
 * the display shows (atari_view60_push: 200 lines show 20 .. 219 of the
 * 240, 60 Hz 224 10 .. 233): the alien's subtitles start no higher than
 * the view's top, the responses scroll before the view's end */
extern int atari_vofs_lines;
extern volatile short hw_vis_lines;
static int
ste_view_top (void)
{
	int t = atari_vofs_lines - CommWndRect.corner.y + 2;
	return t > 0 ? t : 0;
}
static COORD
ste_resp_bottom (void)
{
	int b = atari_vofs_lines + hw_vis_lines - SIS_ORG_Y - 3;
	if (hw_vis_lines < 200)
		return SIS_SCREEN_HEIGHT;
	return (COORD) (b < SIS_SCREEN_HEIGHT ? b : SIS_SCREEN_HEIGHT);
}
#define RESP_BOTTOM ste_resp_bottom ()
#define ALIEN_TEXT_H (LOGIC_SIS_HEIGHT - SLIDER_Y - SLIDER_HEIGHT + 2)
		/* (stage 94b) the rows of the alien's window, 107 in both layouts:
		 * the subtitles' cache and the talk's summary are over it (the
		 * answers' area below happens to be as high at 240 lines only) */
/* (stage 94b) a page about its middle, moved up if its last line's tails
 * would be below the window (the Yehat's pages of 6 lines; the original
 * cuts them): y before its first line, a third of the leading for tails */
static COORD
ste_sub_fit (COORD y, SIZE leading, int lines)
{
	int over = y + leading * lines + leading / 3 - (ALIEN_TEXT_H - 1);
	return over > 0 ? y - over : y;
}
#define RESP_TIGHT(l) (STE_L200 ? (l) - 1 : (l))
		/* (stage 94) the player's lines, a row closer at 200 lines */
/* (stage 19) The cache frame has a margin of STE_TC_XO pixels on its left
 * (the text is drawn that far in: the cache context's origin, which is
 * the frame's hot spot, so a stamp of it lands that far left again): its
 * 16-pixel groups then lie on the screen's,
 * and the stamp - a CPU blit while the raster bands show - needs no
 * shift (it was ~310k cycles a subtitle stamp, shifting every word). */
#define STE_TC_XO (SIS_ORG_X & 15)
int ste_no_narrow;	/* NOSUBNAR.TST: the subtitle's whole rows again */
extern void atari_overlay_capture (int on), atari_overlay_use (int on);

/* (stage 19) set while the text is only put back over what an animation
 * step drew (UpdateAnimations): the box of the frames it drew - the stamp
 * is clipped to it as well (it was the subtitle's whole rows, ~130k
 * cycles, for a blink of a few pixels) */
static BOOLEAN ste_nar;
static COORD ste_nar_x0, ste_nar_x1, ste_nar_y0, ste_nar_y1;
static COORD ste_clip_x0, ste_clip_y0;	/* the last ste_band_clip's corner */

static BOOLEAN
ste_band_clip (RECT *save)
{
	RECT r;
	COORD x0 = 0, x1, y0 = ste_sub_y0, y1 = ste_sub_y1;
	GetContextClipRect (save);
	x1 = save->extent.width;
	if (y1 > (COORD) save->extent.height)
		y1 = save->extent.height;
	if (ste_nar)
	{
		if (ste_nar_x0 > x0) x0 = ste_nar_x0;
		if (ste_nar_x1 < x1) x1 = ste_nar_x1;
		if (ste_nar_y0 > y0) y0 = ste_nar_y0;
		if (ste_nar_y1 < y1) y1 = ste_nar_y1;
	}
	if (y1 <= y0 || x1 <= x0)
		return FALSE;
	r = *save;
	r.corner.x += x0;
	r.corner.y += y0;
	r.extent.width = x1 - x0;
	r.extent.height = y1 - y0;
	ste_clip_x0 = x0;
	ste_clip_y0 = y0;
	SetContextClipRect (&r);
	return TRUE;
}

static void
ste_sub_stamp_1 (void)
{
	STAMP s;
	RECT save;
	if (!ste_band_clip (&save))
		return;
	s.origin.x = -ste_clip_x0;	/* (the frame's hot spot = the cache
				 * context's origin puts it STE_TC_XO to the left) */
	s.origin.y = -ste_clip_y0;
	s.frame = TextCacheFrame;
	atari_overlay_capture (1);	/* (stage 20: the overlay's place) */
	DrawStamp (&s);
	atari_overlay_capture (0);
	SetContextClipRect (&save);
}

static void
ste_sub_stamp (void)
{
	extern RECT ste_anim_rect[];
	extern int ste_anim_nrect;
	int i;
	if (!ste_nar || ste_anim_nrect <= 0)
	{
		ste_sub_stamp_1 ();
		return;
	}
	/* over each frame the animation step drew */
	for (i = 0; i < ste_anim_nrect; i++)
	{
		const RECT *r = &ste_anim_rect[i];
		ste_nar_x0 = r->corner.x;
		ste_nar_x1 = r->corner.x + r->extent.width;
		ste_nar_y0 = r->corner.y;
		ste_nar_y1 = r->corner.y + r->extent.height;
		ste_sub_stamp_1 ();
	}
}
#endif

/* _count_lines - sees how many lines a given input string would take to
 * display given the line wrapping information
 */
static int
_count_lines (TEXT *pText)
{
	SIZE text_width;
	const char *pStr;
	int numLines = 0;
	BOOLEAN eol;

	text_width = CommData.AlienTextWidth;
	SetContextFont (CommData.AlienFont);

	pStr = pText->pStr;
	do
	{
		++numLines;
		pText->pStr = pStr;
		eol = getLineWithinWidth (pText, &pStr, text_width, (COUNT)~0);
	} while (!eol);
	pText->pStr = pStr;

	return numLines;
}

#ifdef __ATARI__
/* (stage 86) Subtitle pages, two of them: the one showing, and the next,
 * drawn a line every other frame into a spare cache frame while the one
 * before it is read (a page at once held the alien for 0.2-0.35 s). A
 * page's lines are add_text's own (status 1), in the same order; the
 * next one is used if its text and place are what add_text wants, else
 * the page is drawn at once as before. NOSUBPRE.TST: always. */
typedef struct
{
	FRAME f;	/* the cache frame (0: TextCacheFrame / a spare not made yet) */
	CONTEXT cx;
	const UNICODE *str;	/* its text */
	POINT base;	/* where that was to go */
	TEXT t;
	const char *p;	/* the next line */
	COORD y0, y1;
	SIZE leading;
	char st;	/* 0 nothing, 1 lines left, 2 its mask left, 3 ready */
} STE_PAGE;
static STE_PAGE ste_pg[2];
static int ste_pg_cur;
static unsigned char ste_pg_wait, ste_pg_fail;
static signed char ste_pg_off = -1;
long ste_pg_hit, ste_pg_part, ste_pg_miss;
extern void atari_pkey_swap (FRAME), atari_pkey_make (FRAME);

static CONTEXT
ste_cache_context (FRAME *f, const char *name)
{
	CONTEXT cx = CreateContext (name);
	Color back = BUILD_COLOR (MAKE_RGB15 (0x00, 0x00, 0x10), 0x00);
	*f = CaptureDrawable (CreateDrawable (WANT_PIXMAP, SIS_SCREEN_WIDTH
			+ STE_TC_XO, ALIEN_TEXT_H, 1));
	if (!cx || !*f)
		return cx;
	SetContext (cx);
	SetContextFGFrame (*f);
	SetContextOrigin (MAKE_POINT (STE_TC_XO, 0));
	SetContextBackGroundColor (back);	/* (the key) */
	ClearDrawable ();
	SetFrameTransparentColor (*f, back);
	return cx;
}

/* a page begun: its frame cleared, its first line's place */
static void
ste_page_begin (STE_PAGE *g, const TEXT *t)
{
	CONTEXT old = SetContext (g->cx);
	int top;
	atari_pkey_swap (g->f);
	ClearDrawable ();
	g->str = t->pStr;
	g->base = t->baseline;
	g->t = *t;
	SetContextFont (CommData.AlienFont);
	GetContextFontLeading (&g->leading);
	if (CommData.AlienTextValign & (VALIGN_MIDDLE | VALIGN_BOTTOM))
	{
		int num_lines = _count_lines (&g->t);
		if (CommData.AlienTextValign == VALIGN_BOTTOM)
			g->t.baseline.y -= (g->leading * num_lines);
		else if (CommData.AlienTextValign == VALIGN_MIDDLE)
			g->t.baseline.y -= ((g->leading * num_lines) / 2);
		g->t.baseline.y = ste_sub_fit (g->t.baseline.y, g->leading,
				num_lines);
		if (g->t.baseline.y < 0)
			g->t.baseline.y = 0;
	}
	/* (stage 60) 200 lines (60 Hz 224 too): the buffer's rows above
	 * the view are not shown - the subtitles of an alien whose text
	 * starts at the window's top (most) lost their first line's top */
	top = ste_view_top ();
	if (g->t.baseline.y < top)
		g->t.baseline.y = top;
	g->y0 = g->t.baseline.y - 2;
	if (g->y0 < 0)
		g->y0 = 0;
	g->p = g->str;
	g->st = 1;
	atari_pkey_swap (ste_pg[ste_pg_cur].f);
	SetContext (old);
}

/* its next line */
static void
ste_page_line (STE_PAGE *g)
{
	CONTEXT old = SetContext (g->cx);
	BOOLEAN eol;
	atari_pkey_swap (g->f);
	g->t.pStr = g->p;
	g->t.baseline.y += g->leading;
	eol = getLineWithinWidth (&g->t, &g->p, CommData.AlienTextWidth,
			(COUNT)~0);
	font_DrawTracedText (&g->t, CommData.AlienTextFColor,
			CommData.AlienTextBColor);
	if (eol)
	{
		g->y1 = g->t.baseline.y + 6;
		g->st = 2;
	}
	atari_pkey_swap (ste_pg[ste_pg_cur].f);
	SetContext (old);
}

/* DoTalkSegue's frame: a little more of the next page */
static void
ste_page_ahead (void)
{
	extern const UNICODE *atari_next_subtitle (const UNICODE *);
	STE_PAGE *g = &ste_pg[ste_pg_cur ^ 1];
	const UNICODE *s;
	if (ste_pg_off < 0)
	{
		extern int atari_flag_present (const char *);
		ste_pg_off = atari_flag_present ("NOSUBPRE.TST") != 0;
	}
	if (ste_pg_off || ste_pg_fail || !optSubtitles || !last_subtitle
			|| last_subtitle != SubtitleText.pStr)
		return;	/* (the last: a new page is due, not shown yet - the spare
				 * holds it) */
	if (ste_pg_wait)
	{
		ste_pg_wait--;
		return;
	}
	s = atari_next_subtitle (last_subtitle);
	if (!s || s == last_subtitle || (g->st == 3 && g->str == s))
		return;
	ste_pg_wait = 1;
	if (!g->f)
	{
		CONTEXT old = SetContext (AnimContext);
		g->cx = ste_cache_context (&g->f, "TextCacheContext2");
		SetContext (old);
		if (!g->cx || !g->f)
			ste_pg_fail = 1;
		return;
	}
	if (g->st == 0 || g->str != s)
	{
		TEXT t = SubtitleText;
		t.pStr = s;
		t.CharCount = (COUNT)~0;
		ste_page_begin (g, &t);
	}
	else if (g->st == 1)
		ste_page_line (g);
	else
	{
		atari_pkey_swap (g->f);
		atari_pkey_make (g->f);
		atari_pkey_swap (ste_pg[ste_pg_cur].f);
		g->st = 3;
	}
}

/* add_text's status 1, a new text: the page made ahead, or drawn now */
static void
ste_page_show (const TEXT *t)
{
	extern long atari_ovl_gen;
	extern void asnd_mix_wait (void);
	STE_PAGE *g = &ste_pg[ste_pg_cur ^ 1];
	if (g->st && g->str == t->pStr && g->base.x == t->baseline.x
			&& g->base.y == t->baseline.y && g->t.align == t->align)
	{
		if (g->st == 1)
			ste_pg_part++;
		else
			ste_pg_hit++;
		ste_pg_cur ^= 1;
		atari_pkey_swap (g->f);
		TextCacheFrame = g->f;
		TextCacheContext = g->cx;
		ste_pg[ste_pg_cur ^ 1].st = 0;
	}
	else
	{
		ste_pg_miss++;
		g = &ste_pg[ste_pg_cur];
		ste_page_begin (g, t);
	}
	if (g->st == 1)
		asnd_mix_wait ();	/* (stage 85) a module's mixing waits meanwhile */
	while (g->st == 1)
		ste_page_line (g);
	atari_ovl_gen++;	/* (stage 76) a new text in the cache (ovl_tmask) */
	ste_sub_y0 = g->y0;
	ste_sub_y1 = g->y1;
	last_subtitle = t->pStr;
	ste_pg_wait = 6;	/* (its first frames first) */
}
#endif

// status == -1: draw highlighted player dialog option
// status == -2: draw non-highlighted player dialog option
// status == -4: use current context, and baseline from pTextIn
// status ==  1:  draw alien speech; subtitle cache is used
static COORD
add_text (int status, TEXT *pTextIn)
{
	COUNT maxchars, numchars;
	TEXT locText;
	TEXT *pText;
	SIZE leading;
	const char *pStr;
	SIZE text_width;
	int num_lines = 0;
	static COORD last_baseline;
	BOOLEAN eol;
	CONTEXT OldContext = NULL;
	
	BatchGraphics ();

	maxchars = (COUNT)~0;
	if (status == 1)
	{
		if (last_subtitle == pTextIn->pStr)
		{
			// draws cached subtitle
			STAMP s;

			s.origin.x = 0;
			s.origin.y = 0;
			s.frame = TextCacheFrame;
#ifdef __ATARI__
			ste_sub_stamp ();
#else
			DrawStamp (&s);
#endif
			UnbatchGraphics ();
			return last_baseline;
		}
		else
		{
			// draw to subtitle cache; prepare first
#ifdef __ATARI__
			ste_nar = FALSE;	/* new text: all of its rows */
			ste_page_show (pTextIn);	/* (stage 86) */
			ste_sub_stamp ();
			last_baseline = ste_pg[ste_pg_cur].t.baseline.y;
			UnbatchGraphics ();
			return last_baseline;
#else
			OldContext = SetContext (TextCacheContext);
			ClearDrawable ();
			last_subtitle = pTextIn->pStr;
#endif
		}

		text_width = CommData.AlienTextWidth;
		SetContextFont (CommData.AlienFont);
		GetContextFontLeading (&leading);

		pText = pTextIn;
	}
	else if (GetContextFontLeading (&leading), leading = RESP_TIGHT (leading),
			status <= -4)
	{
		text_width = (SIZE) (SIS_SCREEN_WIDTH - 8 - (TEXT_X_OFFS << 2));

		pText = pTextIn;
	}
	else
	{
		text_width = (SIZE) (SIS_SCREEN_WIDTH - 8 - (TEXT_X_OFFS << 2));

		switch (status)
		{
			case -3:
				// Unknown. Never reached; color matches the background color.
				SetContextForeGroundColor (
						BUILD_COLOR (MAKE_RGB15 (0x00, 0x00, 0x14), 0x01));
				break;
			case -2:
				// Not highlighted dialog options.
				SetContextForeGroundColor (COMM_PLAYER_TEXT_NORMAL_COLOR);
				break;
			case -1:
				// Currently highlighted dialog option.
				SetContextForeGroundColor (COMM_PLAYER_TEXT_HIGHLIGHT_COLOR);
				break;
		}

		maxchars = pTextIn->CharCount;
		locText = *pTextIn;
		locText.baseline.x -= 8;
		locText.CharCount = (COUNT)~0;
		locText.pStr = STR_BULLET;
		font_DrawText (&locText);

		locText = *pTextIn;
		pText = &locText;
		pText->baseline.y -= leading;
	}

	numchars = 0;
	pStr = pText->pStr;

	if (status > 0 && (CommData.AlienTextValign &
			(VALIGN_MIDDLE | VALIGN_BOTTOM)))
	{
		num_lines = _count_lines(pText);
		if (CommData.AlienTextValign == VALIGN_BOTTOM)
			pText->baseline.y -= (leading * num_lines);
		else if (CommData.AlienTextValign == VALIGN_MIDDLE)
			pText->baseline.y -= ((leading * num_lines) / 2);
#ifdef __ATARI__
		pText->baseline.y = ste_sub_fit (pText->baseline.y, leading,
				num_lines);
#endif
		if (pText->baseline.y < 0)
			pText->baseline.y = 0;
	}

#ifdef __ATARI__
	if (status > 0)
	{	/* (stage 60) 200 lines (60 Hz 224 too): the buffer's rows above
		 * the view are not shown - the subtitles of an alien whose text
		 * starts at the window's top (most) lost their first line's top */
		int top = ste_view_top ();
		if (pText->baseline.y < top)
			pText->baseline.y = top;
	}
#endif
	do
	{
		pText->pStr = pStr;
		pText->baseline.y += leading;

		eol = getLineWithinWidth (pText, &pStr, text_width, maxchars);

		maxchars -= pText->CharCount;
		if (maxchars != 0)
			--maxchars;
		numchars += pText->CharCount;
		
		if (status <= 0)
		{
			// Player dialog option or (status == -4) other non-alien
			// text.
			if (pText->baseline.y < SIS_SCREEN_HEIGHT)
				font_DrawText (pText);

			if (status < -4 && pText->baseline.y >= -status - 10)
			{
				// Never actually reached. Status is never <-4.
				++pStr;
				break;
			}
		}
		else
		{
			// Alien speech
			font_DrawTracedText (pText,
					CommData.AlienTextFColor, CommData.AlienTextBColor);
		}
	} while (!eol && maxchars);
	pText->pStr = pStr;

	if (status == 1)
	{
		STAMP s;
		
		// We were drawing to cache -- flush to screen
		SetContext (OldContext);
		s.origin.x = s.origin.y = 0;
		s.frame = TextCacheFrame;
		DrawStamp (&s);
		
		last_baseline = pText->baseline.y;
	}

	UnbatchGraphics ();
	return (pText->baseline.y);
}

// This function calculates how much of a string can be fitted within
// a specific width, up to a newline or terminating \0.
// pText is the text to be fitted. pText->CharCount will be set to the
// number of characters that fitted.
// startNext will be filled with the start of the first word that
// doesn't fit in one line, or if an entire line fits, to the character
// past the newline, or if the entire string fits, to the end of the
// string.
// maxWidth is the maximum number of pixels that a line may be wide
//   ASSUMPTION: there are no words in the text wider than maxWidth
// maxChars is the maximum number of characters (not bytes) that are to
// be fitted.
// TRUE is returned if a complete line fitted
// FALSE otherwise
BOOLEAN
getLineWithinWidth(TEXT *pText, const char **startNext,
		SIZE maxWidth, COUNT maxChars)
{
	BOOLEAN eol;
			// The end of the line of text has been reached.
	BOOLEAN done;
			// We cannot add any more words.
	RECT rect;
	COUNT oldCount;
	const char *ptr;
	const char *wordStart;
	UniChar ch;
	COUNT charCount;

	//GetContextClipRect (&rect);

	eol = FALSE;	
	done = FALSE;
	oldCount = 1;
	charCount = 0;
	ch = '\0';
	ptr = pText->pStr;
#ifdef __ATARI__
	{	/* (stage 48) TextRect's width kept up as the characters come, not
		 * measured again from the line's start at each word (~0.03 s a
		 * subtitle page); past MAX_DELTAS characters TextRect itself
		 * (it clamps the count). NOLWINC.TST: TextRect at each word. */
		extern int atari_char_box (UniChar, int *, int *, int *);
		static int nolwinc = -1;
		int W = 0, top = 0, bot = 0, last = 0, dw, ty, by, k;
		if (nolwinc < 0)
		{
			extern int atari_flag_present (const char *);
			nolwinc = atari_flag_present ("NOLWINC.TST");
		}
		if (nolwinc || atari_char_box (' ', &dw, &ty, &by) < 0)
			goto pc_way;
#define LW_ACC(c) do { last = 0; \
		if ((k = atari_char_box ((c), &dw, &ty, &by)) > 0) { \
			if (ty < top) top = ty; \
			if (by > bot) bot = by; \
			W += dw; last = dw; } } while (0)
		for (;;)
		{
			SIZE width;
			wordStart = ptr;
			for (;;)
			{
				if (*ptr == '\0')
				{
					eol = TRUE;
					done = TRUE;
					break;
				}
				ch = getCharFromString (&ptr);
				eol = ch == '\0' || ch == '\n' || ch == '\r';
				done = eol || charCount >= maxChars;
				if (done || ch == ' ')
					break;
				charCount++;
				LW_ACC (ch);
			}
			oldCount = pText->CharCount;
			pText->CharCount = charCount;
			if (charCount > 100)	/* (font.h MAX_DELTAS) */
			{
				TextRect (pText, &rect, NULL);
				width = rect.extent.width;
			}
			else
				width = charCount && W > 0 && bot - top > 0
						? W - (last > 0) : 0;
			if (width >= maxWidth)
			{
				pText->CharCount = oldCount;
				*startNext = wordStart;
				return FALSE;
			}
			if (done)
			{
				*startNext = ptr;
				return eol;
			}
			charCount++;
			LW_ACC (ch);	/* (the space) */
		}
#undef LW_ACC
	}
pc_way:
#endif
	for (;;)
	{
		wordStart = ptr;

		// Scan one word.
		for (;;)
		{
			if (*ptr == '\0')
			{
				eol = TRUE;
				done = TRUE;
				break;
			}
			ch = getCharFromString (&ptr);
			eol = ch == '\0' || ch == '\n' || ch == '\r';
			done = eol || charCount >= maxChars;
			if (done || ch == ' ')
				break;
			charCount++;
		}

		oldCount = pText->CharCount;
		pText->CharCount = charCount;
		TextRect (pText, &rect, NULL);
		
		if (rect.extent.width >= maxWidth)
		{
			pText->CharCount = oldCount;
			*startNext = wordStart;
			return FALSE;
		}

		if (done)
		{
			*startNext = ptr;
			return eol;
		}
		charCount++;
				// For the space in between words.
	}
}

static void
DrawSISComWindow (void)
{
	CONTEXT OldContext;

	if (LOBYTE (GLOBAL (CurrentActivity)) != WON_LAST_BATTLE)
	{
		RECT r;

		OldContext = SetContext (SpaceContext);

		r.corner.x = 0;
		r.corner.y = SLIDER_Y + SLIDER_HEIGHT;
		r.extent.width = SIS_SCREEN_WIDTH;
		r.extent.height = SIS_SCREEN_HEIGHT - r.corner.y;
		SetContextForeGroundColor (COMM_PLAYER_BACKGROUND_COLOR);
		DrawFilledRectangle (&r);

		SetContext (OldContext);
	}
}

void
init_communication (void)
{
	// now a no-op
}

void
uninit_communication (void)
{
	// now a no-op
}

static void
RefreshResponses (ENCOUNTER_STATE *pES)
{
	COORD y;
	BYTE response;
	SIZE leading;
	STAMP s;

	SetContext (SpaceContext);
	GetContextFontLeading (&leading);
	leading = RESP_TIGHT (leading);
	BatchGraphics ();

	DrawSISComWindow ();
	y = SLIDER_Y + SLIDER_HEIGHT + 1;
	for (response = pES->top_response; response < pES->num_responses;
			++response)
	{
		pES->response_list[response].response_text.baseline.x = TEXT_X_OFFS + 8;
		pES->response_list[response].response_text.baseline.y = y + leading;
		pES->response_list[response].response_text.align = ALIGN_LEFT;
		if (response == pES->cur_response)
			y = add_text (-1, &pES->response_list[response].response_text);
		else
			y = add_text (-2, &pES->response_list[response].response_text);
	}

	if (pES->top_response)
	{
		s.origin.y = SLIDER_Y + SLIDER_HEIGHT + 1;
		s.frame = SetAbsFrameIndex (ActivityFrame, 6);
	}
	else if (y > RESP_BOTTOM)
	{
		s.origin.y = RESP_BOTTOM - 2;
		s.frame = SetAbsFrameIndex (ActivityFrame, 7);
	}
	else
		s.frame = 0;
	if (s.frame)
	{
		RECT r;

		GetFrameRect (s.frame, &r);
		s.origin.x = SIS_SCREEN_WIDTH - r.extent.width - 1;
		DrawStamp (&s);
	}

	UnbatchGraphics ();
}

#ifdef __ATARI__
/* the last baseline of answer i, not the last one, as RefreshResponses put
 * them (the next one starts a line below) */
static COORD
ste_response_end (ENCOUNTER_STATE *pES, int i)
{
	SIZE leading;
	if (i + 1 >= pES->num_responses)
		return 0;
	GetContextFontLeading (&leading);
	return pES->response_list[i + 1].response_text.baseline.y
			- RESP_TIGHT (leading);
}
#endif

#ifdef __ATARI__
/* the lines add_text makes of an answer (the player's font set) */
static int
ste_player_lines (const UNICODE *s)
{
	TEXT t;
	const char *q = s;
	BOOLEAN eol;
	int n = 0;
	do
	{
		t.pStr = q;
		eol = getLineWithinWidth (&t, &q, (SIZE) (SIS_SCREEN_WIDTH - 8
				- (TEXT_X_OFFS << 2)), (COUNT)~0);
		n++;
	} while (!eol && n < 20);
	return n;
}
#endif

static void
FeedbackPlayerPhrase (UNICODE *pStr)
{
	SetContext (SpaceContext);
	
	BatchGraphics ();
	DrawSISComWindow ();
	if (pStr[0])
	{
		TEXT ct;

		ct.baseline.x = SIS_SCREEN_WIDTH >> 1;
		ct.baseline.y = SLIDER_Y + SLIDER_HEIGHT + 13;
		ct.align = ALIGN_CENTER;
		ct.CharCount = (COUNT)~0;

		ct.pStr = GAME_STRING (FEEDBACK_STRING_BASE);
				// "(In response to your statement)"
#ifdef __ATARI__
		if (STE_L200)
		{	/* (stage 94b) as many lines as the statement has: 4 below the
			 * title's place, a longer one (names in it: the Yehat's oath)
			 * moves up with its title, the title goes before a line does */
			SIZE leading;
			COORD y;
			GetContextFontLeading (&leading);
			leading = RESP_TIGHT (leading);
			y = SIS_SCREEN_HEIGHT - 4
					- (ste_player_lines (pStr) - 1) * leading;
			if (y > ct.baseline.y + 16)
				y = ct.baseline.y + 16;
			if (ct.baseline.y > y - leading)
				ct.baseline.y = y - leading;
			if (ct.baseline.y >= SLIDER_Y + SLIDER_HEIGHT + 8)
			{
				SetContextForeGroundColor (COMM_RESPONSE_INTRO_TEXT_COLOR);
				font_DrawText (&ct);
			}
			ct.baseline.y = y - leading;	/* (add_text goes a line down first) */
		}
		else
#endif
		{
			SetContextForeGroundColor (COMM_RESPONSE_INTRO_TEXT_COLOR);
			font_DrawText (&ct);
			ct.baseline.y += 16;
		}
		SetContextForeGroundColor (COMM_FEEDBACK_TEXT_COLOR);
		ct.pStr = pStr;
		add_text (-4, &ct);
	}
	UnbatchGraphics ();
}

static void
InitSpeechGraphics (void)
{
	InitOscilloscope (SetAbsFrameIndex (ActivityFrame, 9));

	InitSlider (0, SLIDER_Y, SIS_SCREEN_WIDTH,
			SetAbsFrameIndex (ActivityFrame, 5),
			SetAbsFrameIndex (ActivityFrame, 2));
}

static void
UpdateSpeechGraphics (void)
{
	static TimeCount NextTime;
	CONTEXT OldContext;

	if (GetTimeCounter () < NextTime)
		return; // too early

	NextTime = GetTimeCounter () + OSCILLOSCOPE_RATE;

	OldContext = SetContext (RadarContext);
	DrawOscilloscope ();
	SetContext (SpaceContext);
	DrawSlider ();
	SetContext (OldContext);
}

static void
UpdateAnimations (bool paused)
{
	static TimeCount NextTime;
	CONTEXT OldContext;
	BOOLEAN change;

	if (GetTimeCounter () < NextTime)
		return; // too early

	NextTime = GetTimeCounter () + COMM_ANIM_RATE;

	OldContext = SetContext (AnimContext);
	BatchGraphics ();
	// Advance and draw ambient, transit and talk animations
#ifdef __ATARI__
	{
		extern void atari_ovl_check (int), atari_ovl_snap (void);
		atari_ovl_check (0);
		extern COORD ste_anim_y0, ste_anim_y1, ste_anim_x0, ste_anim_x1;
		extern void ste_DrawAlienBand (COORD yofs);
		BOOLEAN full = clear_subtitles;
		RECT save;
		ste_nar = FALSE;
		if (full && ste_band_clip (&save))
		{	/* the old text goes: the alien again, in its rows only
			 * (the PC draws the whole window again) */
			ste_DrawAlienBand (-ste_sub_y0);
			SetContextClipRect (&save);
			full = FALSE;
		}
		if (clear_subtitles)
			ste_sub_y0 = ste_sub_y1 = 0;
		ste_anim_y0 = 32767;
		ste_anim_y1 = -32767;
		ste_anim_x0 = 32767;
		ste_anim_x1 = -32767;
		{
			extern int ste_anim_nrect;
			ste_anim_nrect = 0;
		}
		/* (stage 20) frames drawn over the subtitle are composed with
		 * it off screen (agfx.c ovl_compose): no frame without its text
		 * on display */
		atari_overlay_use (ste_sub_y1 > ste_sub_y0);
		change = ProcessCommAnimations (full, paused);
		atari_overlay_use (0);
		if (!clear_subtitles)
			atari_ovl_check (1);
		/* (stage 76) every frame that met the text came by its mask or
		 * the scratch copy (agfx.c): the text on the screen is whole, the
		 * same text is still up - no stamp of it again */
		extern int atari_overlay_clean (void);
		if (!clear_subtitles && change && last_subtitle == SubtitleText.pStr
				&& SubtitleText.pStr && atari_overlay_clean ())
			change = FALSE;
		if (clear_subtitles || (change && ste_anim_y1 > ste_sub_y0
				&& ste_anim_y0 < ste_sub_y1))
		{
			if (!clear_subtitles && !ste_no_narrow)
			{	/* only an animation step went over the text */
				ste_nar = TRUE;
				ste_nar_x0 = ste_anim_x0;
				ste_nar_x1 = ste_anim_x1;
				ste_nar_y0 = ste_anim_y0;
				ste_nar_y1 = ste_anim_y1;
			}
			RedrawSubtitles ();
			ste_nar = FALSE;
		}
		atari_ovl_snap ();
	}
#else
	change = ProcessCommAnimations (clear_subtitles, paused);
	if (change || clear_subtitles)
		RedrawSubtitles ();
#endif
	UnbatchGraphics ();
	clear_subtitles = FALSE;
	SetContext (OldContext);
}

static void
UpdateCommGraphics (void)
{
	UpdateAnimations (false);
	UpdateSpeechGraphics ();
}

// Derived from INPUT_STATE_DESC
typedef struct talking_state
{
	// Fields required by DoInput()
	BOOLEAN (*InputFunc) (struct talking_state *);

	TimeCount NextTime;  // framerate control
	COUNT waitTrack;
	bool rewind;
	bool seeking;
	bool ended;

} TALKING_STATE;

#ifdef STE_TALKCHK
/* (stage 94b) A test build (OPT="-O2 -DSTE_TALKCHK", tools/autoplay/
 * talkchk.sh). TALKCHK.TST: at a race's first conversation every phrase of
 * its script is drawn page by page through the subtitles' own code into
 * their cache; TALKCHK.TXT gets the ink's box and a checksum of each, and
 * the lines the phrase takes as the player's answer. WINCRC.TST: a checksum
 * of the alien's window (the screen's rows 0 - 116) every 4th talk frame.
 * The two layouts' files must be the same. */
#include <stdio.h>
extern int SplitSubPages (UNICODE *text, UNICODE *pages[], long timestamp[],
		int size);
extern unsigned long atari_tchk_ink (FRAME f, int box[4]);
extern unsigned long atari_tchk_win (int rows);
extern int atari_flag_present (const char *);

static void
ste_talkchk_page (FILE *o, int i, int p, char who, UNICODE *s)
{
	TEXT t = SubtitleText;
	int box[4], n;
	unsigned long c;
	TEXT u;
	t.baseline = CommData.AlienTextBaseline;
	t.align = CommData.AlienTextAlign;
	t.pStr = s;
	t.CharCount = (COUNT)~0;
	ste_pg_cur = 0;
	ste_page_begin (&ste_pg[0], &t);
	for (n = 0; ste_pg[0].st == 1; n++)
		ste_page_line (&ste_pg[0]);
	c = atari_tchk_ink (ste_pg[0].f, box);
	fprintf (o, "A %d.%d%c lines %d box %d %d %d %d crc %08lx\r\n", i, p, who,
			n, box[0], box[1], box[2], box[3], c);
	(void) u;
}

static void
ste_talkchk (void)
{
	static UNICODE *done[40];
	UNICODE *pg[64];
	long ts[64];
	FILE *o;
	int i, n, p, k;
	CONTEXT old;
	const char *res = (const char *) CommData.ConversationPhrasesRes;
	if (!atari_flag_present ("TALKCHK.TST"))
		return;
	for (i = 0; i < 40 && done[i]; i++)
		if (!strcmp (done[i], res))
			return;
	done[i] = HMalloc (strlen (res) + 1);
	strcpy (done[i], res);
	o = fopen ("TALKCHK.TXT", "ab");
	n = GetStringTableCount (CommData.ConversationPhrases);
	{
		SIZE pl, al;
		old = SetContext (SpaceContext);
		SetContextFont (CommData.AlienFont);
		GetContextFontLeading (&al);
		SetContextFont (ste_PlayerFont);
		GetContextFontLeading (&pl);
		SetContext (old);
		fprintf (o, "R %s phrases %d base %d %d width %d valign %d"
				" leading %d player's %d\r\n", res, n,
				CommData.AlienTextBaseline.x, CommData.AlienTextBaseline.y,
				CommData.AlienTextWidth, CommData.AlienTextValign, al, pl);
	}
	for (i = 0; i < n; i++)
	{
		STRING st = SetAbsStringTableIndex (CommData.ConversationPhrases, i);
		UNICODE *s = (UNICODE *) GetStringAddress (st);
		TEXT t;
		const char *q;
		BOOLEAN eol;
		if (!s || !*s)
			continue;
		/* as the player's answer */
		old = SetContext (SpaceContext);
		SetContextFont (ste_PlayerFont);
		q = s;
		for (k = 0, eol = FALSE; !eol && k < 99; k++)
		{
			t.pStr = q;
			eol = getLineWithinWidth (&t, &q, (SIZE) (SIS_SCREEN_WIDTH - 8
					- (TEXT_X_OFFS << 2)), (COUNT)~0);
		}
		SetContext (old);
		fprintf (o, "P %d answer lines %d clip %d %.60s\r\n", i, k,
				GetStringSoundClip (st) != 0, s);
		p = SplitSubPages (s, pg, ts, 64);
		for (k = 0; k < p; k++)
		{
			if (strstr (res, "zoqfot"))
			{	/* (zoqfotc.c: Zoq's and Pik's places) */
				POINT b = CommData.AlienTextBaseline;
				CommData.AlienTextBaseline.y = 24;
				CommData.AlienTextBaseline.x = TEXT_X_OFFS
						+ ((SIS_TEXT_WIDTH >> 1) >> 1);
				ste_talkchk_page (o, i, k, 'z', pg[k]);
				CommData.AlienTextBaseline.x = SIS_SCREEN_WIDTH
						- (TEXT_X_OFFS + ((SIS_TEXT_WIDTH >> 1) >> 1));
				ste_talkchk_page (o, i, k, 'k', pg[k]);
				CommData.AlienTextBaseline = b;
			}
			else
				ste_talkchk_page (o, i, k, ' ', pg[k]);
			HFree (pg[k]);
		}
	}
	fclose (o);
	ste_pg[0].st = 0;
	ste_pg[0].str = 0;
	last_subtitle = 0;
}

static void
ste_wincrc (int what)
{
	static signed char on = -1;
	static unsigned long buf[256];
	static int n, k;
	FILE *o;
	if (on < 0)
		on = atari_flag_present ("WINCRC.TST") != 0;
	if (!on || (what && (++k & 3)))
		return;
	if (what)
		buf[n++] = atari_tchk_win (117);
	if (n == 256 || (!what && n))
	{
		o = fopen ("WINCRC.TXT", "ab");
		if (!what)
			fprintf (o, "%s\r\n", (char *) CommData.ConversationPhrasesRes);
		for (what = 0; what < n; what++)
			fprintf (o, "%08lx\r\n", buf[what]);
		fclose (o);
		n = 0;
	}
}
#endif

static BOOLEAN
DoTalkSegue (TALKING_STATE *pTS)
{
#ifdef STE_TALKCHK
	ste_wincrc (1);
#endif

	bool left = false;
	bool right = false;
	COUNT curTrack;

	if (GLOBAL (CurrentActivity) & CHECK_ABORT)
	{
		pTS->ended = true;
		return FALSE;
	}
	
	if (PulsedInputState.menu[KEY_MENU_CANCEL])
	{
		JumpTrack ();
		pTS->ended = true;
		return FALSE;
	}

	if (optSmoothScroll == OPT_PC)
	{
		left = PulsedInputState.menu[KEY_MENU_LEFT] != 0;
		right = PulsedInputState.menu[KEY_MENU_RIGHT] != 0;
	}
	else if (optSmoothScroll == OPT_3DO)
	{
		left = CurrentInputState.menu[KEY_MENU_LEFT] != 0;
		right = CurrentInputState.menu[KEY_MENU_RIGHT] != 0;
	}

#if DEMO_MODE || CREATE_JOURNAL
	left = false;
	right = false;
#endif

	if (right)
	{
		SetSliderImage (SetAbsFrameIndex (ActivityFrame, 3));
		if (optSmoothScroll == OPT_PC)
			FastForward_Page ();
		else if (optSmoothScroll == OPT_3DO)
			FastForward_Smooth ();
		pTS->seeking = true;
	}
	else if (left || pTS->rewind)
	{
		pTS->rewind = false;
		SetSliderImage (SetAbsFrameIndex (ActivityFrame, 4));
		if (optSmoothScroll == OPT_PC)
			FastReverse_Page ();
		else if (optSmoothScroll == OPT_3DO)
			FastReverse_Smooth ();
		pTS->seeking = true;
	}
	else if (pTS->seeking)
	{
		// This is only done once the seeking is over (in the smooth
		// scroll case, once the user releases the seek button)
		pTS->seeking = false;
		SetSliderImage (SetAbsFrameIndex (ActivityFrame, 2));
	}
	else
	{
		// This used to have a buggy guard condition, which
		// would cause the animations to remain paused in a couple cases
		// after seeking back to the beginning.
		// Broken cases were: Syreen "several hours later" and Starbase
		// VUX Beast analysis by the scientist.
		if (ste_ct_fr < 3) CT ("(frame)");
		CheckSubtitles ();
		if (ste_ct_fr < 3) CT ("CheckSubtitles");
	}

	// XXX: When seeking, all animations (talking and ambient) stop
	// progressing. This is an original 3DO behavior, and I see no
	// reason why the animations cannot continue while seeking.
	UpdateAnimations (pTS->seeking);
	if (ste_ct_fr < 3) CT ("UpdateAnimations");
	UpdateSpeechGraphics ();
	if (ste_ct_fr < 3) { CT ("UpdateSpeechGraphics"); ste_ct_fr++; }

	curTrack = PlayingTrack ();
	pTS->ended = !pTS->seeking && !curTrack;

#ifdef __ATARI__
	if (!pTS->seeking)
		ste_page_ahead ();	/* (stage 86) */
#endif
	SleepThreadUntil (pTS->NextTime);
	// Need a high enough framerate for 3DO smooth seeking
	pTS->NextTime = GetTimeCounter () + ONE_SECOND / 60;

	return pTS->seeking || (curTrack && curTrack <= pTS->waitTrack);
}

static void
runCommAnimFrame (void)
{
	UpdateCommGraphics ();
	SleepThread (COMM_ANIM_RATE);
}

static BOOLEAN
TalkSegue (COUNT wait_track)
{
	TALKING_STATE talkingState;

	// Transition animation to talking state, if necessary
	if (wantTalkingAnim () && haveTalkingAnim ())
	{	
		if (haveTransitionAnim ())
			setRunIntroAnim ();
					
		setRunTalkingAnim ();

		// wait until the transition finishes
		while (runningIntroAnim ())
			runCommAnimFrame ();
	}

	memset (&talkingState, 0, sizeof talkingState);

	if (wait_track == 0)
	{	// Restarting with a rewind
		wait_track = WAIT_TRACK_ALL;
		talkingState.rewind = true;
	}
	else if (!PlayingTrack ())
	{	// initial start of player
		CT ("intro anim");
		PlayTrack ();
		CT ("PlayTrack");
		assert (PlayingTrack ());
	}

	// Run the talking controls
	SetMenuSounds (MENU_SOUND_NONE, MENU_SOUND_NONE);
	talkingState.InputFunc = DoTalkSegue; AP_NAME (DoTalkSegue);
	talkingState.waitTrack = wait_track;
	DoInput (&talkingState, FALSE);

	ClearSubtitles ();

	if (talkingState.ended)
	{	// reached the end; set STOP icon
		SetSliderImage (SetAbsFrameIndex (ActivityFrame, 8));
	}

	// transition back to silent, if necessary
	if (runningTalkingAnim ())
		setStopTalkingAnim ();

	// Wait until the animation task stops "talking"
	while (runningTalkingAnim ())
		runCommAnimFrame ();

	return talkingState.ended;
}

static void
CommIntroTransition (void)
{
	if (curIntroMode == CIM_CROSSFADE_SCREEN)
	{
		ScreenTransition (3, NULL);
		UnbatchGraphics ();
	}
	else if (curIntroMode == CIM_CROSSFADE_SPACE)
	{
		RECT r;
		r.corner.x = SIS_ORG_X;
		r.corner.y = SIS_ORG_Y;
		r.extent.width = SIS_SCREEN_WIDTH;
		r.extent.height = SIS_SCREEN_HEIGHT;
		ScreenTransition (3, &r);
		UnbatchGraphics ();
	}
	else if (curIntroMode == CIM_CROSSFADE_WINDOW)
	{
		ScreenTransition (3, &CommWndRect);
		UnbatchGraphics ();
	}
	else if (curIntroMode == CIM_FADE_IN_SCREEN)
	{
		UnbatchGraphics ();
		FadeScreen (FadeAllToColor, fadeTime);
	}
	else
	{	// Uknown transition
		// Have to unbatch anyway or no more graphics, ever
		UnbatchGraphics ();
		assert (0 && "Unknown comm intro transition");
	}

	// Reset the mode for next time. Everything that needs a
	// different one will let us know.
	curIntroMode = CIM_DEFAULT;
}

void
AlienTalkSegue (COUNT wait_track)
{
	// this skips any talk segues that follow an aborted one
	if ((GLOBAL (CurrentActivity) & CHECK_ABORT) || TalkingFinished)
		return;

	if (!pCurInputState->Initialized)
	{
		CT ("AlienTalkSegue");
#ifdef __ATARI__
		{ extern void asnd_poll (void); asnd_poll (); }
#endif
		InitSpeechGraphics ();
		SetColorMap (GetColorMapAddress (CommData.AlienColorMap));
		SetContext (AnimContext);
		CT ("speech gfx, colormap");
		DrawAlienFrame (NULL, 0, TRUE);
		CT ("DrawAlienFrame");
		UpdateSpeechGraphics ();
		CommIntroTransition ();
		CT ("transition");
		
		pCurInputState->Initialized = TRUE;

		PlayMusic (CommData.AlienSong, TRUE, 1);
		SetMusicVolume (BACKGROUND_VOL);

		CT ("PlayMusic");
		InitCommAnimations ();
		CT ("InitCommAnimations");

		LastActivity &= ~CHECK_LOAD;
	}
	
	TalkingFinished = TalkSegue (wait_track);
	if (TalkingFinished)
		FadeMusic (FOREGROUND_VOL, ONE_SECOND);
}


typedef struct summary_state
{
	// standard state required by DoInput
	BOOLEAN (*InputFunc) (struct summary_state *pSS);

	// extended state
	BOOLEAN Initialized;
	BOOLEAN PrintNext;
	SUBTITLE_REF NextSub;
	const UNICODE *LeftOver;

} SUMMARY_STATE;

static BOOLEAN
DoConvSummary (SUMMARY_STATE *pSS)
{
#define DELTA_Y_SUMMARY 8
#define MAX_SUMM_ROWS ((ALIEN_TEXT_H - 2) \
			/ DELTA_Y_SUMMARY) - 1

	if (!pSS->Initialized)
	{
		pSS->PrintNext = TRUE;
		pSS->NextSub = GetFirstTrackSubtitle ();
		pSS->LeftOver = NULL;
		pSS->InputFunc = DoConvSummary; AP_NAME (DoConvSummary);
		pSS->Initialized = TRUE;
		DoInput (pSS, FALSE);
	}
	else if (GLOBAL (CurrentActivity) & CHECK_ABORT)
	{
		return FALSE; // bail out
	}
	else if (PulsedInputState.menu[KEY_MENU_SELECT]
			|| PulsedInputState.menu[KEY_MENU_CANCEL]
			|| PulsedInputState.menu[KEY_MENU_RIGHT])
	{
		if (pSS->NextSub)
		{	// we want the next page
			pSS->PrintNext = TRUE;
		}
		else
		{	// no more, we are done
			return FALSE;
		}
	}
	else if (pSS->PrintNext)
	{	// print the next page
		RECT r;
		TEXT t;
		int row;

		r.corner.x = 0;
		r.corner.y = 0;
		r.extent.width = SIS_SCREEN_WIDTH;
		r.extent.height = ALIEN_TEXT_H;

		SetContext (AnimContext);
		SetContextForeGroundColor (COMM_HISTORY_BACKGROUND_COLOR);
		DrawFilledRectangle (&r);

		SetContextForeGroundColor (COMM_HISTORY_TEXT_COLOR);

		r.extent.width -= 2 + 2;
		t.baseline.x = 2;
		t.align = ALIGN_LEFT;
		t.baseline.y = DELTA_Y_SUMMARY;
		SetContextFont (TinyFont);

		for (row = 0; row < MAX_SUMM_ROWS && pSS->NextSub;
				++row, pSS->NextSub = GetNextTrackSubtitle (pSS->NextSub))
		{
			const char *next = NULL;

			if (pSS->LeftOver)
			{	// some text left from last subtitle
				t.pStr = pSS->LeftOver;
				pSS->LeftOver = NULL;
			}
			else
			{
				t.pStr = GetTrackSubtitleText (pSS->NextSub);
				if (!t.pStr)
					continue;
			}

			t.CharCount = (COUNT)~0;
			for ( ; row < MAX_SUMM_ROWS &&
					!getLineWithinWidth (&t, &next, r.extent.width, (COUNT)~0);
					++row)
			{
				font_DrawText (&t);
				t.baseline.y += DELTA_Y_SUMMARY;
				t.pStr = next;
				t.CharCount = (COUNT)~0;
			}

			if (row >= MAX_SUMM_ROWS)
			{	// no more space on screen, but some text left over
				// from the current subtitle
				pSS->LeftOver = next;
				break;
			}
		
			// this subtitle fit completely
			font_DrawText (&t);
			t.baseline.y += DELTA_Y_SUMMARY;
		}

		if (row >= MAX_SUMM_ROWS && (pSS->NextSub || pSS->LeftOver))
		{	// draw *MORE*
			TEXT mt;
			UNICODE buffer[80];

			mt.baseline.x = SIS_SCREEN_WIDTH >> 1;
			mt.baseline.y = t.baseline.y;
			mt.align = ALIGN_CENTER;
			snprintf (buffer, sizeof (buffer), "%s%s%s", // "MORE"
					STR_MIDDLE_DOT, GAME_STRING (FEEDBACK_STRING_BASE + 1),
					STR_MIDDLE_DOT);
			mt.pStr = buffer;
			SetContextForeGroundColor (COMM_MORE_TEXT_COLOR);
			font_DrawText (&mt);
		}


		pSS->PrintNext = FALSE;
	}
	else
	{
		SleepThread (ONE_SECOND / 20);
	}

	return TRUE; // keep going
}

// Called when the player presses the select button on a response.
static void
SelectResponse (ENCOUNTER_STATE *pES)
{
	TEXT *response_text =
			&pES->response_list[pES->cur_response].response_text;
	utf8StringCopy (pES->phrase_buf, sizeof pES->phrase_buf,
			response_text->pStr);
	FeedbackPlayerPhrase (pES->phrase_buf);
	StopTrack ();
	ClearSubtitles ();
	SetSliderImage (SetAbsFrameIndex (ActivityFrame, 2));

	FadeMusic (BACKGROUND_VOL, ONE_SECOND);

	TalkingFinished = FALSE;
	pES->num_responses = 0;
	(*pES->response_list[pES->cur_response].response_func)
			(pES->response_list[pES->cur_response].response_ref);
}

#ifdef __ATARI__
/* (stage 39) the alien window black (and msg in red at its centre) while
 * the raster bands still show, the alien pens already black (agfx.c
 * atari_comm_blackout): a banded picture is never seen in the plain
 * palette - at the conversation's end, the summary's start */
static void
ste_comm_black (const char *msg, FONT font)
{
	extern int atari_comm_blackout (void);
	extern void atari_comm_hold (void);
	CONTEXT ctx, old;
	RECT r = CommWndRect;
	if (!atari_comm_blackout ())
		return;
	ctx = CreateContext ("CommEndContext");
	old = SetContext (ctx);
	SetContextFGFrame (Screen);
	SetContextClipRect (&r);
	r.corner.x = r.corner.y = 0;
	SetContextForeGroundColor (BLACK_COLOR);
	DrawFilledRectangle (&r);
	if (msg)
	{
		TEXT t;
		SetContextFont (font);
		SetContextForeGroundColor (
				BUILD_COLOR (MAKE_RGB15 (0x1F, 0x00, 0x00), 0x00));
		t.baseline.x = r.extent.width >> 1;
		t.baseline.y = (r.extent.height >> 1) + 3;
		t.align = ALIGN_CENTER;
		t.pStr = msg;
		t.CharCount = (COUNT)~0;
		font_DrawText (&t);
	}
	FlushGraphics ();
	SetContext (old);
	DestroyContext (ctx);
	if (msg)
		atari_comm_hold ();
}
#endif

// Called when the player presses the cancel button in comm.
static void
SelectConversationSummary (ENCOUNTER_STATE *pES)
{
	SUMMARY_STATE SummaryState;
	
	if (pES)
		FeedbackPlayerPhrase (pES->phrase_buf);

	SummaryState.Initialized = FALSE;
#ifdef __ATARI__
	{	/* the summary's text over the window: no bands meanwhile */
		extern void atari_comm_suspend (int on);
		ste_comm_black (NULL, 0);	/* (stage 39) */
		atari_comm_suspend (1);
		DoConvSummary (&SummaryState);
		atari_comm_suspend (0);	/* (on again with the full redraw) */
	}
#else
	DoConvSummary (&SummaryState);
#endif

	if (pES)
		RefreshResponses (pES);
	clear_subtitles = TRUE;
}

static void
SelectReplay (ENCOUNTER_STATE *pES)
{
	FadeMusic (BACKGROUND_VOL, ONE_SECOND);
	if (pES)
		FeedbackPlayerPhrase (pES->phrase_buf);

	TalkSegue (0);
}

/* the highlight goes to another answer */
static void
MoveResponse (ENCOUNTER_STATE *pES, BYTE response)
{
	COORD y;

	BatchGraphics ();
	add_text (-2,
			&pES->response_list[pES->cur_response].response_text);

	pES->cur_response = response;

	y = add_text (-1,
			&pES->response_list[pES->cur_response].response_text);
	if (response < pES->top_response)
	{
		pES->top_response = 0;
		RefreshResponses (pES);
#ifdef __ATARI__
		/* (stage 94b) up in a scrolled list went to the list's top
		 * even when this answer is below the area from there (6
		 * lines at 200 lines): then it is the top one */
		if (y = ste_response_end (pES, response), y > RESP_BOTTOM)
		{
			pES->top_response = response;
			RefreshResponses (pES);
		}
#endif
	}
	else if (y > RESP_BOTTOM)
	{
		pES->top_response = response;
		RefreshResponses (pES);
	}
	UnbatchGraphics ();
}

#ifdef STE_TALKCHK
/* (stage 94b) each list of answers, down to its last one and up again: L
 * lines for an answer not whole in the area while highlighted, and one
 * line a list (answers, text lines, the bad ones) */
static void
ste_listchk (ENCOUNTER_STATE *pES)
{
	extern int atari_flag_present (const char *);
	FILE *o;
	int i, k, bad = 0, n = pES->num_responses, lines = 0;
	SIZE leading;
	if (!atari_flag_present ("WINCRC.TST")
			|| !(o = fopen ("LISTCHK.TXT", "ab")))
		return;
	GetContextFontLeading (&leading);
	leading = RESP_TIGHT (leading);
	for (k = 0; k < n * 2; k++)
	{
		TEXT t;
		const char *q;
		BOOLEAN eol = FALSE;
		int c = 0, y;
		i = k < n ? k : n * 2 - 1 - k;
		if (i != pES->cur_response)
			MoveResponse (pES, i);
		q = pES->response_list[i].response_text.pStr;
		while (!eol && c < 50)
		{
			t.pStr = q;
			eol = getLineWithinWidth (&t, &q, (SIZE) (SIS_SCREEN_WIDTH - 8
					- (TEXT_X_OFFS << 2)), (COUNT)~0);
			c++;
		}
		if (k < n)
		{
			lines += c;
			fprintf (o, "L answer lines %d\r\n", c);
		}
		y = pES->response_list[i].response_text.baseline.y;
		if (i < pES->top_response || y < SLIDER_Y + SLIDER_HEIGHT + 8
				|| y + (c - 1) * leading + 2 >= SIS_SCREEN_HEIGHT)
		{
			fprintf (o, "L bad %d of %d top %d y %d lines %d %.40s\r\n", i,
					n, pES->top_response, y, c,
					pES->response_list[i].response_text.pStr);
			bad++;
		}
	}
	fprintf (o, "L list %d lines %d bad %d\r\n", n, lines, bad);
	fclose (o);
	pES->cur_response = pES->top_response = 0;
	RefreshResponses (pES);
}
#endif

static void
PlayerResponseInput (ENCOUNTER_STATE *pES)
{
	BYTE response;

	if (pES->top_response == (BYTE)~0)
	{
		pES->top_response = 0;
		RefreshResponses (pES);
#ifdef STE_TALKCHK
		ste_listchk (pES);
#endif
	}

	if (PulsedInputState.menu[KEY_MENU_SELECT])
	{
		SelectResponse (pES);
	}
	else if (PulsedInputState.menu[KEY_MENU_CANCEL] &&
			LOBYTE (GLOBAL (CurrentActivity)) != WON_LAST_BATTLE)
	{
		SelectConversationSummary (pES);
	}
	else
	{
		response = pES->cur_response;
		if (PulsedInputState.menu[KEY_MENU_LEFT])
		{
			SelectReplay (pES);

			if (!(GLOBAL (CurrentActivity) & CHECK_ABORT))
			{
				RefreshResponses (pES);
				FadeMusic (FOREGROUND_VOL, ONE_SECOND);
			}
		}
		else if (PulsedInputState.menu[KEY_MENU_UP])
			response = (BYTE)((response + (BYTE)(pES->num_responses - 1))
					% pES->num_responses);
		else if (PulsedInputState.menu[KEY_MENU_DOWN])
			response = (BYTE)((BYTE)(response + 1) % pES->num_responses);

		if (response != pES->cur_response)
			MoveResponse (pES, response);

		UpdateCommGraphics ();

		SleepThreadUntil (pES->NextTime);
		pES->NextTime = GetTimeCounter () + COMM_ANIM_RATE;
	}
}

// Derived from INPUT_STATE_DESC
typedef struct last_replay_state
{
	// Fields required by DoInput()
	BOOLEAN (*InputFunc) (struct last_replay_state *);

	TimeCount NextTime; // framerate control
	TimeCount TimeOut;

} LAST_REPLAY_STATE;

static BOOLEAN
DoLastReplay (LAST_REPLAY_STATE *pLRS)
{
	if (GLOBAL (CurrentActivity) & CHECK_ABORT)
		return FALSE;

	if (GetTimeCounter () > pLRS->TimeOut)
		return FALSE; // timed out and done

	if (PulsedInputState.menu[KEY_MENU_CANCEL] &&
			LOBYTE (GLOBAL (CurrentActivity)) != WON_LAST_BATTLE)
	{
		FadeMusic (BACKGROUND_VOL, ONE_SECOND);
		SelectConversationSummary (NULL);
		pLRS->TimeOut = FadeMusic (0, ONE_SECOND * 2) + ONE_SECOND / 60;
	}
	else if (PulsedInputState.menu[KEY_MENU_LEFT])
	{
		SelectReplay (NULL);
		pLRS->TimeOut = FadeMusic (0, ONE_SECOND * 2) + ONE_SECOND / 60;
	}

	UpdateCommGraphics ();
	
	SleepThreadUntil (pLRS->NextTime);
	pLRS->NextTime = GetTimeCounter () + COMM_ANIM_RATE;

	return TRUE;
}

static BOOLEAN
DoCommunication (ENCOUNTER_STATE *pES)
{
	SetMenuSounds (MENU_SOUND_UP | MENU_SOUND_DOWN, MENU_SOUND_SELECT);

	// First, finish playing all queued tracks if not done yet
	if (!TalkingFinished)
	{
		AlienTalkSegue (WAIT_TRACK_ALL);
		return TRUE;
	}

	if (GLOBAL (CurrentActivity) & CHECK_ABORT)
		;
	else if (pES->num_responses == 0)
	{
		// The player doesn't get a chance to say anything,
		// but can still review alien's last phrases.
		LAST_REPLAY_STATE replayState;

		memset (&replayState, 0, sizeof replayState);
		replayState.TimeOut = FadeMusic (0, ONE_SECOND * 3) + ONE_SECOND / 60;
		replayState.InputFunc = DoLastReplay; AP_NAME (DoLastReplay);
		DoInput (&replayState, FALSE);
	}
	else
	{
		PlayerResponseInput (pES);
		return TRUE;
	}

	SetContext (SpaceContext);
	DestroyContext (AnimContext);
	AnimContext = NULL;

	FlushColorXForms ();
	ClearSubtitles ();

	StopMusic ();
	StopSound ();
	StopTrack ();
	SleepThreadUntil (FadeMusic (NORMAL_VOLUME, 0) + ONE_SECOND / 60);

	return FALSE;
}

void
DoResponsePhrase (RESPONSE_REF R, RESPONSE_FUNC response_func,
		UNICODE *ConstructStr)
{
	ENCOUNTER_STATE *pES = pCurInputState;
	RESPONSE_ENTRY *pEntry;

	if (GLOBAL (CurrentActivity) & CHECK_ABORT)
		return;
			
	if (pES->num_responses == 0)
	{
		pES->cur_response = 0;
		pES->top_response = (BYTE)~0;
	}

	pEntry = &pES->response_list[pES->num_responses];
	pEntry->response_ref = R;
	pEntry->response_text.pStr = ConstructStr;
	if (pEntry->response_text.pStr)
		pEntry->response_text.CharCount = (COUNT)~0;
	else
	{
		STRING locString;
		
		locString = SetAbsStringTableIndex (CommData.ConversationPhrases,
				(COUNT) (R - 1));
		pEntry->response_text.pStr =
				(UNICODE *) GetStringAddress (locString);
		pEntry->response_text.CharCount = GetStringLength (locString);
//#define BVT_PROBLEM
#ifdef BVT_PROBLEM
		if (pEntry->response_text.pStr[pEntry->response_text.CharCount - 1]
				== '\0')
			--pEntry->response_text.CharCount;
#endif /* BVT_PROBLEM */
	}
	pEntry->response_func = response_func;
	++pES->num_responses;
}

static void
HailAlien (void)
{
	ENCOUNTER_STATE ES;
	FONT PlayerFont, OldFont;
	MUSIC_REF SongRef = 0;
	Color TextBack;

	pCurInputState = &ES;
	memset (pCurInputState, 0, sizeof (*pCurInputState));

	TalkingFinished = FALSE;
#ifdef __ATARI__
	log_hold (1);	/* (stage 51) the conversation's lines: one write */
#endif

	ES.InputFunc = DoCommunication; AP_NAME (DoCommunication);
#ifdef __ATARI__
	PlayerFont = ste_PlayerFont ? ste_PlayerFont : LoadFont (PLAYER_FONT);
#else
	PlayerFont = LoadFont (PLAYER_FONT);
#endif

	CT ("Hail begins"); ste_ct_fr = 0;
	CommData.AlienFrame = CaptureDrawable (
			LoadGraphic (CommData.AlienFrameRes));
	CT ("frames");
	CommData.AlienFont = LoadFont (CommData.AlienFontRes);
	CT ("font");
	CommData.AlienColorMap = CaptureColorMap (
			LoadColorMap (CommData.AlienColorMapRes));
	CT ("colormap");
	if ((CommData.AlienSongFlags & LDASF_USE_ALTERNATE)
			&& CommData.AlienAltSongRes)
		SongRef = LoadMusic (CommData.AlienAltSongRes);
	if (SongRef)
		CommData.AlienSong = SongRef;
	else
		CommData.AlienSong = LoadMusic (CommData.AlienSongRes);

	CT ("song");
	CommData.ConversationPhrases = CaptureStringTable (
			LoadStringTable (CommData.ConversationPhrasesRes));

	CT ("phrases");
	SubtitleText.baseline = CommData.AlienTextBaseline;
	SubtitleText.align = CommData.AlienTextAlign;


	// init subtitle cache context
	TextCacheContext = CreateContext ("TextCacheContext");
#ifdef __ATARI__
	TextCacheFrame = CaptureDrawable (
			CreateDrawable (WANT_PIXMAP, SIS_SCREEN_WIDTH + STE_TC_XO,
			ALIEN_TEXT_H, 1));
	SetContext (TextCacheContext);
	SetContextFGFrame (TextCacheFrame);
	SetContextOrigin (MAKE_POINT (STE_TC_XO, 0));
#else
	TextCacheFrame = CaptureDrawable (
			CreateDrawable (WANT_PIXMAP, SIS_SCREEN_WIDTH,
			ALIEN_TEXT_H, 1));
	SetContext (TextCacheContext);
	SetContextFGFrame (TextCacheFrame);
#endif
	TextBack = BUILD_COLOR (MAKE_RGB15 (0x00, 0x00, 0x10), 0x00);
			// Color key for the background.
	SetContextBackGroundColor (TextBack);
	ClearDrawable ();
	SetFrameTransparentColor (TextCacheFrame, TextBack);
#ifdef __ATARI__
	{	/* (stage 47) agfx.c pkr_c: its masked version by rows */
		extern void atari_pkey_rows (FRAME);
		atari_pkey_rows (TextCacheFrame);
		memset (ste_pg, 0, sizeof ste_pg);
		ste_pg_cur = 0;
		ste_pg_fail = 0;
		ste_pg_hit = ste_pg_part = ste_pg_miss = 0;
		ste_pg[0].f = TextCacheFrame;
		ste_pg[0].cx = TextCacheContext;
	}
#ifdef STE_TALKCHK
	{
		extern CONTEXT SpaceContext;
		CONTEXT cur = SetContext (TextCacheContext);
		ste_talkchk ();
		SetContext (cur);
	}
#endif
#endif

	CT ("text cache");
	ES.phrase_buf[0] = '\0';

	SetContext (SpaceContext);
	OldFont = SetContextFont (PlayerFont);

	{
		RECT r;

		AnimContext = CreateContext ("AnimContext");
		SetContext (AnimContext);
		SetContextFGFrame (Screen);
		GetFrameRect (CommData.AlienFrame, &r);
		r.extent.width = SIS_SCREEN_WIDTH;
		CommWndRect.extent = r.extent;
		
		SetTransitionSource (NULL);
		BatchGraphics ();
#ifdef __ATARI__
		{	/* (stage 87) its module read while the panel is drawn */
			extern void atari_music_ahead (MUSIC_REF);
			atari_music_ahead (CommData.AlienSong);
		}
#endif
		if (LOBYTE (GLOBAL (CurrentActivity)) == WON_LAST_BATTLE)
		{
			r.corner = CommWndRect.corner;
			SetContextClipRect (&r);
		}
		else
		{
			r.corner.x = SIS_ORG_X;
			r.corner.y = SIS_ORG_Y;
			SetContextClipRect (&r);
			CommWndRect.corner = r.corner;

			DrawSISFrame ();
			// TODO: find a better way to do this, perhaps set the titles
			// forward from callers.
			if (GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) == (BYTE)~0
					&& GET_GAME_STATE (STARBASE_AVAILABLE))
			{	// Talking to allied Starbase
				DrawSISMessage (GAME_STRING (STARBASE_STRING_BASE + 1));
						// "Starbase Commander"
				DrawSISTitle (GAME_STRING (STARBASE_STRING_BASE + 0));
						// "Starbase"
			}
			else
			{	// Default titles: star name + planet name
				DrawSISMessage (NULL);
				DrawSISTitle (GLOBAL_SIS (PlanetName));
			}
		}

		CT ("SIS frame");
	DrawSISComWindow ();
	}
#ifdef __ATARI__
	{	/* stage 12: the alien window in raster bands (agfx.c) */
		extern void atari_comm_begin (const char *res, Color f, Color b,
				int wx, int wy, int ww);
		extern void atari_view60_push (int);
		/* (stage 40) 60 Hz: the subtitles to the responses' last line
		 * (agfx.h V60_COMM), before the bands are made */
		atari_view60_push (10);
		atari_comm_begin (CommData.AlienFrameRes, CommData.AlienTextFColor,
				CommData.AlienTextBColor, CommWndRect.corner.x,
				CommWndRect.corner.y, CommWndRect.extent.width);
		{	/* (stage 74) its tune held whole if it fits (asnd_dma.c) */
			extern void asnd_hold_tunes (int);
			asnd_hold_tunes (1);
		}
	}
#endif


	CT ("comm_begin");
#ifdef __ATARI__
	{ extern void asnd_poll (void); asnd_poll (); }	/* (stage 87: its next) */
#endif
	LastActivity |= CHECK_LOAD; /* prevent spurious input */
	(*CommData.init_encounter_func) ();
	CT ("init_encounter");
	DoInput (&ES, FALSE);
	CT ("talk over");
	if (!(GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD)))
		(*CommData.post_encounter_func) ();
	(*CommData.uninit_encounter_func) ();
	CT ("post / uninit");

#ifdef __ATARI__
	/* (stage 39) the bands' window black with "Communications
	 * terminated" in red, before the plain palette takes the screen */
	if (!(GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD)))
		ste_comm_black (LOBYTE (GLOBAL (CurrentActivity))
				== WON_LAST_BATTLE ? NULL	/* (the ending: black only) */
				: "Communications terminated", PlayerFont);
#endif
	CT ("black");
	SetContext (SpaceContext);
	SetContextFont (OldFont);
#ifdef __ATARI__
	{
		extern void atari_comm_end (void);
		extern void atari_view60_pop (void);
		atari_comm_end ();
		atari_view60_pop ();	/* (stage 40) the window is black, bands off */
		{ extern void asnd_spk_close (void); asnd_spk_close (); }
		{ extern void asnd_hold_tunes (int); asnd_hold_tunes (0); }
	}
#endif

	CT ("comm_end");
	DestroyStringTable (ReleaseStringTable (CommData.ConversationPhrases));
	DestroyMusic (CommData.AlienSong);
	DestroyColorMap (ReleaseColorMap (CommData.AlienColorMap));
	DestroyFont (CommData.AlienFont);
	DestroyDrawable (ReleaseDrawable (CommData.AlienFrame));

#ifdef STE_TALKCHK
	ste_wincrc (0);
#endif
	DestroyContext (TextCacheContext);
#ifdef __ATARI__
	{	/* (stage 86) the spare page's */
		STE_PAGE *g = &ste_pg[ste_pg_cur ^ 1];
		if (g->cx)
			DestroyContext (g->cx);
		if (g->f)
			DestroyDrawable (ReleaseDrawable (g->f));
		log_add (log_Info, "comm: subtitle pages ready ahead %ld, partly %ld,"
				" drawn at once %ld", ste_pg_hit, ste_pg_part, ste_pg_miss);
		memset (ste_pg, 0, sizeof ste_pg);
	}
#endif
#ifdef __ATARI__
	{
		extern void atari_pkey_rows (FRAME);
		atari_pkey_rows (NULL);
	}
#endif
	DestroyDrawable (ReleaseDrawable (TextCacheFrame));

#ifdef __ATARI__
	if (PlayerFont != ste_PlayerFont)
#endif
	DestroyFont (PlayerFont);

	CT ("destroyed");
	// Some support code tests either of these to see if the
	// game is currently in comm or encounter
	CommData.ConversationPhrasesRes = 0;
	CommData.ConversationPhrases = 0;
	pCurInputState = 0;
#ifdef __ATARI__
	{	/* heap after each conversation (MEMMAP.TST: who holds it) -
		 * the free heap shrank from one Hayes visit to the next */
		extern void atari_heap_log (const char *);
		extern void atari_heap_map (const char *);
		extern int atari_flag_present (const char *);
		atari_heap_log ("comm end");
		if (atari_flag_present ("MEMMAP.TST"))
			atari_heap_map ("comm end");
		log_hold (0);
	}
#endif
}

void
SetCommIntroMode (CommIntroMode newMode, TimeCount howLong)
{
	curIntroMode = newMode;
	fadeTime = howLong;
}

COUNT
InitCommunication (CONVERSATION which_comm)
{
	COUNT status;
	LOCDATA *LocDataPtr;

#ifdef DEBUG
	if (disableInteractivity)
		return 0;
#endif
	CT ("0");

	if (LastActivity & CHECK_LOAD)
	{
		LastActivity &= ~CHECK_LOAD;
		if (which_comm != COMMANDER_CONVERSATION)
		{
			if (LOBYTE (LastActivity) == 0)
			{
				DrawSISFrame ();
			}
			else
			{
				ClearSISRect (DRAW_SIS_DISPLAY);
				RepairSISBorder ();
			}
			DrawSISMessage (NULL);
			if (inHQSpace ())
				DrawHyperCoords (GLOBAL (ShipStamp.origin));
			else if (GLOBAL (ip_planet) == 0)
				DrawHyperCoords (CurStarDescPtr->star_pt);
			else
				DrawSISTitle (GLOBAL_SIS (PlanetName));
		}
	}


	if (which_comm == URQUAN_DRONE_CONVERSATION)
	{
		status = URQUAN_DRONE_SHIP;
		which_comm = URQUAN_CONVERSATION;
	}
	else
	{
#ifdef STE_TALKCHK
		{	/* (no session meets the rebels, the Spathi's Safe Ones) */
			extern int atari_flag_present (const char *);
			if (which_comm == SPATHI_CONVERSATION
					&& atari_flag_present ("SAFEONE.TST"))
				SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA,
						GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) | (1 << 7));
			if (which_comm == YEHAT_CONVERSATION
					&& atari_flag_present ("REBEL.TST"))
				which_comm = YEHAT_REBEL_CONVERSATION;
		}
#endif
		if (which_comm == YEHAT_REBEL_CONVERSATION)
		{
			status = YEHAT_REBEL_SHIP;
			which_comm = YEHAT_CONVERSATION;
		}
		else
		{
			COUNT commToShip[] = {
				RACE_SHIP_FOR_COMM
			};
			status = commToShip[which_comm];
			if (status >= YEHAT_REBEL_SHIP) {
				/* conversation exception, set to self */
				status = HUMAN_SHIP;
			}
		}
		StartSphereTracking (status);

		if (which_comm == ORZ_CONVERSATION
				|| (which_comm == TALKING_PET_CONVERSATION
				&& (!GET_GAME_STATE (TALKING_PET_ON_SHIP)
				|| LOBYTE (GLOBAL (CurrentActivity)) == IN_LAST_BATTLE))
				|| (which_comm != CHMMR_CONVERSATION
				&& which_comm != SYREEN_CONVERSATION
				))//&& CheckAlliance (status) == BAD_GUY))
			BuildBattle (NPC_PLAYER_NUM);
	}

	CT ("battle built");
	LocDataPtr = init_race (
			status != YEHAT_REBEL_SHIP ? which_comm :
			YEHAT_REBEL_CONVERSATION);
	if (LocDataPtr)
	{	// We make a copy here
		CommData = *LocDataPtr;
	}

	CT ("init_race");
	if (GET_GAME_STATE (BATTLE_SEGUE) == 0)
	{
		// Not offered the chance to attack.
		status = HAIL;
	}
	else if ((status = InitEncounter ()) == HAIL && LocDataPtr)
	{
		// The player chose to talk.
		SET_GAME_STATE (BATTLE_SEGUE, 0);
	}
	else
	{
		// The player chose to attack.
		status = ATTACK;
		SET_GAME_STATE (BATTLE_SEGUE, 1);
	}

	if (status == HAIL)
	{
		HailAlien ();
	}
	else if (LocDataPtr)
	{	// only when comm initied successfully
		if (!(GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD)))
			(*CommData.post_encounter_func) (); // process states

		(*CommData.uninit_encounter_func) (); // cleanup
	}

	status = 0;
	if (!(GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD)))
	{
		// The Sa-Matra battle is skipped when Cyborg is enabled.
		// Most likely because the Cyborg is too dumb to know what
		// to do in this battle.
		if (LOBYTE (GLOBAL (CurrentActivity)) == IN_LAST_BATTLE
				&& (GLOBAL (glob_flags) & CYBORG_ENABLED))
			ReinitQueue (&GLOBAL (npc_built_ship_q));

		// Clear the location flags
		SET_GAME_STATE (GLOBAL_FLAGS_AND_DATA, 0);
		status = (GET_GAME_STATE (BATTLE_SEGUE)
				&& GetHeadLink (&GLOBAL (npc_built_ship_q)));
		if (status)
		{
			// Start combat
#ifdef __ATARI__
			{	/* (stage 86) kept through the talk (solarsys.c) */
				extern int ste_ip_release (void);
				ste_ip_release ();
			}
#endif
			BuildBattle (RPG_PLAYER_NUM);
			EncounterBattle ();
		}
		else
		{
			SET_GAME_STATE (BATTLE_SEGUE, 0);
		}
	}

	CT ("InitComm status");
	UninitEncounter ();
	CT ("UninitEncounter"); CT (0);
	return (status);
}

void
RaceCommunication (void)
{
	COUNT i, status;
	HSHIPFRAG hStarShip;
	SHIP_FRAGMENT *FragPtr;
	HENCOUNTER hEncounter = 0;
	CONVERSATION RaceComm[] =
	{
		RACE_COMMUNICATION
	};

	if (LOBYTE (GLOBAL (CurrentActivity)) == IN_LAST_BATTLE)
	{
		/* Going into talking pet conversation */
		ReinitQueue (&GLOBAL (npc_built_ship_q));
		CloneShipFragment (SAMATRA_SHIP, &GLOBAL (npc_built_ship_q), 0);
		InitCommunication (TALKING_PET_CONVERSATION);
		if (!(GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD))
				&& GLOBAL_SIS (CrewEnlisted) != (COUNT)~0)
		{
			GLOBAL (CurrentActivity) = WON_LAST_BATTLE;
		}
		return;
	}
	else if (NextActivity & CHECK_LOAD)
	{
		BYTE ec;

		ec = GET_GAME_STATE (ESCAPE_COUNTER);

		if (GET_GAME_STATE (FOUND_PLUTO_SPATHI) == 1)
			InitCommunication (SPATHI_CONVERSATION);
		else if (GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) == 0)
			InitCommunication (TALKING_PET_CONVERSATION);
		else if (GET_GAME_STATE (GLOBAL_FLAGS_AND_DATA) &
				((1 << 4) | (1 << 5)))
			// Communicate with the Ilwrath using a Hyperwave Broadcaster.
			InitCommunication (ILWRATH_CONVERSATION);
		else
			InitCommunication (CHMMR_CONVERSATION);
		if (GLOBAL_SIS (CrewEnlisted) != (COUNT)~0)
		{
			NextActivity = GLOBAL (CurrentActivity) & ~START_ENCOUNTER;
			if (LOBYTE (NextActivity) == IN_INTERPLANETARY)
				NextActivity |= START_INTERPLANETARY;
			GLOBAL (CurrentActivity) |= CHECK_LOAD; /* fake a load game */
		}

		SET_GAME_STATE (ESCAPE_COUNTER, ec);
		return;
	}
	else if (inHQSpace ())
	{
		ReinitQueue (&GLOBAL (npc_built_ship_q));
		if (GET_GAME_STATE (ARILOU_SPACE_SIDE) >= 2)
		{
			InitCommunication (ARILOU_CONVERSATION);
			return;
		}
		else
		{
			/* Encounter with a black globe in HS, prepare enemy ship list */
			ENCOUNTER *EncounterPtr;

			// The encounter globe that the flagship collided with is moved
			// to the head of the queue in hyper.c:cleanup_hyperspace()
			hEncounter = GetHeadEncounter ();
			LockEncounter (hEncounter, &EncounterPtr);

			for (i = 0; i < EncounterPtr->num_ships; ++i)
			{
				CloneShipFragment (EncounterPtr->race_id,
						&GLOBAL (npc_built_ship_q),
						EncounterPtr->ShipList[i].crew_level);
			}

			// XXX: Bug: CurStarDescPtr was abused to point within
			//    an ENCOUNTER struct, which is immediately unlocked
			//CurStarDescPtr = (STAR_DESC*)&EncounterPtr->SD;
			UnlockEncounter (hEncounter);
		}
	}

	// First ship in the npc queue defines which alien race
	// the player will be talking to
	hStarShip = GetHeadLink (&GLOBAL (npc_built_ship_q));
	FragPtr = LockShipFrag (&GLOBAL (npc_built_ship_q), hStarShip);
	i = FragPtr->race_id;
	UnlockShipFrag (&GLOBAL (npc_built_ship_q), hStarShip);

	status = InitCommunication (RaceComm[i]);

	if (GLOBAL (CurrentActivity) & (CHECK_ABORT | CHECK_LOAD))
		return;

	if (i == CHMMR_SHIP)
		ReinitQueue (&GLOBAL (npc_built_ship_q));

	if (LOBYTE (GLOBAL (CurrentActivity)) == IN_INTERPLANETARY)
	{
		/* if used destruct code in interplanetary */
		if (i == SLYLANDRO_SHIP && status == 0)
			ReinitQueue (&GLOBAL (npc_built_ship_q));
	}
	else if (hEncounter)
	{
		/* Update HSpace encounter info, ships lefts, etc. */
		BYTE i, NumShips;
		ENCOUNTER *EncounterPtr;

		LockEncounter (hEncounter, &EncounterPtr);

		NumShips = CountLinks (&GLOBAL (npc_built_ship_q));
		EncounterPtr->num_ships = NumShips;
		EncounterPtr->flags |= ENCOUNTER_REFORMING;
		if (status == 0)
			EncounterPtr->flags |= ONE_SHOT_ENCOUNTER;

		for (i = 0; i < NumShips; ++i)
		{
			HSHIPFRAG hStarShip;
			SHIP_FRAGMENT *FragPtr;
			BRIEF_SHIP_INFO *BSIPtr;

			hStarShip = GetStarShipFromIndex (&GLOBAL (npc_built_ship_q), i);
			FragPtr = LockShipFrag (&GLOBAL (npc_built_ship_q), hStarShip);
			BSIPtr = &EncounterPtr->ShipList[i];
			BSIPtr->race_id = FragPtr->race_id;
			BSIPtr->crew_level = FragPtr->crew_level;
			BSIPtr->max_crew = FragPtr->max_crew;
			BSIPtr->max_energy = FragPtr->max_energy;
			UnlockShipFrag (&GLOBAL (npc_built_ship_q), hStarShip);
		}
		
		UnlockEncounter (hEncounter);
		ReinitQueue (&GLOBAL (npc_built_ship_q));
	}
}

#ifdef __ATARI__
/* (stage 52) cargo.c: the status panel beside the window drew something
 * new (the cargo display of a mineral / bio sale). pens: it opened (wish:
 * its own colours, the most needed first) - if
 * the bands keep more pens for it (agfx.c atari_comm_panel_pens), the
 * alien whole again, converted for the new pens, and the subtitle over
 * it, then the new band colours (atari_comm_rescan_done). Every time: the
 * panel's pixels in pens a band does not keep to the nearest kept one
 * (screen rows y0 to y1 - 1 when not pens; -1, -1: all). */
void __attribute__ ((optimize ("Os")))	/* (stage 52: size) */
ste_comm_panel_drawn (int pens, const Color *wish, int nwish, int y0,
		int y1)
{
	extern int atari_comm_panel_pens (const Color *wish, int nwish);
	extern void atari_comm_panel_fix (int y0, int y1);
	extern void atari_comm_rescan_done (void);
	extern void ste_DrawAlienBand (COORD yofs);
	extern int atari_comm_sale_on (void);
	extern void atari_comm_sale_dark (void);
	extern void atari_comm_sale_end (void);
	CONTEXT OldContext;
	int sale;
	if (!pens)
	{
		atari_comm_panel_fix (y0, y1);
		return;
	}
	/* (stage 54) after ste_comm_sale_black / _text: the window was made
	 * black - drawn again whether the pens grew or not */
	sale = atari_comm_sale_on ();
	if (!atari_comm_panel_pens (wish, nwish) && !sale)
	{
		atari_comm_panel_fix (-1, -1);
		return;
	}
	atari_comm_sale_dark ();
	OldContext = SetContext (AnimContext);
	BatchGraphics ();
	ste_DrawAlienBand (0);
	RedrawSubtitles ();
	UnbatchGraphics ();
	SetContext (OldContext);
	atari_comm_panel_fix (-1, -1);
	if (sale)
		atari_comm_sale_end ();
	else
		atari_comm_rescan_done ();
}

/* (stage 54) a sale's start: every band black before the cargo display
 * is drawn (cargo.c DrawCargoStrings), 1 if so */
int
ste_comm_sale_black (void)
{
	extern int atari_comm_sale_black (void);
	return atari_comm_sale_black ();
}

/* ... and once it is drawn: the window black with msg at its centre in a
 * pen the panel does not use on the message's lines (shown by itself
 * while the pens are counted; ste_comm_panel_drawn draws the alien again) */
const char *ste_sale_msg;	/* (melnorm.c: its own words) */

void __attribute__ ((optimize ("Os")))
ste_comm_sale_text (void)
{
	extern int atari_comm_sale_on (void);
	extern int atari_comm_sale_pen (int ty0, int ty1, Color *c);
	extern void atari_comm_sale_show (int p, int ty0, int ty1);
	CONTEXT ctx, old;
	RECT r = CommWndRect, tr;
	TEXT t;
	Color c;
	int p, y0, y1;
	if (!atari_comm_sale_on ())
		return;
	ctx = CreateContext ("CommSaleContext");
	old = SetContext (ctx);
	SetContextFGFrame (Screen);
	SetContextClipRect (&r);
	r.corner.x = r.corner.y = 0;
	SetContextForeGroundColor (BLACK_COLOR);
	DrawFilledRectangle (&r);
	SetContextFont (ste_PlayerFont);
	t.baseline.x = r.extent.width >> 1;
	t.baseline.y = (r.extent.height >> 1) + 3;
	t.align = ALIGN_CENTER;
	t.pStr = ste_sale_msg ? ste_sale_msg : "Preparing to offload minerals";
	t.CharCount = (COUNT)~0;
	TextRect (&t, &tr, NULL);
	y0 = CommWndRect.corner.y + tr.corner.y - 1;
	y1 = y0 + tr.extent.height + 2;
	p = atari_comm_sale_pen (y0, y1, &c);
	if (p >= 0)
	{
		SetContextForeGroundColor (c);
		font_DrawText (&t);
	}
	FlushGraphics ();
	SetContext (old);
	DestroyContext (ctx);
	atari_comm_sale_show (p, y0, y1);
}
#endif

static void
RedrawSubtitles (void)
{
	TEXT t;

	if (!optSubtitles)
		return;

	if (SubtitleText.pStr)
	{
		t = SubtitleText;
		add_text (1, &t);
	}
}

static void
ClearSubtitles (void)
{
	clear_subtitles = TRUE;
	last_subtitle = NULL;
#ifdef __ATARI__
	ste_pg[0].st = ste_pg[1].st = 0;	/* (the texts may be freed) */
#endif
	SubtitleText.pStr = NULL;
	SubtitleText.CharCount = 0;
}

static void
CheckSubtitles (void)
{
	const UNICODE *pStr;
	POINT baseline;
	TEXT_ALIGN align;

	pStr = GetTrackSubtitle ();
	baseline = CommData.AlienTextBaseline;
	align = CommData.AlienTextAlign;

	if (pStr != SubtitleText.pStr ||
			SubtitleText.baseline.x != baseline.x ||
			SubtitleText.baseline.y != baseline.y ||
			SubtitleText.align != align)
	{	// Subtitles changed
		clear_subtitles = TRUE;
		// Baseline may be updated by the ZFP
		SubtitleText.baseline = baseline;
		SubtitleText.align = align;
		// Make a note in the logs if the update was multiframe
		if (SubtitleText.pStr == pStr)
		{
			log_add (log_Warning, "Dialog text and location changed out of sync");
		}

		SubtitleText.pStr = pStr;
		// may have been cleared too
		if (pStr)
			SubtitleText.CharCount = (COUNT)~0;
		else
			SubtitleText.CharCount = 0;
	}
}

void
EnableTalkingAnim (BOOLEAN enable)
{
	if (enable)
		CommData.AlienTalkDesc.AnimFlags &= ~PAUSE_TALKING;
	else
		CommData.AlienTalkDesc.AnimFlags |= PAUSE_TALKING;
}
