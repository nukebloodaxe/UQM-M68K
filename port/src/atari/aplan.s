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
