; UQM-M68K - The Ur-Quan Masters for the Atari STE
; Copyright (C) 2026 Nuke Bloodaxe
;
; This program is free software; you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation; either version 2 of the License, or
; (at your option) any later version.
;
; This program is distributed in the hope that it will be useful,
; but WITHOUT ANY WARRANTY; without even the implied warranty of
; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
; GNU General Public License for more details.
;
; amisc.s - small loops for agfx.c (68000, vasm -Felf), stage 18
;
; void asparse (void *base, const unsigned short *list, long n, long pen)
;
; Sets n pixels to one pen. list = n x {word byte offset of the pixel's
; 16-pixel group from base (4 interleaved plane words there), word bit
; mask}. The sparse colour-cycled overlays (agfx.c sparse_stamp: the
; shipyard's power lines), one call per palette index.

	xdef	asparse
	section	.text,code

XPIX	macro				; \1 = pen
	move.w	(a1)+,d0
	lea	(a0,d0.l),a2
	move.w	(a1)+,d1
	ifne	(\1)-15
	move.w	d1,d2
	not.w	d2
	endc
	ifne	(\1)&1
	or.w	d1,(a2)+
	else
	and.w	d2,(a2)+
	endc
	ifne	(\1)&2
	or.w	d1,(a2)+
	else
	and.w	d2,(a2)+
	endc
	ifne	(\1)&4
	or.w	d1,(a2)+
	else
	and.w	d2,(a2)+
	endc
	ifne	(\1)&8
	or.w	d1,(a2)
	else
	and.w	d2,(a2)
	endc
	endm

XVAR	macro				; \1 = pen
xp_\1:	XPIX	\1
	dbra	d3,xp_\1
	bra	sp_out
	endm

asparse:
	movem.l	d2-d3/a2,-(sp)
	move.l	16(sp),a0
	move.l	20(sp),a1
	move.l	24(sp),d3
	ble.s	sp_out
	subq.l	#1,d3
	move.l	28(sp),d1
	and.w	#15,d1
	add.w	d1,d1
	add.w	d1,d1
	lea	sp_tab(pc),a2
	move.l	(a2,d1.w),a2
	moveq	#0,d0
	jmp	(a2)
sp_out:	movem.l	(sp)+,d2-d3/a2
	rts

	XVAR	0
	XVAR	1
	XVAR	2
	XVAR	3
	XVAR	4
	XVAR	5
	XVAR	6
	XVAR	7
	XVAR	8
	XVAR	9
	XVAR	10
	XVAR	11
	XVAR	12
	XVAR	13
	XVAR	14
	XVAR	15

	; (in .text: reached pc-relative)
	even
sp_tab:	dc.l	xp_0,xp_1,xp_2,xp_3,xp_4,xp_5,xp_6,xp_7
	dc.l	xp_8,xp_9,xp_10,xp_11,xp_12,xp_13,xp_14,xp_15

; void ascope (unsigned short **rowp, const unsigned char *ext, long ncols,
;		long bit, long off, long pen)
;
; The comm oscilloscope's trace (agfx.c atari_scope_fast): ext[1..ncols]
; are the rows of columns 0..ncols-1 (ext[0] = ext[1], ext[ncols+1] =
; ext[ncols]); column c is one vertical run - from its row, half the line
; to the next column's and the rest of the line from the previous one.
; rowp[row] = the screen row's start; bit / off (bytes) = column 0's
; bit and group; pen = the trace's pen.

	xdef	ascope

SRUN	macro				; \1 = pen
sr_\1:
	ifne	(\1)&1
	or.w	d5,(a1)
	else
	and.w	d7,(a1)
	endc
	ifne	(\1)&2
	or.w	d5,2(a1)
	else
	and.w	d7,2(a1)
	endc
	ifne	(\1)&4
	or.w	d5,4(a1)
	else
	and.w	d7,4(a1)
	endc
	ifne	(\1)&8
	or.w	d5,6(a1)
	else
	and.w	d7,6(a1)
	endc
	lea	160(a1),a1
	dbra	d2,sr_\1
	rts
	endm

ascope:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),a2		; rowp
	move.l	44(sp),a0		; ext
	move.l	48(sp),d0		; ncols
	ble	sc_out
	lea	1(a0,d0.l),a4		; end: &ext[ncols + 1]
	addq.l	#1,a0			; &ext[1]
	move.l	52(sp),d5		; bit
	move.l	56(sp),d6		; off
	move.l	60(sp),d0
	and.w	#15,d0
	add.w	d0,d0
	add.w	d0,d0
	lea	sr_tab(pc),a3
	move.l	(a3,d0.w),a3
	move.w	d5,d7
	not.w	d7
sc_col:
	moveq	#0,d0
	move.b	(a0),d0			; yc
	move.w	d0,d1			; r0
	move.w	d0,d2			; r1
	moveq	#0,d3
	move.b	1(a0),d3
	sub.w	d0,d3			; next - yc
	bmi.s	sc_n1
	asr.w	#1,d3
	add.w	d3,d2
	bra.s	sc_pv
sc_n1:	neg.w	d3
	asr.w	#1,d3
	sub.w	d3,d1
sc_pv:	moveq	#0,d3
	move.b	-1(a0),d3		; previous
	move.w	d0,d4
	sub.w	d3,d4			; yc - previous
	beq.s	sc_pl
	bmi.s	sc_n2
	move.w	d4,d3			; came down: e = ad - ad/2 - 1 above yc
	asr.w	#1,d3
	sub.w	d3,d4
	subq.w	#1,d4
	move.w	d0,d3
	sub.w	d4,d3
	cmp.w	d1,d3
	bge.s	sc_pl
	move.w	d3,d1
	bra.s	sc_pl
sc_n2:	neg.w	d4			; came up: below yc
	move.w	d4,d3
	asr.w	#1,d3
	sub.w	d3,d4
	subq.w	#1,d4
	move.w	d0,d3
	add.w	d4,d3
	cmp.w	d2,d3
	ble.s	sc_pl
	move.w	d3,d2
sc_pl:	move.w	d1,d3
	add.w	d3,d3
	add.w	d3,d3
	move.l	(a2,d3.w),a1
	add.l	d6,a1
	sub.w	d1,d2			; rows - 1
	jsr	(a3)
	lsr.w	#1,d5
	bne.s	sc_nb
	move.w	#$8000,d5
	addq.l	#8,d6
sc_nb:	move.w	d5,d7
	not.w	d7
	addq.l	#1,a0
	cmp.l	a4,a0
	blt	sc_col
sc_out:	movem.l	(sp)+,d2-d7/a2-a4
	rts

	SRUN	0
	SRUN	1
	SRUN	2
	SRUN	3
	SRUN	4
	SRUN	5
	SRUN	6
	SRUN	7
	SRUN	8
	SRUN	9
	SRUN	10
	SRUN	11
	SRUN	12
	SRUN	13
	SRUN	14
	SRUN	15

	even
sr_tab:	dc.l	sr_0,sr_1,sr_2,sr_3,sr_4,sr_5,sr_6,sr_7
	dc.l	sr_8,sr_9,sr_10,sr_11,sr_12,sr_13,sr_14,sr_15

; ---------------------------------------------------------------------
; (stage 19) colormaps as the STE shows them
;
; long acm_same (const Color *a, const Color *b)
; a, b: 256 colours of 4 bytes r, g, b, a. 1 when no colour differs in the
; top 4 bits of r, g or b (the STE's 12 bits), else 0 (at the first).
; void acm_copy (Color *dst, const Color *src): 256 colours.
	xdef	acm_same
	xdef	acm_copy
	section	.text,code
acm_same:
	move.l	4(sp),a0
	move.l	8(sp),a1
	movem.l	d2-d3,-(sp)
	move.l	#$f0f0f000,d2
	move.w	#255,d1
.dl:	cmpm.l	(a0)+,(a1)+
	dbne	d1,.dl
	beq.s	.same			; count ran out on an equal pair
	move.l	-4(a0),d0
	move.l	-4(a1),d3
	eor.l	d3,d0
	and.l	d2,d0
	bne.s	.diff
	dbra	d1,.dl
.same:	moveq	#1,d0
	movem.l	(sp)+,d2-d3
	rts
.diff:	moveq	#0,d0
	movem.l	(sp)+,d2-d3
	rts

acm_copy:
	move.l	4(sp),a1
	move.l	8(sp),a0
	moveq	#63,d0
.cl:	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	dbra	d0,.cl
	rts

; void acb_words (const Color *c, unsigned short *out,
;		const unsigned char *nib)
; 256 colours -> STE palette words nib[r] << 8 | nib[g] << 4 | nib[b]
; (nib: a gun's STE nibble, agfx.c ste_nib).
	xdef	acb_words
acb_words:
	move.l	4(sp),a0
	move.l	8(sp),a1
	movem.l	d2/a2,-(sp)
	move.l	20(sp),a2
	move.w	#255,d1
	moveq	#0,d0
.wl:	moveq	#0,d2
	move.b	(a0)+,d0
	move.b	(a2,d0.w),d2
	lsl.w	#4,d2
	move.b	(a0)+,d0
	or.b	(a2,d0.w),d2
	lsl.w	#4,d2
	move.b	(a0)+,d0
	or.b	(a2,d0.w),d2
	addq.l	#1,a0
	move.w	d2,(a1)+
	dbra	d1,.wl
	movem.l	(sp)+,d2/a2
	rts

; long acb_bands (const unsigned short *rep, unsigned short *w,
;		const unsigned short *wt, const unsigned short *defw, long n)
; The comm bands' palette words (agfx.c cb_colours): n slots (bands * 16,
; pen = slot & 15); rep = $ffff: the default palette's word defw[pen],
; else wt[rep & 511]. Returns 1 when a word changed.
	xdef	acb_bands
acb_bands:
	movem.l	d2-d5/a2-a3,-(sp)
	move.l	28(sp),a0
	move.l	32(sp),a1
	move.l	36(sp),a2
	move.l	40(sp),a3
	move.l	44(sp),d1
	subq.w	#1,d1
	bmi.s	.bout0
	moveq	#-1,d3			; $ffff
	move.w	#511,d4
	moveq	#0,d5			; changed
	moveq	#0,d2			; pen * 2
.bl:	move.w	(a0)+,d0
	cmp.w	d3,d0
	beq.s	.bdef
	and.w	d4,d0
	add.w	d0,d0
	move.w	(a2,d0.w),d0
.bc:	cmp.w	(a1)+,d0
	beq.s	.bn
	move.w	d0,-2(a1)
	moveq	#1,d5
.bn:	addq.w	#2,d2
	and.w	#30,d2
	dbra	d1,.bl
	move.l	d5,d0
	movem.l	(sp)+,d2-d5/a2-a3
	rts
.bdef:	move.w	(a3,d2.w),d0
	bra.s	.bc
.bout0:	moveq	#0,d0
	movem.l	(sp)+,d2-d5/a2-a3
	rts

; (stage 21) void amark (const unsigned char *s, long n, unsigned char *used)
;
; used[s[i]] = 1 for i < n (n < 512K): the palette indices present in a
; run of rows (agfx.c cb_planar: which indices a comm band's rows use).
; 8 at a time, ~22 cycles a byte (the C loop was ~65).

	xdef	amark
	section	.text,code
amark:
	move.l	d2,-(sp)
	move.l	8(sp),a0
	move.l	12(sp),d1
	move.l	16(sp),a1
	moveq	#0,d0
	moveq	#1,d2
	move.w	d1,-(sp)
	lsr.l	#3,d1
	beq.s	am_rest
	subq.w	#1,d1
am_8:
	rept	8
	move.b	(a0)+,d0
	move.b	d2,(a1,d0.w)
	endr
	dbra	d1,am_8
am_rest:
	move.w	(sp)+,d1
	and.w	#7,d1
	beq.s	am_out
	subq.w	#1,d1
am_1:
	move.b	(a0)+,d0
	move.b	d2,(a1,d0.w)
	dbra	d1,am_1
am_out:
	move.l	(sp)+,d2
	rts

; long apath_hash (const unsigned char *s, unsigned long *ph,
;                  const unsigned char *cls)
;
; (stage 26) auio.c pack_find_rel's loop: h = h * 33 ^ c over the
; characters (h from *ph), refused (-1) at a character of class 1 (upper
; case, backslash) or of class 2 ('.', '/') after a '/' (or at the
; start); else the number of characters and *ph = h (the last character
; is s[n - 1]). ~90 cycles a character (the C: ~165).
	xdef	apath_hash
apath_hash:
	movem.l	d2-d3/a2,-(sp)
	move.l	16(sp),a0
	move.l	20(sp),a1
	move.l	24(sp),a2
	move.l	(a1),d1
	moveq	#'/',d3			; the previous character
	moveq	#0,d0
	move.l	a0,-(sp)
.ph_l:	move.b	(a0)+,d0
	beq.s	.ph_d
	move.b	(a2,d0.w),d2
	bne.s	.ph_c
.ph_h:	move.l	d1,d2
	lsl.l	#5,d2
	add.l	d2,d1
	eor.l	d0,d1
	move.b	d0,d3
	bra.s	.ph_l
.ph_c:	cmp.b	#1,d2
	beq.s	.ph_x
	cmp.b	#'/',d3
	bne.s	.ph_h
.ph_x:	addq.l	#4,sp
	moveq	#-1,d0
	bra.s	.ph_o
.ph_d:	move.l	d1,(a1)
	move.l	a0,d0
	sub.l	(sp)+,d0
	subq.l	#1,d0
.ph_o:	movem.l	(sp)+,d2-d3/a2
	rts

; (stage 28) void axlat (const void *src, void *dst, long n,
;                        const unsigned char *tab)
;
; dst[i] = tab[src[i]] for i < n (n < 4M): plangen.c RenderTopography
; (the map's palette index is a function of the elevation byte alone).
; 8 at a time, ~26 cycles a byte (the C loop was ~250).
	xdef	axlat
axlat:
	move.l	a2,-(sp)
	move.l	8(sp),a0
	move.l	12(sp),a1
	move.l	16(sp),d1
	move.l	20(sp),a2
	moveq	#0,d0
	move.w	d1,-(sp)
	lsr.l	#3,d1
	beq.s	.ax_r
	subq.l	#1,d1
.ax_8:
	rept	8
	move.b	(a0)+,d0
	move.b	(a2,d0.w),(a1)+
	endr
	dbra	d1,.ax_8
	sub.l	#$10000,d1
	bcc.s	.ax_8
.ax_r:	move.w	(sp)+,d1
	and.w	#7,d1
	beq.s	.ax_o
	subq.w	#1,d1
.ax_1:	move.b	(a0)+,d0
	move.b	(a2,d0.w),(a1)+
	dbra	d1,.ax_1
.ax_o:	move.l	(sp)+,a2
	rts

; (stage 28) void acount (const unsigned char *s, long n,
;                         unsigned short *cnt)
;
; cnt[s[i]]++ for i < n (n < 4M; each count must stay below 65536):
; plangen.c ste_sphere_texture (which map colours are used, how much).
	xdef	acount
acount:
	move.l	d2,-(sp)
	move.l	8(sp),a0
	move.l	12(sp),d1
	move.l	16(sp),a1
	moveq	#0,d0
	move.w	d1,-(sp)
	lsr.l	#3,d1
	beq.s	.ac_r
	subq.l	#1,d1
.ac_8:
	rept	8
	move.b	(a0)+,d0
	move.w	d0,d2
	add.w	d2,d2
	addq.w	#1,(a1,d2.w)
	endr
	dbra	d1,.ac_8
	sub.l	#$10000,d1
	bcc.s	.ac_8
.ac_r:	move.w	(sp)+,d1
	and.w	#7,d1
	beq.s	.ac_o
	subq.w	#1,d1
.ac_1:	move.b	(a0)+,d0
	move.w	d0,d2
	add.w	d2,d2
	addq.w	#1,(a1,d2.w)
	dbra	d1,.ac_1
.ac_o:	move.l	(sp)+,d2
	rts

; (stage 28) void atexrow (const unsigned char *s, const signed char *lv,
;              unsigned short *t, int n, const unsigned short *base,
;              const unsigned short *lvt)
;
; t[x] = base[s[x]] + lvt[(unsigned char) lv[x]] for x < n (n <= 65536):
; a row of the orbit sphere's texture (plangen.c ste_sphere_texture).
	xdef	atexrow
atexrow:
	movem.l	d2-d4/a2-a4,-(sp)
	movem.l	28(sp),a0-a2
	move.l	40(sp),d1
	move.l	44(sp),a3
	move.l	48(sp),a4
	moveq	#0,d0
	moveq	#0,d2
	subq.w	#1,d1
	bmi.s	.at_o
.at_1:	move.b	(a0)+,d0
	move.w	d0,d3
	add.w	d3,d3
	move.b	(a1)+,d2
	move.w	d2,d4
	add.w	d4,d4
	move.w	(a3,d3.w),d3
	add.w	(a4,d4.w),d3
	move.w	d3,(a2)+
	dbra	d1,.at_1
.at_o:	movem.l	(sp)+,d2-d4/a2-a4
	rts

; (stage 28) void avalid (signed char *p, long n, int last)
;
; plangen.c ValidateMap's second loop: an elevation more than 128 away
; from the one before it takes that one's value. n >= 1.
	xdef	avalid
avalid:
	movem.l	d2-d3,-(sp)
	move.l	12(sp),a0
	move.l	16(sp),d1
	move.l	20(sp),d0
	ext.w	d0
	subq.l	#1,d1
.av_l:	move.b	(a0)+,d2
	ext.w	d2
	move.w	d0,d3
	sub.w	d2,d3
	bpl.s	.av_p
	neg.w	d3
.av_p:	cmp.w	#128,d3
	bgt.s	.av_f
	move.w	d2,d0
	dbra	d1,.av_l
	sub.l	#$10000,d1
	bcc.s	.av_l
	movem.l	(sp)+,d2-d3
	rts
.av_f:	move.b	d0,-1(a0)
	dbra	d1,.av_l
	sub.l	#$10000,d1
	bcc.s	.av_l
	movem.l	(sp)+,d2-d3
	rts

; (stage 28) void alut_free (unsigned char *lut, const unsigned char *fix,
;      const unsigned short *wr, const unsigned short *wg,
;      const unsigned short *wb)
;
; agfx.c build_lut_free's loop: lut[c] for the 4096 4-bit colours c =
; (r, g, b), wr / wg / wb = [level][pen] word distances: the first best
; of the free pens 7, 8, 10, 11, 13, 15, then against fix[c] (the nearest
; of the other ten) - the lower pen on a tie (the first best of all 16).
FPEN	macro
	move.w	\1*2(a0),d3
	add.w	\1*2(a3),d3
	cmp.w	d2,d3
	bcc.s	.fp\@
	move.w	d3,d2
	moveq	#\1,d4
.fp\@:
	endm

	xdef	alut_free
alut_free:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a4
	move.l	52(sp),a2
	move.l	56(sp),a5
	move.l	60(sp),a6
	lea	-32(sp),sp
	move.l	sp,a0
	moveq	#15,d7
.lf_r:	move.l	a6,a1
	moveq	#15,d6
.lf_g:	moveq	#30,d0
.lf_s:	move.w	(a5,d0.w),d3
	add.w	(a1,d0.w),d3
	move.w	d3,(a0,d0.w)
	subq.w	#2,d0
	bpl.s	.lf_s
	lea	32(a1),a1
	move.l	96(sp),a3
	moveq	#15,d1
.lf_e:	move.w	14(a0),d2
	add.w	14(a3),d2
	moveq	#7,d4
	FPEN	8
	FPEN	10
	FPEN	11
	FPEN	13
	FPEN	15
	moveq	#0,d0
	move.b	(a2)+,d0
	move.w	d0,d5
	add.w	d5,d5
	move.w	(a0,d5.w),d3
	add.w	(a3,d5.w),d3
	cmp.w	d3,d2
	bcs.s	.lf_fr
	bne.s	.lf_fx
	cmp.b	d0,d4
	bcs.s	.lf_fr
.lf_fx:	move.b	d0,(a4)+
	lea	32(a3),a3
	dbra	d1,.lf_e
	bra.s	.lf_ge
.lf_fr:	move.b	d4,(a4)+
	lea	32(a3),a3
	dbra	d1,.lf_e
.lf_ge:	dbra	d6,.lf_g
	lea	32(a5),a5
	dbra	d7,.lf_r
	lea	32(sp),sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; ---------------------------------------------------------------------------
; (stage 29) void adither (signed char *map, long n, unsigned long *seed)
; plangen.c DitherMap: one SysGenRNG number per 4 points, its low byte for
; the first; each point += 4 - (byte & 7). The generator inline: exactly
; RandomContext_Random (random2.c, the Atari version's mulu.w steps).
	xdef	adither
	macro	RNG			; d0 seed -> d0 next (d1-d3 used)
	move.l	d0,d1
	swap	d1
	mulu.w	#33614,d1
	clr.w	d1
	swap	d1			; q
	move.w	d1,d2
	mulu.w	#62237,d2
	move.l	d0,d3
	sub.l	d2,d3
	move.w	d1,d2
	swap	d2
	clr.w	d2
	sub.l	d2,d3			; r
.w\@:	cmp.l	#127773,d3
	bcs.s	.k\@
	sub.l	#127773,d3
	addq.w	#1,d1
	bra.s	.w\@
.k\@:	move.w	d3,d0
	mulu.w	#16807,d0
	btst	#16,d3
	beq.s	.n\@
	add.l	#16807<<16,d0
.n\@:	move.w	d1,d2
	mulu.w	#2836,d2
	sub.l	d2,d0
	cmp.l	#$7fffffff,d0
	bls.s	.l\@
	sub.l	#$7fffffff,d0
	bra.s	.d\@
.l\@:	tst.l	d0
	bne.s	.d\@
	moveq	#1,d0
.d\@:
	endm

adither:
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	36(sp),a0
	move.l	40(sp),d7
	move.l	44(sp),a3
	move.l	(a3),d0
	lea	.dt(pc),a1
	moveq	#0,d4
	move.l	d7,d6
	lsr.l	#2,d6
	beq	.tail
	subq.w	#1,d6
.lp:	RNG
	move.b	d0,d4
	move.b	0(a1,d4.w),d5
	add.b	d5,(a0)+
	move.w	d0,d4
	lsr.w	#8,d4
	move.b	0(a1,d4.w),d5
	add.b	d5,(a0)+
	swap	d0
	move.b	d0,d4
	move.b	0(a1,d4.w),d5
	add.b	d5,(a0)+
	move.w	d0,d4
	lsr.w	#8,d4
	move.b	0(a1,d4.w),d5
	add.b	d5,(a0)+
	swap	d0
	dbra	d6,.lp
.tail:	and.w	#3,d7
	beq.s	.out
	RNG
	move.l	d0,d6
	subq.w	#1,d7
.tl:	move.b	d6,d4
	move.b	0(a1,d4.w),d5
	add.b	d5,(a0)+
	lsr.l	#8,d6
	dbra	d7,.tl
.out:	move.l	d0,(a3)
	movem.l	(sp)+,d2-d7/a2-a3
	rts
.dt:
	rept	32
	dc.b	4,3,2,1,0,-1,-2,-3
	endr

; (stage 30) asigil_copy (src, dst, ng, nr): one frame rectangle of the
; start-up sigil (asigil.c): nr rows of ng (1..10) 16-pixel groups, src
; packed (8 bytes a group), dst rows 160 bytes apart. An unrolled row of
; move.l entered by a jump: 5 cycles a byte (the C loop was ~8), ahead of
; the beam from the VBL on.
	xdef	asigil_copy
asigil_copy:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),a0
	move.l	16(sp),a1
	move.l	20(sp),d0
	move.l	24(sp),d1
	subq.w	#1,d1
	bmi.s	.out
	moveq	#10,d2
	sub.w	d0,d2
	add.w	d2,d2
	add.w	d2,d2		; (10 - ng) x 4 bytes of code skipped
.row:	move.l	a1,a2
	jmp	.tab(pc,d2.w)
.tab:
	rept	20
	move.l	(a0)+,(a2)+
	endr
	lea	160(a1),a1
	dbra	d1,.row
.out:	movem.l	(sp)+,d2/a2
	rts

; (stage 47) void apkey (const unsigned short *p, unsigned short *q,
;	unsigned short *m, long rows, long wpl, unsigned long x01,
;	unsigned long x23, long last)
; agfx.c pkey_canvas's loop: a planar canvas with a colour key pen ->
; its masked version. Per 16-pixel group: eq = the bits equal to the
; key (each plane word XORed with 0 / $ffff by the key's bit: x01 =
; planes 0:1, x23 = planes 2:3), mask = ~eq (the row's last group ANDed
; with last), the planes ANDed with the mask. ~150 cycles a group (the
; C loop ~420: the comm subtitle's cache, 1744 groups at each new page).
	xdef	apkey
apkey:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),a0
	move.l	44(sp),a1
	move.l	48(sp),a2
	move.l	52(sp),a4
	move.l	56(sp),d7
	move.l	60(sp),d4
	move.l	64(sp),d5
	move.l	68(sp),a3
	move.l	a4,d0
	ble.s	.pkout
	subq.w	#2,d7		; groups before the last, - 1
PKGRP	macro			; \1 = 1: the row's last group
	move.l	(a0)+,d0
	move.l	(a0)+,d1
	move.l	d0,d2
	eor.l	d4,d2
	move.l	d1,d3
	eor.l	d5,d3
	and.l	d3,d2
	move.w	d2,d3
	swap	d2
	and.w	d3,d2
	not.w	d2
	ifne	\1
	move.l	a3,d3
	and.w	d3,d2
	endc
	move.w	d2,(a2)+
	move.w	d2,d3
	swap	d2
	move.w	d3,d2
	and.l	d2,d0
	and.l	d2,d1
	move.l	d0,(a1)+
	move.l	d1,(a1)+
	endm
.pkrow:	move.w	d7,d6
	bmi.s	.pklast
.pkg:	PKGRP	0
	dbra	d6,.pkg
.pklast:
	PKGRP	1
	subq.l	#1,a4
	move.l	a4,d3
	bne.s	.pkrow
.pkout:	movem.l	(sp)+,d2-d7/a2-a4
	rts

; (stage 47) void atrace (const unsigned short *m, unsigned short *dm,
;	long h, long wpl, long wd)
; agfx.c atari_text_char_trace's mask: a glyph's mask m (h rows of wpl
; words) -> dm ((h + 2) rows of wd words, cleared here first): the
; glyph one row up, one row down, one pixel left and one right, ORed.
	xdef	atrace
atrace:
	movem.l	d2-d6/a2-a3,-(sp)
	move.l	32(sp),a0
	move.l	36(sp),a1
	move.l	40(sp),d6
	move.l	44(sp),d5	; wpl
	move.l	48(sp),d4	; wd
	subq.w	#1,d6
	bmi.s	.trout
	move.w	d6,d0		; (stage 47) dm cleared here: (h + 2) * wd
	addq.w	#3,d0		; words
	mulu.w	d4,d0
	move.l	a1,a2
	moveq	#0,d1
	subq.w	#1,d0
.trclr:	move.w	d1,(a2)+
	dbra	d0,.trclr
	move.w	d4,d0
	add.w	d0,d0		; wd * 2: the next row
	move.w	d0,a2
	add.w	d0,d0
	move.w	d0,a3		; the row after
	sub.w	d5,d4		; wd - wpl: 0 or 1
	subq.w	#1,d5		; wpl - 1
.trrow:	moveq	#0,d1
	move.w	d5,d0
.trg:	move.w	(a0)+,d1
	move.l	d1,d2
	lsr.l	#1,d2
	move.l	d1,d3
	lsr.l	#2,d3
	or.w	d1,d3
	or.w	d2,(a1)
	or.w	d3,(a1,a2.w)
	or.w	d2,(a1,a3.w)
	addq.l	#2,a1
	swap	d1
	dbra	d0,.trg
	tst.w	d4
	beq.s	.trnx
	clr.w	d1
	move.l	d1,d2
	lsr.l	#1,d2
	move.l	d1,d3
	lsr.l	#2,d3
	or.w	d2,(a1)
	or.w	d3,(a1,a2.w)
	or.w	d2,(a1,a3.w)
	addq.l	#2,a1
.trnx:	dbra	d6,.trrow
.trout:	movem.l	(sp)+,d2-d6/a2-a3
	rts

; (stage 47) void aglyph (const unsigned char *data, unsigned short *m,
;	long w, long h, long pitch)
; agfx.c glyph_mask's loop: a glyph's alpha bytes (h rows, pitch apart,
; w of them) -> its 1-bit mask (bit set: byte >= 128), rows of
; (w + 15) / 16 words, the last word's bits left-aligned. ~16 cycles a
; pixel (the C loop ~40).
	xdef	aglyph
aglyph:
	movem.l	d2-d7/a2,-(sp)
	move.l	32(sp),a0
	move.l	36(sp),a1
	move.l	40(sp),d6	; w (> 0)
	move.l	44(sp),d5	; h
	move.l	48(sp),d4	; pitch
	subq.w	#1,d5
	bmi.s	.agout
.agrow:	move.l	a0,a2
	move.w	d6,d3		; pixels left in the row
.aggrp:	moveq	#16,d2
	cmp.w	d2,d3
	bcc.s	.ag16
	move.w	d3,d2		; the last, partial word
.ag16:	sub.w	d2,d3
	moveq	#16,d7
	sub.w	d2,d7		; the left-align shift
	moveq	#0,d0
	subq.w	#1,d2
.agpix:	move.b	(a2)+,d1
	add.b	d1,d1		; X = the byte's top bit
	addx.w	d0,d0
	dbra	d2,.agpix
	lsl.w	d7,d0
	move.w	d0,(a1)+
	tst.w	d3
	bgt.s	.aggrp
	add.l	d4,a0
	dbra	d5,.agrow
.agout:	movem.l	(sp)+,d2-d7/a2
	rts

; ---------------------------------------------------------------- stage 48
; long acbp_pens (const unsigned char *ent, long n, const unsigned char *pm)
; agfx.c cbp_fill: a segment's entries (index, pen | 0x80 = check) against
; the band's pen table. Returns how many entries passed: n = all; less =
; the entry there needs the C side (a pen not known yet: 0xff, or a pen
; that differs from the file's).
	xdef	acbp_pens
acbp_pens:
	move.l	4(sp),a0
	move.l	8(sp),d1
	move.l	12(sp),a1
	move.l	d1,d0
	subq.w	#1,d1
	bmi.s	.cpend
	movem.l	d2-d3,-(sp)
	moveq	#0,d2
.cpent:	move.b	(a0)+,d2	; index
	move.b	(a1,d2.w),d3	; its pen
	cmp.b	#$ff,d3
	beq.s	.cpstop
	move.b	(a0)+,d2	; the file's
	bpl.s	.cpnext		; (not checked)
	and.b	#15,d2
	cmp.b	d2,d3
	bne.s	.cpstop
.cpnext:	moveq	#0,d2
	dbra	d1,.cpent
	movem.l	(sp)+,d2-d3
.cpend:	rts
.cpstop:	sub.l	d1,d0		; d0 = n - (left - 1) - 1
	subq.l	#1,d0
	movem.l	(sp)+,d2-d3
	rts

; void acbp_mask (unsigned short *m, long rows, long wpl, long last)
; an opaque frame's mask: wpl - 1 words of ones, then `last', each row
	xdef	acbp_mask
acbp_mask:
	move.l	4(sp),a0
	move.l	8(sp),d0
	move.l	12(sp),d1
	move.l	16(sp),a1
	subq.w	#1,d0
	bmi.s	.cmend
	move.l	d2,-(sp)
	subq.w	#2,d1		; full words - 1
	moveq	#-1,d2
.cmrow:	move.w	d1,-(sp)
	bmi.s	.cmlast
.cmw:	move.w	d2,(a0)+
	dbra	d1,.cmw
.cmlast:	move.w	a1,(a0)+
	move.w	(sp)+,d1
	dbra	d0,.cmrow
	move.l	(sp)+,d2
.cmend:	rts

; void aglor (unsigned short *d, const unsigned short *m, long h, long wpl,
;	long sh, long dstride)
; (stage 48) agfx.c's string mask: a glyph's 1-bit mask (h rows of wpl
; words) ORed in at bit offset sh (0-15) of d's first word; d's rows are
; dstride bytes apart and have a spare word on the right.
	xdef	aglor
aglor:
	movem.l	d2-d5/a2,-(sp)
	move.l	24(sp),a0
	move.l	28(sp),a1
	move.l	32(sp),d2
	move.l	36(sp),d3
	move.l	40(sp),d4
	move.l	44(sp),d5
	subq.w	#1,d2
	bmi.s	.goout
	subq.w	#1,d3
	bmi.s	.goout
.gorow:	move.l	a0,a2
	move.w	d3,d1
.gow:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.goz
	swap	d0
	lsr.l	d4,d0
	or.l	d0,(a2)
.goz:	addq.l	#2,a2
	dbra	d1,.gow
	add.l	d5,a0
	dbra	d2,.gorow
.goout:	movem.l	(sp)+,d2-d5/a2
	rts

; void atrline (const unsigned short *l, unsigned short *t, long rows,
;	long wl, long ws)
; (stage 48) the trace of a string mask: l = the first inner word of the
; row above t's first row's, rows of ws words (a zero word each side, wl
; inner); t gets rows of ws words (zero ends): each pixel set where l has
; one above, below, left or right of it.
	xdef	atrline
atrline:
	movem.l	d2-d5/a2-a4,-(sp)
	move.l	32(sp),a0
	move.l	36(sp),a1
	move.l	40(sp),d2
	move.l	44(sp),d3
	move.l	48(sp),d4
	add.l	d4,d4		; row bytes
	lea	(a0,d4.l),a0	; the row itself
	subq.w	#1,d2
	bmi.s	.tlout
	subq.w	#1,d3
	bmi.s	.tlout
.tlrow:	move.l	a0,a4
	move.l	a0,a2
	sub.l	d4,a2		; up
	lea	(a0,d4.l),a3	; down
	clr.w	(a1)+
	move.w	d3,d5
.tlw:	move.l	-2(a4),d0	; l[k-1]:l[k]
	lsr.l	#1,d0		; .w: one pixel right
	move.l	(a4),d1		; l[k]:l[k+1]
	lsl.l	#1,d1
	swap	d1		; .w: one pixel left
	or.w	d1,d0
	or.w	(a2)+,d0
	or.w	(a3)+,d0
	move.w	d0,(a1)+
	addq.l	#2,a4
	dbra	d5,.tlw
	clr.w	(a1)+
	add.l	d4,a0
	dbra	d2,.tlrow
.tlout:	movem.l	(sp)+,d2-d5/a2-a4
	rts

; (stage 48) agfx.c cb_pens' loops:
; void acb_moves (const unsigned short *s, long n, unsigned char *pen,
;	long M, long f): pen[s[i]] = f for the n slots s[i] < M
	xdef	acb_moves
acb_moves:
	move.l	4(sp),a0
	move.l	8(sp),d1
	move.l	12(sp),a1
	move.l	16(sp),d0
	subq.w	#1,d1
	bmi.s	.cmvo
	move.l	d2,-(sp)
	move.l	24(sp),d2
.cmv:	move.w	(a0)+,d0	; (M in d0's high word? no: compare words)
	cmp.w	22(sp),d0	; M (low word of the argument)
	bcc.s	.cmvn
	move.b	d2,(a1,d0.w)
.cmvn:	dbra	d1,.cmv
	move.l	(sp)+,d2
.cmvo:	rts

; void acb_pm (const unsigned short *mem, long M, const unsigned char *pen,
;	unsigned char *pm0, unsigned char *pm1): member i ((cm - 10) << 8 |
;	index) -> pm0[index] = pen[i] (cm 10), pm1[index] (cm 11; pm1 NULL:
;	left out)
	xdef	acb_pm
acb_pm:
	movem.l	d2-d3/a2-a3,-(sp)
	move.l	20(sp),a0
	move.l	24(sp),d1
	move.l	28(sp),a1
	move.l	32(sp),a2
	move.l	36(sp),a3
	subq.w	#1,d1
	bmi.s	.cpmo
	moveq	#0,d0
.cpm:	move.w	(a0)+,d0
	move.b	(a1)+,d2
	btst	#8,d0
	bne.s	.cpm1
	move.b	d2,(a2,d0.w)
	dbra	d1,.cpm
	bra.s	.cpmo
.cpm1:	move.l	a3,d3
	beq.s	.cpmn
	and.w	#255,d0
	move.b	d2,(a3,d0.w)
.cpmn:	dbra	d1,.cpm
.cpmo:	movem.l	(sp)+,d2-d3/a2-a3
	rts

;---------------------------------------------------------------------------
; (stage 49) const char *aani_scan (const char *l, char *name, int *v)
;
; gfxload.c's .ani line: sscanf (l, "%s %d %d %d %d", ...) as
; atari_scan_ani did it in C (~3.5k cycles a line): white space, a token
; (copied to name and terminated, unless name is NULL), then up to four
; decimal numbers with an optional sign into v[0..3], stopping at the first
; that is not there and leaving it and the rest unchanged. A '\n' ends the
; line as a NUL does (so the line can be read in place in the .ani text:
; the old way saw '\n' then the NUL of fgets' copy). Returns where it
; stopped (at the line's end when the line is whole).
	xdef	aani_scan
	section	.text,code
aani_scan:
	movem.l	d2-d3/a2-a3,-(sp)
	move.l	20(sp),a0		; l
	move.l	24(sp),a1		; name
	move.l	28(sp),a2		; v
	lea	aani_cls(pc),a3
	moveq	#0,d0
.as_w0:	move.b	(a0)+,d0
	move.b	(a3,d0.w),d1
	subq.b	#1,d1
	beq.s	.as_w0			; white space
	bpl.s	.as_end1		; the end (NUL, '\n')
	; the token's first character is in d0, a0 one past it
	cmp.w	#0,a1
	beq.s	.as_sk
.as_cp:	move.b	d0,(a1)+
	move.b	(a0)+,d0
	tst.b	(a3,d0.w)
	beq.s	.as_cp
	clr.b	(a1)
	bra.s	.as_num
.as_sk:	move.b	(a0)+,d0
	tst.b	(a3,d0.w)
	beq.s	.as_sk
.as_num:
	; d0 = the character after the token, a0 one past it
	moveq	#3,d3			; four numbers at most
.as_n:	move.b	(a3,d0.w),d1
	subq.b	#1,d1
	bne.s	.as_n1			; not white space
	move.b	(a0)+,d0
	bra.s	.as_n
.as_n1:	moveq	#0,d2			; the sign: 0 +, 1 -
	cmp.b	#'-',d0
	bne.s	.as_p
	moveq	#1,d2
	bra.s	.as_sg
.as_p:	cmp.b	#'+',d0
	bne.s	.as_dg
.as_sg:	move.b	(a0)+,d0
.as_dg:	sub.b	#'0',d0
	cmp.b	#9,d0
	bhi.s	.as_end1		; not a digit: done
	moveq	#0,d1
.as_dl:	ext.w	d0
	ext.l	d0
	add.l	d1,d1			; x * 10 + digit
	add.l	d1,d0
	lsl.l	#2,d1
	add.l	d0,d1
	moveq	#0,d0
	move.b	(a0)+,d0
	sub.b	#'0',d0
	cmp.b	#9,d0
	bls.s	.as_dl
	tst.b	d2
	beq.s	.as_st
	neg.l	d1
.as_st:	move.l	(a2)+,a1
	move.l	d1,(a1)
	moveq	#0,d0
	move.b	-1(a0),d0		; the character that ended the number
	dbra	d3,.as_n
.as_end1:
	subq.l	#1,a0			; at the character that stopped it
	move.l	a0,d0
	movem.l	(sp)+,d2-d3/a2-a3
	rts

; the classes: 0 a token character, 1 white space, 2 the end
aani_cls:
	dc.b	2,0,0,0,0,0,0,0,0,1,2,1,1,1,0,0
	dc.b	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
	dc.b	1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
	dcb.b	256-48,0
	even

; void acb_count (const unsigned short *row, const unsigned char *gx,
;                 const unsigned short *gm, long ngx, unsigned short *cnt)
;
; (stage 53) agfx.c atari_comm_panel_pens' count: for each of the ngx
; groups gx[i] of a screen row (4 plane words at row + gx[i] * 8 bytes),
; the pixels of mask gm[gx[i]] added to cnt[pen] (16 words). A group in
; one pen (each plane 0 or $ffff: the panel's background) costs ~150
; cycles, a mixed one ~1100 (the C, with cb_group_pens: ~5000).
	xdef	acb_count
acb_count:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),a0
	move.l	44(sp),a2
	move.l	48(sp),a3
	move.l	52(sp),d6
	move.l	56(sp),a1
	subq.w	#1,d6
	bmi	acc_out
acc_g:
	moveq	#0,d0
	move.b	(a2)+,d0
	move.w	d0,d1
	add.w	d1,d1
	move.w	0(a3,d1.w),d5
	lsl.w	#3,d0
	lea	0(a0,d0.w),a4
	movem.w	(a4),d0-d3
	move.w	d0,d4
	addq.w	#1,d4
	cmp.w	#1,d4
	bhi.s	acc_mix
	move.w	d1,d4
	addq.w	#1,d4
	cmp.w	#1,d4
	bhi.s	acc_mix
	move.w	d2,d4
	addq.w	#1,d4
	cmp.w	#1,d4
	bhi.s	acc_mix
	move.w	d3,d4
	addq.w	#1,d4
	cmp.w	#1,d4
	bhi.s	acc_mix
	moveq	#0,d4			; one pen: its number from the planes
	add.w	d3,d3
	addx.w	d4,d4
	add.w	d2,d2
	addx.w	d4,d4
	add.w	d1,d1
	addx.w	d4,d4
	add.w	d0,d0
	addx.w	d4,d4
	moveq	#16,d7
	cmp.w	#-1,d5
	beq.s	acc_add
	moveq	#0,d7			; the mask's pixels
	tst.w	d5
	beq.s	acc_nxt
acc_pc:
	move.w	d5,d1
	subq.w	#1,d1
	and.w	d1,d5
	addq.w	#1,d7
	tst.w	d5
	bne.s	acc_pc
acc_add:
	add.w	d4,d4
	add.w	d7,0(a1,d4.w)
	bra.s	acc_nxt
acc_mix:
	moveq	#15,d7
acc_px:
	moveq	#0,d4
	add.w	d3,d3
	addx.w	d4,d4
	add.w	d2,d2
	addx.w	d4,d4
	add.w	d1,d1
	addx.w	d4,d4
	add.w	d0,d0
	addx.w	d4,d4
	add.w	d5,d5
	bcc.s	acc_skip
	add.w	d4,d4
	addq.w	#1,0(a1,d4.w)
acc_skip:
	dbra	d7,acc_px
acc_nxt:
	dbra	d6,acc_g
acc_out:
	movem.l	(sp)+,d2-d7/a2-a4
	rts

; long acb_remap (unsigned short *row, const unsigned char *gx,
;                 const unsigned short *gm, long ngx, const unsigned char *xr)
;
; (stage 53) agfx.c atari_comm_panel_fix's full pass: in each of the ngx
; groups gx[i] of a screen row, every pixel of mask gm[gx[i]] whose pen p
; has xr[p] != 0 (p ^ the nearest kept pen) gets that pen (the planes'
; bits of xr[p] toggled). 0: nothing changed. A group in one pen ~150
; cycles, a mixed one ~1300 (the C with cb_group_pens: ~4000).
	xdef	acb_remap
acb_remap:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),a0
	move.l	44(sp),a2
	move.l	48(sp),a3
	move.l	52(sp),d6
	move.l	56(sp),a1
	and.l	#$ffff,d6
	subq.w	#1,d6
	bmi	arm_out
arm_g:
	moveq	#0,d0
	move.b	(a2)+,d0
	move.w	d0,d1
	add.w	d1,d1
	move.w	0(a3,d1.w),d5
	beq	arm_nxt
	lsl.w	#3,d0
	lea	0(a0,d0.w),a4
	movem.w	(a4),d0-d3
	move.w	d0,d4
	addq.w	#1,d4
	cmp.w	#1,d4
	bhi.s	arm_mix
	move.w	d1,d4
	addq.w	#1,d4
	cmp.w	#1,d4
	bhi.s	arm_mix
	move.w	d2,d4
	addq.w	#1,d4
	cmp.w	#1,d4
	bhi.s	arm_mix
	move.w	d3,d4
	addq.w	#1,d4
	cmp.w	#1,d4
	bhi.s	arm_mix
	moveq	#0,d4			; one pen: its number from the planes
	add.w	d3,d3
	addx.w	d4,d4
	add.w	d2,d2
	addx.w	d4,d4
	add.w	d1,d1
	addx.w	d4,d4
	add.w	d0,d0
	addx.w	d4,d4
	move.b	0(a1,d4.w),d4
	beq	arm_nxt
	bset	#31,d6
	lsr.b	#1,d4
	bcc.s	arm_u1
	eor.w	d5,(a4)
arm_u1:
	lsr.b	#1,d4
	bcc.s	arm_u2
	eor.w	d5,2(a4)
arm_u2:
	lsr.b	#1,d4
	bcc.s	arm_u3
	eor.w	d5,4(a4)
arm_u3:
	lsr.b	#1,d4
	bcc.s	arm_nxt
	eor.w	d5,6(a4)
	bra.s	arm_nxt
arm_mix:
	move.w	#$8000,d7
arm_px:
	moveq	#0,d4
	add.w	d3,d3
	addx.w	d4,d4
	add.w	d2,d2
	addx.w	d4,d4
	add.w	d1,d1
	addx.w	d4,d4
	add.w	d0,d0
	addx.w	d4,d4
	add.w	d5,d5
	bcc.s	arm_skip
	move.b	0(a1,d4.w),d4
	beq.s	arm_skip
	bset	#31,d6
	lsr.b	#1,d4
	bcc.s	arm_p1
	eor.w	d7,(a4)
arm_p1:
	lsr.b	#1,d4
	bcc.s	arm_p2
	eor.w	d7,2(a4)
arm_p2:
	lsr.b	#1,d4
	bcc.s	arm_p3
	eor.w	d7,4(a4)
arm_p3:
	lsr.b	#1,d4
	bcc.s	arm_skip
	eor.w	d7,6(a4)
arm_skip:
	lsr.w	#1,d7
	bne.s	arm_px
arm_nxt:
	dbra	d6,arm_g
arm_out:
	move.l	d6,d0
	and.l	#$80000000,d0
	movem.l	(sp)+,d2-d7/a2-a4
	rts

; void aprist_pts (void **sl, long n, unsigned short *pl,
;                  const unsigned short *prist, const long *lim)
;
; (stage 53) agfx.c arena_erase's pristine path, the star list: each entry
; (a group of 4 plane words in the back buffer pl) at offset o = entry - pl
; with lim[0] <= o < lim[1] (the window's rows) and group g = (o mod 160)
; / 8: cleared if zg0 <= g < zg1 (the black groups), else copied from the
; pristine copy (prist + o) if g0 <= g < g1. lim: long lo, hi; short g0,
; g1, zg0, zg1. ~100 cycles an entry (the C: ~600).
	xdef	aprist_pts
aprist_pts:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	44(sp),a0
	move.l	48(sp),d7
	move.l	52(sp),a1
	move.l	56(sp),a2
	move.l	60(sp),a3
	move.l	(a3)+,d4
	move.l	(a3)+,d5
	move.w	(a3)+,d2
	move.w	(a3)+,d3
	move.w	(a3)+,d6
	move.w	(a3),a5
	subq.w	#1,d7
	bmi.s	apr_out
apr_lp:
	move.l	(a0)+,a4
	move.l	a4,d0
	sub.l	a1,d0
	cmp.l	d4,d0
	blt.s	apr_nx
	cmp.l	d5,d0
	bge.s	apr_nx
	move.l	d0,d1
	divu.w	#160,d1
	swap	d1
	lsr.w	#3,d1
	cmp.w	d6,d1
	blt.s	apr_nz
	cmp.w	a5,d1
	bge.s	apr_nz
	clr.l	(a4)+
	clr.l	(a4)
	dbra	d7,apr_lp
	bra.s	apr_out
apr_nz:
	cmp.w	d2,d1
	blt.s	apr_nx
	cmp.w	d3,d1
	bge.s	apr_nx
	move.l	0(a2,d0.l),(a4)+
	move.l	4(a2,d0.l),(a4)
apr_nx:
	dbra	d7,apr_lp
apr_out:
	movem.l	(sp)+,d2-d7/a2-a5
	rts

; long aclip_rects (const short *d, long n, const short *lim, short *cl,
;                   short *zl)
;
; (stage 53) agfx.c arena_erase's pristine path, the rectangles: each of
; the n records {g0, ng, y, h} clipped to the window (lim: g0, g1, y0, y1,
; zg0, zg1 - no black groups: zg0 = zg1 = $7fff); its part in the black
; groups zg0..zg1 - 1 goes to zl, the rest (up to two pieces) to cl.
; Returns the records written: cl's | zl's << 16. ~90 cycles a record.
	xdef	aclip_rects
aclip_rects:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	44(sp),a0
	move.l	48(sp),d7
	move.l	52(sp),a3
	move.l	56(sp),a1
	move.l	60(sp),a2
	movem.w	(a3),d2-d5
	move.w	8(a3),a3
	move.l	52(sp),a4
	move.w	10(a4),a4
	subq.w	#1,d7
	bmi	acr_end
acr_lp:
	movem.w	(a0)+,d0-d1/d6/a5	; g0, ng, y, h
	add.w	d0,d1			; e
	cmp.w	d2,d0
	bge.s	acr_1
	move.w	d2,d0
acr_1:
	cmp.w	d3,d1
	ble.s	acr_2
	move.w	d3,d1
acr_2:
	cmp.w	d1,d0
	bge.s	acr_nx			; (e <= a)
	adda.w	d6,a5			; ye
	cmp.w	d4,d6
	bge.s	acr_3
	move.w	d4,d6
acr_3:
	cmp.w	a5,d5
	bge.s	acr_4
	move.w	d5,a5
acr_4:
	cmp.w	a5,d6
	bge.s	acr_nx			; (ye <= yy)
	suba.w	d6,a5			; h
	cmp.w	a4,d0
	bge.s	acr_nz
	cmp.w	a3,d1
	ble.s	acr_nz
	movem.l	d2-d3,-(sp)		; in the black groups: m0, m1
	move.w	d0,d2
	cmp.w	a3,d2
	bge.s	acr_z1
	move.w	a3,d2
acr_z1:
	move.w	d1,d3
	cmp.w	a4,d3
	ble.s	acr_z2
	move.w	a4,d3
acr_z2:
	cmp.w	d2,d0
	bge.s	acr_z3
	move.w	d0,(a1)+		; a .. m0 copied
	move.w	d2,(a1)
	sub.w	d0,(a1)+
	move.w	d6,(a1)+
	move.w	a5,(a1)+
acr_z3:
	cmp.w	d3,d1
	ble.s	acr_z4
	move.w	d3,(a1)+		; m1 .. e copied
	move.w	d1,(a1)
	sub.w	d3,(a1)+
	move.w	d6,(a1)+
	move.w	a5,(a1)+
acr_z4:
	move.w	d2,(a2)+		; m0 .. m1 cleared
	move.w	d3,(a2)
	sub.w	d2,(a2)+
	move.w	d6,(a2)+
	move.w	a5,(a2)+
	movem.l	(sp)+,d2-d3
	dbra	d7,acr_lp
	bra.s	acr_end
acr_nz:
	move.w	d0,(a1)+
	move.w	d1,(a1)
	sub.w	d0,(a1)+
	move.w	d6,(a1)+
	move.w	a5,(a1)+
acr_nx:
	dbra	d7,acr_lp
acr_end:
	move.l	a1,d0
	sub.l	56(sp),d0
	lsr.l	#3,d0
	move.l	a2,d1
	sub.l	60(sp),d1
	lsl.l	#5,d1			; (/ 8 << 16)
	lsl.l	#8,d1
	or.l	d1,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts

; void arows_put (unsigned short *dst, const unsigned short *rows,
;                 const unsigned char *idx, long n)
;
; (stage 53) DrawSISFrame's frame put back (agfx.c atari_fsnap_try): n
; screen rows of 160 bytes from dst on, row i a copy of rows' row idx[i].
; (stage 54) By runs of rows with the same idx (most of the frame: the
; window's rows are one row 200 times): each 48-byte part loaded once and
; stored down the run - ~400 cycles a row, was ~700 (3 movems of 13
; registers and a long a row, loaded and stored).
; Locals: 0(sp) source row, 4(sp) rows left, 6(sp) the run, 8(sp) count.
	xdef	arows_put
arows_put:
	movem.l	d2-d7/a2-a6,-(sp)
	lea	-12(sp),sp
	move.l	48+12(sp),a1		; dst
	move.l	56+12(sp),a4		; idx
	move.l	60+12(sp),d0
	ble	arp_out
	move.w	d0,4(sp)
arp_run:
	moveq	#0,d0
	move.b	(a4)+,d0
	moveq	#1,d1
arp_cnt:
	cmp.w	4(sp),d1		; (the run: the next rows of this idx)
	bge.s	arp_cnd
	cmp.b	(a4),d0
	bne.s	arp_cnd
	addq.l	#1,a4
	addq.w	#1,d1
	bra.s	arp_cnt
arp_cnd:
	sub.w	d1,4(sp)
	move.w	d1,6(sp)
	mulu.w	#160,d0
	add.l	52+12(sp),d0		; rows + idx * 160
	move.l	d0,(sp)
	move.l	d0,a0
	movem.l	(a0),d0-d7/a2-a3/a5-a6
	move.l	a1,a0
	move.w	6(sp),8(sp)
arp_c0:
	movem.l	d0-d7/a2-a3/a5-a6,(a0)
	lea	160(a0),a0
	subq.w	#1,8(sp)
	bne.s	arp_c0
	move.l	(sp),a0
	movem.l	48(a0),d0-d7/a2-a3/a5-a6
	lea	48(a1),a0
	move.w	6(sp),8(sp)
arp_c1:
	movem.l	d0-d7/a2-a3/a5-a6,(a0)
	lea	160(a0),a0
	subq.w	#1,8(sp)
	bne.s	arp_c1
	move.l	(sp),a0
	movem.l	96(a0),d0-d7/a2-a3/a5-a6
	lea	96(a1),a0
	move.w	6(sp),8(sp)
arp_c2:
	movem.l	d0-d7/a2-a3/a5-a6,(a0)
	lea	160(a0),a0
	subq.w	#1,8(sp)
	bne.s	arp_c2
	move.l	(sp),a0
	movem.l	144(a0),d0-d3
	lea	144(a1),a0
	move.w	6(sp),d4
	subq.w	#1,d4
arp_c3:
	movem.l	d0-d3,(a0)
	lea	160(a0),a0
	dbra	d4,arp_c3
	move.w	6(sp),d0
	mulu.w	#160,d0
	add.l	d0,a1
	tst.w	4(sp)
	bne	arp_run
arp_out:
	lea	12(sp),sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void aidx_gm (const unsigned char *idx, long w, long v, unsigned short *gm)
;
; (stage 83) one row of an indexed picture as 16-pixel group masks: bit
; 15 - (i & 15) of gm[i >> 4] set where idx[i] == v, for i < w (the last
; group's bits past w clear). The main menu's flash (agfx.c draw_additive,
; the overlay's text pixels). ~22 cycles a pixel.
	xdef	aidx_gm
aidx_gm:
	movem.l	d2-d4,-(sp)
	move.l	16(sp),a0
	move.l	20(sp),d1
	move.l	24(sp),d2
	move.l	28(sp),a1
	move.w	d1,d4
	lsr.w	#4,d1			; whole groups
	beq	ag_part
	subq.w	#1,d1
ag_grp:
	moveq	#0,d3
	rept	16
	add.w	d3,d3
	cmp.b	(a0)+,d2
	seq	d0
	sub.b	d0,d3
	endr
	move.w	d3,(a1)+
	dbra	d1,ag_grp
ag_part:
	and.w	#15,d4
	beq.s	ag_out
	moveq	#16,d1
	sub.w	d4,d1			; shift left at the end
	subq.w	#1,d4
	moveq	#0,d3
ag_px:
	add.w	d3,d3
	cmp.b	(a0)+,d2
	seq	d0
	sub.b	d0,d3
	dbra	d4,ag_px
	lsl.w	d1,d3
	move.w	d3,(a1)+
ag_out:
	movem.l	(sp)+,d2-d4
	rts

; void aadd_grp (unsigned short *tp, const unsigned short *gm, long ng,
;                const unsigned char *map, unsigned short *tm)
;
; (stage 83) a pen map applied to the pixels of a planar row that a mask
; selects: tp = the row's first group (4 interleaved plane words a group),
; gm[ng] = the pixels to change, map[16] = for each pen 0x80 | the pen to
; write, or 0x40 to leave the pixel; tm = the row's mask words (bits of the
; pixels written are set), or 0. Each round takes every selected pixel of
; the group with the pen of the lowest one left (plane logic) and writes
; them together: a flat area is 1-3 rounds a group. ~150 cycles a round.
	xdef	aadd_grp
aadd_grp:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	44(sp),a0		; tp
	move.l	48(sp),a3		; gm
	move.l	52(sp),d0		; ng
	move.l	56(sp),a1		; map
	move.l	60(sp),a4		; tm (0: none)
	add.l	d0,d0
	lea	(a3,d0.l),a5		; gm's end
	subq.l	#2,sp			; the group's written bits
ad_grp:
	cmpa.l	a5,a3
	beq	ad_out
	move.w	(a3)+,d3		; m
	bne.s	ad_go
	addq.l	#8,a0
	move.l	a4,d1			; (no tst on An on the 68000)
	beq.s	ad_grp
	addq.l	#2,a4
	bra.s	ad_grp
ad_go:
	clr.w	(sp)
	movem.w	(a0),d4-d7		; (sign-extends; only the words are used)
ad_round:
	move.w	d3,d0
	neg.w	d0
	and.w	d3,d0			; b = the lowest pixel left
	move.w	d3,d1			; eq
	suba.l	a2,a2			; k
	move.w	d4,d2
	and.w	d0,d2
	beq.s	ad_z0
	and.w	d4,d1
	addq.w	#1,a2
	bra.s	ad_n0
ad_z0:	move.w	d4,d2
	not.w	d2
	and.w	d2,d1
ad_n0:	move.w	d5,d2
	and.w	d0,d2
	beq.s	ad_z1
	and.w	d5,d1
	addq.w	#2,a2
	bra.s	ad_n1
ad_z1:	move.w	d5,d2
	not.w	d2
	and.w	d2,d1
ad_n1:	move.w	d6,d2
	and.w	d0,d2
	beq.s	ad_z2
	and.w	d6,d1
	addq.w	#4,a2
	bra.s	ad_n2
ad_z2:	move.w	d6,d2
	not.w	d2
	and.w	d2,d1
ad_n2:	move.w	d7,d2
	and.w	d0,d2
	beq.s	ad_z3
	and.w	d7,d1
	addq.w	#8,a2
	bra.s	ad_n3
ad_z3:	move.w	d7,d2
	not.w	d2
	and.w	d2,d1
ad_n3:	move.w	d1,d0
	not.w	d0			; ~eq
	and.w	d0,d3			; m &= ~eq
	move.b	(a1,a2.w),d2		; np
	btst	#6,d2
	bne.s	ad_next			; leave these
	or.w	d1,(sp)
	btst	#0,d2
	beq.s	ad_c0
	or.w	d1,d4
	bra.s	ad_p1
ad_c0:	and.w	d0,d4
ad_p1:	btst	#1,d2
	beq.s	ad_c1
	or.w	d1,d5
	bra.s	ad_p2
ad_c1:	and.w	d0,d5
ad_p2:	btst	#2,d2
	beq.s	ad_c2
	or.w	d1,d6
	bra.s	ad_p3
ad_c2:	and.w	d0,d6
ad_p3:	btst	#3,d2
	beq.s	ad_c3
	or.w	d1,d7
	bra.s	ad_next
ad_c3:	and.w	d0,d7
ad_next:
	tst.w	d3
	bne	ad_round
	move.w	(sp),d0
	beq.s	ad_none
	move.w	d4,(a0)+
	move.w	d5,(a0)+
	move.w	d6,(a0)+
	move.w	d7,(a0)+
	move.l	a4,d1
	beq	ad_grp
	or.w	d0,(a4)+
	bra	ad_grp
ad_none:
	addq.l	#8,a0
	move.l	a4,d1
	beq	ad_grp
	addq.l	#2,a4
	bra	ad_grp
ad_out:
	addq.l	#2,sp
	movem.l	(sp)+,d2-d7/a2-a5
	rts

; long adisp_near (const unsigned char *sc, long r, long g, long b,
;                  const unsigned long *q)
;
; (stage 83) agfx.c disp_nearest's search: of 16 colours (r, g, b, a bytes
; each) the first with the least 3 dr2 + 4 dg2 + 2 db2; q = a table of
; squares centred on its 255th entry (q[d] = d * d, d = -255..255). The C
; was ~5700 cycles a call under gcc; ~2000 here.
	xdef	adisp_near
adisp_near:
	movem.l	d2-d7/a2,-(sp)
	move.l	32(sp),a0
	move.l	36(sp),d2
	move.l	40(sp),d3
	move.l	44(sp),d4
	move.l	48(sp),a1
	move.l	#$7fffffff,d5
	moveq	#0,d6
	moveq	#15,d7
dn_loop:
	moveq	#0,d0
	move.b	(a0)+,d0
	move.w	d2,a2
	suba.w	d0,a2
	adda.l	a2,a2
	adda.l	a2,a2
	move.l	(a1,a2.l),d0
	move.l	d0,d1
	add.l	d1,d1
	add.l	d0,d1			; 3 dr2
	moveq	#0,d0
	move.b	(a0)+,d0
	move.w	d3,a2
	suba.w	d0,a2
	adda.l	a2,a2
	adda.l	a2,a2
	move.l	(a1,a2.l),d0
	add.l	d0,d0
	add.l	d0,d0
	add.l	d0,d1			; + 4 dg2
	moveq	#0,d0
	move.b	(a0)+,d0
	move.w	d4,a2
	suba.w	d0,a2
	adda.l	a2,a2
	adda.l	a2,a2
	move.l	(a1,a2.l),d0
	add.l	d0,d0
	add.l	d0,d1			; + 2 db2
	addq.l	#1,a0			; (alpha)
	cmp.l	d5,d1
	bge.s	dn_next
	move.l	d1,d5
	moveq	#15,d6
	sub.w	d7,d6
dn_next:
	dbra	d7,dn_loop
	move.l	d6,d0
	movem.l	(sp)+,d2-d7/a2
	rts

; long amf_put (unsigned short *t, const unsigned short *chk,
;               const unsigned short *src, long h, long ng, long lastm)
;
; (stage 83) agfx.c atari_mflash_frame: a planar canvas of h rows x ng
; groups (4 plane words a group) checked against chk - the pixels of each
; row's last group outside lastm not compared - and, if equal, src copied
; over it (the last group's pixels outside lastm kept). 1: copied, 0:
; different (nothing written).
	xdef	amf_put
amf_put:
	movem.l	d2-d6/a2-a4,-(sp)
	move.l	36(sp),a0		; t
	move.l	40(sp),a1		; chk
	move.l	44(sp),a2		; src
	move.l	48(sp),d4		; h
	move.l	52(sp),d5		; ng
	move.l	56(sp),d3		; lastm
	move.l	a0,a3
	subq.w	#1,d4
	bmi	mf_ok
	subq.w	#2,d5			; whole groups - 1 per row (-1: none)
	move.w	d4,d6
mf_crow:
	move.w	d5,d2
	bmi.s	mf_clast
mf_cgrp:
	cmpm.l	(a1)+,(a0)+
	bne.s	mf_diff
	cmpm.l	(a1)+,(a0)+
	bne.s	mf_diff
	dbra	d2,mf_cgrp
mf_clast:
	rept	4
	move.w	(a0)+,d0
	move.w	(a1)+,d1
	eor.w	d1,d0
	and.w	d3,d0
	bne.s	mf_diff
	endr
	dbra	d6,mf_crow
	move.l	a3,a0			; equal: the copy
mf_prow:
	move.w	d5,d2
	bmi.s	mf_plast
mf_pgrp:
	move.l	(a2)+,(a0)+
	move.l	(a2)+,(a0)+
	dbra	d2,mf_pgrp
mf_plast:
	rept	4
	move.w	(a0),d0
	move.w	(a2)+,d1
	eor.w	d0,d1
	and.w	d3,d1
	eor.w	d1,d0
	move.w	d0,(a0)+
	endr
	dbra	d4,mf_prow
mf_ok:
	moveq	#1,d0
	bra.s	mf_out
mf_diff:
	moveq	#0,d0
mf_out:
	movem.l	(sp)+,d2-d6/a2-a4
	rts

; (stage 84) void aslt_rows (unsigned short *dst, const unsigned short *f,
;	const unsigned short *o, long rows, long groups, const long *sel)
; A slide's subtitle recoloured (agfx.c atari_slt_*): f and o are its
; letters and their outline as 1-plane masks, 20 words a row, disjoint;
; sel = the letters' pen as two longs (planes 0-1, 2-3: 0 or ffff a
; plane), then the outline's. Only the masks' pixels change. dst: a
; planar screen, 160 bytes a row. A group without text ~36 cycles, with
; ~230.
	xdef	aslt_rows
aslt_rows:
	movem.l	d2-d7/a2-a6,-(sp)
	movem.l	48(sp),a0-a2
	move.l	64(sp),d3		; groups a row
	move.l	68(sp),a3
	movem.l	(a3),d4-d7
	add.w	d3,d3
	move.w	#40,a5			; masks: to the next row
	sub.w	d3,a5
	move.w	#160,a6			; screen
	lsl.w	#2,d3
	sub.w	d3,a6
	lsr.w	#2,d3
	move.w	d3,64(sp)		; bytes of mask a row
slt_row:
	move.l	a1,a4
	add.w	64(sp),a4
slt_g:	move.w	(a1)+,d0
	move.w	(a2)+,d1
	move.w	d0,d2
	or.w	d1,d2
	beq.s	slt_n
	move.w	d2,d3
	swap	d2
	move.w	d3,d2
	not.l	d2			; the picture's pixels stay
	move.w	d0,d3
	swap	d0
	move.w	d3,d0
	move.w	d1,d3
	swap	d1
	move.w	d3,d1
	move.l	d0,a3
	and.l	d4,d0
	move.l	(a0),d3
	and.l	d2,d3
	or.l	d0,d3
	move.l	d1,d0
	and.l	d6,d0
	or.l	d0,d3
	move.l	d3,(a0)+
	and.l	(a0),d2
	move.l	a3,d0
	and.l	d5,d0
	or.l	d0,d2
	and.l	d7,d1
	or.l	d1,d2
	move.l	d2,(a0)+
	cmp.l	a4,a1
	bne.s	slt_g
	bra.s	slt_e
slt_n:	addq.l	#8,a0
	cmp.l	a4,a1
	bne.s	slt_g
slt_e:	add.w	a5,a1
	add.w	a5,a2
	add.w	a6,a0
	subq.l	#1,60(sp)
	bne.s	slt_row
	movem.l	(sp)+,d2-d7/a2-a6
	rts
