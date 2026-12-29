/* Atari STE port (UQM-M68K): changed 2026 by Nuke Bloodaxe; see the git history. */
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

#include "uqmlog.h"
#include "loginternal.h"
#include "msgbox.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <signal.h>
#include <errno.h>
#include "libs/threadlib.h"

#ifndef MAX_LOG_ENTRY_SIZE
#	define MAX_LOG_ENTRY_SIZE 256
#endif

#ifdef __ATARI__
/* (stage 49) the queue and msgBuf only feed the message box at a fatal
 * error, which the STE does not show (msgbox_stub.c; UQM.LOG has every
 * line): 44 KB of BSS that is heap now */
#	define MAX_LOG_ENTRIES 8
#	define LOG_MSGBUF 6144	/* (stage 91: 2048) */
#endif
#ifndef MAX_LOG_ENTRIES
#	define MAX_LOG_ENTRIES 128
#endif
#ifndef LOG_MSGBUF
#	define LOG_MSGBUF 16384
#endif

typedef char log_Entry[MAX_LOG_ENTRY_SIZE];

// static buffers in case we run out of memory
static log_Entry queue[MAX_LOG_ENTRIES];
static log_Entry msgNoThread;
static char msgBuf[LOG_MSGBUF];

static int maxLevel = log_Error;
#ifdef __ATARI__
static int maxStreamLevel = log_Info;	/* (UQM.LOG: a GEMDOS write a line) */
#else
static int maxStreamLevel = log_Debug;
#endif
static int maxDisp = 10;
static int qtotal = 0;
static int qhead = 0;
static int qtail = 0;
static volatile bool noThreadReady = false;
static bool showBox = true;
static bool errorBox = true;

FILE *streamOut;

static volatile int qlock = 0;
static Mutex qmutex;

static void exitCallback (void);
static void displayLog (bool isError);

#ifdef __ATARI__
/* (stage 51) a conversation's lines held in msgBuf (only used for the
 * fatal-error box at exit, which the STE does not show) and written in
 * one GEMDOS call at its end: a write a line was ~8 Fwrite calls at a
 * conversation's end on a real disk. A crash inside a conversation loses
 * its held lines (David's call). log_hold (1) / log_hold (0). */
static int held_on, held_n;

/* (stage 91) Outside a conversation too, from the main menu on: every
 * write to an SD drive keeps it busy for up to seconds after (DharkStar's
 * logs: the disk's slow and failed reads came right after lines written).
 * The lines are held and written together: 2 s after the last one, at most
 * every minute, or when the buffer is full, at an error or a crash, at
 * Alt+Help and at the end. log_idle () is called at each input poll */
static int burst_on;
static unsigned long burst_last, burst_wr;
#define LOG_HZ (*(volatile unsigned long *) 0x4baL)

extern volatile unsigned char hw_rd_busy;	/* (stage 57) hw.s: a disk
		 * write holds the interrupt mask too on a real hard disk */
static void
held_flush (void)
{
	if (held_n && streamOut)
	{
		hw_rd_busy = 1;
		fwrite (msgBuf, 1, held_n, streamOut);
		fflush (streamOut);
		hw_rd_busy = 0;
		if (burst_on)
			burst_wr = LOG_HZ;	/* (supervisor mode only) */
	}
	held_n = 0;
}

void
log_burst (void)
{
	extern int atari_flag_present (const char *);
	if (!atari_flag_present ("NOLOGHLD.TST"))
		burst_on = 1;
}

void
log_idle (void)
{
	if (held_n && !held_on && LOG_HZ - burst_last >= 400
			&& LOG_HZ - burst_wr >= 12000)
		held_flush ();
}

/* (stage 95) the game goes back to user mode (amain.c atari_shutdown): the
 * held lines now, and from here on a write a line - held_flush reads the
 * 200 Hz counter, which bus errors in user mode. Stages 91-94 did that in
 * the exit handler: two bombs and Pterm (-1) at every quit */
void
log_burst_end (void)
{
	held_flush ();
	held_on = burst_on = 0;
}

/* (stage 57) the held lines now (Alt+Help's mark in a conversation) */
void
log_flush_held (void)
{
	held_flush ();
}

void
log_hold (int on)
{
	extern int atari_flag_present (const char *);
	if (on && atari_flag_present ("NOLOGHLD.TST"))
		return;	/* (a write a line, as before) */
	if (!on && !burst_on)
		held_flush ();
	held_on = on;
}
#endif

static void
lockQueue (void)
{
	if (!qlock)
		return;

	LockMutex (qmutex);
}

static void
unlockQueue (void)
{
	if (!qlock)
		return;

	UnlockMutex (qmutex);
}

static void
removeExcess (int room)
{
	room = maxDisp - room;
	if (room < 0)
		room = 0;

	for ( ; qtotal > room; --qtotal, ++qtail)
		;
	qtail %= MAX_LOG_ENTRIES;
}

static int
acquireSlot (void)
{
	int slot;

	lockQueue ();
	
	removeExcess (1);
	slot = qhead;
	qhead = (qhead + 1) % MAX_LOG_ENTRIES;
	++qtotal;
	
	unlockQueue ();

	return slot;
}

// queues the non-threaded message when present
static void
queueNonThreaded (void)
{
	int slot;

	// This is not perfect. A race condition still exists
	// between buffering the no-thread message and setting
	// the noThreadReady flag. Neither does this prevent
	// the fully or partially overwritten message (by
	// another competing thread). But it is 'good enough'
	if (!noThreadReady)
		return;
	noThreadReady = false;

	slot = acquireSlot ();
	memcpy (queue[slot], msgNoThread, sizeof (msgNoThread));
}

void
log_init (int max_lines)
{
	int i;

	maxDisp = max_lines;
	streamOut = stderr;

	// pre-term queue strings
	for (i = 0; i < MAX_LOG_ENTRIES; ++i)
		queue[i][MAX_LOG_ENTRY_SIZE - 1] = '\0';
	
	msgBuf[sizeof (msgBuf) - 1] = '\0';
	msgNoThread[sizeof (msgNoThread) - 1] = '\0';

	// install exit handlers
	atexit (exitCallback);
}

void
log_initThreads (void)
{
	qmutex = CreateMutex ("Logging Lock", SYNC_CLASS_RESOURCE);
	qlock = 1;
}

int
log_exit (int code)
{
	showBox = false;

	if (qlock)
	{
		qlock = 0;
		DestroyMutex (qmutex);
		qmutex = 0;
	}

	return code;
}

void
log_setLevel (int level)
{
	maxLevel = level;
	//maxStreamLevel = level;
}

FILE *
log_setOutput (FILE *out)
{
	FILE *old = streamOut;
	streamOut = out;
	
	return old;
}

void
log_addV (log_Level level, const char *fmt, va_list list)
{
	log_Entry full_msg;
#ifdef __ATARI__
	if ((int)level > maxStreamLevel && (int)level > maxLevel)
		return;	/* (formatting cost ~10k cycles a message) */
#endif
	vsnprintf (full_msg, sizeof (full_msg) - 1, fmt, list);
	full_msg[sizeof (full_msg) - 1] = '\0';
	
	if ((int)level <= maxStreamLevel && streamOut)	/* (stage 55: no
			 * UQM.LOG on a write-protected disk) */
	{
#ifdef __ATARI__
		{	/* (stage 25) one fwrite: fprintf's "%s\n" went through putc,
			 * an fwrite a character (~1200 cycles each) */
			size_t n = strlen (full_msg);
			full_msg[n] = '\n';
			if ((held_on || burst_on) && (int)level > maxLevel
					&& n + 1 < sizeof (msgBuf))
			{	/* (stage 51) held: copied, written at the hold's end */
				if (held_n + n + 1 > sizeof (msgBuf))
					held_flush ();
				memcpy (msgBuf + held_n, full_msg, n + 1);
				held_n += n + 1;
				burst_last = LOG_HZ;
				return;	/* (an error is never held: written at
						 * once and queued, below) */
			}
			held_flush ();	/* (order kept) */
			hw_rd_busy = 1;
			fwrite (full_msg, 1, n + 1, streamOut);
			hw_rd_busy = 0;
			full_msg[n] = '\0';
		}
		fflush (streamOut);
#else
		fprintf (streamOut, "%s\n", full_msg);
#endif
	}

	if ((int)level <= maxLevel)
	{
		int slot;

		queueNonThreaded ();
		
		slot = acquireSlot ();
		memcpy (queue[slot], full_msg, sizeof (queue[0]));
	}
}

void
log_add (log_Level level, const char *fmt, ...)
{
	va_list list;

	va_start (list, fmt);
	log_addV (level, fmt, list);
	va_end (list);
}

// non-threaded version of 'add'
// uses single-instance static storage with entry into the
// queue delayed until the next threaded 'add' or 'exit'
void
log_add_nothreadV (log_Level level, const char *fmt, va_list list)
{
	log_Entry full_msg;
	vsnprintf (full_msg, sizeof (full_msg) - 1, fmt, list);
	full_msg[sizeof (full_msg) - 1] = '\0';
	
	if ((int)level <= maxStreamLevel && streamOut)	/* (stage 55: no
			 * UQM.LOG on a write-protected disk) */
	{
#ifdef __ATARI__
		held_flush ();
#endif
		fprintf (streamOut, "%s\n", full_msg);
	}

	if ((int)level <= maxLevel)
	{
		memcpy (msgNoThread, full_msg, sizeof (msgNoThread));
		noThreadReady = true;
	}
}

void
log_add_nothread (log_Level level, const char *fmt, ...)
{
	va_list list;

	va_start (list, fmt);
	log_add_nothreadV (level, fmt, list);
	va_end (list);
}

void
log_showBox (bool show, bool err)
{
	showBox = show;
	errorBox = err;
#ifdef __ATARI__
	if (show && err)
	{	/* (stage 55) UQM asks for its fatal error box (none on the STE):
		 * amain.c shows this after the machine is restored, unless a
		 * more precise reason was set (atari_set_fatal) */
		extern char atari_fatal_msg[256];
		if (!atari_fatal_msg[0])
			strcpy (atari_fatal_msg, "The game stopped with an error.\r\n"
					" UQM.LOG (next to UQM.PRG) has the\r\n details.");
	}
#endif
}

// sets the maximum log lines captured for the final
// display to the user on failure exit
void
log_captureLines (int num)
{
	if (num > MAX_LOG_ENTRIES)
		num = MAX_LOG_ENTRIES;
	if (num < 1)
		num = 1;
	maxDisp = num;

	// remove any extra lines already on queue
	lockQueue ();
	removeExcess (0);
	unlockQueue ();
}

static void
exitCallback (void)
{
#ifdef __ATARI__
	held_flush ();	/* (a quit inside a conversation) */
	held_on = 0;
	showBox = false;	/* (no message box on the STE: msgbox_stub.c
						 * would only log that it has none) */
#endif
	if (showBox)
		displayLog (errorBox);

	log_exit (0);
}

static void
displayLog (bool isError)
{
	char *p = msgBuf;
	int left = sizeof (msgBuf) - 1;
	int len;
	int ptr;

	if (isError)
	{
		strcpy (p, "The Ur-Quan Masters encountered a fatal error.\n"
				"Part of the log follows:\n\n");
		len = strlen (p);
		p += len;
		left -= len;
	}

	// Glue the log entries together
	// Locking is not a good idea at this point and we do not
	// really need it -- the worst that can happen is we get
	// an extra or an incomplete message
	for (ptr = qtail; ptr != qhead && left > 0;
			ptr = (ptr + 1) % MAX_LOG_ENTRIES)
	{
		len = strlen (queue[ptr]) + 1;
		if (len > left)
			len = left;
		memcpy (p, queue[ptr], len);
		p[len - 1] = '\n';
		p += len;
		left -= len;
	}

	// Glue the non-threaded message if present
	if (noThreadReady)
	{
		noThreadReady = false;
		len = strlen (msgNoThread);
		if (len > left)
			len = left;
		memcpy (p, msgNoThread, len);
		p += len;
		left -= len;
	}
	
	*p = '\0';

	log_displayBox ("The Ur-Quan Masters", isError, msgBuf);
}

