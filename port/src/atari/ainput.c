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
/* ainput.c - keyboard and joysticks for UQM on the STE.
 *
 * The IKBD interrupt (hw.s) keeps kbd_state[] (one byte per scancode),
 * a FIFO of make codes and joy_state[0..1]. Each pump turns that into
 * UQM's "virtual control" counters: value 1 while held, plus
 * VCONTROL_STARTBIT from the press until BeginInputFrame().
 */
#include <string.h>
#include <mint/osbind.h>
#include "libs/inplib.h"
#include "libs/input/input_common.h"
#include "libs/log.h"
#include "uqm/controls.h"
#include "atari/atari.h"

#define STARTBIT 0x10000

volatile int MouseButtonDown;
volatile int QuitPosted;
volatile int GameActive = 1;

static volatile int *menu_vec;
static int num_menu;
static volatile int *flight_vec;
static int num_templ, num_flight;

static int in_char_mode;
static UniChar charbuf[32];
static int ch_head, ch_tail;
static UniChar lastchar;
static unsigned char *kt_lo, *kt_hi, *kt_caps;

/* scancodes */
enum {
	SC_ESC = 0x01, SC_BS = 0x0e, SC_TAB = 0x0f, SC_RET = 0x1c, SC_CTRL = 0x1d,
	SC_LSHIFT = 0x2a, SC_RSHIFT = 0x36, SC_ALT = 0x38, SC_SPACE = 0x39,
	SC_F1 = 0x3b, SC_F6 = 0x40, SC_F10 = 0x44, SC_HOME = 0x47, SC_UP = 0x48,
	SC_KMINUS = 0x4a, SC_LEFT = 0x4b, SC_RIGHT = 0x4d, SC_KPLUS = 0x4e,
	SC_DOWN = 0x50, SC_INS = 0x52, SC_DEL = 0x53, SC_UNDO = 0x61,
	SC_HELP = 0x62, SC_K7 = 0x67, SC_K8 = 0x68, SC_K9 = 0x69, SC_K4 = 0x6a,
	SC_K6 = 0x6c, SC_K1 = 0x6d, SC_K2 = 0x6e, SC_K3 = 0x6f, SC_K0 = 0x70,
	SC_KDOT = 0x71, SC_KENTER = 0x72, SC_SLASH = 0x35,
	SC_W = 0x11, SC_E = 0x12, SC_Q = 0x10, SC_A = 0x1e, SC_S = 0x1f,
	SC_D = 0x20, SC_F = 0x21, SC_V = 0x2f, SC_B = 0x30,
	SC_LBRACK = 0x1a, SC_RBRACK = 0x1b,
};

/* down now, or pressed (and maybe released) since the last poll */
extern volatile unsigned char kbd_latch[128], joy_latch[2];
/* Keys and stick bits held when the controls were reset (FlushInput)
 * count as up until they are released, as on the PC (SDL's controls stay
 * at 0 until the next key-down event): the Return that picked "Quit"
 * must not answer the confirmation at once. */
static unsigned char kign[128], jign[2];
static int nign;
#define K(sc) ((kbd_state[sc] | kbd_latch[sc]) != 0 && !kign[sc])
#define JS(j) ((joy_state[j] | joy_latch[j]) & ~jign[j])
#define JU(j) (JS (j) & 1)
#define JD(j) (JS (j) & 2)
#define JL(j) (JS (j) & 4)
#define JR(j) (JS (j) & 8)
#define JF(j) (JS (j) & 0x80)

static void
set_ctl (volatile int *t, int down)
{
	int v = *t;
	if (down)
	{
		if (!(v & 0xffff))
			v = 1 | STARTBIT;
		else
			v = (v & STARTBIT) | 1;
	}
	else
		v &= STARTBIT;	/* keep a press that started this frame */
	*t = v;
}

static int
menu_down (int k)
{
	switch (k)
	{
		case KEY_PAUSE: return K (SC_F1) || K (SC_HELP);
		case KEY_EXIT: return K (SC_F10);
		case KEY_MENU_UP: return K (SC_UP) || K (SC_K8) || JU (0) || JU (1);
		case KEY_MENU_DOWN: return K (SC_DOWN) || K (SC_K2) || JD (0) || JD (1);
		case KEY_MENU_LEFT: return K (SC_LEFT) || K (SC_K4) || JL (0) || JL (1);
		case KEY_MENU_RIGHT: return K (SC_RIGHT) || K (SC_K6) || JR (0) || JR (1);
		case KEY_MENU_SELECT: return K (SC_RET) || K (SC_KENTER) || K (SC_CTRL)
				|| JF (0) || JF (1);
		case KEY_MENU_CANCEL: return K (SC_SPACE) || K (SC_RSHIFT) || K (SC_ESC)
				|| K (SC_K0);
		case KEY_MENU_SPECIAL: return K (SC_ALT);
		case KEY_MENU_PAGE_UP: return K (SC_K9);
		case KEY_MENU_PAGE_DOWN: return K (SC_K3);
		case KEY_MENU_HOME: return K (SC_HOME) || K (SC_K7);
		case KEY_MENU_END: return K (SC_K1);
		case KEY_MENU_ZOOM_IN: return K (SC_KPLUS) || K (SC_K9);
		case KEY_MENU_ZOOM_OUT: return K (SC_KMINUS) || K (SC_K3);
		case KEY_MENU_DELETE: return K (SC_DEL) || K (SC_KDOT);
		case KEY_MENU_BACKSPACE: return K (SC_BS);
		case KEY_MENU_EDIT_CANCEL: return K (SC_ESC);
		case KEY_MENU_SEARCH: return K (SC_SLASH) || K (SC_F6);
		case KEY_MENU_NEXT: return K (SC_TAB);
	}
	return 0;
}

static int
flight_down (int t, int k)
{
	int j;
	switch (t)
	{
		case CONTROL_TEMPLATE_KB_1:
			switch (k)
			{
				case KEY_UP: return K (SC_UP) || K (SC_K8);
				case KEY_DOWN: return K (SC_DOWN) || K (SC_K2);
				case KEY_LEFT: return K (SC_LEFT) || K (SC_K4);
				case KEY_RIGHT: return K (SC_RIGHT) || K (SC_K6);
				case KEY_WEAPON: return K (SC_CTRL) || K (SC_RET) || K (SC_KENTER);
				case KEY_SPECIAL: return K (SC_RSHIFT) || K (SC_K0);
				case KEY_ESCAPE: return K (SC_ESC);
			}
			break;
		case CONTROL_TEMPLATE_KB_2:
			switch (k)
			{
				case KEY_UP: return K (SC_W);
				case KEY_DOWN: return K (SC_S);
				case KEY_LEFT: return K (SC_A);
				case KEY_RIGHT: return K (SC_D);
				case KEY_WEAPON: return K (SC_V);
				case KEY_SPECIAL: return K (SC_B);
				case KEY_ESCAPE: return K (SC_ESC);
			}
			break;
		case CONTROL_TEMPLATE_KB_3:
			switch (k)
			{
				case KEY_UP: return K (SC_E);
				case KEY_DOWN: return K (SC_D);
				case KEY_LEFT: return K (SC_S);
				case KEY_RIGHT: return K (SC_F);
				case KEY_WEAPON: return K (SC_Q);
				case KEY_SPECIAL: return K (SC_A);
				case KEY_ESCAPE: return K (SC_ESC);
			}
			break;
		case CONTROL_TEMPLATE_JOY_1:
		case CONTROL_TEMPLATE_JOY_2:
		case CONTROL_TEMPLATE_JOY_3:
			/* JOY_1 = the joystick port (IKBD 1), JOY_2 = the mouse port */
			j = (t == CONTROL_TEMPLATE_JOY_2) ? 0 : 1;
			switch (k)
			{
				case KEY_UP: return JU (j);
				case KEY_DOWN: return 0;
				case KEY_LEFT: return JL (j);
				case KEY_RIGHT: return JR (j);
				case KEY_WEAPON: return JF (j) && !JD (j);
				/* one-button sticks: pull back for the special */
				case KEY_SPECIAL: return JD (j);
				case KEY_ESCAPE: return K (SC_ESC);
			}
			break;
	}
	return 0;
}

static void
poll_chars (void)
{
	while (kbd_tail != kbd_head)
	{
		unsigned char sc = kbd_fifo[kbd_tail];
		unsigned char c;
		kbd_tail = (kbd_tail + 1) & 63;
		if (!in_char_mode || sc >= 0x80)
			continue;
		if (!kt_lo)
		{
			_KEYTAB *kt = (_KEYTAB *) Keytbl ((void *) -1, (void *) -1,
					(void *) -1);
			kt_lo = (unsigned char *) kt->unshift;
			kt_hi = (unsigned char *) kt->shift;
			kt_caps = (unsigned char *) kt->caps;
		}
		c = (K (SC_LSHIFT) || K (SC_RSHIFT)) ? kt_hi[sc] : kt_lo[sc];
		if (c >= 32 && c < 127)
		{
			int n = (ch_tail + 1) & 31;
			if (n != ch_head)
			{
				charbuf[ch_tail] = c;
				ch_tail = n;
			}
			lastchar = c;
		}
	}
}

static long proc_seen = -2, proc_gen;	/* see atari_input_quiet */
static int vec_zero;

void
TFB_ProcessEvents (void)
{
	extern volatile long hw_input_seq;
	static long seen = -1;
	int i, t;
	poll_chars ();
	/* the controls only change when the IKBD sent something: set_ctl is
	 * idempotent otherwise */
	if (hw_input_seq == seen)
		return;
	seen = hw_input_seq;
	if (nign)
	{	/* a key held at the reset counts again once it was let go (or
		 * pressed again: a new make code sets its latch) */
		int n = 0;
		for (i = 0; i < 128; i++)
			if (kign[i])
			{
				if (!kbd_state[i] || kbd_latch[i])
					kign[i] = 0;
				else
					n++;
			}
		for (i = 0; i < 2; i++)
		{
			jign[i] &= joy_state[i];
			n += jign[i] != 0;
		}
		nign = n;
	}
	if (menu_vec)
		for (i = 0; i < num_menu; i++)
			set_ctl (&menu_vec[i], menu_down (i));
	if (flight_vec)
		for (t = 0; t < num_templ; t++)
			for (i = 0; i < num_flight; i++)
				set_ctl (&flight_vec[t * num_flight + i], flight_down (t, i));
	/* Control+Alt+Undo: emergency quit */
	if (K (SC_CTRL) && K (SC_ALT) && K (SC_UNDO))
		QuitPosted = 1;
	{	/* for atari_input_quiet */
		int z = 1;
		if (menu_vec)
			for (i = 0; i < num_menu; i++)
				if (menu_vec[i])
					z = 0;
		if (flight_vec)
			for (i = 0; i < num_templ * num_flight; i++)
				if (flight_vec[i])
					z = 0;
		vec_zero = z;
		proc_gen++;
		proc_seen = seen;
	}
	{	/* taps were seen (STARTBIT keeps them for this frame): drop the
		 * latches and look again next time, as the key may be up now */
		long *l = (long *) kbd_latch, any = joy_latch[0] | joy_latch[1];
		for (i = 0; i < 32; i++)
			if (l[i])
			{
				any = 1;
				l[i] = 0;
			}
		if (any)
		{
			joy_latch[0] = joy_latch[1] = 0;
			seen = -1;
			proc_seen = -2;	/* look again before calling it quiet */
		}
	}
}

/* TRUE when TFB_ProcessEvents has handled everything the IKBD sent, did
 * not change anything since the previous call, and all controls are up
 * (UpdateInputState then skips its work) */
int
atari_input_quiet (void)
{	/* 0: input since the last call; (stage 53) 2: none and every control
	 * up, 1: none but some held */
	extern volatile long hw_input_seq;
	static long last_gen = -1;
	if (hw_input_seq != proc_seen)
		return 0;		/* input not processed yet */
	if (proc_gen != last_gen)
	{
		last_gen = proc_gen;
		return 0;		/* something was processed: a normal frame */
	}
	return vec_zero ? 2 : 1;
}

void
TFB_SetInputVectors (volatile int menu[], int nm, volatile int flight[],
		int nt, int nf)
{
	extern volatile long hw_input_seq;
	hw_input_seq++;		/* re-evaluate everything at the next pump */
	menu_vec = menu;
	num_menu = nm;
	flight_vec = flight;
	num_templ = nt;
	num_flight = nf;
}

int TFB_InitInput (int driver, int flags) { (void) driver; (void) flags; return 0; }
void TFB_UninitInput (void) { }

void
BeginInputFrame (void)
{
	int i;
	/* (stage 53) the high words cleared as words (big-endian): clr.w a
	 * control, not an and.l through a C loop - ~3.7k -> ~1.7k cycles a
	 * frame */
	if (menu_vec)
	{
		volatile short *q = (volatile short *) menu_vec;
		for (i = num_menu; --i >= 0; q += 2)
			*q = 0;
	}
	if (flight_vec)
	{
		volatile short *q = (volatile short *) flight_vec;
		for (i = num_templ * num_flight; --i >= 0; q += 2)
			*q = 0;
	}
}

void
TFB_ResetControls (void)
{
	extern volatile long hw_input_seq;
	int i;
	hw_input_seq++;
	{	/* what is held now stays up until released (see K) */
		int n = 0;
		for (i = 0; i < 128; i++)
		{
			kign[i] = kbd_state[i] != 0;
			n += kign[i];
			kbd_latch[i] = 0;
		}
		for (i = 0; i < 2; i++)
		{
			jign[i] = joy_state[i];
			n += jign[i] != 0;
			joy_latch[i] = 0;
		}
		nign = n;
	}
	if (menu_vec)
		for (i = 0; i < num_menu; i++)
			menu_vec[i] = 0;
	if (flight_vec)
		for (i = 0; i < num_templ * num_flight; i++)
			flight_vec[i] = 0;
	ch_head = ch_tail = 0;
	lastchar = 0;
}

void EnterCharacterMode (void) { ch_head = ch_tail = 0; lastchar = 0; in_char_mode = 1; }
void ExitCharacterMode (void) { in_char_mode = 0; }

UniChar
GetNextCharacter (void)
{
	UniChar c;
	if (ch_head == ch_tail)
		return 0;
	c = charbuf[ch_head];
	ch_head = (ch_head + 1) & 31;
	return c;
}

UniChar GetLastCharacter (void) { return lastchar; }

/* (stage 33, autoplay "type") characters into the queue, as typed */
void
TFB_AutoplayChars (const char *s)
{
	for (; *s; s++)
	{
		int n = (ch_tail + 1) & 31;
		if (n == ch_head)
			break;
		charbuf[ch_tail] = (unsigned char) *s;
		lastchar = (unsigned char) *s;
		ch_tail = n;
	}
}

/* Key re-binding is not offered on the Atari (fixed templates). */
void
InterrogateInputState (int templat, int control, int index, char *buffer,
		int maxlen)
{
	static const char *names[6][7] = {
		{ "Up", "Down", "Left", "Right", "Ctrl/Return", "R.Shift", "Esc" },
		{ "W", "S", "A", "D", "V", "B", "Esc" },
		{ "E", "D", "S", "F", "Q", "A", "Esc" },
		{ "Stick up", "-", "Stick left", "Stick right", "Fire", "Stick back", "Esc" },
		{ "Stick up", "-", "Stick left", "Stick right", "Fire", "Stick back", "Esc" },
		{ "Stick up", "-", "Stick left", "Stick right", "Fire", "Stick back", "Esc" },
	};
	if (index == 0 && templat >= 0 && templat < 6 && control >= 0
			&& control < 7)
		strncpy (buffer, names[templat][control], maxlen);
	else
		buffer[0] = 0;
	if (maxlen > 0)
		buffer[maxlen - 1] = 0;
}
void RemoveInputState (int t, int c, int i) { (void) t; (void) c; (void) i; }
void RebindInputState (int t, int c, int i) { (void) t; (void) c; (void) i; }
void SaveKeyConfiguration (uio_DirHandle *p, const char *f) { (void) p; (void) f; }
