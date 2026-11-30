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
#include <mint/osbind.h>
extern void hw_init(void), hw_exit(void), hw_set_screen(void*), hw_border(int);
extern volatile long hw_vbl_count; extern unsigned short hw_pal_shadow[16]; extern volatile char hw_pal_dirty;
static unsigned short buf[(160*290+512)/2];
int main(void){ void *old=(void*)Super(0L); unsigned short *s=(unsigned short*)(((long)buf+255)&~255L);
 int y,x; for(y=0;y<240;y++) for(x=0;x<20;x++){ unsigned short *w=s+y*80+x*4; w[0]=0x5555; w[1]=0x3333; w[2]=0x0f0f; w[3]=0x00ff; }
 hw_init(); for(y=0;y<16;y++) { int r=(y&1)?7:0, g=(y&2)?7:0, b=(y&4)?7:0; if(y&8){r=r?7:3;g=g?7:3;b=b?7:3;} hw_pal_shadow[y]=(r<<8)|(g<<4)|b; } hw_pal_dirty=1;
 hw_set_screen(s); hw_border(1); { long t=hw_vbl_count; while(hw_vbl_count<t+3000); }
 hw_exit(); Super(old); return 0; }
