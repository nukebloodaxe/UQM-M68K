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
; aplan.s - the rotating planet's frame, written planar (aplanet.c)
;
; void ap_rend (uchar *planes, const ushort *tex, long offset,
;               const uchar *shade4)
;
; planes: the sphere frame's planes (75 rows of 5 groups, 40 bytes a row).
; Per pixel (ap_pw, ap_lw, set up by ap_setup_planar):
;   t   = tex[(pw + 32768) / 2 + offset]       (a biased word)
;   pen = shade4[t + lw + 32768] / 4
; and its four plane bits (from the table for its place in the byte)
; or-ed into a long that movep.l writes as the four plane bytes of 8
; pixels. Rows: ap_rows (first byte, bytes, mask of
; the first byte, of the last): the first and last byte are and-ed with
; their masks. ~66 cycles a pixel. ap_rend_c is the same in C.

	section	.text,code
; one pixel: its pen's plane bits, already at its bit position, into d4
	macro	PIX
	move.w	(a0)+,d0
	move.w	0(a2,d0.w),d0
	add.w	(a1)+,d0
	move.b	0(a3,d0.w),d1
	\1.l	\3(\2,d1.w),d4
	endm


	xdef	ap_rend
	xref	ap_pw,ap_lw,ap_rows,ap_spread8

ap_rend:
	movem.l	d2-d7/a2-a6,-(sp)	; 44 bytes
	move.l	48(sp),d5		; row base
	move.l	52(sp),a2		; tex
	move.l	56(sp),d0		; offset
	add.l	d0,d0
	add.l	#32768,d0
	add.l	d0,a2			; tex + 32768 + offset * 2
	move.l	60(sp),a3
	add.l	#32768,a3		; shade4 + 32768
	move.l	ap_pw,a0
	move.l	ap_lw,a1
	lea	ap_spread8+128,a4	; pixels 0-3 of a byte: -128 -64 0 64
	lea	ap_spread8+384,a6	; pixels 4-7
	pea	ap_rows			; (sp): the row information
	moveq	#74,d7			; rows - 1
	moveq	#0,d1			; (pen * 4: bits 8-31 stay 0)
.row:
	move.l	(sp),a5
	moveq	#0,d0
	move.b	(a5)+,d0		; first byte
	moveq	#0,d6
	move.b	(a5)+,d6		; bytes
	beq	.empty
	move.b	(a5)+,d2		; mask of the first byte
	swap	d2
	move.b	(a5)+,d2		; of the last
	move.l	a5,(sp)
	move.l	d5,a5
	moveq	#1,d3			; step to the next byte: 1 from an even
	lsr.w	#1,d0			; byte, 7 from an odd one
	bcc.s	.even
	addq.l	#1,a5
	moveq	#7,d3
.even:
	lsl.w	#3,d0
	add.w	d0,a5			; first byte's address
	move.l	a5,-(sp)
	subq.w	#1,d6
.byte:
	PIX	move,a4,-128		; (the first one: move)
	PIX	or,a4,-64
	PIX	or,a4,0
	PIX	or,a4,64
	PIX	or,a6,-128
	PIX	or,a6,-64
	PIX	or,a6,0
	PIX	or,a6,64
	movep.l	d4,0(a5)
	add.w	d3,a5
	neg.w	d3
	addq.w	#8,d3
	dbra	d6,.byte
	lea	-8(a5,d3.w),a5		; the last byte (step back)
	and.b	d2,(a5)
	and.b	d2,2(a5)
	and.b	d2,4(a5)
	and.b	d2,6(a5)
	swap	d2
	move.l	(sp)+,a5
	and.b	d2,(a5)
	and.b	d2,2(a5)
	and.b	d2,4(a5)
	and.b	d2,6(a5)
	bra.s	.next
.empty:
	addq.l	#2,a5
	move.l	a5,(sp)
.next:
	moveq	#40,d0
	add.l	d0,d5
	dbra	d7,.row
	addq.l	#4,sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void lm_col16 (const signed char *e, long w, short *out)
;
; GenerateLightMap's block for an interior row (aplanet.c lm_block_avg):
; the 16 values e[0], e[w], ... e[15w] (rows y-8 .. y+7), weights k =
; 1 2 3 4 5x9 4 3 2 (sum 64); out[0] = min, out[1] = max,
; out[2] = trunc (trunc (S / 64) / 16) as C divides.
	xdef	lm_col16
	macro	LMV
	move.b	(a0),d0
	ext.w	d0
	cmp.w	d0,d4
	ble.s	.a\@
	move.w	d0,d4
.a\@:	cmp.w	d0,d5
	bge.s	.b\@
	move.w	d0,d5
.b\@:	add.w	d0,\1
	adda.w	d1,a0
	endm
lm_col16:
	movem.l	d2-d6,-(sp)		; 20 bytes
	move.l	24(sp),a0
	move.l	28(sp),d1
	move.l	32(sp),a1
	moveq	#127,d4			; min
	moveq	#-127,d5		; max
	moveq	#0,d2			; s1: row 0 (k 1), and 1 2 3 below
	moveq	#0,d3
	moveq	#0,d6
	LMV	d2			; row 0: k 1
	LMV	d3			; row 1: k 2
	add.w	d3,d2			; 1 r0 + 2 r1
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 2: k 3
	move.w	d3,d6
	add.w	d3,d3
	add.w	d6,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 3: k 4
	add.w	d3,d3
	add.w	d3,d3
	add.w	d3,d2
	moveq	#0,d3			; rows 4-12: k 5
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	move.w	d3,d6
	add.w	d3,d3
	add.w	d3,d3
	add.w	d6,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 13: k 4
	add.w	d3,d3
	add.w	d3,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 14: k 3
	move.w	d3,d6
	add.w	d3,d3
	add.w	d6,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 15: k 2
	add.w	d3,d3
	add.w	d3,d2
	; S / 64 then / 16, truncated toward zero (|S| <= 8128)
	ext.l	d2
	bpl.s	.pos
	add.l	#63,d2
.pos:	asr.l	#6,d2
	tst.l	d2
	bpl.s	.pos2
	add.l	#15,d2
.pos2:	asr.l	#4,d2
	move.w	d4,(a1)+
	move.w	d5,(a1)+
	move.w	d2,(a1)
	movem.l	(sp)+,d2-d6
	rts

; void lm_cols (const signed char *e, long w, long ncols, const short *rows,
;               short *out)
;
; (stage 13) GenerateLightMap's blocks for ncols consecutive columns of a
; row (aplanet.c lm_row_blocks): e = the first row of the window at the
; first column; out = {min, max, avg} per column (lm_block).
; rows: [0] number of rows n, [1] K (sum of the weights), [2] cnt (n),
; [3] 1 = the interior window (16 rows, lm_col16's weights: unrolled),
; [4..] the weight of each row.
; avg = trunc (trunc (S / K) / cnt) as C divides (divs.w: |S| <= 8192).
	xdef	lm_cols
lm_cols:
	movem.l	d2-d7/a2-a4,-(sp)	; 36 bytes
	move.l	40(sp),a2		; e
	move.l	44(sp),d1		; w
	move.l	48(sp),d7		; ncols
	move.l	52(sp),a3		; rows
	move.l	56(sp),a1		; out
	subq.w	#1,d7
	bmi	.lcx
	tst.w	6(a3)
	beq	.gen
.fcol:	move.l	a2,a0
	moveq	#127,d4
	moveq	#-127,d5
	moveq	#0,d2
	moveq	#0,d3
	LMV	d2			; row 0: k 1
	LMV	d3			; row 1: k 2
	add.w	d3,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 2: k 3
	move.w	d3,d6
	add.w	d3,d3
	add.w	d6,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 3: k 4
	add.w	d3,d3
	add.w	d3,d3
	add.w	d3,d2
	moveq	#0,d3			; rows 4-12: k 5
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	LMV	d3
	move.w	d3,d6
	add.w	d3,d3
	add.w	d3,d3
	add.w	d6,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 13: k 4
	add.w	d3,d3
	add.w	d3,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 14: k 3
	move.w	d3,d6
	add.w	d3,d3
	add.w	d6,d3
	add.w	d3,d2
	moveq	#0,d3
	LMV	d3			; row 15: k 2
	add.w	d3,d3
	add.w	d3,d2
	tst.w	d2			; S / 64, then / 16, toward zero
	bpl.s	.fp
	add.w	#63,d2
.fp:	asr.w	#6,d2
	bpl.s	.fp2
	add.w	#15,d2
.fp2:	asr.w	#4,d2
	move.w	d4,(a1)+
	move.w	d5,(a1)+
	move.w	d2,(a1)+
	addq.l	#1,a2
	dbra	d7,.fcol
	bra	.lcx
.gen:	move.w	(a3),d6
	subq.w	#1,d6			; rows - 1
.gcol:	move.l	a2,a0
	lea	8(a3),a4		; weights
	moveq	#127,d4
	moveq	#-127,d5
	moveq	#0,d2			; S
	move.w	d6,d3
.grow:	move.b	(a0),d0
	ext.w	d0
	cmp.w	d0,d4
	ble.s	.g1
	move.w	d0,d4
.g1:	cmp.w	d0,d5
	bge.s	.g2
	move.w	d0,d5
.g2:	muls.w	(a4)+,d0
	add.l	d0,d2
	adda.w	d1,a0
	dbra	d3,.grow
	divs.w	2(a3),d2		; / K (C truncation)
	ext.l	d2
	divs.w	4(a3),d2		; / cnt
	move.w	d4,(a1)+
	move.w	d5,(a1)+
	move.w	d2,(a1)+
	addq.l	#1,a2
	dbra	d7,.gcol
.lcx:	movem.l	(sp)+,d2-d7/a2-a4
	rts

; void lm_pass (LmPass *p)
;
; (stage 13) GenerateLightMap's points x0 .. x1-1 of a row (aplanet.c
; ap_light_map): the window's max / min from the blocks of columns x-8 ..
; x+8 through monotonic deques (entries: block byte offsets), the
; 17-block weighted average as the sliding sum T / 65, then
; med = ((min + max) / 2 + T / 65) / 2 (C truncations), *elev -= med.
; LmPass: 0 elev, 4 B (block of column -8), 8 S5p (&S5[x0 - 7]),
;   12 dqmax, 16 dqmin (word arrays), 20 qh0, 22 qh1, 24 ql0, 26 ql1
;   (byte offsets), 28 T, 30 x0, 32 x1
	xdef	lm_pass
lm_pass:
	movem.l	d2-d7/a2-a6,-(sp)	; 44 bytes
	move.l	48(sp),a6
	move.l	a6,-(sp)		; (the struct, at 0(sp))
	move.l	(a6),a0
	move.l	4(a6),a1
	move.l	12(a6),a3
	move.l	16(a6),a4
	movem.w	20(a6),d2-d6		; qh0 qh1 ql0 ql1 T
	move.w	30(a6),d7		; x
	move.w	32(a6),a2		; x1
	move.w	d7,d0
	add.w	#16,d0
	mulu.w	#6,d0
	move.w	d0,a5			; block offset of column x + 8
	move.l	8(a6),a6		; &S5[x - 7]
.px:	cmp.w	a2,d7
	bge	.pdone
	tst.w	d7
	beq.s	.pt
	add.w	26(a6),d6		; T += S5[x + 6] - S5[x - 7]
	sub.w	(a6),d6
.pt:	addq.l	#2,a6
	move.w	2(a1,a5.w),d0		; push j onto the max deque
.pm:	cmp.w	d2,d3
	ble.s	.pmd
	move.w	-2(a3,d3.w),d1
	cmp.w	2(a1,d1.w),d0
	blt.s	.pmd
	subq.w	#2,d3
	bra.s	.pm
.pmd:	move.w	a5,0(a3,d3.w)
	addq.w	#2,d3
	move.w	0(a1,a5.w),d0		; and the min deque
.pn:	cmp.w	d4,d5
	ble.s	.pnd
	move.w	-2(a4,d5.w),d1
	cmp.w	0(a1,d1.w),d0
	bgt.s	.pnd
	subq.w	#2,d5
	bra.s	.pn
.pnd:	move.w	a5,0(a4,d5.w)
	addq.w	#2,d5
	move.w	a5,d1			; drop entries before column x - 8
	sub.w	#96,d1
.em:	cmp.w	0(a3,d2.w),d1
	ble.s	.emd
	addq.w	#2,d2
	bra.s	.em
.emd:
.en:	cmp.w	0(a4,d4.w),d1
	ble.s	.end
	addq.w	#2,d4
	bra.s	.en
.end:	move.w	0(a3,d2.w),d1
	move.w	2(a1,d1.w),d0		; max
	move.w	0(a4,d4.w),d1
	add.w	0(a1,d1.w),d0		; + min
	bpl.s	.m1
	addq.w	#1,d0
.m1:	asr.w	#1,d0			; (min + max) / 2
	move.w	d6,d1			; T / 65 = |T| * 64528 >> 22
	bpl.s	.q1
	neg.w	d1
	mulu.w	#64528,d1
	swap	d1
	lsr.w	#6,d1
	neg.w	d1
	bra.s	.q2
.q1:	mulu.w	#64528,d1
	swap	d1
	lsr.w	#6,d1
.q2:	add.w	d1,d0
	bpl.s	.m2
	addq.w	#1,d0
.m2:	asr.w	#1,d0
	sub.b	d0,(a0)+
	addq.w	#6,a5
	addq.w	#1,d7
	bra	.px
.pdone:	move.l	(sp)+,a2
	move.l	a0,(a2)
	move.l	a6,8(a2)
	movem.w	d2-d6,20(a2)
	move.w	d7,30(a2)
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void dt_flush_a (signed char *row, short *diff, long width, short *hi,
;                  short *lo)
;
; (stage 13) aplanet.c dt_flush: a row's pending differences added in
; (running sum), the differences cleared (and diff[width]), *hi = the
; row's max, *lo = its min (of the sums, as the C).
	xdef	dt_flush_a
dt_flush_a:
	movem.l	d2-d4,-(sp)
	move.l	16(sp),a0
	move.l	20(sp),a1
	move.l	24(sp),d4
	moveq	#0,d1			; run
	moveq	#-128,d2		; max
	moveq	#127,d3			; min
	subq.w	#1,d4
	bmi.s	.dfx
.dfl:	add.w	(a1),d1
	clr.w	(a1)+
	move.b	(a0),d0
	ext.w	d0
	add.w	d1,d0
	move.b	d0,(a0)+
	cmp.w	d0,d2
	bge.s	.df1
	move.w	d0,d2
.df1:	cmp.w	d0,d3
	ble.s	.df2
	move.w	d0,d3
.df2:	dbra	d4,.dfl
.dfx:	clr.w	(a1)
	move.l	28(sp),a0
	move.w	d2,(a0)
	move.l	32(sp),a0
	move.w	d3,(a0)
	movem.l	(sp)+,d2-d4
	rts

; void dt_rows (DtFault *f)
;
; (stage 13) aplanet.c ap_delta_topo's row loop for one fault, step for
; step (the C stays under AP_HOST; DTCHK.TST compares with the original):
; per row the bound check (flush, maybe point by point), the two segments
; (+d from L0 for L1 - L0 columns, -d for the rest, each wrapping), the
; next row, the two lines' DDA steps.
; DtFault: 0 rowbase, 4 rdiff, 8 hi, 12 lo, 16 width, 18 h, 20 d, 22 ad,
;   24 delta_y, 26 col, 28 L0 {x_top, x_bot, x_incr, delta_x, error},
;   38 L1 {...}, 48 direct
	xdef	dt_rows
	xref	dt_seg_direct
	macro	DTSEG			; \1: the segment's length (word reg)
	tst.w	\1
	beq.s	.x\@
	tst.w	48(a6)
	bne.s	.d\@
	move.w	d6,d0
	add.w	d0,d0
	add.w	d4,0(a1,d0.w)
	move.w	d6,d0
	add.w	\1,d0
	add.w	d0,d0
	sub.w	d4,0(a1,d0.w)
	bra.s	.x\@
.d\@:	movem.l	d0-d2/a0-a1,-(sp)	; dt_seg_direct (row, col, n, d)
	move.w	d4,d0
	ext.l	d0
	move.l	d0,-(sp)
	moveq	#0,d0
	move.w	\1,d0
	move.l	d0,-(sp)
	move.w	d6,d0
	ext.l	d0
	move.l	d0,-(sp)
	move.l	a0,-(sp)
	jsr	dt_seg_direct
	lea	16(sp),sp
	movem.l	(sp)+,d0-d2/a0-a1
.x\@:
	endm
	macro	DPART			; \1: w1 or w2 (d1 / d2)
	move.w	d5,d0
	ext.l	d0
	moveq	#0,d3
	move.w	\1,d3
	add.l	d3,d0			; (int) (x_top + w1)
	moveq	#0,d3
	move.w	16(a6),d3
	cmp.l	d3,d0
	ble.s	.p\@
	move.w	16(a6),d3		; w = width - x_top
	sub.w	d5,d3
	bra.s	.q\@
.p\@:	move.w	\1,d3			; w = w1, x_top += w1
	add.w	\1,d5
.q\@:	sub.w	d3,\1			; w1 -= w
	DTSEG	d3
	add.w	d3,d6
	tst.w	\1
	bne.s	.r\@
	cmp.w	16(a6),d5
	bne.s	.s\@
	clr.w	d5
	sub.w	16(a6),d6
	bra.s	.s\@
.r\@:	move.w	\1,d5
	sub.w	16(a6),d6
	DTSEG	\1
	add.w	\1,d6
.s\@:
	endm
dt_rows:
	movem.l	d2-d7/a2-a6,-(sp)	; 44 bytes
	move.l	48(sp),a6
	move.l	(a6),a0
	move.l	4(a6),a1
	move.l	8(a6),a2
	move.l	12(a6),a3
	move.w	18(a6),d7
	move.w	26(a6),d6
	move.w	28(a6),d5
; (stage 19) The usual row - its bounds stay inside the byte range, so
; nothing is flushed or done point by point - with the two lines' state in
; registers and the two segments as four updates: with a = L0's column,
; b = L1's (a <= b <= a + width) and W = width,
;   b <= W:  diff[a] += 2d, diff[b] -= 2d,     diff[0] -= d, diff[W] += d
;   b >  W:  diff[a] += 2d, diff[b - W] -= 2d, diff[0] += d, diff[W] -= d
; which is +d on [a, b) and -d on the rest, wrapping (the sums of what
; the row code below adds to the same array). ~380 cycles a row, was
; ~1100: 30000 rows a planet. Any other row goes through the code below
; (.row), state written back and read again around it.
; d5 L0.x, d6 L1.x, d3 L0.error, d4 L1.error, d2 delta_y, a4 L0.delta_x,
; a5 L1.delta_x.
	move.w	20(a6),d0
	add.w	d0,d0
	move.w	d0,50(a6)		; 2d
	move.w	16(a6),d0
	add.w	d0,d0
	move.w	d0,52(a6)		; 2W
	addq.w	#2,d0
	move.w	d0,54(a6)		; 2W + 2: a diff row
	move.w	34(a6),a4
	move.w	44(a6),a5
.fin:	move.w	24(a6),d2
	move.w	36(a6),d3
	move.w	46(a6),d4
	move.w	38(a6),d6
.frow:	move.w	22(a6),d0		; ad
	move.w	(a2),d1
	add.w	d0,d1
	cmp.w	#127,d1
	bgt	.fslow
	neg.w	d0
	add.w	(a3),d0
	cmp.w	#-128,d0
	blt	.fslow
	move.w	d1,(a2)+		; hi += ad
	move.w	d0,(a3)+		; lo -= ad
	move.w	50(a6),d0		; 2d
	move.w	d5,d1
	add.w	d1,d1
	add.w	d0,0(a1,d1.w)		; diff[a] += 2d
	move.w	d6,d1
	sub.w	16(a6),d1
	bgt.s	.fwrap
	move.w	d6,d1			; b <= W
	add.w	d1,d1
	sub.w	d0,0(a1,d1.w)
	move.w	20(a6),d0
	sub.w	d0,(a1)
	move.w	52(a6),d1
	add.w	d0,0(a1,d1.w)
	bra.s	.fnext
.fwrap:	add.w	d1,d1			; b > W: at b - W
	sub.w	d0,0(a1,d1.w)
	move.w	20(a6),d0
	add.w	d0,(a1)
	move.w	52(a6),d1
	sub.w	d0,0(a1,d1.w)
.fnext:	adda.w	16(a6),a0		; the next row
	adda.w	54(a6),a1
	cmp.w	a4,d2			; L0's step
	blt.s	.f0b
	add.w	a4,d3
	bmi.s	.f0d
	add.w	32(a6),d5
	sub.w	d2,d3
	bra.s	.f0d
.f0b:	move.w	32(a6),d1
.f0c:	add.w	d1,d5
	add.w	d2,d3
	bmi.s	.f0c
	sub.w	a4,d3
.f0d:	cmp.w	a5,d2			; L1's
	blt.s	.f1b
	add.w	a5,d4
	bmi.s	.f1d
	add.w	42(a6),d6
	sub.w	d2,d4
	bra.s	.f1d
.f1b:	move.w	42(a6),d1
.f1c:	add.w	d1,d6
	add.w	d2,d4
	bmi.s	.f1c
	sub.w	a5,d4
.f1d:	subq.w	#1,d7
	bne	.frow
	bra	.fdone
.fslow:	move.w	d3,36(a6)		; this row by the code below
	move.w	d4,46(a6)
	move.w	d6,38(a6)
	move.w	d5,d6			; (its column = L0's)
.row:	clr.w	48(a6)
	move.w	22(a6),d0		; ad
	move.w	(a2),d1
	add.w	d0,d1
	cmp.w	#127,d1
	bgt.s	.fl
	move.w	(a3),d1
	sub.w	d0,d1
	cmp.w	#-128,d1
	bge.s	.nf
.fl:	movem.l	d0-d1/a0-a1,-(sp)	; dt_flush_a (row, diff, width, hi, lo)
	move.l	a3,-(sp)
	move.l	a2,-(sp)
	moveq	#0,d0
	move.w	16(a6),d0
	move.l	d0,-(sp)
	move.l	a1,-(sp)
	move.l	a0,-(sp)
	bsr	dt_flush_a
	lea	20(sp),sp
	movem.l	(sp)+,d0-d1/a0-a1
	move.w	(a2),d1
	add.w	d0,d1
	cmp.w	#127,d1
	bgt.s	.dir
	move.w	(a3),d1
	sub.w	d0,d1
	cmp.w	#-128,d1
	bge.s	.nf
.dir:	move.w	#1,48(a6)
.nf:	move.w	(a2),d1			; hi += ad, lo -= ad, clamped
	add.w	d0,d1
	cmp.w	#127,d1
	ble.s	.h1
	moveq	#127,d1
.h1:	move.w	d1,(a2)+
	move.w	(a3),d1
	sub.w	d0,d1
	cmp.w	#-128,d1
	bge.s	.h2
	moveq	#-128,d1
.h2:	move.w	d1,(a3)+
	move.w	20(a6),d4		; +d
	move.w	38(a6),d1
	sub.w	d5,d1			; w1 = L1.x_top - L0.x_top
	move.w	16(a6),d2
	sub.w	d1,d2			; w2 = width - w1
	DPART	d1
	neg.w	d4			; -d
	DPART	d2
	move.w	16(a6),d0		; the next row
	adda.w	d0,a0
	add.w	d0,d0
	addq.w	#2,d0
	adda.w	d0,a1
	move.w	24(a6),d0		; delta_y
	cmp.w	34(a6),d0		; L0
	blt.s	.l0b
	move.w	34(a6),d1
	add.w	d1,36(a6)
	bmi.s	.l0d
	move.w	32(a6),d1
	add.w	d1,d6
	add.w	d1,d5
	sub.w	d0,36(a6)
	bra.s	.l0d
.l0b:	move.w	32(a6),d1
.l0c:	add.w	d1,d6
	add.w	d1,d5
	add.w	d0,36(a6)
	bmi.s	.l0c
	move.w	34(a6),d1
	sub.w	d1,36(a6)
.l0d:	cmp.w	44(a6),d0		; L1
	blt.s	.l1b
	move.w	44(a6),d1
	add.w	d1,46(a6)
	bmi.s	.l1d
	move.w	42(a6),d1
	add.w	d1,38(a6)
	sub.w	d0,46(a6)
	bra.s	.l1d
.l1b:	move.w	42(a6),d1
.l1c:	add.w	d1,38(a6)
	add.w	d0,46(a6)
	bmi.s	.l1c
	move.w	44(a6),d1
	sub.w	d1,46(a6)
.l1d:	subq.w	#1,d7
	bne	.fin			; (the next row: the fast way again)
.fdone:	move.w	d5,26(a6)
	move.w	d5,28(a6)
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; ------------------------------------------------------------ (stage 21)
; The light map's blocks from sliding per-column state (aplanet.c
; lm_colst, 64 bytes a column: 0 S, 2 A, 4 Bs, 6 pfx, 7 pfn, 8 sfx[8],
; 16 sfn[8], 24 sox[8], 32 son[8], 40 pox[8], 48 pon[8], 56 pad: -128,
; 127). Same values as aplanet.c's C (lms_* there, tools/hostcheck).

; void lms_blk (LmsBlk *p)
; LmsBlk: 0 st, 4 out (lm_block: min, max, avg words), 8 w, 10 jf, 12 j,
;         14 K, 16 n (K = 64, n = 16: the shifts of lm_cols)
	xdef	lms_blk
lms_blk:
	movem.l	d2-d7/a2-a3,-(sp)	; 32 bytes
	move.l	36(sp),a2
	move.l	(a2),a0
	move.l	4(a2),a1
	move.w	8(a2),d3
	subq.w	#1,d3
	bmi	.bx
	move.w	10(a2),d6		; jf
	move.w	12(a2),d7		; j
	move.w	14(a2),d4		; K
	move.w	16(a2),d5		; n
	move.w	d7,d0			; the original prefix: pox[j-1], pon[j-1]
	beq.s	.bj0
	add.w	#39,d0
	move.w	d0,a2
	add.w	#8,d0
	move.w	d0,a3
	bra.s	.bj1
.bj0:	move.w	#56,a2			; (pad: -128, 127)
	move.w	#57,a3
.bj1:	cmp.w	#64,d4
	bne	.bg
	cmp.w	#16,d5
	bne	.bg
.bl:	move.b	8(a0,d6.w),d0		; max
	move.b	16(a0,d6.w),d1		; min
	move.b	6(a0),d2
	cmp.b	d2,d0
	bge.s	.b1
	move.b	d2,d0
.b1:	move.b	7(a0),d2
	cmp.b	d2,d1
	ble.s	.b2
	move.b	d2,d1
.b2:	move.b	24(a0,d7.w),d2
	cmp.b	d2,d0
	bge.s	.b3
	move.b	d2,d0
.b3:	move.b	32(a0,d7.w),d2
	cmp.b	d2,d1
	ble.s	.b4
	move.b	d2,d1
.b4:	move.b	(a0,a2.w),d2
	cmp.b	d2,d0
	bge.s	.b5
	move.b	d2,d0
.b5:	move.b	(a0,a3.w),d2
	cmp.b	d2,d1
	ble.s	.b6
	move.b	d2,d1
.b6:	ext.w	d1
	move.w	d1,(a1)+
	ext.w	d0
	cmp.w	#-127,d0
	bge.s	.b7
	moveq	#-127,d0
.b7:	move.w	d0,(a1)+
	move.w	(a0),d2			; S / 64 then / 16, toward zero
	bpl.s	.b8
	add.w	#63,d2
.b8:	asr.w	#6,d2
	bpl.s	.b9
	add.w	#15,d2
.b9:	asr.w	#4,d2
	move.w	d2,(a1)+
	lea	64(a0),a0
	dbra	d3,.bl
	bra	.bx
.bg:	move.b	8(a0,d6.w),d0		; (edge rows: divs as lm_cols)
	move.b	16(a0,d6.w),d1
	move.b	6(a0),d2
	cmp.b	d2,d0
	bge.s	.g1
	move.b	d2,d0
.g1:	move.b	7(a0),d2
	cmp.b	d2,d1
	ble.s	.g2
	move.b	d2,d1
.g2:	move.b	24(a0,d7.w),d2
	cmp.b	d2,d0
	bge.s	.g3
	move.b	d2,d0
.g3:	move.b	32(a0,d7.w),d2
	cmp.b	d2,d1
	ble.s	.g4
	move.b	d2,d1
.g4:	move.b	(a0,a2.w),d2
	cmp.b	d2,d0
	bge.s	.g5
	move.b	d2,d0
.g5:	move.b	(a0,a3.w),d2
	cmp.b	d2,d1
	ble.s	.g6
	move.b	d2,d1
.g6:	ext.w	d1
	move.w	d1,(a1)+
	ext.w	d0
	cmp.w	#-127,d0
	bge.s	.g7
	moveq	#-127,d0
.g7:	move.w	d0,(a1)+
	move.w	(a0),d2
	ext.l	d2
	divs.w	d4,d2
	ext.l	d2
	divs.w	d5,d2
	move.w	d2,(a1)+
	lea	64(a0),a0
	dbra	d3,.bg
.bx:	movem.l	(sp)+,d2-d7/a2-a3
	rts

; void lms_nxt (LmsNxt *p)
; LmsNxt: 0 st, 4 ry (row y, changed), 8 orig (row y before), 12 m8 (row
; y-8), 16 m3 (y-3), 20 p5 (y+5), 24 p8 (y+8) - a row of 0 outside the
; map -, 28 w. S += Bs + 2 q8 - A + 5 (v - orig); A += m3 - m8;
; Bs += q8 - p5; pfx / pfn take v.
	xdef	lms_nxt
lms_nxt:
	movem.l	d2-d7/a2-a6,-(sp)	; 44 bytes
	move.l	48(sp),a0
	move.w	28(a0),d7
	movem.l	4(a0),a1-a6
	move.l	(a0),a0
	subq.w	#1,d7
	bmi	.nx
.nl:	move.b	(a1)+,d0
	ext.w	d0			; v
	move.b	(a2)+,d1
	ext.w	d1
	move.b	(a6)+,d2
	ext.w	d2			; q8
	move.w	d0,d3
	sub.w	d1,d3
	move.w	d3,d1
	add.w	d3,d3
	add.w	d3,d3
	add.w	d1,d3			; 5 (v - orig)
	add.w	d2,d3
	add.w	d2,d3
	move.w	4(a0),d1		; Bs
	add.w	d1,d3
	sub.w	2(a0),d3		; - A
	add.w	d3,(a0)
	move.b	(a5)+,d3
	ext.w	d3
	sub.w	d3,d2
	add.w	d2,d1
	move.w	d1,4(a0)		; Bs + q8 - p5
	move.b	(a4)+,d3
	ext.w	d3
	move.b	(a3)+,d4
	ext.w	d4
	sub.w	d4,d3
	add.w	d3,2(a0)		; A + m3 - m8
	cmp.b	6(a0),d0
	ble.s	.n1
	move.b	d0,6(a0)
.n1:	cmp.b	7(a0),d0
	bge.s	.n2
	move.b	d0,7(a0)
.n2:	lea	64(a0),a0
	dbra	d7,.nl
.nx:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; one row of a suffix / prefix: max d0, min d1, stored at i / 8 + i
LMSROW	macro			; \1 = i, \2 = suba / adda to the next row
	move.b	(a1),d2
	cmp.b	d2,d0
	bge.s	.ma\@
	move.b	d2,d0
.ma\@:	cmp.b	d2,d1
	ble.s	.mi\@
	move.b	d2,d1
.mi\@:	move.b	d0,\1(a0)
	move.b	d1,8+\1(a0)
	\2.l	d3,a1
	endm
SUFROW	macro
	LMSROW	\1,suba
	endm
PREROW	macro
	LMSROW	\1,adda
	endm

; void lms_suf (lm_colst *st, long w, const signed char *row7, long off)
; per column the suffix max / min of 8 rows (row7 = the last, the others
; w bytes apart above it): max at off + i, min at off + 8 + i, i = 7..0
	xdef	lms_suf
lms_suf:
	movem.l	d2-d5,-(sp)		; 16 bytes
	move.l	20(sp),a0
	move.l	24(sp),d4		; w (= the row stride)
	move.l	28(sp),a1
	move.l	32(sp),d5		; off
	add.w	d5,a0
	subq.w	#1,d4
	bmi	.sx
	move.l	24(sp),d3
.sc:	move.l	a1,-(sp)
	moveq	#-128,d0
	moveq	#127,d1
	SUFROW	7
	SUFROW	6
	SUFROW	5
	SUFROW	4
	SUFROW	3
	SUFROW	2
	SUFROW	1
	SUFROW	0
	move.l	(sp)+,a1
	addq.l	#1,a1
	lea	64(a0),a0
	dbra	d4,.sc
.sx:	movem.l	(sp)+,d2-d5
	rts

; void lms_pre (lm_colst *st, long w, const signed char *row0, long off)
; per column the prefix max / min of 8 rows down from row0: max at
; off + i, min at off + 8 + i, i = 0..7
	xdef	lms_pre
lms_pre:
	movem.l	d2-d5,-(sp)
	move.l	20(sp),a0
	move.l	24(sp),d4
	move.l	28(sp),a1
	move.l	32(sp),d5
	add.w	d5,a0
	subq.w	#1,d4
	bmi	.px
	move.l	24(sp),d3
.pc:	move.l	a1,-(sp)
	moveq	#-128,d0
	moveq	#127,d1
	PREROW	0
	PREROW	1
	PREROW	2
	PREROW	3
	PREROW	4
	PREROW	5
	PREROW	6
	PREROW	7
	move.l	(sp)+,a1
	addq.l	#1,a1
	lea	64(a0),a0
	dbra	d4,.pc
.px:	movem.l	(sp)+,d2-d5
	rts

; ---------------------------------------------------------------------------
; (stage 29) void ap_shade_row (unsigned short *e, const ApShadeArg *a)
; One colour's 49 shade entries, as aplanet.c ap_shade + ap_pair_t (the
; same integer arithmetic: the same table). ApShadeArg:
;   0 r0, 2 g0, 4 b0 (words, after the shield filter), 6 pad,
;   8 flift (49 bytes: the lifted light per level), 12 radd (49 words: the
;   shield's red per level, or 0), 16 memo (4096 words: val + 1 or 0),
;   20 lut (4096 bytes: the nearest pen per 12-bit colour), 24 hw (16
;   Colors, 4 bytes each), 28 ptab (16 x 16 ApPairT: 16 bytes each:
;   ar ag ab sh (words), den (long), d2 dn6 (words))
	xdef	ap_shade_row
	xref	atari_lut_fill
ap_shade_row:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a2		; e
	move.l	52(sp),a6		; the arguments
	move.l	#$ffff0030,d7		; 49 levels; (stage 35) high word: the last f
	move.l	8(a6),a0		; flift
	move.l	12(a6),a1		; radd
.q:	moveq	#0,d0
	move.b	(a0)+,d0		; f
	swap	d7
	cmp.w	d0,d7
	beq	.dup			; (the dark levels are all f = 3: 19 of 49)
	move.w	d0,d7
	swap	d7
	move.w	(a6),d4
	mulu.w	d0,d4
	lsr.w	#4,d4
	add.w	(a1)+,d4		; r
	cmp.w	#255,d4
	bls.s	.r1
	move.w	#255,d4
.r1:	move.w	2(a6),d5
	mulu.w	d0,d5
	lsr.w	#4,d5			; g
	cmp.w	#255,d5
	bls.s	.g1
	move.w	#255,d5
.g1:	move.w	4(a6),d6
	mulu.w	d0,d6
	lsr.w	#4,d6			; b
	cmp.w	#255,d6
	bls.s	.b1
	move.w	#255,d6
.b1:	move.w	d4,d1			; the 12-bit key
	and.w	#$f0,d1
	lsl.w	#4,d1
	move.w	d5,d0
	and.w	#$f0,d0
	or.w	d0,d1
	move.w	d6,d0
	lsr.w	#4,d0
	or.w	d0,d1
	move.l	16(a6),a3
	add.w	d1,d1
	move.w	0(a3,d1.w),d0
	beq.s	.srch
	subq.w	#1,d0
	move.w	d0,(a2)+
	dbra	d7,.q
	bra	.out
.srch:	movem.l	d1/d7/a0-a2,-(sp)	; (stage 44) the search a subroutine
	lsr.w	#1,d1
	bsr	ap_pair_sub
	movem.l	(sp)+,d1/d7/a0-a2	; d1 = key * 2
	move.w	d0,(a2)+
	addq.w	#1,d0
	move.l	16(a6),a3
	move.w	d0,0(a3,d1.w)
	dbra	d7,.q
	bra.s	.out
.dup:	swap	d7			; (stage 35) the same f (and radd): the same entry
	addq.l	#2,a1
	move.w	-2(a2),(a2)+
	dbra	d7,.q
.out:	movem.l	(sp)+,d2-d7/a2-a6
	rts

;---------------------------------------------------------------------------
; (stage 44) ap_shade_row's pair search as a subroutine (ap_pair_t): in
; d1.w = the 12-bit key of (d4, d5, d6) = r, g, b (words), a6 = the
; ApShadeArg; out d0.w = p1 | p2 << 4 | k << 8. Trashes d1-d7, a0, a1,
; a3-a5. (Tried: skipping a candidate whose line p1-p2 cannot beat
; besterr - num^2 / den against D2 (e) - 5/4 besterr - 45 - only ~5 % of
; the divisions: one mix seldom gains much on the nearest pen.)
ap_pair_sub:
	move.l	20(a6),a3
	moveq	#0,d3
	move.b	0(a3,d1.w),d3		; p1
	cmp.b	#$ff,d3			; (stage 34) not made yet: agfx.c makes it
	bne.s	.pl_ok
	ext.l	d1			; (C: d2-d7 / a2-a6 kept)
	move.l	d1,-(sp)
	jsr	atari_lut_fill
	addq.l	#4,sp
	move.l	d0,d3
.pl_ok:
	move.l	24(a6),a3
	move.w	d3,d0
	add.w	d0,d0
	add.w	d0,d0
	lea	0(a3,d0.w),a3		; hw[p1]
	moveq	#0,d0
	move.b	(a3)+,d0
	sub.w	d0,d4			; er
	move.b	(a3)+,d0
	sub.w	d0,d5			; eg
	move.b	(a3)+,d0
	sub.w	d0,d6			; eb
	move.w	d4,d0			; besterr = D2 (er, eg, eb)
	muls.w	d0,d0
	move.l	d0,d1
	add.l	d1,d1
	add.l	d1,d0
	move.w	d5,d1
	muls.w	d1,d1
	add.l	d1,d1
	add.l	d1,d1
	add.l	d1,d0
	move.w	d6,d1
	muls.w	d1,d1
	add.l	d1,d1
	add.l	d1,d0
	move.l	d0,d7			; besterr
	move.w	d3,d2			; best2 = p1, bestk = 0
	move.l	28(a6),a3		; ptab
	move.w	d3,d0
	lsl.w	#8,d0
	lea	0(a3,d0.w),a1		; the p1 row (16 x 16 bytes)
	move.l	a1,a3			; its start (p2 = (a1 - a3) / 16)
	lea	256(a1),a5		; its end
	move.w	d3,d0
	lsl.w	#4,d0
	lea	0(a1,d0.w),a0		; the p2 == p1 entry
.pl_lp:	tst.l	d7
	ble	.pl_dn
	cmpa.l	a0,a1
	beq	.pl_nx
	move.w	(a1),d0
	muls.w	d4,d0
	move.l	d0,d1
	add.l	d1,d1
	add.l	d1,d0			; 3 er ar
	move.w	2(a1),d1
	muls.w	d5,d1
	add.l	d1,d1
	add.l	d1,d1
	add.l	d1,d0			; + 4 eg ag
	move.w	4(a1),d1
	muls.w	d6,d1
	add.l	d1,d1
	add.l	d1,d0			; + 2 eb ab = num
	ble	.pl_nx
	cmp.l	8(a1),d0
	bge.s	.pl_16
	move.w	6(a1),d1
	asr.l	d1,d0			; n2
	lsl.l	#4,d0
	moveq	#0,d3
	move.w	12(a1),d3		; d2
	move.l	d3,d1
	lsr.w	#1,d1
	add.l	d1,d0
	divu.w	d3,d0
	move.w	d0,d3			; k
	beq.s	.pl_nx
	bra.s	.pl_hk
.pl_16:	moveq	#16,d3
.pl_hk:	move.w	(a1),d0			; mr = er - (ar k >> 4)
	muls.w	d3,d0
	asr.l	#4,d0
	move.w	d4,d1
	sub.w	d0,d1
	muls.w	d1,d1
	move.l	d1,d0
	add.l	d1,d1
	add.l	d0,d1
	move.l	d1,a4			; 3 mr^2
	move.w	2(a1),d0
	muls.w	d3,d0
	asr.l	#4,d0
	move.w	d5,d1
	sub.w	d0,d1
	muls.w	d1,d1
	add.l	d1,d1
	add.l	d1,d1
	add.l	d1,a4			; + 4 mg^2
	move.w	4(a1),d0
	muls.w	d3,d0
	asr.l	#4,d0
	move.w	d6,d1
	sub.w	d0,d1
	muls.w	d1,d1
	add.l	d1,d1
	add.l	d1,a4			; + 2 mb^2
	moveq	#16,d0			; noise: dn6 k (16 - k) >> 3
	sub.w	d3,d0
	mulu.w	d3,d0
	mulu.w	14(a1),d0
	lsr.l	#3,d0
	add.l	a4,d0			; err
	cmp.l	d7,d0
	bge.s	.pl_nx
	move.l	d0,d7
	move.l	a1,d0
	sub.l	a3,d0
	lsr.w	#4,d0
	move.w	d3,d2
	lsl.w	#8,d2
	or.b	d0,d2			; p2 | k << 8
.pl_nx:	lea	16(a1),a1
	cmpa.l	a5,a1
	blo	.pl_lp
.pl_dn:	move.l	a0,d0			; p1 = (a0 - a3) / 16
	sub.l	a3,d0
	lsr.w	#4,d0
	moveq	#0,d3
	move.b	d2,d3
	lsl.w	#4,d3
	or.w	d3,d0
	clr.b	d2
	or.w	d2,d0			; p1 | p2 << 4 | k << 8
	rts

;---------------------------------------------------------------------------
; (stage 44) void ap_pair_na (const Color *col, long n, const ApShadeArg *a,
;     unsigned char *k, unsigned char *p1, unsigned char *p2)
; ap_pair_n's searches (aplanet.c: ap_pair_t for each colour) in assembler;
; the ApShadeArg's lut, hw and ptab are used.
	xdef	ap_pair_na
ap_pair_na:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a2		; col
	move.l	56(sp),a6
	subq.l	#1,52(sp)
	bmi.s	.na_o
.na_1:	moveq	#0,d4
	moveq	#0,d5
	moveq	#0,d6
	move.b	(a2)+,d4
	move.b	(a2)+,d5
	move.b	(a2)+,d6
	addq.l	#1,a2
	move.w	d4,d1			; the 12-bit key
	and.w	#$f0,d1
	lsl.w	#4,d1
	move.w	d5,d0
	and.w	#$f0,d0
	or.w	d0,d1
	move.w	d6,d0
	lsr.w	#4,d0
	or.w	d0,d1
	bsr	ap_pair_sub
	move.l	60(sp),a0
	move.w	d0,d1
	lsr.w	#8,d1
	move.b	d1,(a0)+		; k
	move.l	a0,60(sp)
	move.l	64(sp),a0
	moveq	#15,d1
	and.w	d0,d1
	move.b	d1,(a0)+		; p1
	move.l	a0,64(sp)
	move.l	68(sp),a0
	lsr.w	#4,d0
	and.w	#15,d0
	move.b	d0,(a0)+		; p2
	move.l	a0,68(sp)
	subq.l	#1,52(sp)
	bpl.s	.na_1
.na_o:	movem.l	(sp)+,d2-d7/a2-a6
	rts

;---------------------------------------------------------------------------
; (stage 29) void ap_light_row (const unsigned short *gq, const long *ext,
;     long m, long xl8, long lx8, long y8ly, unsigned char *lq,
;     unsigned char *th, const unsigned char *bay4)
; ap_setup_fast's light half for one sphere row, x = -m..m (aplanet.c):
; gq = the geometry row (|y|): per |x| z8, len8, rim (words); ext = per |x|
; z8 * lz and 1638 * len8 (longs; $7fffffff where len8 = 0).
; diff = dot / len8 (dot >= 1638 len8, else 1638), x rim / 256 (rim < 256),
; level = (diff + 512) >> 10; th = bay4[(x + 37) & 3].
	xdef	ap_light_row
ap_light_row:
	movem.l	d2-d7/a2-a6,-(sp)
	movem.l	48(sp),a0-a1		; gq, ext
	movem.l	56(sp),d7/a4/a5		; m, xl8, lx8
	move.l	68(sp),d6		; y8ly
	movem.l	72(sp),a2/a3/a6		; lq, th, bay4
	add.l	d6,a4			; xl8 + y8ly (stepped by lx8)
	moveq	#37,d5
	sub.w	d7,d5
	and.w	#3,d5			; the pattern's phase at x = -m
	move.l	a0,d2			; |x| = 0
	move.l	a1,d3
	move.w	d7,d0
	add.w	d0,d0
	add.w	d7,d0
	add.w	d0,d0			; 6 m
	add.w	d0,a0			; |x| = m
	move.w	d7,d0
	lsl.w	#3,d0
	add.w	d0,a1
	move.w	d7,d4			; x = -m .. -1: m pixels, |x| falling
	subq.w	#1,d4
	bmi.s	.mid
.l1:	bsr.s	.pix
	subq.l	#6,a0
	subq.l	#8,a1
	dbra	d4,.l1
.mid:	move.l	d2,a0
	move.l	d3,a1
	move.w	d7,d4			; x = 0 .. m: m + 1 pixels
.l2:	bsr.s	.pix
	addq.l	#6,a0
	addq.l	#8,a1
	dbra	d4,.l2
	movem.l	(sp)+,d2-d7/a2-a6
	rts
; one pixel at gq a0, ext a1; a4 = x lx8 + y8ly
.pix:	move.l	a4,d0
	add.l	(a1),d0			; dot
	add.l	a5,a4			; next x
	cmp.l	4(a1),d0
	bge.s	.dv
	move.w	#1638,d0
	bra.s	.rim
.dv:	divu.w	2(a0),d0		; (< 16385: no overflow)
.rim:	move.w	4(a0),d1
	cmp.w	#256,d1
	beq.s	.lv
	mulu.w	d1,d0
	lsr.l	#8,d0
.lv:	add.w	#512,d0
	lsr.w	#8,d0
	lsr.w	#2,d0
	move.b	d0,(a2)+
	move.b	0(a6,d5.w),(a3)+
	addq.w	#1,d5
	and.w	#3,d5
	rts


;---------------------------------------------------------------------------
; (stage 45) void ap_light_row2 (const unsigned short *e, long m, long dot0,
;     long lx8, unsigned char *lq)
; ap_light_row without a call a pixel: e = the row's geometry/light
; entries for |x| = 0..m, 12 bytes each - z8 lz (long), 1638 len8 (long,
; $7fffffff where len8 = 0), len8 (word), rim (word); dot0 = -m lx8 +
; y ly8 (stepped by lx8). Level = (diff + 512) >> 10 by rol.w #6 (the sum
; < 32768). The same bytes as ap_light_row (LIGHTROW1.TST: that one).
	xdef	ap_light_row2
ap_light_row2:
	movem.l	d2-d7/a2-a5,-(sp)
	movem.l	44(sp),a0/a1		; e, m
	movem.l	52(sp),a4/a5		; dot0, lx8
	move.l	60(sp),a2		; lq
	move.l	a1,d4			; m
	move.w	#256,d6
	move.w	#512,d7
	moveq	#63,d3
	move.w	d4,d0
	add.w	d0,d0
	add.w	d4,d0
	add.w	d0,d0
	add.w	d0,d0			; 12 m
	lea	0(a0,d0.w),a1		; |x| = m
	subq.w	#1,d4
	bmi.s	.l2_mid
.l2_b:	move.l	a4,d0
	add.l	a5,a4
	add.l	(a1),d0			; dot
	cmp.l	4(a1),d0
	blt.s	.l2_ba
	divu.w	8(a1),d0		; (< 16385: no overflow)
.l2_bb:	move.w	10(a1),d1
	cmp.w	d6,d1
	bne.s	.l2_bm
.l2_bc:	add.w	d7,d0
	rol.w	#6,d0
	and.w	d3,d0
	move.b	d0,(a2)+
	lea	-12(a1),a1
	dbra	d4,.l2_b
	bra.s	.l2_mid
.l2_ba:	move.w	#1638,d0
	bra.s	.l2_bb
.l2_bm:	mulu.w	d1,d0
	lsr.l	#8,d0
	bra.s	.l2_bc
.l2_mid:
	move.l	48(sp),d4		; x = 0 .. m: m + 1 pixels
.l2_f:	move.l	a4,d0
	add.l	a5,a4
	add.l	(a0)+,d0
	cmp.l	(a0)+,d0
	blt.s	.l2_fa
	divu.w	(a0)+,d0
.l2_fb:	move.w	(a0)+,d1
	cmp.w	d6,d1
	bne.s	.l2_fm
.l2_fc:	add.w	d7,d0
	rol.w	#6,d0
	and.w	d3,d0
	move.b	d0,(a2)+
	dbra	d4,.l2_f
	movem.l	(sp)+,d2-d7/a2-a5
	rts
.l2_fa:	addq.l	#2,a0
	move.w	#1638,d0
	bra.s	.l2_fb
.l2_fm:	mulu.w	d1,d0
	lsr.l	#8,d0
	bra.s	.l2_fc

;---------------------------------------------------------------------------
; (stage 45) const unsigned char *ap_tex_rows (const unsigned char *tp,
;     const unsigned char *e, unsigned short *o, const unsigned char *nx,
;     const short *dt, long tw)
; ap_setup_fast's texel offsets (aplanet.c): for each of the AP_D rows with
; nx[r] pixels, the first texel as (x, y), then a byte a pixel - a step
; through dt[], or $88 and the next texel as (x, y). Returns the table's
; end, or 0 where a row would run past e. (APTEXC.TST: the C loop.)
	xdef	ap_tex_rows
ap_tex_rows:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),a0		; tp
	move.l	44(sp),a2		; e
	move.l	48(sp),a1		; o
	move.l	52(sp),a4		; nx
	move.l	56(sp),a3		; dt
	move.l	60(sp),d7		; tw
	move.w	#75-1,d6		; AP_D rows
	move.b	#$88,d5
.tr_r:	moveq	#0,d4
	move.b	(a4)+,d4		; j
	beq.s	.tr_n
	lea	1(a0,d4.w),a3		; (tp + 1 + j > e: out)
	cmp.l	a2,a3
	bhi.s	.tr_x
	move.l	56(sp),a3
	moveq	#0,d1
	move.b	(a0)+,d1
	moveq	#0,d2
	move.b	(a0)+,d2
	mulu.w	d7,d2
	add.w	d2,d1			; off
	move.w	d1,(a1)+
	subq.w	#2,d4			; j - 1 more pixels
	bmi.s	.tr_e
.tr_p:	moveq	#0,d0
	move.b	(a0)+,d0
	cmp.b	d5,d0
	beq.s	.tr_s
	add.w	d0,d0
	add.w	0(a3,d0.w),d1
	move.w	d1,(a1)+
	dbra	d4,.tr_p
	bra.s	.tr_e
.tr_s:	moveq	#0,d1
	move.b	(a0)+,d1
	moveq	#0,d2
	move.b	(a0)+,d2
	mulu.w	d7,d2
	add.w	d2,d1
	move.w	d1,(a1)+
	dbra	d4,.tr_p
.tr_e:	cmp.l	a2,a0
	bhi.s	.tr_x
.tr_n:	dbra	d6,.tr_r
	move.l	a0,d0
	movem.l	(sp)+,d2-d7/a2-a4
	rts
.tr_x:	moveq	#0,d0
	movem.l	(sp)+,d2-d7/a2-a4
	rts
