/* aplanet.h - the STE's rotating planet (aplanet.c) */
#ifndef ATARI_APLANET_H_
#define ATARI_APLANET_H_
#define AP_R 37			/* plangen.c RADIUS */
#define AP_D (2 * AP_R + 1)	/* DIAMETER */
#define AP_SPAN 75		/* SPHERE_SPAN_X (= MAP_HEIGHT) */
#define AP_QBIAS 16		/* light levels: 16 = 1.0; a pixel's level */
#define AP_Q 49			/* + the texel's variance runs -16..32 */
extern int ap_count;
void ap_setup (int locx, int locy, int tilt, int tw, int maph);
unsigned short ap_texel (int i, int lvf);
void ap_shade (unsigned short *shade, const Color *pal, int n,
		const unsigned char *used, int shielded,
		int (*pen_of) (int r, int g, int b), const Color *hw);
void ap_render (unsigned char *out, const unsigned short *tex, int offset,
		const unsigned short *shade);
#endif
