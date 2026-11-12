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
