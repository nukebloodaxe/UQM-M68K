/* amain.c - TOS start-up and the main-thread pump */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <mint/osbind.h>
#include "libs/graphics/gfx_common.h"
#include "libs/inplib.h"
#include "uqm/starcon.h"
#include "atari/atari.h"

extern void __mallocChunkSize (size_t);
static void *old_ssp;
static int started;

void
atari_shutdown (void)
{
	if (!started)
		return;
	started = 0;
	hw_border (0);
	hw_exit ();
	if (old_ssp)
		Super (old_ssp);
	old_ssp = NULL;
}

void
atari_startup (void)
{
	long free_mem;
	/* one big arena for malloc: TOS 1.x can only track a few dozen
	 * Malloc blocks; keep 64 KB for GEMDOS buffers and the stack */
	free_mem = (long) Malloc (-1L);
	if (free_mem > 128 * 1024L)
		__mallocChunkSize (free_mem - 64 * 1024L);

	old_ssp = (void *) Super (0L);
	hw_init ();
	started = 1;
	atexit (atari_shutdown);
}

#include "libs/log.h"
void
atari_main_pump (void)
{
	TFB_ProcessEvents ();
	ProcessUtilityKeys ();
	TFB_FlushGraphics ();
	if (QuitPosted)
	{
		/* Ctrl+Alt+Undo: leave at once, restoring the machine */
		exit (0);
	}
}

/* Test hooks: a file of this name in the game folder triggers a one-shot
 * shortcut (used by the Hatari scripts). */
int
atari_test_flag (const char *name)
{
	static char used[4][16];
	int i;
	FILE *f;
	for (i = 0; i < 4; i++)
		if (!strcmp (used[i], name))
			return 0;
	f = fopen (name, "rb");
	if (!f)
		return 0;
	fclose (f);
	for (i = 0; i < 4; i++)
		if (!used[i][0])
		{
			strncpy (used[i], name, 15);
			break;
		}
	return 1;
}

/* empty: a breakpoint target for tools/prof.sh (BPOFF=atari_prof_mark) */
void __attribute__ ((noinline))
atari_prof_mark (void)
{
}

void __attribute__((noinline))
atari_prof_mark2 (void)
{
	__asm__ volatile ("");
}
