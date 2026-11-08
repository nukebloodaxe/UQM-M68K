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
void asnd_music_play (const unsigned char *m, unsigned long l, int loop) { (void) m; (void) l; (void) loop; mplay = 1; }
void asnd_music_stop (void) { mplay = 0; }
int asnd_music_playing (void) { return mplay; }
void asnd_music_pause (int on) { (void) on; }
void asnd_music_volume (int v) { (void) v; }
