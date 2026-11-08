/* agfx.h - Atari graphics back end extras */
#ifndef ATARI_AGFX_H_
#define ATARI_AGFX_H_
#include "libs/gfxlib.h"
extern Color atari_pal[16];
extern long atari_pal_version;
void atari_set_palette (const Color *p);
void atari_set_default_palette (void);
#endif
