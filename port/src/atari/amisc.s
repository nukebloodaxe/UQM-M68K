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
