/* atime.c - time base from the 200 Hz system timer ($4ba) */
#include "libs/timelib.h"
#include "atari.h"

static unsigned long t0;

void NativeInitTimeSystem (void) { t0 = hw_ticks (); }
void NativeUnInitTimeSystem (void) { }

/* ONE_SECOND = 840 = 4.2 per 5 ms tick */
TimeCount
NativeGetTimeCounter (void)
{
	unsigned long t = hw_ticks () - t0;
	return (TimeCount) ((t * 21) / 5);
}

unsigned long
atari_ms (void)
{
	return (hw_ticks () - t0) * 5;
}

/* Nothing to wait for but the next tick; keep it cheap. */
void
atari_idle (void)
{
}
