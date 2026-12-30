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

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "options.h"
#include "port.h"
#include "libs/uio.h"
#include "libs/reslib.h"
		// for _cur_resfile_name
#include "libs/log.h"
#include "libs/memlib.h"
#include "libs/graphics/tfb_draw.h"
#include "libs/graphics/drawable.h"
#include "libs/graphics/font.h"


typedef struct anidata
{
	int transparent_color;
	int colormap_index;
	int hotspot_x;
	int hotspot_y;
} AniData;

extern uio_Repository *repository;
static uio_AutoMount *autoMount[] = { NULL };

static void
process_image (FRAME FramePtr, TFB_Canvas img[], AniData *ani, int cel_ct)
{
	TFB_Image *tfbimg;
	int hx, hy;

	FramePtr->Type = ROM_DRAWABLE;
	FramePtr->Index = cel_ct;

	// handle transparency cases
	if (TFB_DrawCanvas_IsPaletted (img[cel_ct]))
	{	// indexed color image
		if (ani[cel_ct].transparent_color >= 0)
		{
		    TFB_DrawCanvas_SetTransparentIndex (img[cel_ct],
					ani[cel_ct].transparent_color, FALSE);
		}
	}
	else
	{	// special transparency cases for truecolor images
		if (ani[cel_ct].transparent_color == 0)
		{	// make RGB=0,0,0 transparent
			Color color = {0, 0, 0, 0};
		    TFB_DrawCanvas_SetTransparentColor (img[cel_ct], color, FALSE);
		}
	}
	if (ani[cel_ct].transparent_color == -1)
	{	// enforce -1 to mean 'no transparency'
		TFB_DrawCanvas_SetTransparentIndex (img[cel_ct], -1, FALSE);
		// set transparent_color == -2 to use PNG tRNS transparency
#ifdef __ATARI__
		/* (stage 97) the PC's collision test takes index 0 as empty even
		 * where a picture has no transparent index. Of the pictures that
		 * can collide only the Orz marine's two at the near zoom
		 * (turret-big 20 and 21, 3 x 4) have such pixels: two corners,
		 * with which it hit or missed where the PC's did not */
		if (cel_ct == 20 || cel_ct == 21)
		{
			EXTENT e;
			TFB_DrawCanvas_GetExtent (img[cel_ct], &e);
			if (e.width == 3 && e.height == 4)
				TFB_DrawCanvas_SetTransparentIndex (img[cel_ct], 0, FALSE);
		}
#endif
	}
	
	hx = ani[cel_ct].hotspot_x;
	hy = ani[cel_ct].hotspot_y;

	FramePtr->image = TFB_DrawImage_New (img[cel_ct]);

	tfbimg = FramePtr->image;
	tfbimg->colormap_index = ani[cel_ct].colormap_index;
	img[cel_ct] = tfbimg->NormalImg;
	
	FramePtr->HotSpot = MAKE_HOT_SPOT (hx, hy);
	SetFrameBounds (FramePtr, tfbimg->extent.width, tfbimg->extent.height);

#ifdef CLIPDEBUG
	{
		/* for debugging clipping:
		   draws white (or most matching color from palette) pixels to
	       every corner of the image
		 */
		Color color = {0xff, 0xff, 0xff, 0xff};
		RECT r = {{0, 0}, {1, 1}};
		if (tfbimg->extent.width > 2 && tfbimg->extent.height > 2)
		{
			TFB_DrawImage_Rect (&r, color, tfbimg);
			r.corner.x = tfbimg->extent.width - 1;
			TFB_DrawImage_Rect (&r, color, tfbimg);
			r.corner.y = tfbimg->extent.height - 1;
			TFB_DrawImage_Rect (&r, color, tfbimg);
			r.corner.x = 0;
			TFB_DrawImage_Rect (&r, color, tfbimg);
		}
	}
#endif
}

static void
processFontChar (TFB_Char* CharPtr, TFB_Canvas canvas)
{
	BYTE* newdata;
	size_t dpitch;

	TFB_DrawCanvas_GetExtent (canvas, &CharPtr->extent);

	// Currently, each font char has its own separate data
	//  but that can change to common mem area
	dpitch = CharPtr->extent.width;
	newdata = HMalloc (dpitch * CharPtr->extent.height * sizeof (BYTE));
	TFB_DrawCanvas_GetFontCharData (canvas, newdata, dpitch);

	CharPtr->data = newdata;
	CharPtr->pitch = dpitch;
	CharPtr->disp.width = CharPtr->extent.width + 1;
	CharPtr->disp.height = CharPtr->extent.height + 1;
			// XXX: why the +1?
			// I brought it into this function from the only calling
			// function, but I don't know why it was there in the first
			// place.
			// XXX: the +1 appears to be for character and line spacing
			//  text_blt just adds the frame width to move to the next char
	
	{
		// This tunes the font positioning to be about what it should
		// TODO: prolly needs a little tweaking still

		int tune_amount = 0;

		if (CharPtr->extent.height == 8)
			tune_amount = -1;
		else if (CharPtr->extent.height == 9)
			tune_amount = -2;
		else if (CharPtr->extent.height > 9)
			tune_amount = -3;

		CharPtr->HotSpot = MAKE_HOT_SPOT (0,
				CharPtr->extent.height + tune_amount);
	}
}

#ifdef __ATARI__
/* sscanf (l, "%s %d %d %d %d", ...) for .ani lines (sscanf ~14k cycles a
 * frame): a token, then up to four decimal numbers; stops at the first
 * that is not there, leaving it and the rest unchanged, as sscanf does */
/* (stage 43) a class a character: 1 white space (' ', \t-\r), 2 NUL; the
 * loops below test one table byte a character (the C tests were ~90
 * cycles a character: 0.67M cycles of a ship's load, 187 lines) */
static const unsigned char ani_cls[256] = { 2, 0, 0, 0, 0, 0, 0, 0, 0,
		1, 1, 1, 1, 1, [' '] = 1 };
/* (stage 49) the same in assembler (amisc.s aani_scan: ~1/3 of the C's
 * cycles), which also stops at a '\n' (the line is read in place in the
 * .ani text); returns where it stopped. ANISCANC.TST: the C below. */
extern const char *aani_scan (const char *l, char *name, int **v);
static int ani_scan_c = -1, ani_scan_chk;
static void atari_scan_ani_c (const char *l, char *name, int *a, int *b,
		int *c, int *d);
static const char *
atari_scan_ani (const char *l, char *name, int *a, int *b, int *c, int *d)
{
	int *v[4];
	if (ani_scan_c)
	{
		if (ani_scan_c < 0)
		{
			extern int atari_flag_present (const char *);
			ani_scan_c = atari_flag_present ("ANISCANC.TST");
			ani_scan_chk = atari_flag_present ("ANICHK.TST");
			if (ani_scan_c)
				return atari_scan_ani (l, name, a, b, c, d);
		}
		else
		{	/* the C on a copy of the line, as fgets made it */
			char t[1024];
			int k = 0;
			while (k < 1022 && l[k] && l[k] != '\n')
			{
				t[k] = l[k];
				k++;
			}
			t[k] = l[k] == '\n' ? '\n' : 0;
			t[k + 1] = 0;
			atari_scan_ani_c (t, name, a, b, c, d);
			return l + k;	/* (at the '\n' or the end) */
		}
	}
	v[0] = a; v[1] = b; v[2] = c; v[3] = d;
	if (ani_scan_chk)
	{	/* ANICHK.TST: the C too, on a copy, compared */
		static long lines, bad;
		int w[8] = { *a, *b, *c, *d, *a, *b, *c, *d };
		char n1[PATH_MAX], n2[PATH_MAX];
		const char *e1, *e2;
		int *v2[4];
		strcpy (n1, "?");
		strcpy (n2, "?");
		v2[0] = &w[4]; v2[1] = &w[5]; v2[2] = &w[6]; v2[3] = &w[7];
		e1 = aani_scan (l, n1, v);
		ani_scan_c = 1;
		e2 = atari_scan_ani (l, n2, v2[0], v2[1], v2[2], v2[3]);
		ani_scan_c = 0;
		lines++;
		if (e1 != e2 || strcmp (n1, n2) || *a != w[4] || *b != w[5]
				|| *c != w[6] || *d != w[7])
		{
			bad++;
			log_add (log_Info, "ani scan check: %ld of %ld lines DIFFER",
					bad, lines);
		}
		else if (!(lines & 1023))
			log_add (log_Info, "ani scan check: %ld lines, %ld differ",
					lines, bad);
		if (name)
			strcpy (name, n1);
		return e1;
	}
	return aani_scan (l, name, v);
}

static void
atari_scan_ani_c (const char *l, char *name, int *a, int *b, int *c, int *d)
{
	const unsigned char *u = (const unsigned char *) l;
	int *v[4];
	int k;
	v[0] = a; v[1] = b; v[2] = c; v[3] = d;
	while (ani_cls[*u] == 1)
		u++;
	if (!*u)
		return;
	if (name)
	{
		while (!ani_cls[*u])
			*name++ = (char) *u++;
		*name = 0;
	}
	else	/* (stage 33) the frame comes from a bundle: no copy */
		while (!ani_cls[*u])
			u++;
	for (k = 0; k < 4; k++)
	{
		int neg = 0, x;
		unsigned int dg;
		while (ani_cls[*u] == 1)
			u++;
		if (*u == '-' || *u == '+')
			neg = *u++ == '-';
		dg = (unsigned int) *u - '0';
		if (dg > 9)
			return;
		x = 0;
		do
		{
			x = (x << 3) + (x << 1) + (int) dg;
			dg = (unsigned int) *++u - '0';
		} while (dg <= 9);
		*v[k] = neg ? -x : x;
	}
}
#endif

#ifdef __ATARI__
extern int atari_noanib;
int atari_cel_stub_n;	/* the first n frames of the next .ani: stubs */
/* (stage 95) >= 0: only this frame of the next .ani, the others stand-ins
 * (setupmenu.c: a page's background when the page is opened) */
int atari_cel_only = -1;
#define CEL_STUB(i) ((i) < atari_cel_stub_n \
		|| (atari_cel_only >= 0 && (i) != atari_cel_only))
#endif
#ifdef __ATARI__
/* fgets on a memory buffer: through '\n', at most size - 1 characters */
static char *
ani_gets (char *buf, int size, const char *t, long n, long *pos)
{
	const char *p = t + *pos, *nl;
	long k = n - *pos;
	if (k <= 0 || size < 2)
		return NULL;
	if (k > size - 1)
		k = size - 1;
	nl = memchr (p, '\n', k);
	if (nl)
		k = nl - p + 1;
	memcpy (buf, p, k);
	buf[k] = '\0';
	*pos += k;
	return buf;
}
#endif

void *
_GetCelData (uio_Stream *fp, DWORD length)
{
	int cel_total, cel_index, n;
	DWORD opos;
	char CurrentLine[1024], filename[PATH_MAX];
	TFB_Canvas *img;
	AniData *ani;
	DRAWABLE Drawable;
	uio_MountHandle *aniMount = 0;
	uio_DirHandle *aniDir = 0;
	uio_Stream *aniFile = 0;
	
	opos = uio_ftell (fp);

	{
		char *s1, *s2;
		char aniDirName[PATH_MAX];			
		const char *aniFileName;
		uint8 buf[4] = { 0, 0, 0, 0 };
		uint32 header;

		if (_cur_resfile_name == 0
				|| (((s2 = 0), (s1 = strrchr (_cur_resfile_name, '/')) == 0)
						&& (s2 = strrchr (_cur_resfile_name, '\\')) == 0))
		{
			n = 0;
		}
		else
		{
			if (s2 > s1)
				s1 = s2;
			n = s1 - _cur_resfile_name + 1;
		}

		uio_fread(buf, 4, 1, fp);
		header = buf[0] | (buf[1] << 8) | (buf[2] << 16) | (buf[3] << 24);
 		if (_cur_resfile_name && header == 0x04034b50)
		{
			// zipped ani file
			if (n)
			{
				strncpy (aniDirName, _cur_resfile_name, n - 1);
				aniDirName[n - 1] = 0;
				aniFileName = _cur_resfile_name + n;
			}
			else
			{
				strcpy(aniDirName, ".");
				aniFileName = _cur_resfile_name;
			}
			aniDir = uio_openDir (repository, aniDirName, 0);
			aniMount = uio_mountDir (repository, aniDirName, uio_FSTYPE_ZIP,
							aniDir, aniFileName, "/", autoMount,
							uio_MOUNT_RDONLY | uio_MOUNT_TOP,
							NULL);
			aniFile = uio_fopen (aniDir, aniFileName, "r");
			opos = 0;
			n = 0;
		}
		else
		{
			// unpacked ani file
			strncpy (filename, _cur_resfile_name, n);
			aniFile = fp;
			aniDir = contentDir;
		}
	}

#ifdef __ATARI__
	/* (stage 28) the .ani text read once and taken a line at a time from
	 * memory, with fgets' semantics (two uio_fgets a frame were ~8k
	 * cycles: ~0.1 s for a conversation's alien) */
	char *atxt = NULL;
	long apos = 0, alen = 0;
	/* (stage 49) and a line read in place where every line fits
	 * CurrentLine (aani_scan stops at its '\n'): no copy a line */
	const char *line = CurrentLine;
	int ainpl = 0;
	if (!aniMount && length > 0 && length < 32768)
	{
		atxt = HMalloc (length);
		uio_fseek (aniFile, opos, SEEK_SET);
		if (atxt && (alen = (long) uio_fread (atxt, 1, length, aniFile))
				!= (long) length)
		{
			HFree (atxt);
			atxt = NULL;
		}
		/* (the text read in place when it ends with a '\n': every line
		 * ends there, nothing is read past the end; the buffer is the
		 * text's size, as before - a byte more moved the heap's layout) */
		/* (stage 50) any size of text whose lines all fit CurrentLine
		 * (fgets would read each whole): stage 49 asked the whole
		 * text to be shorter than one line, so most .ani files (a
		 * ship's, the IP's, an alien's) still took ani_gets' copies */
		if (atxt && alen > 0 && atxt[alen - 1] == '\n')
		{
			const char *p = atxt, *e = atxt + alen, *nl;
			int nl_n = 0, fits = 1;
			while (p < e)
			{
				nl = memchr (p, '\n', e - p);
				if (nl - p >= (long) sizeof CurrentLine - 1)
					fits = 0;	/* (fgets would split it) */
				nl_n++;
				p = nl + 1;
			}
			if (fits)
				ainpl = nl_n;	/* (the line count, > 0) */
		}
	}
#	define ANI_GETS() (ainpl ? (apos < alen ? (line = atxt + apos, 1) : 0) \
			: atxt ? ani_gets (CurrentLine, sizeof CurrentLine, \
			atxt, alen, &apos) : uio_fgets (CurrentLine, \
			sizeof (CurrentLine), aniFile))
#else
#	define ANI_GETS() uio_fgets (CurrentLine, sizeof (CurrentLine), aniFile)
#endif
	cel_total = 0;
	uio_fseek (aniFile, opos, SEEK_SET);
#ifdef __ATARI__
	if (ainpl)
		cel_total = ainpl;	/* (stage 50: counted above) */
	else if (atxt && alen < (long) sizeof CurrentLine)
	{	/* (stage 33) fgets' line count without the copies: the lines
		 * are shorter than CurrentLine (the text is) */
		const char *p = atxt, *e = atxt + alen, *nl;
		while (p < e)
		{
			++cel_total;
			nl = memchr (p, '\n', e - p);
			if (!nl)
				break;
			p = nl + 1;
		}
	}
	else
#endif
	while (ANI_GETS ())
	{
		++cel_total;
	}

	img = HMalloc (sizeof (TFB_Canvas) * cel_total);
	ani = HMalloc (sizeof (AniData) * cel_total);
	if (!img || !ani)
	{
		log_add (log_Warning, "Couldn't allocate space for '%s'", _cur_resfile_name);
		if (aniMount)
		{
			uio_fclose(aniFile);
			uio_closeDir(aniDir);
			uio_unmountDir(aniMount);
		}
		HFree (img);
		HFree (ani);
		return NULL;
	}

#ifdef __ATARI__
	/* the frames in one file (mkpack.py _bundle/<ani path>, battle
	 * graphics): one lookup and one read instead of one per frame */
	unsigned char *bun = NULL;
	long bat = 6, bsz = 0;
	long bstr = -1, bend = 0;	/* (stage 29) a big bundle, streamed: the
					 * pack offset of its next frame */
	int bprev_ok = 0;	/* the line before made an image */
	int bpal = 0;	/* (stage 33) the streamed bundle is an "AANP" */
	extern TFB_Canvas atari_canvas_from_aanp (long *, long, int,
			const char *);
	extern long auio_pack_locate (void *, const char *, unsigned long *);
	extern long auio_pack_read (unsigned long, void *, long);
	extern TFB_Canvas atari_canvas_from_pack (unsigned long, long, int,
			const char *);
	if (!aniMount && _cur_resfile_name && !atari_noanib)
	{
		extern void *auio_load (uio_DirHandle *, const char *, long *);
		char bn[PATH_MAX];
		unsigned long boff;
		long bn_sz;
		strcpy (bn, "_bundle/");
		strncat (bn, _cur_resfile_name, sizeof bn - 9);
		bn_sz = auio_pack_locate (contentDir, bn, &boff);
		if (bn_sz >= 6)
		{	/* (stage 33) "AANP": the alien's frames, the palette only
			 * where it changes, always read frame by frame */
			unsigned char h6[6];
			if (auio_pack_read (boff, h6, 6) == 6 && !memcmp (h6, "AANP", 4)
					&& ((h6[4] << 8) | h6[5]) == cel_total)
			{
				bstr = (long) boff + 6;
				bend = (long) boff + bn_sz;
				bpal = 1;
				bn_sz = 0;
			}
		}
		if (bn_sz > 65536L)
		{	/* (mkpack: base/nav's big ones) read frame by frame */
			unsigned char h6[6];
			if (auio_pack_read (boff, h6, 6) == 6 && !memcmp (h6, "AANB", 4)
					&& ((h6[4] << 8) | h6[5]) == cel_total)
			{
				bstr = (long) boff + 6;
				bend = (long) boff + bn_sz;
			}
		}
		else if (bn_sz >= 6)
			bun = auio_load (contentDir, bn, &bsz);
		if (bun && (bsz < 6 || memcmp (bun, "AANB", 4)
				|| ((bun[4] << 8) | bun[5]) != cel_total))
		{
			free (bun);
			bun = NULL;
		}
	}
#endif
	cel_index = 0;
	uio_fseek (aniFile, opos, SEEK_SET);
#ifdef __ATARI__
	apos = 0;
#endif
	while (ANI_GETS () && cel_index < cel_total)
	{
#ifdef __ATARI__
		{
			const char *e = atari_scan_ani (line, (bun || bstr >= 0)
					&& !atari_noanib && !CEL_STUB (cel_index) ? NULL
					: &filename[n], &ani[cel_index].transparent_color,
					&ani[cel_index].colormap_index, &ani[cel_index].hotspot_x,
					&ani[cel_index].hotspot_y);
			if (ainpl)
			{	/* the next line: past this one's '\n' (fgets' way; a NUL
				 * ends a line for the scan, not for fgets) */
				while (*e != '\n')
					e++;
				apos = (e - atxt) + 1;
			}
		}
		if (CEL_STUB (cel_index))
		{	/* (stage 24) a frame that is never drawn (the 3DO menu's
			 * pictures under the PC's text menus): 1 x 1, no file read */
			if (bun && bat + 4 <= bsz)
			{
				long len = ((long) (bun[bat] & 0x7f) << 24)
						| ((long) bun[bat + 1] << 16)
						| ((long) bun[bat + 2] << 8) | bun[bat + 3];
				bat += 4 + len + (len & 1);
				bprev_ok = 0;
			}
			else if (bstr >= 0 && bstr + 4 <= bend)
			{
				unsigned char l4[4];
				if (auio_pack_read ((unsigned long) bstr, l4, 4) == 4)
				{
					long len = ((long) (l4[0] & 0x7f) << 24)
							| ((long) l4[1] << 16) | ((long) l4[2] << 8) | l4[3];
					bstr += 4 + len + (len & 1);
				}
				else
					bstr = -1;
				bprev_ok = 0;
			}
			img[cel_index] = TFB_DrawCanvas_New_Paletted (1, 1, NULL, -1);
			ani[cel_index].hotspot_x = ani[cel_index].hotspot_y = 0;
		}
		else if (bstr >= 0)
		{	/* (stage 29) the streamed bundle's next frame */
			unsigned char l4[4];
			img[cel_index] = NULL;
			if (bpal)
			{
				img[cel_index] = atari_canvas_from_aanp (&bstr, bend,
						bprev_ok, filename);
				{	/* (stage 48) agfx.c cb_planar's precomputed frames */
					extern void atari_cb_tag (TFB_Canvas, const char *, int);
					atari_cb_tag (img[cel_index], _cur_resfile_name,
							cel_index);
				}
				bprev_ok = img[cel_index] != NULL;
				{
					extern void asnd_poll (void);
					asnd_poll ();
				}
			}
			else if (bstr + 4 <= bend
					&& auio_pack_read ((unsigned long) bstr, l4, 4) == 4)
			{
				long len = ((long) (l4[0] & 0x7f) << 24) | ((long) l4[1] << 16)
						| ((long) l4[2] << 8) | l4[3];
				if (bstr + 4 + len <= bend)
					img[cel_index] = atari_canvas_from_pack (
							(unsigned long) bstr + 4, len,
							(l4[0] & 0x80) && bprev_ok, filename);
				bprev_ok = img[cel_index] != NULL;
				{
					extern void asnd_poll (void);
					asnd_poll ();
				}
				bstr += 4 + len + (len & 1);
			}
			if (!img[cel_index])
			{	/* (as below) file by file from here */
				int dm;
				bstr = -1;
				atari_scan_ani (line, &filename[n], &dm, &dm, &dm, &dm);
				img[cel_index] = TFB_DrawCanvas_LoadFromFile (aniDir,
						filename);
			}
		}
		else if (bun)
		{
			extern TFB_Canvas atari_canvas_from_aimg (const unsigned char *,
					long, const char *);
			long len = 0;
			img[cel_index] = NULL;
			if (bat + 4 <= bsz)
			{
				extern int atari_aimg_same_pal;
				len = ((long) (bun[bat] & 0x7f) << 24) | ((long) bun[bat + 1] << 16)
						| ((long) bun[bat + 2] << 8) | bun[bat + 3];
				/* bit 31: same palette as the bundle's previous image */
				atari_aimg_same_pal = (bun[bat] & 0x80) && bprev_ok;
				if (bat + 4 + len <= bsz)
					img[cel_index] = atari_canvas_from_aimg (bun + bat + 4,
							len, filename);
				atari_aimg_same_pal = 0;
				bprev_ok = img[cel_index] != NULL;
				{	/* music read-ahead (the per-file pack reads polled) */
					extern void asnd_poll (void);
					asnd_poll ();
				}
				bat += 4 + len + (len & 1);
			}
			if (!img[cel_index])
			{	/* (stage 21) out of memory with the bundle held (a
				 * fragmented heap: s08's solar system after a battle):
				 * let it go, this frame and the rest file by file */
				int dm;
				free (bun);
				bun = NULL;
				atari_scan_ani (line, &filename[n], &dm, &dm, &dm, &dm);
				img[cel_index] = TFB_DrawCanvas_LoadFromFile (aniDir,
						filename);
			}
		}
		else
#else
		sscanf (CurrentLine, "%s %d %d %d %d", &filename[n], 
			&ani[cel_index].transparent_color, &ani[cel_index].colormap_index, 
			&ani[cel_index].hotspot_x, &ani[cel_index].hotspot_y);
#endif
	
		img[cel_index] = TFB_DrawCanvas_LoadFromFile (aniDir, filename);
		if (img[cel_index] == NULL)
		{
			const char *err;

			err = TFB_DrawCanvas_GetError ();
			log_add (log_Warning, "_GetCelData: Unable to load image!");
			if (err != NULL)
				log_add (log_Warning, "Gfx Driver reports: %s", err);
		}
		else
		{
			++cel_index;
		}

#ifdef __ATARI__
		if (atxt)
		{
			if (apos >= (long) length)
				break;
		}
		else
#endif
		if ((int)uio_ftell (aniFile) - (int)opos >= (int)length)
			break;
	}
#undef ANI_GETS

#ifdef __ATARI__
	if (bun)
		free (bun);
	HFree (atxt);
#endif
	Drawable = NULL;
	if (cel_index && (Drawable = AllocDrawable (cel_index)))
	{
		if (!Drawable)
		{
			while (cel_index--)
				TFB_DrawCanvas_Delete (img[cel_index]);

			HFree (Drawable);
			Drawable = NULL;
		}
		else
		{
			FRAME FramePtr;

			Drawable->Flags = WANT_PIXMAP;
			Drawable->MaxIndex = cel_index - 1;

			FramePtr = &Drawable->Frame[cel_index];
			while (--FramePtr, cel_index--)
				process_image (FramePtr, img, ani, cel_index);
		}
	}

	if (Drawable == NULL)
		log_add (log_Warning, "Couldn't get cel data for '%s'",
				_cur_resfile_name);

	if (aniMount)
	{
		uio_fclose(aniFile);
		uio_closeDir(aniDir);
		uio_unmountDir(aniMount);
	}

	HFree (img);
	HFree (ani);
	return Drawable;
}

#ifdef __ATARI__
int atari_noanib;	/* NOANIB.TST: frames file by file */
#endif

BOOLEAN
_ReleaseCelData (void *handle)
{
	DRAWABLE DrawablePtr;
	int cel_ct;
	FRAME FramePtr = NULL;

	if ((DrawablePtr = handle) == 0)
		return (FALSE);

	cel_ct = DrawablePtr->MaxIndex + 1;
	FramePtr = DrawablePtr->Frame;

	HFree (handle);
	if (FramePtr)
	{
		int i;
		for (i = 0; i < cel_ct; i++)
		{
			TFB_Image *img = FramePtr[i].image;
			if (img)
			{
				FramePtr[i].image = NULL;
				TFB_DrawScreen_DeleteImage (img);
			}
		}
		HFree (FramePtr);
	}

	return (TRUE);
}

typedef struct BuildCharDesc
{
	TFB_Canvas canvas;
	UniChar index;
#ifdef __ATARI__
	const unsigned char *aimg;	/* (stage 28) a bundle's glyph, no canvas */
#endif
} BuildCharDesc;

#ifdef __ATARI__
/* (stage 28) processFontChar for a glyph straight from its AIMG in the
 * font bundle: the same extent, data (255 where the index is not the
 * transparent one, as agfx.c TFB_DrawCanvas_GetFontCharData for an
 * indexed canvas) and hot spot - without making and deleting a canvas
 * per glyph (~20k cycles each: ~0.2 s at a conversation's start) */
static void
processFontCharAimg (TFB_Char* CharPtr, const unsigned char *f, BYTE **inl)
{
	int w = (f[4] << 8) | f[5], h = (f[6] << 8) | f[7], x, y;
	short trans = (short) ((f[8] << 8) | f[9]);
	int n = (f[10] << 8) | f[11], tr;
	const unsigned char *s = f + 12 + n * 3;
	unsigned char t;
	BYTE *d;
	if (trans == -2)
		trans = -1;
	tr = trans >= 0 && trans < 256;
	t = (unsigned char) trans;
	CharPtr->extent.width = w;
	CharPtr->extent.height = h;
	if (*inl)
	{	/* (stage 48) in the font's own block */
		d = *inl;
		*inl += w * h;
	}
	else
		d = HMalloc (w * h * sizeof (BYTE));
	CharPtr->data = d;
	CharPtr->pitch = w;
	if (d)
	{	/* (stage 48) through a table, in assembler (amisc.s axlat; the
		 * C loop was ~65 cycles a pixel) */
		extern void axlat (const void *, void *, long, const unsigned char *);
		static unsigned char tab[256];
		static int tab_t = -3;
		int tt = tr ? t : -1;
		if (tt != tab_t)
		{
			memset (tab, 255, 256);
			if (tt >= 0)
				tab[tt] = 0;
			tab_t = tt;
		}
		axlat (s, d, (long) w * h, tab);
		(void) x;
		(void) y;
	}
	CharPtr->disp.width = w + 1;
	CharPtr->disp.height = h + 1;
	CharPtr->HotSpot = MAKE_HOT_SPOT (0, h + (h == 8 ? -1 : h == 9 ? -2
			: h > 9 ? -3 : 0));
}
#endif

static int
compareBCDIndex (const void *arg1, const void *arg2)
{
	const BuildCharDesc *bcd1 = (const BuildCharDesc *) arg1;
	const BuildCharDesc *bcd2 = (const BuildCharDesc *) arg2;

	return (int) bcd1->index - (int) bcd2->index;
}

void *
_GetFontData (uio_Stream *fp, DWORD length)
{
	COUNT numDirEntries;
	DIRENTRY fontDir = NULL;
	BuildCharDesc *bcds = NULL;
	size_t numBCDs = 0;
	int dirEntryI;
	uio_DirHandle *fontDirHandle = NULL;
	uio_MountHandle *fontMount = NULL;
	FONT fontPtr = NULL;
#ifdef __ATARI__
	unsigned char *font_bun = NULL;
	static int font_nodirect = -1;
	if (font_nodirect < 0)
	{
		extern int atari_flag_present (const char *);
		font_nodirect = atari_flag_present ("FONTCV.TST");
	}
#endif

	if (_cur_resfile_name == 0)
		goto err;

#ifdef __ATARI__
	{	/* the font's glyphs in one file (mkpack.py _bundle/<dir>): no
		 * directory listing, no file per glyph */
		extern void *auio_load (uio_DirHandle *, const char *, long *);
		extern TFB_Canvas atari_canvas_from_aimg (const unsigned char *,
				long, const char *);
		char bn[PATH_MAX];
		long bsz = 0;
		unsigned char *bun;
		strcpy (bn, "_bundle/");
		strncat (bn, _cur_resfile_name, sizeof bn - 9);
		bun = auio_load (contentDir, bn, &bsz);
		if (bun && bsz >= 6 && !memcmp (bun, "AFNB", 4))
		{
			int cnt = (bun[4] << 8) | bun[5], k;
			long at = 6;
			bcds = HMalloc ((cnt ? cnt : 1) * sizeof (BuildCharDesc));
			for (k = 0; bcds && k < cnt && at + 6 <= bsz; k++)
			{
				unsigned code = (bun[at] << 8) | bun[at + 1];
				long len = ((long) bun[at + 2] << 24) | ((long) bun[at + 3] << 16)
						| ((long) bun[at + 4] << 8) | bun[at + 5];
				const unsigned char *g = bun + at + 6;
				if (at + 6 + len > bsz)
					break;
				at += 6 + len + (len & 1);
				if (font_nodirect)
				{	/* FONTCV.TST: a canvas per glyph (stage 27) */
					TFB_Canvas canvas;
					EXTENT size;
					canvas = atari_canvas_from_aimg (g, len, bn);
					if (canvas == NULL)
						continue;
					TFB_DrawCanvas_GetExtent (canvas, &size);
					if (size.width == 0 || size.height == 0)
					{
						TFB_DrawCanvas_Delete (canvas);
						continue;
					}
					bcds[numBCDs].canvas = canvas;
					bcds[numBCDs].aimg = NULL;
				}
				else
				{	/* (the checks atari_canvas_from_aimg makes) */
					int w, h;
					if (len < 12 || memcmp (g, "AIMG", 4))
						continue;
					w = (g[4] << 8) | g[5];
					h = (g[6] << 8) | g[7];
					if (len < 12 + ((g[10] << 8) | g[11]) * 3L + (long) w * h
							|| w == 0 || h == 0)
						continue;
					bcds[numBCDs].canvas = NULL;
					bcds[numBCDs].aimg = g;
				}
				bcds[numBCDs].index = code;
				numBCDs++;
			}
			font_bun = bun;	/* (the glyphs point into it: freed at the end) */
			if (!bcds)
				goto err;
			goto atari_have_glyphs;
		}
		if (bun)
			free (bun);
	}
#endif

	if (fp != (uio_Stream*)~0)
	{
		// font is zipped instead of being in a directory

		char *s1, *s2;
		int n;
		const char *fontZipName;
		char fontDirName[PATH_MAX];

		if ((((s2 = 0), (s1 = strrchr (_cur_resfile_name, '/')) == 0)
						&& (s2 = strrchr (_cur_resfile_name, '\\')) == 0))
		{
			strcpy(fontDirName, ".");
			fontZipName = _cur_resfile_name;
		}
		else
		{
			if (s2 > s1)
				s1 = s2;
			n = s1 - _cur_resfile_name + 1;
			strncpy (fontDirName, _cur_resfile_name, n - 1);
			fontDirName[n - 1] = 0;
			fontZipName = _cur_resfile_name + n;
		}

		fontDirHandle = uio_openDir (repository, fontDirName, 0);
		fontMount = uio_mountDir (repository, _cur_resfile_name, uio_FSTYPE_ZIP,
						fontDirHandle, fontZipName, "/", autoMount,
						uio_MOUNT_RDONLY | uio_MOUNT_TOP,
						NULL);
		uio_closeDir (fontDirHandle);
	}

	fontDir = CaptureDirEntryTable (LoadDirEntryTable (contentDir,
			_cur_resfile_name, ".", match_MATCH_SUBSTRING));
	if (fontDir == 0)
		goto err;
	numDirEntries = GetDirEntryTableCount (fontDir);

	fontDirHandle = uio_openDirRelative (contentDir, _cur_resfile_name, 0);
	if (fontDirHandle == NULL)
		goto err;
		
	bcds = HMalloc (numDirEntries * sizeof (BuildCharDesc));
	if (bcds == NULL)
		goto err;

	// Load the surfaces for all dir Entries
	for (dirEntryI = 0; dirEntryI < numDirEntries; dirEntryI++)
	{
		char *char_name;
		unsigned int charIndex;
		TFB_Canvas canvas;
		EXTENT size;

		char_name = GetDirEntryAddress (SetAbsDirEntryTableIndex (
				fontDir, dirEntryI));
#ifdef __ATARI__
		{	/* "%x." without sscanf (~14k cycles a glyph) */
			const char *q = char_name;
			int nd = 0;
			charIndex = 0;
			for (;; q++, nd++)
			{
				char ch = *q;
				if (ch >= '0' && ch <= '9') ch -= '0';
				else if (ch >= 'a' && ch <= 'f') ch -= 'a' - 10;
				else if (ch >= 'A' && ch <= 'F') ch -= 'A' - 10;
				else break;
				charIndex = (charIndex << 4) | (unsigned) ch;
				if (nd > 8)
					break;
			}
			if (!nd || nd > 8)
				continue;
		}
#else
		if (sscanf (char_name, "%x.", &charIndex) != 1)
			continue;
#endif
			
		if (charIndex > 0xffff)
			continue;

		canvas = TFB_DrawCanvas_LoadFromFile (fontDirHandle, char_name);
		if (canvas == NULL)
			continue;

		TFB_DrawCanvas_GetExtent (canvas, &size);
		if (size.width == 0 || size.height == 0)
		{
			TFB_DrawCanvas_Delete (canvas);
			continue;
		}

		bcds[numBCDs].canvas = canvas;
		bcds[numBCDs].index = charIndex;
#ifdef __ATARI__
		bcds[numBCDs].aimg = NULL;
#endif
		numBCDs++;
	}
	uio_closeDir (fontDirHandle);
	DestroyDirEntryTable (ReleaseDirEntryTable (fontDir));
	if (fontMount != 0)
		uio_unmountDir(fontMount);

#if 0
	if (numBCDs == 0)
		goto err;
#endif

#ifdef __ATARI__
atari_have_glyphs:
#endif
	// sort on the character index
#ifdef __ATARI__
	{	/* (stage 48) a bundle's glyphs come in order: no qsort when
		 * they are strictly increasing (the same order it would give) */
		size_t i;
		for (i = 1; i < numBCDs && bcds[i - 1].index < bcds[i].index; i++)
			;
		if (i < numBCDs)
			qsort (bcds, numBCDs, sizeof (BuildCharDesc), compareBCDIndex);
	}
#else
	qsort (bcds, numBCDs, sizeof (BuildCharDesc), compareBCDIndex);
#endif

#ifdef __ATARI__
	BYTE *font_inl = NULL;
	{	/* (stage 48) the glyphs' data in the font's block */
		long tot = 0;
		size_t i;
		for (i = 0; i < numBCDs; i++)
			if (bcds[i].aimg)
				tot += (long) ((bcds[i].aimg[4] << 8) | bcds[i].aimg[5])
						* ((bcds[i].aimg[6] << 8) | bcds[i].aimg[7]);
		fontPtr = AllocFont (tot);
		if (fontPtr && tot)
		{
			fontPtr->atari_inl = tot;
			font_inl = (BYTE *) (fontPtr + 1);
		}
	}
#else
	fontPtr = AllocFont (0);
#endif
	if (fontPtr == NULL)
		goto err;
	
	fontPtr->Leading = 0;
	fontPtr->LeadingWidth = 0;

	{
		size_t startBCD = 0;
		UniChar pageStart;
		FONT_PAGE **pageEndPtr = &fontPtr->fontPages;
		while (startBCD < numBCDs)
		{
			// Process one character page.
			size_t endBCD;
			pageStart = bcds[startBCD].index & CHARACTER_PAGE_MASK;

			endBCD = startBCD;
			while (endBCD < numBCDs &&
					(bcds[endBCD].index & CHARACTER_PAGE_MASK) == pageStart)
				endBCD++;

			{
				size_t bcdI;
				int numChars = bcds[endBCD - 1].index + 1
						- bcds[startBCD].index;
				FONT_PAGE *page = AllocFontPage (numChars);
				page->pageStart = pageStart;
				page->firstChar = bcds[startBCD].index;
				page->numChars = numChars;
				*pageEndPtr = page;
				pageEndPtr = &page->next;

				for (bcdI = startBCD; bcdI < endBCD; bcdI++)
				{
					// Process one character.
					BuildCharDesc *bcd = &bcds[bcdI];
					TFB_Char *destChar =
							&page->charDesc[bcd->index - page->firstChar];
				
					if (destChar->data != NULL)
					{
						// There's already an image for this character.
						log_add (log_Debug, "Duplicate image for character %d "
								"for font %s.", (int) bcd->index,
								_cur_resfile_name);
						if (bcd->canvas)
							TFB_DrawCanvas_Delete (bcd->canvas);
						continue;
					}
					
#ifdef __ATARI__
					if (bcd->aimg)
					{
						processFontCharAimg (destChar, bcd->aimg, &font_inl);
						goto atari_char_done;
					}
#endif
					processFontChar (destChar, bcd->canvas);
					TFB_DrawCanvas_Delete (bcd->canvas);
#ifdef __ATARI__
				atari_char_done:
#endif

					if (destChar->disp.height > fontPtr->Leading)
						fontPtr->Leading = destChar->disp.height;
					if (destChar->disp.width > fontPtr->LeadingWidth)
						fontPtr->LeadingWidth = destChar->disp.width;
				}
			}

			startBCD = endBCD;
		}
		*pageEndPtr = NULL;
	}

	fontPtr->Leading++;

	HFree (bcds);
#ifdef __ATARI__
	if (font_bun)
		free (font_bun);
#endif

	(void) fp;  /* Satisfying compiler (unused parameter) */
	(void) length;  /* Satisfying compiler (unused parameter) */
	return fontPtr;

err:
	if (fontPtr != 0)
		HFree (fontPtr);
	
	if (bcds != NULL)
	{
		size_t bcdI;
		for (bcdI = 0; bcdI < numBCDs; bcdI++)
			if (bcds[bcdI].canvas)
				TFB_DrawCanvas_Delete (bcds[bcdI].canvas);
		HFree (bcds);
	}
#ifdef __ATARI__
	if (font_bun)
		free (font_bun);
#endif
	
	if (fontDirHandle != NULL)
		uio_closeDir (fontDirHandle);
	
	if (fontDir != 0)
		DestroyDirEntryTable (ReleaseDirEntryTable (fontDir));

	if (fontMount != 0)
		uio_unmountDir(fontMount);

	return 0;
}

BOOLEAN
_ReleaseFontData (void *handle)
{
	FONT font = (FONT) handle;
	if (font == NULL)
		return FALSE;

	{
		FONT_PAGE *page;
		FONT_PAGE *nextPage;

		for (page = font->fontPages; page != NULL; page = nextPage)
		{
			size_t charI;
			for (charI = 0; charI < page->numChars; charI++)
			{
				TFB_Char *c = &page->charDesc[charI];
				
				if (c->data == NULL)
					continue;
#ifdef __ATARI__
				if (font->atari_inl && (BYTE *) c->data >= (BYTE *) (font + 1)
						&& (BYTE *) c->data
						< (BYTE *) (font + 1) + font->atari_inl)
					continue;	/* (stage 48: in the font's block) */
#endif
				
				// XXX: fix this if fonts get per-page data
				//  rather than per-char
				TFB_DrawScreen_DeleteData (c->data);
			}
		
			nextPage = page->next;
			FreeFontPage (page);
		}
	}

	HFree (font);

	return TRUE;
}
