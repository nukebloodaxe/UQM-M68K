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
/* athread.c - single-threaded replacement for libs/threads on TOS.
 *
 * UQM runs the game in a "Starcon2Main" thread while the main thread pumps
 * events and flushes the draw-command queue. Here there is one thread:
 * every point where the game would block or sleep calls atari_pump(),
 * which does the main thread's work. Mutexes are no-ops.
 */
#include <stdlib.h>
#include <string.h>
#include "libs/threadlib.h"
#include "libs/timelib.h"
#include "libs/log.h"
#include "atari.h"
#include "uqm/autoplay.h"

static ThreadLocal tl_main;
static int pump_depth;

void (*atari_pump_hook) (void);

void
atari_pump (void)
{
	{ extern void asnd_poll (void); asnd_poll (); }	/* music read-ahead */
	{ extern int afade_on; extern void afade_poll (void); if (afade_on) afade_poll (); }	/* music fades */
	if (pump_depth)
		return;		/* not re-entrant (flush callbacks may sleep) */
	pump_depth++;
	if (atari_pump_hook)
		atari_pump_hook ();
	pump_depth--;
}

void
InitThreadSystem (void)
{
	memset (&tl_main, 0, sizeof tl_main);
	tl_main.flushSem = CreateSemaphore (0, "FlushGraphics", 0);
}
void UnInitThreadSystem (void) { }

ThreadLocal *CreateThreadLocal (void)
{
	ThreadLocal *tl = calloc (1, sizeof *tl);
	return tl;
}
void DestroyThreadLocal (ThreadLocal *tl) { if (tl != &tl_main) free (tl); }
ThreadLocal *GetMyThreadLocal (void) { return &tl_main; }

/* Threads: StartThread of the game main is handled by the caller (uqm.c
 * runs Starcon2Main directly); anything else is a programming error here. */
Thread
CreateThread_Core (ThreadFunction func, void *data, SDWORD stackSize
#ifdef NAMED_SYNCHRO
		, const char *name
#endif
		)
{
	(void) func; (void) data; (void) stackSize;
#ifdef NAMED_SYNCHRO
	log_add (log_Warning, "CreateThread(%s) ignored on Atari", name);
#endif
	return NULL;
}

void
StartThread_Core (ThreadFunction func, void *data, SDWORD stackSize
#ifdef NAMED_SYNCHRO
		, const char *name
#endif
		)
{
	(void) func; (void) data; (void) stackSize;
#ifdef NAMED_SYNCHRO
	log_add (log_Warning, "StartThread(%s) ignored on Atari", name);
#endif
}

void DestroyThread (Thread t) { (void) t; }
void WaitThread (Thread t, int *status) { (void) t; if (status) *status = 0; }
void FinishThread (Thread t) { (void) t; }
void ProcessThreadLifecycles (void) { }
void PrintThreadsStats (void) { }

void (*atari_sleep_job) (TimeCount until, int vt);

/* (stage 32) the input loops spin here (DoInput: the orbit and scan menus
 * do not sleep): one slice of the sleep job each time (until = 0) */
void
TaskSwitch (void)
{
	if (autoplay_vtime)
		autoplay_taskswitch ();
	else if (atari_sleep_job)
		atari_sleep_job (0, 0);
	atari_pump ();
}

/* (stage 32) work for a sleep's spare time (plangen.c: the lander's
 * surface while in orbit); vt: under the autoplay's virtual clock */

void
SleepThreadUntil (TimeCount wakeTime)
{
	if (atari_sleep_job)
		atari_sleep_job (wakeTime, autoplay_vtime);
	if (autoplay_vtime && autoplay_sleep (wakeTime))
	{	/* virtual time: no waiting */
		atari_pump ();
		return;
	}
	do
	{
		atari_pump ();
		atari_idle ();
	} while ((long) (wakeTime - GetTimeCounter ()) > 0);
}

void SleepThread (TimePeriod p) { SleepThreadUntil (GetTimeCounter () + p); }
void HibernateThread (TimePeriod p) { SleepThread (p); }
void HibernateThreadUntil (TimeCount t) { SleepThreadUntil (t); }

/* Synchronisation objects: counters only. */
typedef struct { long count; } ASem;

Semaphore
CreateSemaphore_Core (DWORD initial
#ifdef NAMED_SYNCHRO
		, const char *name, DWORD syncClass
#endif
		)
{
	ASem *s = malloc (sizeof *s);
#ifdef NAMED_SYNCHRO
	(void) name; (void) syncClass;
#endif
	s->count = initial;
	return s;
}
void DestroySemaphore (Semaphore s) { free (s); }
void
SetSemaphore (Semaphore s)
{
	ASem *a = s;
	int guard = 0;
	while (a->count <= 0 && guard++ < 10000)
		atari_pump ();
	if (a->count > 0)
		a->count--;
}
void ClearSemaphore (Semaphore s) { ((ASem *) s)->count++; }

static char dummy_sync;

Mutex
CreateMutex_Core (
#ifdef NAMED_SYNCHRO
		const char *name, DWORD syncClass
#else
		void
#endif
		)
{
#ifdef NAMED_SYNCHRO
	(void) name; (void) syncClass;
#endif
	return &dummy_sync;
}
void DestroyMutex (Mutex m) { (void) m; }
void LockMutex (Mutex m) { (void) m; }
void UnlockMutex (Mutex m) { (void) m; }

RecursiveMutex
CreateRecursiveMutex_Core (
#ifdef NAMED_SYNCHRO
		const char *name, DWORD syncClass
#else
		void
#endif
		)
{
	int *d = calloc (1, sizeof (int));
#ifdef NAMED_SYNCHRO
	(void) name; (void) syncClass;
#endif
	return d;
}
void DestroyRecursiveMutex (RecursiveMutex m) { free (m); }
void LockRecursiveMutex (RecursiveMutex m) { if (m) (*(int *) m)++; }
void UnlockRecursiveMutex (RecursiveMutex m) { if (m) (*(int *) m)--; }
int GetRecursiveMutexDepth (RecursiveMutex m) { return m ? *(int *) m : 0; }

CondVar
CreateCondVar_Core (
#ifdef NAMED_SYNCHRO
		const char *name, DWORD syncClass
#else
		void
#endif
		)
{
#ifdef NAMED_SYNCHRO
	(void) name; (void) syncClass;
#endif
	return &dummy_sync;
}
void DestroyCondVar (CondVar c) { (void) c; }
/* The game waits on a condvar for the "main thread" to do something
 * (usually flush the draw queue): do that work now. */
void WaitCondVar (CondVar c) { (void) c; atari_pump (); }
void SignalCondVar (CondVar c) { (void) c; }
void BroadcastCondVar (CondVar c) { (void) c; }
