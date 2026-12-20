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

#include "gfxintrn.h"
#include "tfb_prim.h"
#include "libs/log.h"
#ifdef __ATARI__
extern void atari_sync_scissor (void);
extern int atari_probe;
extern void atari_probe_note (unsigned long v, int y0, int y1);
extern int atari_text_begin (TFB_Image *backing, DrawMode mode, int y);
extern int atari_text_begin_on (TFB_Canvas target, TFB_Image *backing,
		DrawMode mode, int y);
/* (stage 47) 1: a trace pass (keep its TextRect), 2: the text pass after
 * it (use it); NOTRMEMO.TST: TextRect both times */
static int atari_tr_memo, atari_tr_have;
int atari_notrmemo;
extern void atari_text_char_trace (TFB_Char *fc, TFB_Image *backing, int x,
		int y, DrawMode mode);
extern int atari_text_trace;
int atari_notrace;	/* NOTRACE.TST: traced text in five passes (the PC) */
extern void atari_text_char (TFB_Char *fc, TFB_Image *backing, int x, int y,
		DrawMode mode);
/* plain ASCII without the UTF-8 decoder's call */
#define ATARI_NEXTCH(p) ((*(const unsigned char *) (p) - 1U < 0x7fU) \
		? (UniChar) *(const unsigned char *) (p)++ : getCharFromString (&(p)))
#else
#define ATARI_NEXTCH(p) getCharFromString (&(p))
#endif

static inline TFB_Char *getCharFrame (FONT_DESC *fontPtr, UniChar ch);


FONT
SetContextFont (FONT Font)
{
	FONT LastFont;

	LastFont = _CurFontPtr;
	_CurFontPtr = Font;
	if (ContextActive ())
		SwitchContextFont (Font);

	return (LastFont);
}

BOOLEAN
DestroyFont (FONT FontRef)
{
	if (FontRef == NULL)
		return (FALSE);

	if (_CurFontPtr && _CurFontPtr == FontRef)
		SetContextFont ((FONT)NULL);

	return (FreeFont (FontRef));
}

// XXX: Should be in frame.c (renamed to something decent?)
void
font_DrawText (TEXT *lpText)
{
	RECT ClipRect;
	POINT origin;
	TEXT text;

#ifdef __ATARI__
	if (atari_probe && _CurFramePtr->Type == SCREEN_DRAWABLE)
	{	/* partial menu redraws: note the string, draw nothing */
		const unsigned char *q = (const unsigned char *) lpText->pStr;
		COUNT n = lpText->CharCount;
		Color c = _get_context_fg_color ();
		unsigned long h = ((unsigned long) lpText->baseline.x << 16)
				^ (lpText->baseline.y & 0xffff) ^ ((long) lpText->align << 30);
		if (!GetContextValidRect (NULL, &origin))
			return;
		/* (stage 45) and where the context is */
		atari_probe_note (((unsigned long) origin.x << 16)
				^ (origin.y & 0xffff), 0, 0);
		atari_probe_note (h, 0, 0);
		atari_probe_note (((unsigned long) c.r << 16) | (c.g << 8) | c.b, 0, 0);
		atari_probe_note ((unsigned long) _CurFontPtr
				^ (unsigned long) _pCurContext->FontEffect, 0, 0);
		for (h = 0; q && n && *q; n--, q++)
			h = ((h << 5) | (h >> 27)) ^ *q;
		{	/* the rows this font's glyphs can reach around a baseline */
			static struct { FONT f; short asc, desc; } span[4];
			static int span_next;
			int k;
			for (k = 0; k < 4; k++)
				if (span[k].f == _CurFontPtr)
					break;
			if (k == 4 && _CurFontPtr)
			{
				FONT_PAGE *pg;
				int asc = 0, desc = 0;
				COUNT ci;
				for (pg = _CurFontPtr->fontPages; pg; pg = pg->next)
					for (ci = 0; ci < pg->numChars; ci++)
					{
						const TFB_Char *fc = &pg->charDesc[ci];
						if (!fc->data)
							continue;
						if (fc->HotSpot.y > asc)
							asc = fc->HotSpot.y;
						if (fc->extent.height - fc->HotSpot.y > desc)
							desc = fc->extent.height - fc->HotSpot.y;
					}
				k = span_next;
				span_next = (span_next + 1) & 3;
				span[k].f = _CurFontPtr;
				span[k].asc = asc;
				span[k].desc = desc;
			}
			if (k < 4)
				atari_probe_note (h, lpText->baseline.y + origin.y
						- span[k].asc, lpText->baseline.y + origin.y
						+ span[k].desc);
		}
		return;
	}
#endif
	FixContextFontEffect ();
	if (!GraphicsSystemActive () || !GetContextValidRect (NULL, &origin))
		return;

	// TextRect() clobbers TEXT.CharCount so we have to make a copy
	text = *lpText;
#ifdef __ATARI__
	{	/* (stage 47) font_DrawTracedText's second pass: the same string
		 * as its trace pass, whose TextRect is kept */
		static RECT m_rect;
		static COUNT m_count;
		if (atari_tr_memo == 2 && atari_tr_have)
		{
			text.CharCount = m_count;
			ClipRect = m_rect;
		}
		else
		{
			if (!TextRect (&text, &ClipRect, NULL))
				return;
			m_rect = ClipRect;
			m_count = text.CharCount;
			atari_tr_have = atari_tr_memo == 1;
		}
	}
#else
	if (!TextRect (&text, &ClipRect, NULL))
		return;
#endif
	// ClipRect is relative to origin
	_text_blt (&ClipRect, &text, origin);
}

/* Draw the stroke by drawing the same text in the
 * background color one pixel shifted to all 4 directions.
 */
void
font_DrawTracedText (TEXT *pText, Color text, Color trace)
{
	// Preserve current foreground color for full correctness
	Color oldfg = SetContextForeGroundColor (trace);
#ifdef __ATARI__
	if (!atari_notrace)
	{	/* (stage 19) the four trace passes as one: each glyph's four
		 * copies in a single mask (_text_blt, atari_text_char_trace) */
		extern unsigned short *atari_tl_keep;
		extern int atari_tl_pass;
		unsigned short keep[(40 + 2) * 22];
		atari_text_trace = 1;
		atari_tr_memo = !atari_notrmemo;
		atari_tr_have = 0;
		atari_tl_keep = keep;	/* (stage 48) both passes' string mask */
		atari_tl_pass = 1;
		font_DrawText (pText);
		atari_text_trace = 0;
		SetContextForeGroundColor (text);
		if (atari_tr_memo)
			atari_tr_memo = 2;
		atari_tl_pass = 2;
		font_DrawText (pText);
		atari_tl_pass = 0;
		atari_tl_keep = NULL;
		atari_tr_memo = 0;
		SetContextForeGroundColor (oldfg);
		return;
	}
#endif
	pText->baseline.x--;
	font_DrawText (pText);
	pText->baseline.x += 2;
	font_DrawText (pText);
	pText->baseline.x--;
	pText->baseline.y--;
	font_DrawText (pText);
	pText->baseline.y += 2;
	font_DrawText (pText);
	pText->baseline.y--;
	SetContextForeGroundColor (text);
	font_DrawText (pText);
	SetContextForeGroundColor (oldfg);
}

BOOLEAN
GetContextFontLeading (SIZE *pheight)
{
	if (_CurFontPtr != 0)
	{
		*pheight = (SIZE)_CurFontPtr->Leading;
		return (TRUE);
	}

	*pheight = 0;
	return (FALSE);
}

BOOLEAN
GetContextFontLeadingWidth (SIZE *pwidth)
{
	if (_CurFontPtr != 0)
	{
		*pwidth = (SIZE)_CurFontPtr->LeadingWidth;
		return (TRUE);
	}

	*pwidth = 0;
	return (FALSE);
}

BOOLEAN
TextRect (TEXT *lpText, RECT *pRect, BYTE *pdelta)
{
	BYTE char_delta_array[MAX_DELTAS];
	FONT FontPtr;

	FontPtr = _CurFontPtr;
	if (FontPtr != 0 && lpText->CharCount != 0)
	{
		COORD top_y, bot_y;
		SIZE width;
		UniChar next_ch = 0;
		const char *pStr;
		COUNT num_chars;
	
		num_chars = lpText->CharCount;
		/* At this point lpText->CharCount contains the *maximum* number of
		 * characters that lpText->pStr may contain.
		 * After the while loop below, it will contain the actual number.
		 */
		if (pdelta == 0)
		{
			pdelta = char_delta_array;
			if (num_chars > MAX_DELTAS)
			{
				num_chars = MAX_DELTAS;
				lpText->CharCount = MAX_DELTAS;
			}
		}

		top_y = 0;
		bot_y = 0;
		width = 0;
		pStr = lpText->pStr;
		if (num_chars > 0)
		{
			next_ch = ATARI_NEXTCH (pStr);
			if (next_ch == '\0')
				num_chars = 0;
		}
#ifdef __ATARI__
		{	/* (stage 79) the ASCII steps in agame.s atextrect_run (the
			 * same state in and out; NOATR.TST: not) */
			extern int atari_noatr;
			extern void atextrect_run (void *);
			if (!atari_noatr && num_chars)
			{
				struct {
					const char *p;
					unsigned long next, n;
					short w, top, bot, pad;
					BYTE *pd;
					const TFB_Char *cd;
					unsigned long first, num;
					COUNT *cc;
				} R;
				FONT_PAGE *pg = FontPtr->fontPages;
				while (pg && pg->pageStart != 0)
					pg = pg->next;
				R.p = pStr;
				R.next = next_ch;
				R.n = num_chars;
				R.w = width;
				R.top = top_y;
				R.bot = bot_y;
				R.pd = pdelta;
				R.cd = pg ? pg->charDesc : NULL;
				R.first = pg ? pg->firstChar : 0;
				R.num = pg ? pg->numChars : 0;
				R.cc = &lpText->CharCount;
				atextrect_run (&R);
				pStr = R.p;
				next_ch = (UniChar) R.next;
				num_chars = (COUNT) R.n;
				width = R.w;
				top_y = R.top;
				bot_y = R.bot;
				pdelta = R.pd;
			}
		}
#endif
		while (num_chars--)
		{
			UniChar ch;
			SIZE last_width;
			TFB_Char *charFrame;

			last_width = width;

			ch = next_ch;
			if (num_chars > 0)
			{
				next_ch = ATARI_NEXTCH (pStr);
				if (next_ch == '\0')
				{
					lpText->CharCount -= num_chars;
					num_chars = 0;
				}
			}

			charFrame = getCharFrame (FontPtr, ch);
			if (charFrame != NULL && charFrame->disp.width)
			{
				COORD y;

				y = -charFrame->HotSpot.y;
				if (y < top_y)
					top_y = y;
				y += charFrame->disp.height;
				if (y > bot_y)
					bot_y = y;

				width += charFrame->disp.width;
#if 0
				if (num_chars && next_ch < (UNICODE) MAX_CHARS
						&& !(FontPtr->KernTab[ch]
						& (FontPtr->KernTab[next_ch] >> 2)))
					width -= FontPtr->KernAmount;
#endif
			}

			*pdelta++ = (BYTE)(width - last_width);
		}

		if (width > 0 && (bot_y -= top_y) > 0)
		{
			/* subtract off default character spacing */
			if (pdelta[-1] > 0)
			{
				--pdelta[-1];
				--width;
			}

			if (lpText->align == ALIGN_LEFT)
				pRect->corner.x = 0;
			else if (lpText->align == ALIGN_CENTER)
				pRect->corner.x = -(width >> 1);
			else
				pRect->corner.x = -width;
			pRect->corner.y = top_y;
			pRect->extent.width = width;
			pRect->extent.height = bot_y;

			pRect->corner.x += lpText->baseline.x;
			pRect->corner.y += lpText->baseline.y;

			return (TRUE);
		}
	}

	pRect->corner = lpText->baseline;
	pRect->extent.width = 0;
	pRect->extent.height = 0;

	return (FALSE);
}

void
_text_blt (RECT *pClipRect, TEXT *TextPtr, POINT ctxOrigin)
{
	FONT FontPtr;
	COUNT num_chars;
	UniChar next_ch;
	const char *pStr;
	POINT origin;
	TFB_Image *backing;
	DrawMode mode = _get_context_draw_mode ();

	FontPtr = _CurFontPtr;
	if (FontPtr == NULL)
		return;
	backing = _get_context_font_backing ();
	if (!backing)
		return;
	
	origin.x = pClipRect->corner.x;
	origin.y = TextPtr->baseline.y;
	num_chars = TextPtr->CharCount;
	if (num_chars == 0)
		return;

	pStr = TextPtr->pStr;

#ifdef __ATARI__
	/* on the screen: one set-up per string, then glyph masks only */
	int atari_fast = 0;
	if (_CurFramePtr->Type == SCREEN_DRAWABLE)
	{
		atari_sync_scissor ();
		{	/* (stage 23) where the string goes: agfx's contrast test */
			extern RECT atari_text_box;
			atari_text_box.corner.x = pClipRect->corner.x + ctxOrigin.x;
			atari_text_box.corner.y = pClipRect->corner.y + ctxOrigin.y;
			atari_text_box.extent = pClipRect->extent;
			{	/* (stage 24) the colour asked for: the backing only
				 * has its pen */
				extern Color atari_text_want;
				atari_text_want = _get_context_fg_color ();
			}
		}
		atari_fast = atari_text_begin (backing, mode,
				origin.y + ctxOrigin.y);
		if (atari_fast == 2)
			return;
	}
	else if (_CurFramePtr->image)
	{	/* (stage 19) an off-screen planar frame: the same way */
		atari_fast = atari_text_begin_on (_CurFramePtr->image->NormalImg,
				backing, mode, origin.y + ctxOrigin.y);
		if (atari_fast == 2)
			return;
		if (atari_fast)
			_CurFramePtr->image->dirty = TRUE;
	}
	/* (stage 48) the fast path's glyphs ORed into one mask, drawn at
	 * the end (agfx.c atari_text_line_*) */
	extern void atari_text_line_begin (unsigned short *, int);
	extern void atari_text_line_end (void);
	unsigned short atari_tlbuf[(40 + 2) * 22];
	if (atari_fast)
	{
		extern int atari_text_line_memo (int);
		atari_text_line_begin (atari_tlbuf, origin.y + ctxOrigin.y);
		if (atari_text_line_memo (origin.y + ctxOrigin.y))
			return;	/* (the trace pass's glyphs, in this pen) */
	}
	if (atari_fast == 1 && !atari_text_trace)
	{	/* (stage 79) the ASCII characters in agame.s atext_run (agfx.c
		 * atari_text_run: when it may); the rest below as before */
		extern int atari_text_run (const unsigned char **, long *,
				short *, int, int, int, const RECT *, const TFB_Char *,
				long, long, TFB_Image *, DrawMode);
		FONT_PAGE *pg = FontPtr->fontPages;
		const unsigned char *p = (const unsigned char *) pStr;
		long n = num_chars;
		short ox = origin.x;
		while (pg && pg->pageStart != 0)
			pg = pg->next;
		if (atari_text_run (&p, &n, &ox, origin.y, ctxOrigin.x, ctxOrigin.y,
				pClipRect, pg ? pg->charDesc : NULL, pg ? (long) pg->firstChar
				: 0, pg ? (long) pg->numChars : 0, backing, mode))
		{
			pStr = (const char *) p;
			num_chars = (COUNT) n;
			origin.x = ox;
			if (!num_chars)
			{
				atari_text_line_end ();
				return;
			}
		}
	}
#endif
	next_ch = ATARI_NEXTCH (pStr);
	if (next_ch == '\0')
		num_chars = 0;
	while (num_chars--)
	{
		UniChar ch;
		TFB_Char* fontChar;

		ch = next_ch;
		if (num_chars > 0)
		{
			next_ch = ATARI_NEXTCH (pStr);
			if (next_ch == '\0')
				num_chars = 0;
		}

		fontChar = getCharFrame (FontPtr, ch);
		if (fontChar != NULL && fontChar->disp.width)
		{
			RECT r;

			r.corner.x = origin.x - fontChar->HotSpot.x;
			r.corner.y = origin.y - fontChar->HotSpot.y;
			r.extent.width = fontChar->disp.width;
			r.extent.height = fontChar->disp.height;
#ifdef __ATARI__
			if (atari_fast)
			{	/* (BoxIntersect's test, inline) */
				int d = r.corner.x - pClipRect->corner.x, n = r.extent.width;
				if (pClipRect->extent.width - d <= n)
					n = pClipRect->extent.width - d;
				if (d < 0)
					n += d;
				if (n > 0)
				{
					d = r.corner.y - pClipRect->corner.y;
					n = r.extent.height;
					if (pClipRect->extent.height - d <= n)
						n = pClipRect->extent.height - d;
					if (d < 0)
						n += d;
					if (n > 0 && atari_text_trace)
						atari_text_char_trace (fontChar, backing,
								origin.x + ctxOrigin.x, origin.y + ctxOrigin.y,
								mode);
					else if (n > 0)
						atari_text_char (fontChar, backing,
								origin.x + ctxOrigin.x, origin.y + ctxOrigin.y,
								mode);
				}
			}
			else if (atari_text_trace)
			{	/* a trace pass without the fast path: the four copies */
				if (BoxIntersect (&r, pClipRect, &r))
				{
					POINT o = origin;
					o.x--;
					TFB_Prim_FontChar (o, fontChar, backing, mode, ctxOrigin);
					o.x += 2;
					TFB_Prim_FontChar (o, fontChar, backing, mode, ctxOrigin);
					o.x--;
					o.y--;
					TFB_Prim_FontChar (o, fontChar, backing, mode, ctxOrigin);
					o.y += 2;
					TFB_Prim_FontChar (o, fontChar, backing, mode, ctxOrigin);
				}
			}
			else
#endif
			if (BoxIntersect (&r, pClipRect, &r))
			{
				TFB_Prim_FontChar (origin, fontChar, backing, mode,
						ctxOrigin);
			}

			origin.x += fontChar->disp.width;
#if 0
			if (num_chars && next_ch < (UNICODE) MAX_CHARS
					&& !(FontPtr->KernTab[ch]
					& (FontPtr->KernTab[next_ch] >> 2)))
				origin.x -= FontPtr->KernAmount;
#endif
		}
	}
#ifdef __ATARI__
	if (atari_fast)
		atari_text_line_end ();
#endif
}

static inline TFB_Char *
getCharFrame (FONT_DESC *fontPtr, UniChar ch)
{
	UniChar pageStart = ch & CHARACTER_PAGE_MASK;
	size_t charIndex;

	FONT_PAGE *page = fontPtr->fontPages;
	for (;;)
	{
		if (page == NULL)
			return NULL;

		if (page->pageStart == pageStart)
			break;

		page = page->next;
	}

	charIndex = ch - page->firstChar;
	if (ch >= page->firstChar && charIndex < page->numChars
			&& page->charDesc[charIndex].data)
	{
		return &page->charDesc[charIndex];
	}
	else
	{
		//log_add (log_Debug, "Character %u not present", (unsigned int) ch);
		return NULL;
	}
}

#ifdef __ATARI__
/* (stage 48) one character's part of TextRect, for comm.c
 * getLineWithinWidth (which measured every line again from its start at
 * each word): -1 no font, 0 no frame (or none wide), 1 dw / ty / by =
 * its advance and its rows from and to the baseline */
int
atari_char_box (UniChar ch, int *dw, int *ty, int *by)
{
	TFB_Char *f;
	if (_CurFontPtr == NULL)
		return -1;
	f = getCharFrame (_CurFontPtr, ch);
	if (f == NULL || !f->disp.width)
		return 0;
	*dw = f->disp.width;
	*ty = -f->HotSpot.y;
	*by = *ty + f->disp.height;
	return 1;
}
#endif
