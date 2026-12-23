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

/* disptest.c - (stage 57) DISPTEST.PRG: the game's display kernel (hw.s)
 * with a test pattern, for testers with real STEs and Mega STEs. F1-F4
 * switch between the game's four pictures (50 Hz 240 lines, 60 Hz 224, 50
 * Hz 200, 60 Hz 200) at once; Left / Right move the bottom-border switch
 * (UQM.CFG atari_border_shift); the counters the game writes to UQM.LOG
 * ("video" lines) are shown live. The pattern marks every 10th line and the
 * last one, so the player sees how much of the picture the monitor shows.
 * (Stage 58) S saves the choice shown (and the shift) in UQM.CFG for the
 * game. tools/disptest/build.sh. */

#include <stdio.h>
#include <string.h>
#include <mint/osbind.h>

/* hw.s */
extern void hw_init (void), hw_exit (void), hw_set_screen (void *);
extern void hw_border (int), hw_set_hz (int), hw_set_lines (int);
extern void hw_set_vofs (long);
extern volatile long hw_vbl_count;
extern volatile unsigned short hw_pal_shadow[16];
extern volatile unsigned char hw_pal_dirty, kbd_state[128];
extern volatile long hw_tb_ok, hw_tb_late, hw_tb_wrong;
extern volatile long hw_bc_ok, hw_bc_late, hw_bc_odd, hw_bc_miss;
extern volatile long hw_fp_ok, hw_fp_short, hw_fp_long;
extern volatile short hw_fp_min, hw_fp_max, hw_fp_exp, hw_tb_pmin, hw_tb_pmax;
extern volatile long hw_rw_res, hw_rw_sync, hw_rw_lw, hw_rw_hs;
extern volatile short hw_bsh, hw_bhold;
extern volatile unsigned char hw_old_sync;

/* what hw.s expects from the game */
char asnd_on;
void asnd_vbl (void) { }
void adisk_off (void) { }	/* (stage 62) hw_exit calls it: no own disk reads here */
unsigned char adisk_state;	/* (stage 65) hw.s reads it */
unsigned char adisk_gap;	/* (stage 88) as well */
/* (stage 88) jumped to at the end of a Timer B handler: never with the state 0 */
__asm__ (".globl adisk_hook\nadisk_hook: rte\n");
void *atari_planet_pool;
long atari_planet_pool_size;
void atari_crash (void) { Pterm (3); }

static unsigned char *scr;
static const unsigned char *font;	/* TOS's 8x8 font: 256 x 8 rows */
static int fwidth, ffirst;

static void
get_font (void)
{
	void **fonts;
	char *h;
	__asm__ volatile (".word 0xa000\n\tmove.l %%a1,%0" : "=g" (fonts) : :
			"d0", "d1", "d2", "a0", "a1", "a2", "memory");
	h = (char *) fonts[1];
	ffirst = *(short *) (h + 36);
	font = *(const unsigned char **) (h + 76);
	fwidth = *(short *) (h + 80);
}

/* a pixel in pen c */
static void
plot (int x, int y, int c)
{
	unsigned short *w = (unsigned short *) (scr + y * 160 + (x >> 4) * 8);
	unsigned short m = 0x8000 >> (x & 15);
	int p;
	for (p = 0; p < 4; p++, c >>= 1)
		if (c & 1)
			w[p] |= m;
		else
			w[p] &= ~m;
}

static void
hline (int x0, int x1, int y, int c)
{
	for (; x0 <= x1; x0++)
		plot (x0, y, c);
}

/* text at byte column cx (8 pixels), line y, in pen c on pen 0 */
static void
text (int cx, int y, int c, const char *s)
{
	for (; *s && cx < 40; s++, cx++)
	{
		int r, p, ch = (unsigned char) *s - ffirst;
		for (r = 0; r < 8; r++)
		{
			unsigned char b = font[r * fwidth + ch];
			unsigned char *q = scr + (y + r) * 160 + (cx >> 1) * 8 + (cx & 1);
			for (p = 0; p < 4; p++)
				q[p * 2] = (c >> p) & 1 ? b : 0;
		}
	}
}

static void
pattern (void)
{
	int y, x;
	char b[48];
	memset (scr, 0, 260 * 160L);
	for (x = 0; x < 320; x++)
	{
		plot (x, 0, 1);
		plot (x, 239, 1);
	}
	for (y = 0; y < 240; y++)
	{
		plot (0, y, 1);
		plot (319, y, 1);
	}
	for (y = 10; y < 240; y += 10)
	{
		hline (1, y % 20 ? 6 : 14, y, 2);
		hline (y % 20 ? 313 : 305, 318, y, 2);
		if (!(y % 20) && y + 8 < 239)
		{
			sprintf (b, "%3d", y);
			text (2, y + 1, 2, b);
			text (35, y + 1, 2, b);
		}
	}
	text (6, 2, 1, "UQM-M68K DISPLAY TEST (stage 58)");
	for (x = 0; x < 15; x++)	/* colour bars, pens 1-15 */
		for (y = 30; y < 58; y++)
			hline (40 + x * 16, 40 + x * 16 + 15, y, x + 1);
	for (y = 62; y < 82; y++)	/* 1-pixel lines: shows jitter */
		hline (40, 279, y, y & 1 ? 1 : 0);
	for (y = 84; y < 104; y++)
		for (x = 40; x < 280; x += 4)
			plot (x, y, 1);
	text (5, 200, 3, "LINES 200-239: OVERSCAN");
	text (5, 210, 3, "(not in the 200-line modes)");
	text (5, 230, 1, "the frame's last line: 239");
}

static const char *const mname[4] = { "F1 50 Hz, 240 lines",
		"F2 60 Hz, 224 lines", "F3 50 Hz, 200 (no overscan)",
		"F4 60 Hz, 200 (no overscan)" };

static void
set_mode (int m)
{
	hw_border (1);
	hw_set_hz (m & 1);
	hw_set_lines ((m >> 1) & 1);
	hw_set_vofs (m == 1 ? 8 * 160L : (m & 2) ? 20 * 160L : 0);
	hw_set_screen (scr);
}

/* (stage 58) S: the current choice into UQM.CFG (next to DISPTEST.PRG,
 * as the game reads it): atari_hz60, atari_lines200, atari_border_shift -
 * the lines Setup -> Display and the shift would write - replaced, every
 * other line kept. 1 = written. */
static char cfg[8192];
static int
cfg_save (int m)
{
	static const char *const key[3] = { "atari_hz60", "atari_lines200",
			"atari_border_shift" };
	long fh, n = 0;
	char *p, *q, *o, *e, nl[3] = "\n";
	int k;
	fh = Fopen ("UQM.CFG", 0);
	if (fh >= 0)
	{
		n = Fread ((short) fh, sizeof cfg - 200, cfg);
		Fclose ((short) fh);
		if (n < 0)
			n = 0;
	}
	cfg[n] = 0;
	if (strstr (cfg, "\r\n"))
		strcpy (nl, "\r\n");
	/* drop the three keys' lines (in place) */
	for (p = o = cfg, e = cfg + n; p < e; p = q)
	{
		const char *s;
		for (q = p; q < e && *q != '\n'; q++)
			;
		if (q < e)
			q++;
		for (s = p; *s == ' ' || *s == '\t'; s++)
			;
		for (k = 0; k < 3; k++)
		{
			size_t l = strlen (key[k]);
			if (!strncmp (s, key[k], l) && (s[l] == ' ' || s[l] == '='
					|| s[l] == '\t'))
				break;
		}
		if (k < 3)
			continue;
		memmove (o, p, q - p);
		o += q - p;
	}
	if (o > cfg && o[-1] != '\n')
		o += sprintf (o, "%s", nl);
	o += sprintf (o, "atari_hz60 = BOOLEAN:%s%satari_lines200 = BOOLEAN:%s%s"
			"atari_border_shift = INT32:%d%s", (m & 1) ? "true" : "false", nl,
			(m & 2) ? "true" : "false", nl, hw_bsh, nl);
	fh = Fcreate ("UQM.CFG", 0);
	if (fh < 0)
		return 0;
	n = Fwrite ((short) fh, o - cfg, cfg);
	Fclose ((short) fh);
	return n == o - cfg;
}

static void
stats (int m)
{
	char b[48];
	int y = 108, x = 5;	/* (30 columns between the line labels) */
	sprintf (b, "%-30s", mname[m]);
	text (x, y, 4, b);
	sprintf (b, "shift %-3d Left/Right S save Esc", hw_bsh);
	text (x, y + 9, 4, b);
	sprintf (b, "frames %-7ld switch %d-%d  ", hw_vbl_count,
			hw_tb_ok ? hw_tb_pmin : 0, hw_tb_pmax);
	text (x, y + 18, 1, b);
	sprintf (b, "border open %-6ld NOT %-5ld", hw_bc_ok + hw_bc_late,
			hw_bc_miss);
	text (x, y + 27, 1, b);
	sprintf (b, "odd %-4ld Timer B late %-5ld", hw_bc_odd, hw_tb_late);
	text (x, y + 36, 1, b);
	sprintf (b, "frames ok %-6ld bad %-3ld/%-3ld", hw_fp_ok, hw_fp_short,
			hw_fp_long);
	text (x, y + 45, 1, b);
	sprintf (b, "ticks %d-%d (%d)  regs %ld  ",
			hw_fp_min == 0x7fff ? 0 : hw_fp_min, hw_fp_max, hw_fp_exp,
			hw_rw_res + hw_rw_sync + hw_rw_lw + hw_rw_hs);
	text (x, y + 54, 1, b);
	sprintf (b, "desktop %d Hz", hw_old_sync & 2 ? 50 : 60);
	text (x, y + 63, 3, b);
}

static const unsigned short pal[16] = { 0x000, 0xfff, 0x888, 0xfe0, 0x0ef,
		0xf00, 0x0f0, 0x00f, 0xff0, 0xf0f, 0x0ff, 0x844, 0x484, 0x448,
		0xfa5, 0x5af };

int
main (void)
{
	short old_rez = Getrez ();
	void *mem, *ssp;
	int m, k, last[5] = { 0 }, saved = 0, saved_key = 0;
	long t;
	mem = (void *) Malloc (262 * 160L + 256);
	if (!mem)
		return 1;
	scr = (unsigned char *) (((long) mem + 255) & -256L);
	get_font ();
	if (old_rez != 0)
		(void) Setscreen ((void *) -1L, (void *) -1L, 0);
	pattern ();
	ssp = (void *) Super (0L);
	hw_init ();
	for (k = 0; k < 16; k++)
		hw_pal_shadow[k] = pal[k];
	hw_pal_dirty = 1;
	m = (hw_old_sync & 2) ? 0 : 1;
	set_mode (m);
	t = hw_vbl_count;
	for (;;)
	{
		static const int keys[5] = { 0x3b, 0x3c, 0x3d, 0x3e, 0 };
		while (hw_vbl_count == t)
			;
		t = hw_vbl_count;
		if (kbd_state[1])
			break;
		for (k = 0; k < 4; k++)
		{
			if (kbd_state[keys[k]] && !last[k] && k != m)
			{
				m = k;
				set_mode (m);
				saved = 0;	/* (stage 58) another choice: not saved */
			}
			last[k] = kbd_state[keys[k]];
		}
		k = kbd_state[0x4d] ? 1 : kbd_state[0x4b] ? -1 : 0;
		if (k && !last[4])
		{
			int s = hw_bsh + k;
			if (s >= -8 && s <= 6)
			{
				hw_bsh = s;
				hw_bhold = 6 - s;
				saved = 0;
			}
		}
		last[4] = k;
		if (kbd_state[0x1f] && !saved_key)
		{	/* (stage 58) S: save this choice for the game */
			saved = cfg_save (m) ? 1 : -1;
		}
		saved_key = kbd_state[0x1f];
		if (!(t % 10))
		{
			stats (m);
			text (5, 180, saved > 0 ? 6 : 5, saved > 0
					? "saved in UQM.CFG for the game" : saved < 0
					? "UQM.CFG could not be written " 
					: "                             ");
		}
	}
	hw_border (0);
	hw_exit ();
	(void) Super (ssp);
	if (old_rez != 0)
		(void) Setscreen ((void *) -1L, (void *) -1L, old_rez);
	Mfree (mem);
	printf ("\033E");
	return 0;
}
