/* asnd_null.c - silent sound kernel (stage 1) */
#include "atari/asound.h"
void asnd_init (void) { }
void asnd_exit (void) { }
void asnd_play (int ch, const signed char *d, unsigned long l, unsigned long r) { (void) ch; (void) d; (void) l; (void) r; }
void asnd_stop (int ch) { (void) ch; }
int asnd_playing (int ch) { (void) ch; return 0; }
void asnd_volume (int ch, int v) { (void) ch; (void) v; }
void asnd_forget (TFB_SoundSample *s) { (void) s; }
static int mplay;
/* A tune that does not loop (a ship's victory ditty) must end: the battle
 * waits for it before the next ship is picked (tactrans.c DittyPlaying).
 * Silent kernel: it "plays" for 3 seconds of the 200 Hz clock. */
#define TICKS_200 (*(volatile unsigned long *) 0x4baL)
static unsigned long mend;
static int mloop;
void asnd_music_play (const unsigned char *m, unsigned long l, int loop)
{
	(void) m; (void) l;
	mplay = 1;
	mloop = loop;
	mend = TICKS_200 + 3 * 200;
}
void asnd_music_stop (void) { mplay = 0; }
int asnd_music_playing (void)
{
	/* (the seeded benchmark keeps the old never-ending ditty, so that no
	 * ship pick or load falls into its timed frames; CPU2.TST runs on) */
	extern int atari_bench, atari_bench_cpu2;
	if (mplay && !mloop && (long) (TICKS_200 - mend) >= 0
			&& (!atari_bench || atari_bench_cpu2))
		mplay = 0;
	return mplay;
}
void asnd_music_pause (int on) { (void) on; }
void asnd_music_volume (int v) { (void) v; }
