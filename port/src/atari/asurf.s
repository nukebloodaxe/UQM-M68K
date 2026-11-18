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

; ---------------------------------------------------------------------------
; (stage 29) SRF3 streams: residuals of the left predictor over the whole
; map, rows joined, so a value is the running sum of the symbols. The table
; (asurf.c build_tab3) has 8 bytes per 11-bit index: 0 the bits used, 1 the
; symbols decoded (1..4), 2..5 the running sums after 1..4 of them (past
; the last decoded symbol the sum repeats, so byte 5 is always the whole
; step's sum).
;
; long asurf_t3 (const unsigned short *bits, const unsigned char *tab8,
;                signed char *out, long n, long *state)
; Decodes while at least 4 points are left (out gets 4 bytes per lookup,
; the ones past the decoded symbols are overwritten by the next step).
; Returns the points done; state[0..2] = bit buffer, bits in it, stream
; pointer, state[3] = the running value - for the tail (asurf.c).
;
; long asurf_m3 (const unsigned short *bits, const unsigned char *tab8,
;                signed char *topo, long n, long *state, const signed char *lt2)
; The light map step: each decoded value v makes *topo = lt2[*topo & 255]
; - v (lt2 = ltab indexed by the unsigned byte), topo in row order.

	xdef	asurf_t3,asurf_m3

; refill and the table index; d4 = the entry's offset
	macro	LOOK3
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
	lsr.w	#2,d4
	and.w	d5,d4			; the top 11 bits x 8
	move.b	0(a1,d4.w),d6		; bits used
	lsl.l	d6,d0
	sub.b	d6,d1
	endm

ARG3	equ	48

asurf_t3:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARG3(sp),a0
	move.l	ARG3+4(sp),a1
	move.l	ARG3+8(sp),a2
	move.l	a2,a3			; start
	move.l	ARG3+12(sp),d0
	lea	-3(a2,d0.l),a4		; stop when fewer than 4 are left
	move.l	ARG3+16(sp),a5		; state
	move.l	(a5),d0
	move.l	4(a5),d1
	move.l	8(a5),a0
	move.l	12(a5),d3
	moveq	#0,d6
	move.w	#$fff8,d5
	cmp.l	a4,a2
	bhs	.tend
.tlp:	LOOK3
	move.b	2(a1,d4.w),d7
	add.b	d3,d7
	move.b	d7,(a2)
	move.b	3(a1,d4.w),d7
	add.b	d3,d7
	move.b	d7,1(a2)
	move.b	4(a1,d4.w),d7
	add.b	d3,d7
	move.b	d7,2(a2)
	add.b	5(a1,d4.w),d3
	move.b	d3,3(a2)
	move.b	1(a1,d4.w),d6
	add.w	d6,a2
	cmp.l	a4,a2
	blo.s	.tlp
.tend:	movem.l	d0-d1/a0,(a5)
	ext.w	d3
	ext.l	d3
	move.l	d3,12(a5)
	move.l	a2,d0
	sub.l	a3,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; one light-map point k of the step (0..3)
	macro	MPT
	move.b	\1(a2),d2
	move.b	0(a6,d2.w),d2
	move.b	\1+2(a1,d4.w),d7
	add.b	d3,d7
	sub.b	d7,d2
	move.b	d2,\1(a2)
	endm

asurf_m3:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARG3+4(sp),a1
	move.l	ARG3+8(sp),a2
	move.l	a2,a3
	move.l	ARG3+12(sp),d0
	lea	-3(a2,d0.l),a4
	move.l	ARG3+16(sp),a5
	move.l	ARG3+20(sp),a6		; lt2
	move.l	(a5),d0
	move.l	4(a5),d1
	move.l	8(a5),a0
	move.l	12(a5),d3
	moveq	#0,d6
	moveq	#0,d2
	move.w	#$fff8,d5
	cmp.l	a4,a2
	bhs	.mend
.mlp:	LOOK3
	move.b	1(a1,d4.w),d6		; 1..4 points
	subq.b	#2,d6
	bmi.s	.m1
	beq.s	.m2
	subq.b	#1,d6
	beq.s	.m3
	MPT	3
.m3:	MPT	2
.m2:	MPT	1
.m1:	MPT	0
	add.b	5(a1,d4.w),d3
	move.b	1(a1,d4.w),d6
	add.w	d6,a2
	cmp.l	a4,a2
	blo	.mlp
.mend:	movem.l	d0-d1/a0,(a5)
	ext.w	d3
	ext.l	d3
	move.l	d3,12(a5)
	move.l	a2,d0
	sub.l	a3,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void asurf_tab3 (unsigned char *t8, const unsigned char *clen,
;                  const unsigned char *csym, long ncodes)
; (stage 29) the SRF3 table from the canonical code list (lengths
; ascending, <= 11): a walk of the code sequences that fit in 11 bits, up
; to 4 deep; each run of indices that decodes the same symbols is filled
; with one entry (two longs). Sums packed in d4: c1 in the top byte, c4 in
; the bottom one, the last sum repeated in the bytes past the depth.
	xdef	asurf_tab3
asurf_tab3:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a2
	move.l	52(sp),a1
	move.l	56(sp),a3
	move.l	60(sp),d7
	moveq	#0,d2			; bits
	moveq	#0,d3			; depth
	moveq	#0,d4			; sums
	bsr.s	.fill
	movem.l	(sp)+,d2-d7/a2-a6
	rts

.fill:	moveq	#11,d0
	sub.w	d2,d0			; budget
	moveq	#8,d1
	lsl.l	d0,d1
	lea	0(a2,d1.l),a5		; this node's end
	cmp.w	#4,d3
	bhs.s	.leaf
	moveq	#0,d5			; code index
.cl:	cmp.w	d7,d5
	bhs.s	.leaf
	moveq	#11,d0
	sub.w	d2,d0
	moveq	#0,d1
	move.b	0(a1,d5.w),d1		; its length
	cmp.w	d0,d1
	bhi.s	.leaf			; (ascending: none further fits)
	sub.w	d1,d0			; the child's budget
	movem.l	d2-d5/a5,-(sp)
	move.b	0(a3,d5.w),d6
	add.b	d4,d6			; the new sum (d4's bottom byte = the last)
	moveq	#0,d5
	move.b	d6,d5
	move.w	d5,d6
	lsl.w	#8,d6
	or.w	d6,d5
	move.w	d5,d6
	swap	d5
	move.w	d6,d5			; the new sum in all four bytes
	add.w	d3,d3
	add.w	d3,d3
	move.l	.keep(pc,d3.w),d6
	and.l	d6,d4
	not.l	d6
	and.l	d6,d5
	or.l	d5,d4
	lsr.w	#2,d3
	addq.w	#1,d3
	add.w	d1,d2
	bsr.s	.fill
	movem.l	(sp)+,d2-d5/a5	; (a2: past the child's range)
	addq.w	#1,d5
	bra.s	.cl
.leaf:	cmp.l	a5,a2
	bhs.s	.ret
	move.l	d4,d1
	swap	d1
	clr.w	d1			; c3 c4 0 0
	move.l	d4,d0
	clr.w	d0
	swap	d0			; c1 c2 (low word)
	move.w	d2,d6
	lsl.w	#8,d6
	or.b	d3,d6			; bits, symbols
	swap	d6
	move.w	d0,d6
.lf:	move.l	d6,(a2)+
	move.l	d1,(a2)+
	cmp.l	a5,a2
	blo.s	.lf
.ret:	rts
.keep:	dc.l	0,$ff000000,$ffff0000,$ffffff00
