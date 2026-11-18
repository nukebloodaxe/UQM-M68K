; asurf.s - (stage 27) the surface pack's stream decoder (asurf.c)
;
; void asurf_dec (const unsigned short *bits, const unsigned char *dlen,
;                 signed char *out, const signed char *up0, long w, long h,
;                 signed char *topo, const signed char *ltab,
;                 const unsigned char *dsym)
;
; Canonical Huffman codes (11-bit lookup: dlen = the code's length, dsym
; = its symbol - stage 28: two byte tables, was one of words), bits
; MSB first from a word-aligned stream; each symbol is a MED (LOCO-I)
; prediction residual mod 256 in row order: a = left, b = up, c = up-left;
; a row starts with a = c = up[0] (so x = 0 predicts the point above), row
; 0's "up" is up0 (a row of zeros: it predicts the point left).
; topo == 0: the map, rows w apart in out (up0 for row 0).
; topo != 0: the light map step - out is a 2-row ring (up0 = out + w,
; zeroed), and each decoded value v makes topo[i] = ltab[topo[i] ^ 0x80]
; - v (the spread-scaled terrain minus the residual), topo in row order.
; ~110 cycles a point (the C was ~500); stage 28: ~60 less (the index by
; swap + lsr, no shifts of the table entry).

	xdef	asurf_dec
	section	.text,code

ARGS	equ	48

; one point: d0 bit buffer (left-aligned), d1 bits in it, a0 the stream,
; a1 dtab, a2 out, a3 up row, d3 a (left), d5 c (up-left) -> v in d3
	macro	SPT
	cmp.w	#11,d1
	bge.s	.h\@
	moveq	#16,d6
	sub.w	d1,d6
	moveq	#0,d4
	move.w	(a0)+,d4
	lsl.l	d6,d4
	or.l	d4,d0
	add.w	#16,d1
.h\@:
	move.l	d0,d4
	swap	d4
	lsr.w	#5,d4			; the top 11 bits
	move.b	0(a1,d4.w),d6		; the code's length
	lsl.l	d6,d0
	sub.b	d6,d1
	move.b	0(a6,d4.w),d4		; the residual
	move.b	(a3)+,d6
	ext.w	d6			; b
	cmp.w	d6,d3
	blt.s	.lt\@
	cmp.w	d3,d5			; a >= b: c >= a -> b
	bge.s	.pb\@
	cmp.w	d6,d5			; c <= b -> a
	ble.s	.pa\@
	bra.s	.pc\@
.lt\@:	cmp.w	d6,d5			; a < b: c >= b -> a
	bge.s	.pa\@
	cmp.w	d3,d5			; c <= a -> b
	ble.s	.pb\@
.pc\@:	add.w	d6,d3			; a + b - c
	sub.w	d5,d3
	bra.s	.pa\@
.pb\@:	move.w	d6,d3
.pa\@:	move.w	d6,d5			; next c = this b
	add.b	d4,d3
	ext.w	d3
	move.b	d3,(a2)+
	endm

asurf_dec:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a0
	move.l	ARGS+4(sp),a1
	move.l	ARGS+8(sp),a2
	move.l	ARGS+12(sp),a3
	move.l	ARGS+16(sp),d7		; w
	move.l	ARGS+24(sp),a4		; topo
	move.l	ARGS+28(sp),a5		; ltab
	move.l	ARGS+32(sp),a6		; dsym
	move.l	a2,-(sp)		; ring / map start
ARG2	equ	ARGS+4
	moveq	#0,d0
	moveq	#0,d1
	cmpa.w	#0,a4
	bne	.ring
; ---- the map
.mrow:	move.b	(a3),d3
	ext.w	d3
	move.w	d3,d5
	move.w	d7,d2
	subq.w	#1,d2
.mpt:	SPT
	dbra	d2,.mpt
	move.l	a2,a3
	sub.l	d7,a3			; up = the row just made
	subq.l	#1,ARG2+20(sp)
	bne	.mrow
	bra	.done
; ---- the light map: 2-row ring, topo updated as it goes
.ring:
.rrow:	move.l	a2,-(sp)		; this row's start
	move.b	(a3),d3
	ext.w	d3
	move.w	d3,d5
	move.w	d7,d2
	subq.w	#1,d2
.rpt:	SPT
	moveq	#0,d6
	move.b	(a4),d6
	eor.b	#$80,d6
	move.b	0(a5,d6.w),d6
	sub.b	d3,d6
	move.b	d6,(a4)+
	dbra	d2,.rpt
	move.l	(sp)+,a3		; up = the row just made
	move.l	(sp),a2			; the other ring row
	cmp.l	a3,a2
	bne.s	.rnext
	add.l	d7,a2
.rnext:	subq.l	#1,ARG2+20(sp)
	bne	.rrow
.done:	addq.l	#4,sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts
