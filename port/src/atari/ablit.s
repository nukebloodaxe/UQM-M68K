; ablit.s - planar blits for agfx.c (68000, vasm -Felf)
;
; void ablit_mask(uint16 *d, const uint16 *s, const uint16 *m, long h,
;                 long ngroups, long sh, long dstride, long sstride,
;                 long mstride, long lmask, long rmask)
;
; Copies a 4-plane ST low-res bitmap (interleaved, 4 words per 16 px)
; through a 1-plane mask (m, 1 word per 16 px; NULL = opaque) onto the
; destination. Destination group g takes source bits starting at bit
; position sh of source group g (i.e. the source is shifted LEFT by sh).
; d/s/m point at the first group of the first row; strides are in bytes.
; lmask/rmask clip the first/last destination group (1 = write).
; Source pixels outside the mask must be 0 (true for all our sources).
;
; Words just before/after a source row may be read (never written); the
; edge masks discard them.

	section	.text,code
	xdef	ablit_mask

	; stack offsets after movem of 11 regs (44 bytes) + return (4)
A_D	equ	48
A_S	equ	52
A_M	equ	56
A_H	equ	60
A_NG	equ	64
A_SH	equ	68
A_DST	equ	72
A_SST	equ	76
A_MST	equ	80
A_LM	equ	84
A_RM	equ	88

ablit_mask:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	A_H(sp),d0
	subq.l	#1,d0
	bmi	.out
	move.l	A_D(sp),a2		; row pointers
	move.l	A_S(sp),a3
	move.l	A_M(sp),a4
	move.l	A_SH(sp),d7		; shift left count 0..15
	move.w	d0,rows

.row:	move.l	a2,a0
	move.l	a3,a1
	move.l	a4,a5
	move.l	A_NG(sp),d6
	subq.w	#1,d6			; groups - 1
	moveq	#0,d5
	not.w	d5			; edge = $ffff
	move.w	A_LM+2(sp),d5		; first group: left mask
	tst.w	d6
	bne	.grp
	and.w	A_RM+2(sp),d5		; single group: both edges

.grp:	; ---- mask word -> d4
	cmp.w	#0,a5
	beq.s	.opaque
	move.l	(a5),d4
	addq.l	#2,a5
	lsl.l	d7,d4
	swap	d4
	and.w	d5,d4
	bra.s	.gotm
.opaque:
	move.w	d5,d4
.gotm:	beq	.skip			; nothing to draw in this group
	move.w	d4,d3
	not.w	d3			; d3 = ~m

	; ---- 4 planes
	rept	4
	move.w	(a1),d0
	swap	d0
	move.w	8(a1),d0
	addq.l	#2,a1
	lsl.l	d7,d0
	swap	d0
	and.w	d4,d0
	move.w	(a0),d1
	and.w	d3,d1
	or.w	d0,d1
	move.w	d1,(a0)+
	endr
	subq.l	#8,a1
	bra.s	.next
.skip:	addq.l	#8,a0
.next:	addq.l	#8,a1
	; edge mask for the next group
	moveq	#-1,d5
	subq.w	#1,d6
	bmi.s	.rowdone
	bne	.grp
	move.w	A_RM+2(sp),d5		; last group: right mask
	bra	.grp

.rowdone:
	add.l	A_DST(sp),a2
	add.l	A_SST(sp),a3
	cmp.w	#0,a4
	beq.s	.nom
	add.l	A_MST(sp),a4
.nom:	subq.w	#1,rows
	bpl	.row
.out:	movem.l	(sp)+,d2-d7/a2-a6
	rts

	section	.bss,bss
rows:	ds.w	1

; void afill(uint16 *d, long h, long ngroups, long dstride, long lmask,
;            long rmask, long col)
; Solid fill of a planar rectangle (no destination mask).
	section	.text,code
	xdef	afill
F_D	equ	48
F_H	equ	52
F_NG	equ	56
F_DST	equ	60
F_LM	equ	64
F_RM	equ	68
F_COL	equ	72
afill:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	F_COL(sp),d0
	moveq	#0,d4			; d4 = planes 0/1 pattern (long)
	moveq	#0,d5			; d5 = planes 2/3 pattern
	btst	#0,d0
	beq.s	.c1
	or.l	#$ffff0000,d4
.c1:	btst	#1,d0
	beq.s	.c2
	or.w	#$ffff,d4
.c2:	btst	#2,d0
	beq.s	.c3
	or.l	#$ffff0000,d5
.c3:	btst	#3,d0
	beq.s	.c4
	or.w	#$ffff,d5
.c4:	move.l	d4,a3
	move.l	d5,a4
	move.l	d4,a5
	move.l	d5,a6
	move.l	F_D(sp),a2
	move.l	F_H(sp),d7
	subq.l	#1,d7
	bmi	.fout
	move.l	F_NG(sp),d6
	move.w	F_LM+2(sp),d2		; left edge
	move.w	F_RM+2(sp),d3		; right edge
	subq.w	#1,d6
	bne.s	.frow
	and.w	d3,d2			; one group: both edges in d2
.frow:	move.l	a2,a0
	; first group (edge d2)
	move.w	d2,d1
	bsr.s	.edge
	move.w	d6,d0			; groups left after the first
	beq.s	.fnext
	subq.w	#1,d0			; middle groups count
	beq.s	.flast
.fm3:	cmp.w	#3,d0
	blo.s	.fm1
	movem.l	d4-d5/a3-a6,(a0)	; 3 groups at once
	lea	24(a0),a0
	subq.w	#3,d0
	bra.s	.fm3
.fm1:	subq.w	#1,d0
	bmi.s	.flast
.fmid:	move.l	d4,(a0)+
	move.l	d5,(a0)+
	dbf	d0,.fmid
.flast:	move.w	d3,d1
	bsr.s	.edge
.fnext:	add.l	F_DST(sp),a2
	dbf	d7,.frow
.fout:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; write one group at (a0)+ through mask d1.w using patterns d4/d5
.edge:	move.w	d1,a1			; keep mask
	not.w	d1			; d1 = ~mask
	swap	d4
	move.w	(a0),d0
	and.w	d1,d0
	move.w	a1,-(sp)
	and.w	d4,(sp)			; pattern & mask
	or.w	(sp)+,d0
	move.w	d0,(a0)+
	swap	d4
	move.w	(a0),d0
	and.w	d1,d0
	move.w	a1,-(sp)
	and.w	d4,(sp)
	or.w	(sp)+,d0
	move.w	d0,(a0)+
	swap	d5
	move.w	(a0),d0
	and.w	d1,d0
	move.w	a1,-(sp)
	and.w	d5,(sp)
	or.w	(sp)+,d0
	move.w	d0,(a0)+
	swap	d5
	move.w	(a0),d0
	and.w	d1,d0
	move.w	a1,-(sp)
	and.w	d5,(sp)
	or.w	(sp)+,d0
	move.w	d0,(a0)+
	rts
