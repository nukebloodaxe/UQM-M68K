/* asound.h - interface between the UQM sound layer and the DMA-sound kernel */
#ifndef ATARI_ASOUND_H_
#define ATARI_ASOUND_H_
#include "libs/sndlib.h"
void asnd_init (void);
void asnd_exit (void);
void asnd_play (int ch, const signed char *data, unsigned long len, unsigned long rate);
void asnd_stop (int ch);
int asnd_playing (int ch);
void asnd_volume (int ch, int vol);
void asnd_forget (TFB_SoundSample *s);
void asnd_music_play (const unsigned char *mod, unsigned long len, int loop);
void asnd_music_stop (void);
int asnd_music_playing (void);
void asnd_music_pause (int on);
void asnd_music_volume (int vol);
void asnd_music_stop_if (TFB_SoundSample *s);
#endif
