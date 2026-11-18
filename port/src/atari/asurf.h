/* asurf.h - (stage 27) the optional planet surface pack (asurf.c) */
#ifndef ASURF_H
#define ASURF_H
int atari_surf_load (unsigned long seed, int type, signed char *terr, int w,
		int h, unsigned long *rng0, unsigned long *rng1, int *crater);
int atari_surf_light (signed char *topo, int w, int h);
void atari_surf_drop (void);
void atari_surf_stats (long *hits, long *miss);
void atari_surf_row_hook (signed char *mrow, int y);
#endif
