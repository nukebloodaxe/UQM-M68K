/* atari.h - shared declarations for the Atari STE platform layer */
#ifndef ATARI_ATARI_H_
#define ATARI_ATARI_H_

/* hw.s */
extern void hw_init (void);
extern void hw_exit (void);
extern void hw_set_screen (void *addr);
extern void hw_flip (void *addr);
extern void * volatile hw_flip_addr;
extern void hw_border (int on);
extern long hw_ticks (void);
extern volatile long hw_vbl_count;
extern unsigned short hw_pal_shadow[16];
extern volatile unsigned char hw_pal_dirty;
extern volatile unsigned char kbd_state[128];
extern volatile unsigned char kbd_fifo[64];
extern volatile unsigned short kbd_head, kbd_tail;
extern volatile unsigned char joy_state[2];
extern void (*hw_vbl_hook) (void);

/* athread.c */
void atari_pump (void);
extern void (*atari_pump_hook) (void);

/* atime.c */
void atari_idle (void);
unsigned long atari_ms (void);

/* agfx.c */
void atari_gfx_present (void);
void atari_prof_mark (void);
void atari_arena_begin (void);
void atari_arena_end (void);
void atari_arena_stop (void);

/* amain.c */
void atari_startup (void);
void atari_main_pump (void);
void atari_shutdown (void);
int atari_test_flag (const char *name);

#define ATARI_SCREEN_W 320
#define ATARI_SCREEN_H 240

#endif
