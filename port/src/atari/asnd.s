; asnd.s - inner loops of the DMA-sound kernel (see asnd_dma.c)
; C ABI: args on the stack, d0-d1/a0-a1 scratch. All counts are bytes,
; multiples of 4 and > 0 (the C side guarantees it).
;
;   asnd_dmapos ()                      DMA frame counter (24 bits)
;   asnd_copy (dst, src, n)             music -> DMA ring (long aligned)
;   asnd_copyvol (dst, src, n, table)   the same through a volume table
;   asnd_zero (dst, n)
;   asnd_mix1 (dst, mus, fx, n)         music + one effect
;   asnd_mix2 (dst, mus, fx1, fx2, n)   music + two effects
;   asnd_mixz1 (dst, fx, n)             one effect, no music
;   asnd_mixz2 (dst, fx1, fx2, n)       two effects, no music
;   asnd_addsat (dst, fx, n)            a further effect, saturating
;
; Levels (tools/sndconv.py): music is signed, |m| <= 58; an effect is stored
; as s + 34 with |s| <= 34, so 0..68. Four samples are mixed by one long
; add: with the music moved to 70..186 (eor $80) no byte can carry into its
; neighbour for music + two effects, and the bias is taken off again
; without a borrow. mus may be dst (music already there).
;   asnd_dma_on (start, end, mode) / asnd_dma_off ()

	section	.text,code
	xdef	asnd_dmapos,asnd_copy,asnd_copyvol,asnd_zero,asnd_addsat
	xdef	asnd_mix1,asnd_mix2,asnd_mixz1,asnd_mixz2
	xdef	asnd_dma_on,asnd_dma_off

SNDCTL	equ	$ffff8901
SNDMODE	equ	$ffff8921

asnd_dmapos:
	lea	$ffff8907.w,a0
.r:	movep.l	0(a0),d0		; (start lo) cnt hi, mid, lo
	movep.l	0(a0),d1
	cmp.l	d0,d1
	bne.s	.r
	and.l	#$00ffffff,d0
	rts

; asnd_dma_on (start, end, mode): loop [start, end) for ever
asnd_dma_on:
	clr.b	SNDCTL.w
	move.l	4(sp),d0
	lea	$ffff8901.w,a0
	movep.l	d0,0(a0)		; 8901 <- 0 (off), 8903/05/07 <- start
	move.l	8(sp),d0
	lea	$ffff890d.w,a0
	movep.l	d0,0(a0)		; 890d (counter lo, read-only), 890f/11/13 <- end
	move.b	15(sp),SNDMODE.w
	move.b	#3,SNDCTL.w
	rts

asnd_dma_off:
	clr.b	SNDCTL.w
	rts

asnd_copy:
	move.l	4(sp),a1
	move.l	8(sp),a0
	move.l	12(sp),d0
	lsr.l	#2,d0
	moveq	#7,d1
	and.w	d0,d1
	lsr.w	#3,d0
	add.w	d1,d1
	neg.w	d1
	jmp	.e(pc,d1.w)
.l:	rept	8
	move.l	(a0)+,(a1)+
	endr
.e:	dbf	d0,.l
	rts

asnd_zero:
	move.l	4(sp),a1
	move.l	8(sp),d0
	lsr.l	#2,d0
	moveq	#7,d1
	and.w	d0,d1
	lsr.w	#3,d0
	add.w	d1,d1
	neg.w	d1
	jmp	.e(pc,d1.w)
.l:	rept	8
	clr.l	(a1)+
	endr
.e:	dbf	d0,.l
	rts

asnd_copyvol:
	move.l	a2,-(sp)
	move.l	8(sp),a1
	move.l	12(sp),a0
	move.l	16(sp),d1
	move.l	20(sp),a2
	lsr.l	#2,d1
	subq.w	#1,d1
	moveq	#0,d0
.l:	rept	4
	move.b	(a0)+,d0
	move.b	(a2,d0.w),(a1)+
	endr
	dbf	d1,.l
	move.l	(sp)+,a2
	rts

; loop skeleton: d1 = byte count; the body handles one long. First the
; (count/4) & 3 odd longs, then four a turn.
MIXLOOP	macro
	lsr.l	#2,d1
	moveq	#3,d0
	and.w	d1,d0
	lsr.w	#2,d1
	move.w	d0,d2
	beq.s	.m4\@
	subq.w	#1,d2
.m1\@:	\1
	dbf	d2,.m1\@
.m4\@:	subq.w	#1,d1
	bmi.s	.mx\@
.ml\@:	\1
	\1
	\1
	\1
	dbf	d1,.ml\@
.mx\@:
	endm

B1	macro				; music + one effect
	move.l	(a0)+,d0
	eor.l	d7,d0
	add.l	(a2)+,d0
	sub.l	d6,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm
B2	macro				; music + two effects
	move.l	(a0)+,d0
	eor.l	d7,d0
	sub.l	d6,d0
	add.l	(a2)+,d0
	add.l	(a3)+,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm
BZ1	macro				; one effect (d6: 128 - 34 a byte)
	move.l	(a2)+,d0
	add.l	d6,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm
BZ2	macro				; two effects (d6: 128 - 68 a byte)
	move.l	(a2)+,d0
	add.l	(a3)+,d0
	add.l	d6,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm

asnd_mix1:
	movem.l	d2/d6-d7/a2,-(sp)
	move.l	20(sp),a1		; dst
	move.l	24(sp),a0
	move.l	28(sp),a2
	move.l	32(sp),d1
	move.l	#$80808080,d7
	move.l	#$22222222,d6
	MIXLOOP	B1
	movem.l	(sp)+,d2/d6-d7/a2
	rts

asnd_mix2:
	movem.l	d2/d6-d7/a2-a3,-(sp)
	move.l	24(sp),a1
	move.l	28(sp),a0
	move.l	32(sp),a2
	move.l	36(sp),a3
	move.l	40(sp),d1
	move.l	#$80808080,d7
	move.l	#$44444444,d6
	MIXLOOP	B2
	movem.l	(sp)+,d2/d6-d7/a2-a3
	rts

asnd_mixz1:
	movem.l	d2/d6-d7/a2,-(sp)
	move.l	20(sp),a1
	move.l	24(sp),a2
	move.l	28(sp),d1
	move.l	#$80808080,d7
	move.l	#$5e5e5e5e,d6
	MIXLOOP	BZ1
	movem.l	(sp)+,d2/d6-d7/a2
	rts

asnd_mixz2:
	movem.l	d2/d6-d7/a2-a3,-(sp)
	move.l	24(sp),a1
	move.l	28(sp),a2
	move.l	32(sp),a3
	move.l	36(sp),d1
	move.l	#$80808080,d7
	move.l	#$3c3c3c3c,d6
	MIXLOOP	BZ2
	movem.l	(sp)+,d2/d6-d7/a2-a3
	rts

; a further effect, byte by byte with saturation: on overflow N is the
; wrong way round (N set = the true sum was above +127)
asnd_addsat:
	movem.l	d2-d3,-(sp)
	move.l	12(sp),a1
	move.l	16(sp),a0
	move.l	20(sp),d1
	lsr.l	#2,d1
	subq.w	#1,d1
	moveq	#-128,d2
	moveq	#34,d3
.l:	rept	4
	move.b	(a0)+,d0
	sub.b	d3,d0
	add.b	d0,(a1)+
	bvc.s	*+10
	smi	d0			; $ff: +127, $00: -128
	eor.b	d2,d0
	move.b	d0,-1(a1)
	endr
	dbf	d1,.l
	movem.l	(sp)+,d2-d3
	rts
