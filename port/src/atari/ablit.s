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
	tst.w	d7
	beq	.aligned		; (stage 19) no shift: whole longs
	cmp.w	#0,a4
	bne.s	.row
	tst.w	ablit_noosh
	beq	.osh			; (stage 33) opaque and shifted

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

; ---- (stage 19) source and destination groups line up (sh = 0): the comm
; screens' alien frames (cached at their screen alignment) and any other
; aligned CPU blit. A group is two longs; d = (d & ~m) | (s & m).
; (stage 76) Masked: the first and last groups (the edge masks) apart,
; the middle ones in their own loop - a run of transparent groups is
; scanned at 18 cycles a group (was ~60), a full one is two long moves,
; a part one d ^= (d ^ s) & m. Opaque: the middle groups by a jump into
; unrolled long moves (5 cycles a byte, was 6.25). The alien's frames in
; a conversation: ~40 % of ablit_mask's cycles each. NOALBLIT.TST
; (atari ablit_noal): the stage 75 loops.
AMP	macro				; a part group, mask word in d4
	move.w	d4,d0
	swap	d4
	move.w	d0,d4			; m : m
	rept	2
	move.l	(a0),d1
	move.l	(a1)+,d0
	eor.l	d1,d0
	and.l	d4,d0
	eor.l	d0,d1
	move.l	d1,(a0)+
	endr
	endm
AMG	macro				; an edge group (flags: its mask in d4)
	beq.s	.z\@
	cmp.w	#-1,d4
	beq.s	.f\@
	AMP
	bra.s	.e\@
.f\@:	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	bra.s	.e\@
.z\@:	addq.l	#8,a0
	addq.l	#8,a1
.e\@:
	endm
.aligned:
	move.w	rows,d2			; rows - 1
	move.l	A_NG(sp),d6
	subq.w	#1,d6			; groups - 1
	move.w	A_LM+2(sp),a6		; (edge masks; a6 is sign-extended:
	move.w	A_RM+2(sp),d7		;  only its low word is used)
	move.l	A_DST(sp),d3
	move.l	A_SST(sp),a5
	tst.w	ablit_noal
	bne	.oaligned
	move.l	a4,d0
	beq	.aop

	; -- masked
.amrow:	move.l	a2,a0
	move.l	a3,a1
	move.l	a4,a5			; (the mask's row)
	move.w	a6,d4			; first group: left mask
	tst.w	d6
	bne.s	.am2
	and.w	d7,d4			; one group: both edges
	and.w	(a5)+,d4
	AMG
	bra	.amrd
.am2:	and.w	(a5)+,d4
	AMG
	move.w	d6,d5
	subq.w	#2,d5			; middle groups - 1
	bmi	.amlast
.amm:	move.w	(a5)+,d4
	beq.s	.amz
.amg2:	cmp.w	#-1,d4
	beq.s	.amf
	AMP
	dbra	d5,.amm
	bra.s	.amlast
.amf:	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	dbra	d5,.amm
	bra.s	.amlast
.amz:	move.w	d5,d0			; middle groups after this one
	beq.s	.amz1
	subq.w	#1,d5
.amzl:	move.w	(a5)+,d4		; a transparent run: on to its end
	dbne	d5,.amzl
	sub.w	d5,d0			; transparent groups passed (d5 is
	lsl.w	#3,d0			;  the count after the one found, or
	add.w	d0,a0			;  -1: none found)
	add.w	d0,a1
	tst.w	d4
	bne.s	.amg2
	bra.s	.amlast
.amz1:	addq.l	#8,a0
	addq.l	#8,a1
.amlast:
	move.w	d7,d4			; last group: right mask
	and.w	(a5)+,d4
	AMG
.amrd:	add.l	d3,a2
	add.l	A_SST(sp),a3
	add.l	A_MST(sp),a4
	dbra	d2,.amrow
	bra	.out

	; -- opaque: edge groups through their masks, the middle by long moves
.aop:	move.w	a6,d4
	move.w	d4,d0
	swap	d4
	move.w	d0,d4			; d4 = lm:lm
	move.w	d7,d5
	swap	d5
	move.w	d7,d5			; d5 = rm:rm
	tst.w	d6
	bne.s	.aop2
	and.l	d5,d4			; one group: both edges
.aop2:	move.w	d6,d0
	subq.w	#1,d0			; middle groups (-1: one group)
	cmp.w	#20,d0
	bgt	.oaoprow		; (wider: the loop)
	tst.w	d0
	bpl.s	.aop3
	moveq	#0,d0
.aop3:	lsl.w	#2,d0			; 4 bytes of moves a group
	neg.w	d0
	lea	.aopje(pc),a4		; (no mask: a4 is free)
	add.w	d0,a4
.aoprow:
	move.l	a2,a0
	move.l	a3,a1
	move.l	(a0),d1			; first group
	move.l	(a1)+,d0
	eor.l	d1,d0
	and.l	d4,d0
	eor.l	d0,d1
	move.l	d1,(a0)+
	move.l	(a0),d1
	move.l	(a1)+,d0
	eor.l	d1,d0
	and.l	d4,d0
	eor.l	d0,d1
	move.l	d1,(a0)+
	tst.w	d6
	beq.s	.aoprd
	jmp	(a4)
	rept	20
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	endr
.aopje:	move.l	(a0),d1			; last group
	move.l	(a1)+,d0
	eor.l	d1,d0
	and.l	d5,d0
	eor.l	d0,d1
	move.l	d1,(a0)+
	move.l	(a0),d1
	move.l	(a1)+,d0
	eor.l	d1,d0
	and.l	d5,d0
	eor.l	d0,d1
	move.l	d1,(a0)+
.aoprd:	add.l	d3,a2
	add.l	a5,a3
	dbra	d2,.aoprow
	bra	.out

; ---- the stage 75 aligned loops (NOALBLIT.TST; and an opaque middle of
; more than 20 groups)
.oaligned:
	move.l	a4,d0
	beq	.oaop

	; -- masked
.oamrow:	move.l	a2,a0
	move.l	a3,a1
	move.l	a4,-(sp)
	move.w	d6,d5			; group counter
	move.w	a6,d4			; first group: left mask
	tst.w	d5
	bne.s	.oamg
	and.w	d7,d4
.oamg:	and.w	(a4)+,d4
	beq.s	.oamskip
	cmp.w	#-1,d4
	beq.s	.oamfull
	move.w	d4,d0
	swap	d4
	move.w	d0,d4			; d4 = m:m
	move.l	d4,d1
	not.l	d1
	rept	2
	move.l	(a1)+,d0
	and.l	d4,d0
	move.l	(a0),d3
	and.l	d1,d3
	or.l	d0,d3
	move.l	d3,(a0)+
	endr
	bra.s	.oamnext
.oamfull:
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	bra.s	.oamnext
.oamskip:
	addq.l	#8,a0
	addq.l	#8,a1
.oamnext:
	moveq	#-1,d4
	subq.w	#1,d5
	bmi.s	.oamrd
	bne.s	.oamg
	move.w	d7,d4			; last group: right mask
	bra.s	.oamg
.oamrd:	move.l	(sp)+,a4
	add.l	A_DST(sp),a2
	add.l	A_SST(sp),a3
	add.l	A_MST(sp),a4
	dbra	d2,.oamrow
	bra	.out

.oaop:	move.w	a6,d4
	move.w	d4,d0
	swap	d4
	move.w	d0,d4			; d4 = lm:lm
	move.w	d7,d5
	swap	d5
	move.w	d7,d5			; d5 = rm:rm
	tst.w	d6
	bne.s	.oaoprow
	and.l	d5,d4			; one group: both edges
.oaoprow:
	move.l	a2,a0
	move.l	a3,a1
	move.l	d4,d1			; first group
	not.l	d1
	rept	2
	move.l	(a1)+,d0
	and.l	d4,d0
	move.l	(a0),d7
	and.l	d1,d7
	or.l	d0,d7
	move.l	d7,(a0)+
	endr
	move.w	d6,d7
	beq.s	.oaoprd
	subq.w	#2,d7			; middle groups - 1
	bmi.s	.oaoplast
.oaopmid:
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	dbra	d7,.oaopmid
.oaoplast:
	move.l	d5,d1
	not.l	d1
	rept	2
	move.l	(a1)+,d0
	and.l	d5,d0
	move.l	(a0),d7
	and.l	d1,d7
	or.l	d0,d7
	move.l	d7,(a0)+
	endr
.oaoprd:	add.l	d3,a2
	add.l	a5,a3
	dbra	d2,.oaoprow
	bra	.out


; ---- (stage 33) an opaque source at another alignment (sh = 1..15): the
; SIS window starts 7 pixels into its group, so every picture drawn
; there whole (the orbit's star background and "entering orbit" panel,
; 242 pixels wide) came through the generic loop above (~410 cycles a
; group). Here each plane is a long (this group : next group) kept in
; d0-d3: per plane a swap, a word read and one shift - left by sh then
; swap for sh <= 8, else right by 16 - sh (the low word); ~170 cycles a
; middle group. Edges: d7 = ~m : m.
OSH_P	macro				; \1 plane reg, \2: l (lsl) or r (lsr)
	swap	\1
	move.w	(a1)+,\1
	move.l	\1,d4
	ifc	"\2","l"
	lsl.l	d5,d4
	swap	d4
	else
	lsr.l	d5,d4
	endif
	endm
OSH_E	macro				; one edge group, \1 = l or r
	OSH_P	d0,\1
	and.w	d7,d4
	swap	d7
	and.w	d7,(a0)
	or.w	d4,(a0)+
	swap	d7
	OSH_P	d1,\1
	and.w	d7,d4
	swap	d7
	and.w	d7,(a0)
	or.w	d4,(a0)+
	swap	d7
	OSH_P	d2,\1
	and.w	d7,d4
	swap	d7
	and.w	d7,(a0)
	or.w	d4,(a0)+
	swap	d7
	OSH_P	d3,\1
	and.w	d7,d4
	swap	d7
	and.w	d7,(a0)
	or.w	d4,(a0)+
	swap	d7
	endm
OSH_M	macro				; one middle group
	OSH_P	d0,\1
	move.w	d4,(a0)+
	OSH_P	d1,\1
	move.w	d4,(a0)+
	OSH_P	d2,\1
	move.w	d4,(a0)+
	OSH_P	d3,\1
	move.w	d4,(a0)+
	endm
OSH_ROW	macro				; \1 = l or r
.or\1:	move.l	a2,a0
	move.l	a3,a1
	move.w	(a1)+,d0		; source group 0 into the low words
	move.w	(a1)+,d1
	move.w	(a1)+,d2
	move.w	(a1)+,d3
	move.w	A_LM+2(sp),d7
	tst.w	osh_ng
	bne.s	.oa\1
	and.w	A_RM+2(sp),d7
.oa\1:	move.w	d7,d4
	not.w	d4
	swap	d7
	move.w	d4,d7
	swap	d7			; d7 = ~m : m
	OSH_E	\1
	move.w	osh_ng,d6
	beq	.oe\1			; one group
	subq.w	#2,d6
	bmi	.ol\1			; two: no middle
.om\1:	OSH_M	\1
	dbra	d6,.om\1
.ol\1:	move.w	A_RM+2(sp),d7
	move.w	d7,d4
	not.w	d4
	swap	d7
	move.w	d4,d7
	swap	d7
	OSH_E	\1
.oe\1:	add.l	A_DST(sp),a2
	add.l	A_SST(sp),a3
	subq.w	#1,rows
	bpl	.or\1
	bra	.out
	endm
.osh:	move.l	A_NG(sp),d6
	subq.w	#1,d6
	move.w	d6,osh_ng		; groups - 1
	cmp.w	#8,d7
	bhi	.oshr
	move.w	d7,d5			; left by sh, then swap
	OSH_ROW	l
.oshr:	moveq	#16,d5
	sub.w	d7,d5			; right by 16 - sh
	OSH_ROW	r

	xdef	ablit_noosh
	section	.bss,bss
rows:	ds.w	1
osh_ng:	ds.w	1
ablit_noosh:	ds.w	1		; NOOSH.TST: the generic loop
	xdef	ablit_noal
ablit_noal:	ds.w	1		; (stage 76) NOALBLIT.TST: stage 75's aligned loops
	xdef	afill_no1
afill_no1:	ds.w	1		; (stage 46) NOAFILL1.TST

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
	tst.l	F_H(sp)
	ble	.fout
	move.l	F_NG(sp),d6
	move.w	F_LM+2(sp),d2		; left edge
	move.w	F_RM+2(sp),d1		; right edge
	subq.w	#2,d6			; middle groups (-1: one group)
	bpl.s	.two
	and.w	d1,d2			; one group: both edges at once
.two:	move.w	d6,a1
	; an edge group is two long operations: new = (old & A) | O
	move.w	d2,d0
	swap	d0
	move.w	d2,d0			; left mask in both halves
	move.l	a3,d3
	and.l	d0,d3			; left O, planes 0/1
	move.l	a4,d4
	and.l	d0,d4			; left O, planes 2/3
	move.l	d0,d2
	not.l	d2			; left A
	move.w	d1,d0
	swap	d0
	move.w	d1,d0
	move.l	a3,d6
	and.l	d0,d6			; right O, planes 0/1
	move.l	a4,d7
	and.l	d0,d7			; right O, planes 2/3
	move.l	d0,d5
	not.l	d5			; right A
	; (stage 33) the middle groups by predecrement movems (2 groups for
	; 40 cycles, no loop: a jump into the run): d1 = their bytes (0: two
	; groups, -1: one), a1 = the entry
	move.w	a1,d1
	bmi.s	.fone
	beq.s	.fsetd
	move.w	d1,d0
	lsr.w	#1,d0			; middle pairs
	bcs.s	.fodd
	add.w	d0,d0
	add.w	d0,d0
	lea	.mevn(pc),a1
	sub.w	d0,a1
	bra.s	.fsb
.fodd:	add.w	d0,d0
	add.w	d0,d0
	lea	.modd(pc),a1
	sub.w	d0,a1
.fsb:	lsl.w	#3,d1			; middle bytes
	bra.s	.frow
.fone:	; (stage 46) one group a row (a vertical line, a narrow box): its
	; own loop with the count and the stride in registers - the general
	; one's were on the stack (~155 -> ~98 cycles a row; DrawSISFrame's
	; dozen frame lines were ~380k cycles). NOAFILL1.TST: the general loop
	tst.w	afill_no1
	bne.s	.fone0
	move.l	F_DST(sp),d6
	subq.l	#4,d6
	move.l	F_H(sp),d1
	subq.w	#1,d1
.f1row:	move.l	(a2),d0
	and.l	d2,d0
	or.l	d3,d0
	move.l	d0,(a2)+
	move.l	(a2),d0
	and.l	d2,d0
	or.l	d4,d0
	move.l	d0,(a2)
	add.l	d6,a2
	dbra	d1,.f1row
	bra	.fout
.fone0:	moveq	#-1,d1
	bra.s	.frow
.fsetd:	moveq	#0,d1
.frow:	move.l	a2,a0
	move.l	(a0),d0
	and.l	d2,d0
	or.l	d3,d0
	move.l	d0,(a0)+
	move.l	(a0),d0
	and.l	d2,d0
	or.l	d4,d0
	move.l	d0,(a0)+
	tst.w	d1
	bmi.s	.fnext			; one group
	beq.s	.flast			; two
	add.w	d1,a0			; the middles' end
	jmp	(a1)
	rept	10
	movem.l	a3-a6,-(a0)
	endr
.mevn:	lea	8(a2,d1.w),a0		; the right edge
	bra.s	.flast
	rept	10
	movem.l	a3-a6,-(a0)
	endr
.modd:	move.l	a4,-(a0)
	move.l	a3,-(a0)
	lea	8(a2,d1.w),a0
.flast:	move.l	(a0),d0
	and.l	d5,d0
	or.l	d6,d0
	move.l	d0,(a0)+
	move.l	(a0),d0
	and.l	d5,d0
	or.l	d7,d0
	move.l	d0,(a0)
.fnext:	add.l	F_DST(sp),a2
	subq.l	#1,F_H(sp)
	bne	.frow
.fout:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void aerase(uint16 *base, uint32 *rows, long nrows, long p01, long p23)
; For each screen line y (160 bytes apart, from base) and each set bit of
; rows[y] (bit 31 = 16-pixel group 0), fill that group with the plane
; patterns p01/p23; rows[] are cleared on the way.
	section	.text,code
	xdef	aerase
aerase:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a2
	move.l	52(sp),a1
	move.l	56(sp),d7
	move.l	60(sp),d4
	move.l	64(sp),d5
	move.l	d4,a3
	move.l	d5,a4
	move.l	d4,a5
	move.l	d5,a6
	subq.w	#1,d7
	bmi	.eout
.erow:	move.l	(a1),d0
	beq.w	.enext
	clr.l	(a1)
	move.l	a2,a0
	cmp.l	#$fffff000,d0
	bne.w	.ebit
	; whole line (20 groups = 160 bytes)
	movem.l	d4-d5/a3-a6,(a0)
	movem.l	d4-d5/a3-a6,24(a0)
	movem.l	d4-d5/a3-a6,48(a0)
	movem.l	d4-d5/a3-a6,72(a0)
	movem.l	d4-d5/a3-a6,96(a0)
	movem.l	d4-d5/a3-a6,120(a0)
	movem.l	d4-d5/a3-a4,144(a0)
	bra.w	.enext
	; four groups per step: dispatch on the top nibble
.ebit:	rol.l	#4,d0
	moveq	#15,d1
	and.w	d0,d1
	add.w	d1,d1
	move.w	.etab(pc,d1.w),d1
	jmp	.etab(pc,d1.w)
.etab:
	dc.w	.en0-.etab
	dc.w	.en1-.etab
	dc.w	.en2-.etab
	dc.w	.en3-.etab
	dc.w	.en4-.etab
	dc.w	.en5-.etab
	dc.w	.en6-.etab
	dc.w	.en7-.etab
	dc.w	.en8-.etab
	dc.w	.en9-.etab
	dc.w	.en10-.etab
	dc.w	.en11-.etab
	dc.w	.en12-.etab
	dc.w	.en13-.etab
	dc.w	.en14-.etab
	dc.w	.en15-.etab
.en0:
	bra.w	.ecnt
.en1:
	move.l	d4,24(a0)
	move.l	d5,28(a0)
	bra.w	.ecnt
.en2:
	move.l	d4,16(a0)
	move.l	d5,20(a0)
	bra.w	.ecnt
.en3:
	move.l	d4,16(a0)
	move.l	d5,20(a0)
	move.l	d4,24(a0)
	move.l	d5,28(a0)
	bra.w	.ecnt
.en4:
	move.l	d4,8(a0)
	move.l	d5,12(a0)
	bra.w	.ecnt
.en5:
	move.l	d4,8(a0)
	move.l	d5,12(a0)
	move.l	d4,24(a0)
	move.l	d5,28(a0)
	bra.w	.ecnt
.en6:
	move.l	d4,8(a0)
	move.l	d5,12(a0)
	move.l	d4,16(a0)
	move.l	d5,20(a0)
	bra.w	.ecnt
.en7:
	move.l	d4,8(a0)
	move.l	d5,12(a0)
	move.l	d4,16(a0)
	move.l	d5,20(a0)
	move.l	d4,24(a0)
	move.l	d5,28(a0)
	bra.w	.ecnt
.en8:
	move.l	d4,(a0)
	move.l	d5,4(a0)
	bra.w	.ecnt
.en9:
	move.l	d4,(a0)
	move.l	d5,4(a0)
	move.l	d4,24(a0)
	move.l	d5,28(a0)
	bra.w	.ecnt
.en10:
	move.l	d4,(a0)
	move.l	d5,4(a0)
	move.l	d4,16(a0)
	move.l	d5,20(a0)
	bra.w	.ecnt
.en11:
	move.l	d4,(a0)
	move.l	d5,4(a0)
	move.l	d4,16(a0)
	move.l	d5,20(a0)
	move.l	d4,24(a0)
	move.l	d5,28(a0)
	bra.w	.ecnt
.en12:
	move.l	d4,(a0)
	move.l	d5,4(a0)
	move.l	d4,8(a0)
	move.l	d5,12(a0)
	bra.w	.ecnt
.en13:
	move.l	d4,(a0)
	move.l	d5,4(a0)
	move.l	d4,8(a0)
	move.l	d5,12(a0)
	move.l	d4,24(a0)
	move.l	d5,28(a0)
	bra.w	.ecnt
.en14:
	move.l	d4,(a0)
	move.l	d5,4(a0)
	move.l	d4,8(a0)
	move.l	d5,12(a0)
	move.l	d4,16(a0)
	move.l	d5,20(a0)
	bra.w	.ecnt
.en15:
	move.l	d4,(a0)
	move.l	d5,4(a0)
	move.l	d4,8(a0)
	move.l	d5,12(a0)
	move.l	d4,16(a0)
	move.l	d5,20(a0)
	move.l	d4,24(a0)
	move.l	d5,28(a0)

.ecnt:	lea	32(a0),a0
	and.b	#$f0,d0
	tst.l	d0
	bne.w	.ebit
.enext:	lea	160(a2),a2
	addq.l	#4,a1
	dbf	d7,.erow
.eout:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void async_rows(uint16 *dst, const uint16 *src, uint32 *rows, long nrows)
; Copy the marked 16-pixel groups (same layout as aerase) from src to dst
; and clear rows[].
	xdef	async_rows
async_rows:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a2		; dst line
	move.l	52(sp),a3		; src line
	move.l	56(sp),a4		; rows
	move.l	60(sp),d7
	subq.w	#1,d7
	bmi.s	.sout
.srow:	move.l	(a4),d0
	beq.s	.snext
	clr.l	(a4)
	move.l	a2,a0
	move.l	a3,a1
	; the status panel is groups 16-19: step over empty stretches
	swap	d0
	tst.w	d0			; groups 0-15
	bne.s	.s16
	lea	128(a0),a0
	lea	128(a1),a1
	bra.s	.s16b			; d0 high word = groups 16-19
.s16:	swap	d0
	bra.s	.s8
.s16b:	clr.w	d0
.s8:	cmp.l	#$00ffffff,d0		; groups 0-7 of what is left
	bhi.s	.sbit
	lea	64(a0),a0
	lea	64(a1),a1
	lsl.l	#8,d0
	beq.s	.snext
.sbit:	add.l	d0,d0
	bcc.s	.sz
	move.l	(a1),(a0)
	move.l	4(a1),4(a0)
.sz:	addq.l	#8,a0
	addq.l	#8,a1
	tst.l	d0
	bne.s	.sbit
.snext:	lea	160(a2),a2
	lea	160(a3),a3
	addq.l	#4,a4
	dbf	d7,.srow
.sout:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; long apoints(void *prims, long index, uint16 *screen, uint32 *rows,
;              const uint8 *lut, long ox, long oy, long x0, long y0,
;              long x1, long y1)
; Plots the run of POINT_PRIMs (Type byte 0) of a UQM primitive list
; starting at index, onto the 320-wide planar screen, clipped to
; [x0,x1) x [y0,y1), marking rows[] (bit 31 = group 0). Returns the
; index of the first primitive that is not a point (or $ffff).
; PRIMITIVE: 24 bytes; +0 Links (succ = high word), +4 Type.b,
; +6 r,g,b, +10 x.w, +12 y.w (checked in agfx.c).
	xdef	apoints,pt_count,pt_list,pt_lend,aerase_list,pt_ovf
apoints:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0		; prims
	move.l	52(sp),d0		; index
	move.l	56(sp),a1		; screen
	move.l	60(sp),a2		; rows
	move.l	64(sp),a3		; lut
	lea	pt_ytab,a5
	move.l	pt_list,a6
	move.w	70(sp),d6		; ox
	swap	d6
	move.w	74(sp),d6		; oy (low), ox (high)
	move.w	78(sp),pt_x0
	move.w	82(sp),pt_y0
	move.w	86(sp),pt_x1
	move.w	90(sp),pt_y1
	tst.b	pt_init
	bne.s	.pnext
	bsr	pt_mktab
.pnext:	cmp.w	#$ffff,d0
	beq	.pdone
	move.w	d0,d1
	lsl.w	#3,d1
	move.w	d1,d2
	add.w	d1,d1
	add.w	d2,d1			; index * 24
	lea	(a0,d1.w),a4
	tst.b	4(a4)
	bne	.pdone			; not a point
	move.w	(a4),d0			; successor
	move.w	10(a4),d2
	swap	d6
	add.w	d6,d2			; + ox
	swap	d6
	cmp.w	pt_x0,d2
	blt.s	.pnext
	cmp.w	pt_x1,d2
	bge.s	.pnext
	move.w	12(a4),d3
	add.w	d6,d3			; + oy
	cmp.w	pt_y0,d3
	blt.s	.pnext
	cmp.w	pt_y1,d3
	bge.s	.pnext
	; pen = lut[(r & $f0) << 4 | (g & $f0) | b >> 4]
	move.b	6(a4),d4
	and.w	#$f0,d4
	lsl.w	#4,d4
	move.b	7(a4),d5
	and.w	#$f0,d5
	or.w	d5,d4
	move.b	8(a4),d5
	lsr.b	#4,d5
	or.w	d5,d4
	move.b	(a3,d4.w),d4
	; address
	add.w	d3,d3
	add.w	d3,d3			; y * 4
	move.l	(a5,d3.w),a4		; y * 160
	add.l	a1,a4
	move.w	d2,d5
	lsr.w	#4,d5
	lsl.w	#3,d5
	add.w	d5,a4			; + group * 8
	cmp.l	pt_lend,a6
	bhs.s	.full
	move.l	a4,(a6)+		; star erase list
	bra.s	.listed
.full:	lsr.w	#1,d5			; list full: mark the row instead
	move.l	#$80000000,d7
	lsr.w	#2,d5
	lsr.l	d5,d7
	or.l	d7,(a2,d3.w)
	st	pt_ovf
.listed:
	addq.l	#1,pt_count
	moveq	#15,d5
	and.w	d2,d5
	move.w	#$8000,d1
	lsr.w	d5,d1			; pixel bit
	move.w	d1,d7
	not.w	d7
	lsr.b	#1,d4
	bcc.s	.c0
	or.w	d1,(a4)+
	bra.s	.p1
.c0:	and.w	d7,(a4)+
.p1:	lsr.b	#1,d4
	bcc.s	.c1
	or.w	d1,(a4)+
	bra.s	.p2
.c1:	and.w	d7,(a4)+
.p2:	lsr.b	#1,d4
	bcc.s	.c2
	or.w	d1,(a4)+
	bra.s	.p3
.c2:	and.w	d7,(a4)+
.p3:	lsr.b	#1,d4
	bcc.s	.c3
	or.w	d1,(a4)
	bra	.pnext
.c3:	and.w	d7,(a4)
	bra	.pnext
.pdone:	and.l	#$ffff,d0
	move.l	a6,pt_list
	movem.l	(sp)+,d2-d7/a2-a6
	rts

pt_mktab:				; (keeps all registers)
	movem.l	d1-d2/a4,-(sp)
	lea	pt_ytab,a4
	moveq	#0,d1
	move.w	#239,d2
.y:	move.l	d1,(a4)+
	add.l	#160,d1
	dbf	d2,.y
	st	pt_init
	movem.l	(sp)+,d1-d2/a4
	rts

	section	.bss,bss
pt_ytab:	ds.l	240
pt_x0:		ds.w	1
pt_y0:		ds.w	1
pt_x1:		ds.w	1
pt_y1:		ds.w	1
pt_count:	ds.l	1
pt_list:	ds.l	1
pt_lend:	ds.l	1
pt_init:	ds.b	1
pt_ovf:	ds.b	1
	even

;-------------------------------------------------------------------------
; void astars_plot(const int16 *xy, long n, uint16 *screen, uint32 *rows,
;                  long pen)
; n points (x, y screen coordinates, already clipped) of one pen: plotted
; like apoints does, group addresses appended to the star erase list
; (rows[] marked when it is full).
	xdef	astars_plot
	section	.text,code
astars_plot:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0		; xy
	move.l	52(sp),d7		; n
	move.l	56(sp),a1		; screen
	move.l	60(sp),a2		; rows
	move.l	64(sp),d4		; pen
	tst.b	pt_init
	bne.s	.ini
	bsr	pt_mktab
.ini:	lea	pt_ytab,a5
	move.l	pt_list,a6
	move.l	pt_lend,a3
	add.l	d7,pt_count
	and.w	#15,d4
	add.w	d4,d4
	move.w	.ptab(pc,d4.w),d4
	lea	.ptab(pc,d4.w),a4	; plane routine for the pen
	subq.w	#1,d7
	bmi	.out
.lp:	move.w	(a0)+,d2		; x
	move.w	(a0)+,d3		; y
	add.w	d3,d3
	add.w	d3,d3
	move.l	(a5,d3.w),a2		; y * 160 (a2 reloaded below if needed)
	add.l	a1,a2
	move.w	d2,d5
	lsr.w	#4,d5
	lsl.w	#3,d5
	add.w	d5,a2			; + group * 8
	cmp.l	a3,a6
	bhs.s	.full
	move.l	a2,(a6)+
.lst:	moveq	#15,d5
	and.w	d2,d5
	move.w	#$8000,d1
	lsr.w	d5,d1			; pixel bit
	move.w	d1,d6
	not.w	d6
	jmp	(a4)
.full:	; erase list full: mark the row (bit 31 = group 0)
	move.l	60(sp),a3		; rows
	lsr.w	#1,d5
	lsr.w	#2,d5
	move.l	#$80000000,d0
	lsr.l	d5,d0
	or.l	d0,(a3,d3.w)
	st	pt_ovf
	move.l	pt_lend,a3
	bra.s	.lst
.next:	dbf	d7,.lp
.out:	move.l	a6,pt_list
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.ptab:	dc.w	.c0-.ptab,.c1-.ptab,.c2-.ptab,.c3-.ptab
	dc.w	.c4-.ptab,.c5-.ptab,.c6-.ptab,.c7-.ptab
	dc.w	.c8-.ptab,.c9-.ptab,.c10-.ptab,.c11-.ptab
	dc.w	.c12-.ptab,.c13-.ptab,.c14-.ptab,.c15-.ptab
; plane k set: or.w d1,2k(a2); clear: and.w d6,2k(a2)
PLOT	macro
	ifne	(\1)&1
	or.w	d1,(a2)
	else
	and.w	d6,(a2)
	endc
	ifne	(\1)&2
	or.w	d1,2(a2)
	else
	and.w	d6,2(a2)
	endc
	ifne	(\1)&4
	or.w	d1,4(a2)
	else
	and.w	d6,4(a2)
	endc
	ifne	(\1)&8
	or.w	d1,6(a2)
	else
	and.w	d6,6(a2)
	endc
	bra	.next
	endm
.c0:	PLOT	0
.c1:	PLOT	1
.c2:	PLOT	2
.c3:	PLOT	3
.c4:	PLOT	4
.c5:	PLOT	5
.c6:	PLOT	6
.c7:	PLOT	7
.c8:	PLOT	8
.c9:	PLOT	9
.c10:	PLOT	10
.c11:	PLOT	11
.c12:	PLOT	12
.c13:	PLOT	13
.c14:	PLOT	14
.c15:	PLOT	15

;-------------------------------------------------------------------------
; long astars_run(const atari_star *s, const atari_star *end, long b,
;                 const star_prm *p, star_hit *out)
; Walks sorted stars from s while s < end and s->u < b (unsigned); for
; each, py = (short) ((wrap (y + offy) - dy) >> r); if ylo <= py < yhi
; writes {prim, px, py} with px = (short) ((((u + offx) & xmask) - dx) >> r).
; Returns the number written. star_prm: +0 dx.l +4 dy.l +8 offx.w
; +10 xmask.w +12 offy.w +14 h.w +16 r.w +18 ylo.w +20 yhi.w
	xdef	astars_run
	section	.text,code
astars_run:
	movem.l	d2-d7/a2-a6,-(sp)
	movem.l	48(sp),a0-a1		; s, end
	move.l	56(sp),d7		; b
	move.l	60(sp),a6		; prm
	move.l	64(sp),a3		; out
	move.l	a3,a5
	move.l	4(a6),a2		; dy
	move.l	(a6),a4			; dx
	move.w	12(a6),d2		; offy
	move.w	14(a6),d3		; h
	move.w	16(a6),d4		; r
	move.w	18(a6),d5		; ylo
	move.w	20(a6),d6		; yhi
.rl:	cmp.l	a1,a0
	bhs.s	.rdone
	move.w	(a0),d0			; u
	cmp.w	d7,d0
	bhs.s	.rdone
	move.w	2(a0),d1		; y
	add.w	d2,d1
	cmp.w	d3,d1
	blo.s	.ry
	sub.w	d3,d1
.ry:	ext.l	d1
	sub.l	a2,d1
	asr.l	d4,d1
	cmp.w	d5,d1
	blt.s	.rn
	cmp.w	d6,d1
	bge.s	.rn
	move.w	4(a0),(a3)+		; prim
	add.w	8(a6),d0
	and.w	10(a6),d0
	ext.l	d0
	sub.l	a4,d0
	asr.l	d4,d0
	move.w	d0,(a3)+		; px
	move.w	d1,(a3)+		; py
.rn:	addq.l	#8,a0
	bra.s	.rl
.rdone:	move.l	a3,d0
	sub.l	a5,d0
	divu	#6,d0
	ext.l	d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

;-------------------------------------------------------------------------
; long astars_layer(const atari_star *s, const star_job *j, star_hit *out)
; One run of a sorted star layer (frame.c, atari_stars_draw): from s while
; s->u < b (unsigned; the layer ends with a $ffff sentinel), stars whose
; raw y passes the y test are visible:
;   d = y - ya (16 bit); visible if d < yw (unsigned), or d >= yw if yinv.
; For each: px = (short) ((((u + offx) & xmask) - dx) >> r),
;   py = (short) ((wrap (y + offy) - dy) >> r)    (as star_project2).
; plot = 0: {prim, px, py} to out; plot = 1: point (px + ox, py + oy) in
; pen, erase list as astars_plot. Returns the count.
; star_job: +0 dx.l +4 dy.l +8 offx.w +10 xmask.w +12 offy.w +14 h.w
; +16 r.w +18 ya.w +20 yw.w +22 yinv.w +24 b.w +26 plot.w +28 ox.w
; +30 oy.w +32 screen.l +36 rows.l +40 pen.w
	xdef	astars_layer
	section	.text,code
SJ_DX	equ	0
SJ_DY	equ	4
SJ_OFFX	equ	8
SJ_XMASK equ	10
SJ_OFFY	equ	12
SJ_H	equ	14
SJ_R	equ	16
SJ_YA	equ	18
SJ_YW	equ	20
SJ_YINV	equ	22
SJ_B	equ	24
SJ_PLOT	equ	26
SJ_OX	equ	28
SJ_OY	equ	30
SJ_SCR	equ	32
SJ_ROWS	equ	36
SJ_PEN	equ	40

; px -> d0 (from u in d0), py -> d1 (from the star at a0)
SPROJ	macro
	add.w	SJ_OFFX(a6),d0
	and.w	SJ_XMASK(a6),d0
	ext.l	d0
	sub.l	SJ_DX(a6),d0
	asr.l	d4,d0
	move.w	2(a0),d1
	add.w	SJ_OFFY(a6),d1
	cmp.w	SJ_H(a6),d1
	blo.s	.y\@
	sub.w	SJ_H(a6),d1
.y\@:	ext.l	d1
	sub.l	SJ_DY(a6),d1
	asr.l	d4,d1
	endm

; loop body: \1 = bhs (normal) / blo (inverted) as the reject branch,
; \2 = hit code label
SLOOP	macro
.l\@:	move.w	(a0),d0
	cmp.w	d7,d0
	bhs	.done
	move.w	2(a0),d1
	sub.w	d2,d1
	cmp.w	d3,d1
	\1.s	.n\@
	SPROJ
	\2
.n\@:	addq.l	#8,a0
	bra.s	.l\@
	endm

SHIT	macro
	move.w	4(a0),(a3)+
	move.w	d0,(a3)+
	move.w	d1,(a3)+
	addq.l	#1,d6
	endm

SPLOT	macro
	add.w	SJ_OX(a6),d0
	add.w	SJ_OY(a6),d1
	addq.l	#1,d6
	jsr	(a4)
	endm

astars_layer:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0		; s
	move.l	52(sp),a6		; job
	move.l	56(sp),a3		; out
	moveq	#0,d6			; count
	move.w	SJ_B(a6),d7
	move.w	SJ_YA(a6),d2
	move.w	SJ_YW(a6),d3
	move.w	SJ_R(a6),d4
	tst.w	SJ_PLOT(a6)
	bne	.plot
	tst.w	SJ_YINV(a6)
	bne	.hinv
	SLOOP	bhs,SHIT
.hinv:	SLOOP	blo,SHIT
.plot:	tst.b	pt_init
	bne.s	.pi
	bsr	pt_mktab
.pi:	lea	pt_ytab,a5
	move.l	pt_list,a2
	move.l	pt_lend,a3
	move.w	SJ_PEN(a6),d5
	and.w	#15,d5
	add.w	d5,d5
	lea	.qtab(pc),a4
	move.w	(a4,d5.w),d5
	lea	(a4,d5.w),a4		; plane routine for the pen
	tst.w	SJ_YINV(a6)
	bne	.pinv
	SLOOP	bhs,SPLOT
.pinv:	SLOOP	blo,SPLOT
.done:	tst.w	SJ_PLOT(a6)
	beq.s	.ret
	move.l	a2,pt_list
	add.l	d6,pt_count
.ret:	move.l	d6,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; plot routines: point (d0, d1), list ptr a2 / end a3; d0, d1, d5, a1 free
.qtab:	dc.w	.q0-.qtab,.q1-.qtab,.q2-.qtab,.q3-.qtab
	dc.w	.q4-.qtab,.q5-.qtab,.q6-.qtab,.q7-.qtab
	dc.w	.q8-.qtab,.q9-.qtab,.q10-.qtab,.q11-.qtab
	dc.w	.q12-.qtab,.q13-.qtab,.q14-.qtab,.q15-.qtab
QADDR	macro			; a1 = group address, d0 = pixel bit, d1 = ~bit
	add.w	d1,d1
	add.w	d1,d1
	move.l	(a5,d1.w),a1		; y * 160
	add.l	SJ_SCR(a6),a1
	move.w	d0,d5
	lsr.w	#4,d5
	lsl.w	#3,d5
	add.w	d5,a1
	cmp.l	a3,a2
	bhs.s	.f\@
	move.l	a1,(a2)+
	bra.s	.k\@
.f\@:	move.l	a2,-(sp)		; erase list full: mark the row
	move.l	SJ_ROWS(a6),a2
	lsr.w	#3,d5
	move.l	d0,-(sp)
	move.l	#$80000000,d0
	lsr.l	d5,d0
	or.l	d0,(a2,d1.w)
	move.l	(sp)+,d0
	move.l	(sp)+,a2
	st	pt_ovf
.k\@:	and.w	#15,d0
	move.w	#$8000,d5
	lsr.w	d0,d5
	move.w	d5,d1
	not.w	d1
	endm
QPEN	macro
	QADDR
	ifne	(\1)&1
	or.w	d5,(a1)
	else
	and.w	d1,(a1)
	endc
	ifne	(\1)&2
	or.w	d5,2(a1)
	else
	and.w	d1,2(a1)
	endc
	ifne	(\1)&4
	or.w	d5,4(a1)
	else
	and.w	d1,4(a1)
	endc
	ifne	(\1)&8
	or.w	d5,6(a1)
	else
	and.w	d1,6(a1)
	endc
	rts
	endm
.q0:	QPEN	0
.q1:	QPEN	1
.q2:	QPEN	2
.q3:	QPEN	3
.q4:	QPEN	4
.q5:	QPEN	5
.q6:	QPEN	6
.q7:	QPEN	7
.q8:	QPEN	8
.q9:	QPEN	9
.q10:	QPEN	10
.q11:	QPEN	11
.q12:	QPEN	12
.q13:	QPEN	13
.q14:	QPEN	14
.q15:	QPEN	15

; void acopy_rects(const short *list, long n, uint16 *dst, const uint16 *src)
; Copies the group-aligned rectangles {g0, ng, y, h} from one 160 byte per
; line buffer to another (the arena's pristine copy -> a back buffer).
	section	.text,code
	xdef	acopy_rects,acopy_list
acopy_rects:
	movem.l	d2-d5/a2-a4,-(sp)
	move.l	32(sp),a0
	move.l	36(sp),d5
	move.l	40(sp),a2
	move.l	44(sp),a4
	subq.w	#1,d5
	bmi.s	.cout
.cl:	move.w	(a0)+,d0		; g0
	move.w	(a0)+,d1		; groups
	move.w	(a0)+,d2		; y
	move.w	(a0)+,d3		; rows
	mulu	#160,d2
	lsl.w	#3,d0
	add.w	d0,d2
	lea	(a2,d2.l),a3		; dst
	lea	(a4,d2.l),a1		; src
	subq.w	#1,d3
	bmi.s	.cn
	move.w	d1,d0
	lsl.w	#3,d0
	move.w	#160,d4
	sub.w	d0,d4			; to the next row
	subq.w	#1,d1
	bmi.s	.cn
.cr:	move.w	d1,d0
.cg:	move.l	(a1)+,(a3)+
	move.l	(a1)+,(a3)+
	dbra	d0,.cg
	add.w	d4,a1
	add.w	d4,a3
	dbra	d3,.cr
.cn:	dbra	d5,.cl
.cout:	movem.l	(sp)+,d2-d5/a2-a4
	rts

; void acopy_list(void **list, long n, long delta)
; the 16-pixel groups at the listed addresses <- the same at +delta
acopy_list:
	move.l	a2,-(sp)
	move.l	8(sp),a0
	move.l	12(sp),d0
	move.l	16(sp),d1
	subq.w	#1,d0
	bmi.s	.aout
.al:	move.l	(a0)+,a2
	lea	(a2,d1.l),a1
	move.l	(a1)+,(a2)+
	move.l	(a1),(a2)
	dbf	d0,.al
.aout:	move.l	(sp)+,a2
	rts

; void aerase_list(void **list, long n, long p01, long p23)
; fill the 16-pixel groups at the listed addresses with the patterns
	section	.text,code
aerase_list:
	move.l	a2,-(sp)
	move.l	8(sp),a0
	move.l	12(sp),d0
	move.l	16(sp),d1
	move.l	20(sp),a1
	subq.w	#1,d0
	bmi.s	.lout
.lp:	move.l	(a0)+,a2
	move.l	d1,(a2)+
	move.l	a1,(a2)
	dbf	d0,.lp
.lout:	move.l	(sp)+,a2
	rts

; void atext(uint16 *dst, const uint16 *mask, long rows, long words,
;            long shift, long dstride, long pen)
; Draws a 1-bit mask (words 16-pixel words per row) in one solid pen:
; per plane, OR the shifted mask in (pen bit set) or AND it out (clear).
; dst = first destination group of the first row; shift = dx & 15.
	section	.text,code
	xdef	atext
atext:
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	36(sp),a0
	move.l	40(sp),a1
	move.l	44(sp),d4
	move.l	48(sp),d5
	move.l	52(sp),d7
	move.l	56(sp),d6
	move.l	60(sp),d0
	and.w	#15,d0
	add.w	d0,d0
	move.w	.atab(pc,d0.w),d0
	subq.w	#1,d4
	bmi.s	.aout
	subq.w	#1,d5
	bmi.s	.aout
	jsr	.atab(pc,d0.w)
.aout:	movem.l	(sp)+,d2-d7/a2-a3
	rts
.atab:
	dc.w	.ap0-.atab
	dc.w	.ap1-.atab
	dc.w	.ap2-.atab
	dc.w	.ap3-.atab
	dc.w	.ap4-.atab
	dc.w	.ap5-.atab
	dc.w	.ap6-.atab
	dc.w	.ap7-.atab
	dc.w	.ap8-.atab
	dc.w	.ap9-.atab
	dc.w	.ap10-.atab
	dc.w	.ap11-.atab
	dc.w	.ap12-.atab
	dc.w	.ap13-.atab
	dc.w	.ap14-.atab
	dc.w	.ap15-.atab
.ap0:
.r0:	move.l	a0,a2
	move.w	d5,d3
.w0:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk0
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk0
	and.w	d1,8(a2)
	and.w	d1,10(a2)
	and.w	d1,12(a2)
	and.w	d1,14(a2)
.sk0:
	swap	d0
	swap	d1
	and.w	d1,(a2)
	and.w	d1,2(a2)
	and.w	d1,4(a2)
	and.w	d1,6(a2)
.zk0:	addq.l	#8,a2
	dbf	d3,.w0
	add.l	d6,a0
	dbf	d4,.r0
	rts
.ap1:
.r1:	move.l	a0,a2
	move.w	d5,d3
.w1:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk1
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk1
	or.w	d0,8(a2)
	and.w	d1,10(a2)
	and.w	d1,12(a2)
	and.w	d1,14(a2)
.sk1:
	swap	d0
	swap	d1
	or.w	d0,(a2)
	and.w	d1,2(a2)
	and.w	d1,4(a2)
	and.w	d1,6(a2)
.zk1:	addq.l	#8,a2
	dbf	d3,.w1
	add.l	d6,a0
	dbf	d4,.r1
	rts
.ap2:
.r2:	move.l	a0,a2
	move.w	d5,d3
.w2:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk2
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk2
	and.w	d1,8(a2)
	or.w	d0,10(a2)
	and.w	d1,12(a2)
	and.w	d1,14(a2)
.sk2:
	swap	d0
	swap	d1
	and.w	d1,(a2)
	or.w	d0,2(a2)
	and.w	d1,4(a2)
	and.w	d1,6(a2)
.zk2:	addq.l	#8,a2
	dbf	d3,.w2
	add.l	d6,a0
	dbf	d4,.r2
	rts
.ap3:
.r3:	move.l	a0,a2
	move.w	d5,d3
.w3:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk3
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk3
	or.w	d0,8(a2)
	or.w	d0,10(a2)
	and.w	d1,12(a2)
	and.w	d1,14(a2)
.sk3:
	swap	d0
	swap	d1
	or.w	d0,(a2)
	or.w	d0,2(a2)
	and.w	d1,4(a2)
	and.w	d1,6(a2)
.zk3:	addq.l	#8,a2
	dbf	d3,.w3
	add.l	d6,a0
	dbf	d4,.r3
	rts
.ap4:
.r4:	move.l	a0,a2
	move.w	d5,d3
.w4:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk4
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk4
	and.w	d1,8(a2)
	and.w	d1,10(a2)
	or.w	d0,12(a2)
	and.w	d1,14(a2)
.sk4:
	swap	d0
	swap	d1
	and.w	d1,(a2)
	and.w	d1,2(a2)
	or.w	d0,4(a2)
	and.w	d1,6(a2)
.zk4:	addq.l	#8,a2
	dbf	d3,.w4
	add.l	d6,a0
	dbf	d4,.r4
	rts
.ap5:
.r5:	move.l	a0,a2
	move.w	d5,d3
.w5:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk5
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk5
	or.w	d0,8(a2)
	and.w	d1,10(a2)
	or.w	d0,12(a2)
	and.w	d1,14(a2)
.sk5:
	swap	d0
	swap	d1
	or.w	d0,(a2)
	and.w	d1,2(a2)
	or.w	d0,4(a2)
	and.w	d1,6(a2)
.zk5:	addq.l	#8,a2
	dbf	d3,.w5
	add.l	d6,a0
	dbf	d4,.r5
	rts
.ap6:
.r6:	move.l	a0,a2
	move.w	d5,d3
.w6:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk6
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk6
	and.w	d1,8(a2)
	or.w	d0,10(a2)
	or.w	d0,12(a2)
	and.w	d1,14(a2)
.sk6:
	swap	d0
	swap	d1
	and.w	d1,(a2)
	or.w	d0,2(a2)
	or.w	d0,4(a2)
	and.w	d1,6(a2)
.zk6:	addq.l	#8,a2
	dbf	d3,.w6
	add.l	d6,a0
	dbf	d4,.r6
	rts
.ap7:
.r7:	move.l	a0,a2
	move.w	d5,d3
.w7:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk7
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk7
	or.w	d0,8(a2)
	or.w	d0,10(a2)
	or.w	d0,12(a2)
	and.w	d1,14(a2)
.sk7:
	swap	d0
	swap	d1
	or.w	d0,(a2)
	or.w	d0,2(a2)
	or.w	d0,4(a2)
	and.w	d1,6(a2)
.zk7:	addq.l	#8,a2
	dbf	d3,.w7
	add.l	d6,a0
	dbf	d4,.r7
	rts
.ap8:
.r8:	move.l	a0,a2
	move.w	d5,d3
.w8:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk8
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk8
	and.w	d1,8(a2)
	and.w	d1,10(a2)
	and.w	d1,12(a2)
	or.w	d0,14(a2)
.sk8:
	swap	d0
	swap	d1
	and.w	d1,(a2)
	and.w	d1,2(a2)
	and.w	d1,4(a2)
	or.w	d0,6(a2)
.zk8:	addq.l	#8,a2
	dbf	d3,.w8
	add.l	d6,a0
	dbf	d4,.r8
	rts
.ap9:
.r9:	move.l	a0,a2
	move.w	d5,d3
.w9:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk9
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk9
	or.w	d0,8(a2)
	and.w	d1,10(a2)
	and.w	d1,12(a2)
	or.w	d0,14(a2)
.sk9:
	swap	d0
	swap	d1
	or.w	d0,(a2)
	and.w	d1,2(a2)
	and.w	d1,4(a2)
	or.w	d0,6(a2)
.zk9:	addq.l	#8,a2
	dbf	d3,.w9
	add.l	d6,a0
	dbf	d4,.r9
	rts
.ap10:
.r10:	move.l	a0,a2
	move.w	d5,d3
.w10:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk10
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk10
	and.w	d1,8(a2)
	or.w	d0,10(a2)
	and.w	d1,12(a2)
	or.w	d0,14(a2)
.sk10:
	swap	d0
	swap	d1
	and.w	d1,(a2)
	or.w	d0,2(a2)
	and.w	d1,4(a2)
	or.w	d0,6(a2)
.zk10:	addq.l	#8,a2
	dbf	d3,.w10
	add.l	d6,a0
	dbf	d4,.r10
	rts
.ap11:
.r11:	move.l	a0,a2
	move.w	d5,d3
.w11:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk11
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk11
	or.w	d0,8(a2)
	or.w	d0,10(a2)
	and.w	d1,12(a2)
	or.w	d0,14(a2)
.sk11:
	swap	d0
	swap	d1
	or.w	d0,(a2)
	or.w	d0,2(a2)
	and.w	d1,4(a2)
	or.w	d0,6(a2)
.zk11:	addq.l	#8,a2
	dbf	d3,.w11
	add.l	d6,a0
	dbf	d4,.r11
	rts
.ap12:
.r12:	move.l	a0,a2
	move.w	d5,d3
.w12:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk12
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk12
	and.w	d1,8(a2)
	and.w	d1,10(a2)
	or.w	d0,12(a2)
	or.w	d0,14(a2)
.sk12:
	swap	d0
	swap	d1
	and.w	d1,(a2)
	and.w	d1,2(a2)
	or.w	d0,4(a2)
	or.w	d0,6(a2)
.zk12:	addq.l	#8,a2
	dbf	d3,.w12
	add.l	d6,a0
	dbf	d4,.r12
	rts
.ap13:
.r13:	move.l	a0,a2
	move.w	d5,d3
.w13:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk13
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk13
	or.w	d0,8(a2)
	and.w	d1,10(a2)
	or.w	d0,12(a2)
	or.w	d0,14(a2)
.sk13:
	swap	d0
	swap	d1
	or.w	d0,(a2)
	and.w	d1,2(a2)
	or.w	d0,4(a2)
	or.w	d0,6(a2)
.zk13:	addq.l	#8,a2
	dbf	d3,.w13
	add.l	d6,a0
	dbf	d4,.r13
	rts
.ap14:
.r14:	move.l	a0,a2
	move.w	d5,d3
.w14:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk14
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk14
	and.w	d1,8(a2)
	or.w	d0,10(a2)
	or.w	d0,12(a2)
	or.w	d0,14(a2)
.sk14:
	swap	d0
	swap	d1
	and.w	d1,(a2)
	or.w	d0,2(a2)
	or.w	d0,4(a2)
	or.w	d0,6(a2)
.zk14:	addq.l	#8,a2
	dbf	d3,.w14
	add.l	d6,a0
	dbf	d4,.r14
	rts
.ap15:
.r15:	move.l	a0,a2
	move.w	d5,d3
.w15:	moveq	#0,d0
	move.w	(a1)+,d0
	beq.s	.zk15
	swap	d0
	lsr.l	d7,d0
	move.l	d0,d1
	not.l	d1
	tst.w	d0
	beq.s	.sk15
	or.w	d0,8(a2)
	or.w	d0,10(a2)
	or.w	d0,12(a2)
	or.w	d0,14(a2)
.sk15:
	swap	d0
	swap	d1
	or.w	d0,(a2)
	or.w	d0,2(a2)
	or.w	d0,4(a2)
	or.w	d0,6(a2)
.zk15:	addq.l	#8,a2
	dbf	d3,.w15
	add.l	d6,a0
	dbf	d4,.r15
	rts

; void c2p_row(const uint8 *src, uint16 *pl, uint16 *mask, long groups,
;              const uint32 *ptab, const uint8 *mtab)
; 16 indexed pixels -> 4 plane words + 1 mask word, per group.
; ptab[i] (4 bytes per index): pen bit 0 in bit 24, bit 1 in 16, bit 2 in
; 8, bit 3 in 0; mtab[i*4] = 1 if index i is opaque. An accumulator
; collects 8 pixels per byte lane; movep.l spreads the lanes over the
; plane words (high bytes from pixels 0-7, low bytes from 8-15).
	section	.text,code
	xdef	c2p_row
c2p_row:
	movem.l	d2-d4/a2-a4,-(sp)
	move.l	28(sp),a0
	move.l	32(sp),a3
	move.l	36(sp),a4
	move.l	40(sp),d1
	move.l	44(sp),a1
	move.l	48(sp),a2
	subq.w	#1,d1
	bmi	.cout
.cg:	moveq	#0,d2
	moveq	#0,d4
	moveq	#0,d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d2,d2
	or.l	(a1,d0.w),d2
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d2,d2
	or.l	(a1,d0.w),d2
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d2,d2
	or.l	(a1,d0.w),d2
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d2,d2
	or.l	(a1,d0.w),d2
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d2,d2
	or.l	(a1,d0.w),d2
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d2,d2
	or.l	(a1,d0.w),d2
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d2,d2
	or.l	(a1,d0.w),d2
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d2,d2
	or.l	(a1,d0.w),d2
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d4,d4
	or.l	(a1,d0.w),d4
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d4,d4
	or.l	(a1,d0.w),d4
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d4,d4
	or.l	(a1,d0.w),d4
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d4,d4
	or.l	(a1,d0.w),d4
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d4,d4
	or.l	(a1,d0.w),d4
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d4,d4
	or.l	(a1,d0.w),d4
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d4,d4
	or.l	(a1,d0.w),d4
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	d4,d4
	or.l	(a1,d0.w),d4
	add.w	d3,d3
	or.b	(a2,d0.w),d3
	movep.l	d2,0(a3)
	movep.l	d4,1(a3)
	addq.l	#8,a3
	move.w	d3,(a4)+
	dbf	d1,.cg
.cout:	movem.l	(sp)+,d2-d4/a2-a4
	rts

; COUNT square_root(DWORD v): floor(sqrt(v)), the same results as UQM's
; libs/math/sqrt.c (checked at start-up against it). v is shifted left by
; an even count until it is >= 2^30; a table gives x0 >= sqrt(v') from its
; top byte (within 0.8%), one Newton step x1 = (x0 + v'/x0) / 2 lands on
; the root or one or two above (the divide cannot overflow: x0 >= sqrt),
; a multiply settles it, and the root is shifted back. ~400 cycles; the
; bit-by-bit loop it replaces took ~1100.
	section	.text,code
	xdef	square_root
square_root:
	move.l	4(sp),d0
	bne.s	.sqnz
	rts
.sqnz:	move.l	d2,a1
	moveq	#0,d1			; half the shift
	cmp.l	#$00ffffff,d0
	bhi.s	.sqn
	lsl.l	#8,d0
	addq.w	#4,d1
	cmp.l	#$00ffffff,d0
	bhi.s	.sqn
	lsl.l	#8,d0
	addq.w	#4,d1
	cmp.l	#$00ffffff,d0
	bhi.s	.sqn
	lsl.l	#8,d0
	addq.w	#4,d1
.sqn:	cmp.l	#$3fffffff,d0
	bhi.s	.sqt
	lsl.l	#2,d0
	addq.w	#1,d1
	bra.s	.sqn
.sqt:	move.l	d0,d2			; v'
	cmp.l	#$fffe0001,d0
	bcc.s	.sqmax			; root 65535 (x0 would be too small)
	rol.l	#8,d0
	and.w	#$00ff,d0
	add.w	d0,d0
	lea	sqtab-128(pc),a0
	move.w	(a0,d0.w),d0		; x0
	move.w	d1,a0			; (the shift)
	move.l	d2,d1
	divu	d0,d1			; v' / x0 < 65536
	swap	d1
	clr.w	d1
	swap	d1
	and.l	#$0000ffff,d0
	add.l	d0,d1
	lsr.l	#1,d1			; x1
.sqc:	move.w	d1,d0
	mulu	d0,d0
	cmp.l	d2,d0
	bls.s	.sqok
	subq.w	#1,d1
	bra.s	.sqc
.sqmax:	move.w	d1,a0
	move.w	#$ffff,d1
.sqok:	move.w	a0,d0
	lsr.w	d0,d1
	moveq	#0,d0
	move.w	d1,d0
	move.l	a1,d2
	rts
sqtab:	; ceil (sqrt ((i + 1) << 24)) for i = 64 .. 255, at most 65535
	dc.w	33024,33277,33528,33777,34024,34270,34514,34756
	dc.w	34997,35236,35473,35709,35943,36175,36407,36636
	dc.w	36864,37091,37317,37541,37764,37985,38205,38424
	dc.w	38642,38859,39074,39288,39501,39713,39923,40133
	dc.w	40341,40549,40755,40960,41165,41368,41570,41772
	dc.w	41972,42171,42370,42567,42764,42960,43155,43348
	dc.w	43542,43734,43925,44116,44306,44494,44683,44870
	dc.w	45056,45242,45427,45612,45795,45978,46160,46341
	dc.w	46522,46702,46881,47060,47238,47415,47592,47768
	dc.w	47943,48118,48292,48465,48638,48810,48982,49152
	dc.w	49323,49493,49662,49830,49999,50166,50333,50499
	dc.w	50665,50831,50995,51160,51323,51486,51649,51811
	dc.w	51973,52134,52295,52455,52615,52774,52932,53091
	dc.w	53248,53406,53563,53719,53875,54030,54185,54340
	dc.w	54494,54648,54801,54954,55107,55259,55410,55561
	dc.w	55712,55862,56012,56162,56311,56460,56608,56756
	dc.w	56904,57051,57198,57344,57491,57636,57782,57927
	dc.w	58071,58216,58360,58503,58646,58789,58932,59074
	dc.w	59216,59357,59498,59639,59780,59920,60060,60199
	dc.w	60338,60477,60616,60754,60892,61030,61167,61304
	dc.w	61440,61577,61713,61849,61984,62119,62254,62389
	dc.w	62523,62657,62791,62924,63058,63191,63323,63455
	dc.w	63588,63719,63851,63982,64113,64244,64374,64504
	dc.w	64634,64764,64893,65022,65151,65280,65408,65535

; void star_project(POINT *ppt, PRIMITIVE *pprim, long n, long wrap,
;                   long dx, long dy, long reduction)
; MoveGalaxy's per-star loop (stepped zoom): x = WRAP_VAL(x, wrap) (x is
; kept, as COUNT -> COORD), prim x/y = (x - dx) >> r, (y - dy) >> r with
; int arithmetic. PRIMITIVE is 24 bytes, Point at +10/+12.
	section	.text,code
	xdef	star_project
star_project:
	movem.l	d2-d7,-(sp)
	move.l	28(sp),a0
	move.l	32(sp),a1
	move.l	36(sp),d7
	move.l	40(sp),d6		; wrap (8192 .. 32768)
	move.l	44(sp),d4		; dx
	move.l	48(sp),d3		; dy
	move.l	52(sp),d5		; reduction
	subq.w	#1,d7
	bmi.s	.spo
.spl:	move.w	(a0),d0
	bpl.s	.spp
	add.w	d6,d0			; x < 0: x + wrap
	bra.s	.sps
.spp:	cmp.w	d6,d0			; unsigned: wrap may be $8000
	blo.s	.sps
	sub.w	d6,d0
.sps:	move.w	d0,(a0)+
	ext.l	d0
	sub.l	d4,d0
	asr.l	d5,d0
	move.w	d0,10(a1)
	move.w	(a0)+,d0
	ext.l	d0
	sub.l	d3,d0
	asr.l	d5,d0
	move.w	d0,12(a1)
	lea	24(a1),a1
	dbf	d7,.spl
.spo:	movem.l	(sp)+,d2-d7
	rts


; void star_project2(POINT *ppt, PRIMITIVE *pprim, long n, long xmask,
;                    long h, long offx, long offy, long dx, long dy, long r)
; Stars kept at fixed positions plus a per-layer scroll offset (offx in
; [0, xmask], offy in [0, h)): x = (x + offx) & xmask, y = (y + offy)
; wrapped once into [0, h); prim x/y = (x - dx) >> r, (y - dy) >> r.
	section	.text,code
	xdef	star_project2
star_project2:
	movem.l	d2-d7/a2,-(sp)
	move.l	32(sp),a0
	move.l	36(sp),a1
	move.l	40(sp),d1
	move.l	44(sp),d7		; xmask
	move.l	48(sp),d2		; h
	move.l	52(sp),d6		; offx
	move.l	56(sp),a2		; offy
	move.l	60(sp),d4		; dx
	move.l	64(sp),d3		; dy
	move.l	68(sp),d5		; r
	subq.w	#1,d1
	bmi.s	.p2o
.p2l:	move.w	(a0)+,d0
	add.w	d6,d0
	and.w	d7,d0
	ext.l	d0
	sub.l	d4,d0
	asr.l	d5,d0
	move.w	d0,10(a1)
	move.w	(a0)+,d0
	add.w	a2,d0
	cmp.w	d2,d0
	blo.s	.p2y
	sub.w	d2,d0
.p2y:	ext.l	d0
	sub.l	d3,d0
	asr.l	d5,d0
	move.w	d0,12(a1)
	lea	24(a1),a1
	dbf	d1,.p2l
.p2o:	movem.l	(sp)+,d2-d7/a2
	rts

;-------------------------------------------------------------------------
; long astars_fplot(const atari_star *s, const star_fjob *j)
; astars_layer's plot case for one run when the visible rows are one
; interval (yinv = 0), in fewer steps: for a star of the run whose raw y
; passes d = y - ya < yw (unsigned),
;   x = (u + kx) >> r,  y = (d + cy) >> r       (screen pixel, exact:
; frame.c folds offx, the run's wrap, dx and the origin into kx, and
; vylo, dy and the origin into cy; 16 bits suffice for visible stars)
; then the pixel in the job's pen through xt (x -> group offset << 16 |
; bit) and yt (y -> row address in this buffer), its group address to the
; erase list. The caller made sure the list has room for every star of
; the layer. Returns the count; pt_list / pt_count move on.
; star_fjob: +0 b.w +2 ya.w +4 yw.w +6 r.w +8 kx.w +10 cy.w +12 pen.w
;            +16 xt.l +20 yt.l
	xdef	astars_fplot
	section	.text,code
FJ_B	equ	0
FJ_YA	equ	2
FJ_YW	equ	4
FJ_R	equ	6
FJ_KX	equ	8
FJ_CY	equ	10
FJ_PEN	equ	12
FJ_XT	equ	16
FJ_YT	equ	20

astars_fplot:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),a0		; s
	move.l	44(sp),a1		; job
	move.w	FJ_B(a1),d7
	move.w	FJ_YA(a1),d2
	move.w	FJ_YW(a1),d3
	move.w	FJ_R(a1),d4
	move.w	FJ_KX(a1),d5
	move.w	FJ_CY(a1),d6
	move.l	FJ_XT(a1),a3
	move.l	FJ_YT(a1),a4
	move.w	FJ_PEN(a1),d0
	move.l	pt_list,a2
	move.l	a2,-(sp)		; (start, for the count)
	and.w	#15,d0
	add.w	d0,d0
	move.w	.ft(pc,d0.w),d0
	jmp	.ft(pc,d0.w)
.ft:	dc.w	.f0-.ft,.f1-.ft,.f2-.ft,.f3-.ft,.f4-.ft,.f5-.ft,.f6-.ft,.f7-.ft
	dc.w	.f8-.ft,.f9-.ft,.f10-.ft,.f11-.ft,.f12-.ft,.f13-.ft,.f14-.ft,.f15-.ft
.fdone:	move.l	a2,d0
	move.l	a2,pt_list
	sub.l	(sp)+,d0
	lsr.l	#2,d0
	add.l	d0,pt_count
	movem.l	(sp)+,d2-d7/a2-a4
	rts

FLOOP	macro				; \1 = pen
.l\@:	move.w	(a0),d0
	cmp.w	d7,d0
	bhs	.fdone
	move.w	2(a0),d1
	sub.w	d2,d1
	cmp.w	d3,d1
	bhs.s	.n\@
	add.w	d5,d0
	lsr.w	d4,d0
	add.w	d6,d1
	lsr.w	d4,d1
	add.w	d0,d0
	add.w	d0,d0
	move.l	0(a3,d0.w),d0		; group offset << 16 | bit
	add.w	d1,d1
	add.w	d1,d1
	move.l	0(a4,d1.w),a1		; row
	swap	d0
	add.w	d0,a1
	swap	d0
	move.l	a1,(a2)+
	ifne	((\1)&15)-15
	move.w	d0,d1
	not.w	d1
	endc
	ifne	(\1)&1
	or.w	d0,(a1)
	else
	and.w	d1,(a1)
	endc
	ifne	(\1)&2
	or.w	d0,2(a1)
	else
	and.w	d1,2(a1)
	endc
	ifne	(\1)&4
	or.w	d0,4(a1)
	else
	and.w	d1,4(a1)
	endc
	ifne	(\1)&8
	or.w	d0,6(a1)
	else
	and.w	d1,6(a1)
	endc
.n\@:	addq.l	#8,a0
	bra.s	.l\@
	endm

.f0:	FLOOP	0
.f1:	FLOOP	1
.f2:	FLOOP	2
.f3:	FLOOP	3
.f4:	FLOOP	4
.f5:	FLOOP	5
.f6:	FLOOP	6
.f7:	FLOOP	7
.f8:	FLOOP	8
.f9:	FLOOP	9
.f10:	FLOOP	10
.f11:	FLOOP	11
.f12:	FLOOP	12
.f13:	FLOOP	13
.f14:	FLOOP	14
.f15:	FLOOP	15

; void *memchr(const void *s, int c, size_t n)
; (stage 25: replaces libcmini's C loop, ~40 cycles a byte -> 18; a
; conversation's start scans ~0.3 MB of phrase files for line ends)
	xdef	memchr
memchr:
	move.l	4(sp),a0
	move.b	11(sp),d0
	move.l	12(sp),d1
	beq.s	.mh_no
	subq.l	#1,d1
.mh_l:	cmp.b	(a0)+,d0
	dbeq	d1,.mh_l
	beq.s	.mh_yes
	sub.l	#$10000,d1		; the next 64 KB, if any
	bcc.s	.mh_l
.mh_no:	moveq	#0,d0
	move.l	d0,a0
	rts
.mh_yes: subq.l	#1,a0
	move.l	a0,d0
	rts

; int memcmp(const void *s1, const void *s2, size_t n)
; (replaces libcmini's byte loop, ~50 cycles a byte). Both pointers even:
; 16 bytes a step with cmpm.l, then bytes from the differing long on.
; Returns *s1 - *s2 of the first differing bytes (unsigned), else 0.
	xdef	memcmp
memcmp:
	move.l	4(sp),a0
	move.l	8(sp),a1
	move.w	a0,d0
	move.w	a1,d1
	eor.w	d1,d0			; (stage 29) both odd: one byte first
	move.l	12(sp),d1
	beq.s	.mc_eq
	btst	#0,d0
	bne.s	.mc_bytes
	move.w	a0,d0
	btst	#0,d0
	beq.s	.mc_even
	cmpm.b	(a1)+,(a0)+
	bne.s	.mc_back1
	subq.l	#1,d1
	beq.s	.mc_eq
.mc_even:
	move.l	d1,d0
	lsr.l	#4,d0			; 16-byte blocks
	beq.s	.mc_tail
	and.l	#15,d1			; (stage 74: was and.w - n >= 64 KB left
					; the high word: compared past the end)
.mc_blk:
	cmpm.l	(a1)+,(a0)+
	bne.s	.mc_back4
	cmpm.l	(a1)+,(a0)+
	bne.s	.mc_back4
	cmpm.l	(a1)+,(a0)+
	bne.s	.mc_back4
	cmpm.l	(a1)+,(a0)+
	bne.s	.mc_back4
	subq.l	#1,d0
	bne.s	.mc_blk
	tst.w	d1
	beq.s	.mc_eq
	bra.s	.mc_bytes
.mc_back4:
	subq.l	#4,a0
	subq.l	#4,a1
	moveq	#4,d1			; the difference is in these 4 bytes
	bra.s	.mc_bytes
.mc_back1:
	subq.l	#1,a0
	subq.l	#1,a1
	moveq	#1,d1
	bra.s	.mc_bytes
.mc_tail:
	tst.l	d1
	beq.s	.mc_eq
.mc_bytes:
	subq.l	#1,d1
.mc_bl:
	cmpm.b	(a1)+,(a0)+
	dbne	d1,.mc_bl
	bne.s	.mc_ne
	; dbne counts 16 bits: a long count > 65536 continues here
	clr.w	d1
	subq.l	#1,d1
	bpl.s	.mc_bl
.mc_eq:
	moveq	#0,d0
	rts
.mc_ne:
	moveq	#0,d0
	moveq	#0,d1
	move.b	-(a0),d0
	move.b	-(a1),d1
	sub.l	d1,d0
	rts

; void atari_native_plut (void *dst, const void *src)
; 256 r,g,b byte triples -> r,g,b,255 (NativePalette); src may be odd
	xdef	atari_native_plut
atari_native_plut:
	move.l	4(sp),a1
	move.l	8(sp),a0
	moveq	#-1,d1
	moveq	#63,d0
.np:	rept	4
	move.b	(a0)+,(a1)+
	move.b	(a0)+,(a1)+
	move.b	(a0)+,(a1)+
	move.b	d1,(a1)+
	endr
	dbra	d0,.np
	rts

; (stage 76) void acopy_grp(void *dst, const void *src, long rows, long ng,
;                           long dstride, long sstride)
; rows of ng 16-pixel groups (8 bytes each, ng 1..20) from src to dst;
; strides in bytes. Each row by a computed jump into 40 unrolled long
; moves: 5 cycles a byte (gcc's loop for agfx.c ovl_compose: 10).
	section	.text,code
	xdef	acopy_grp
acopy_grp:
	movem.l	d2-d3/a2,-(sp)
	move.l	16(sp),a1		; dst
	move.l	20(sp),a0		; src
	move.l	24(sp),d0		; rows
	subq.w	#1,d0
	bmi.s	.gout
	move.l	28(sp),d1		; groups
	lsl.w	#3,d1			; bytes a row
	move.l	32(sp),d2
	sub.l	d1,d2			; dst: to the next row
	move.l	36(sp),d3
	sub.l	d1,d3			; src: to the next row
	lsr.w	#1,d1			; 2 moves of 2 bytes a group: bytes / 2
	neg.w	d1
	lea	.gend(pc),a2
	add.w	d1,a2			; (sign-extended)
	bra.s	.gin
.grow:	add.l	d2,a1
	add.l	d3,a0
.gin:	jmp	(a2)
	rept	40
	move.l	(a0)+,(a1)+
	endr
.gend:	dbra	d0,.grow
.gout:	movem.l	(sp)+,d2-d3/a2
	rts

; (stage 76) void ablit_maskx(uint16 *d, const uint16 *s, const uint16 *m,
;       const uint16 *t, long h, long ng, long dstride, long sstride,
;       long mstride, long tstride, long lmask, long rmask)
; An aligned masked copy (source and destination groups line up) whose
; mask is m & ~t: m the source's mask (NULL: opaque), t a second 1-plane
; mask (one word a group) whose pixels are left alone - agfx.c
; ovl_compose: an alien's frame drawn under the subtitle already on the
; screen, every group written once and the text's pixels never touched.
	section	.text,code
	xdef	ablit_maskx
XG	macro				; an edge group: mask d4 & (a5)+ & ~(a6)+
	and.w	(a5)+,d4
	move.w	(a6)+,d0
	not.w	d0
	and.w	d0,d4
	AMG
	endm
X_D	equ	48
X_S	equ	52
X_M	equ	56
X_T	equ	60
X_H	equ	64
X_NG	equ	68
X_DST	equ	72
X_SST	equ	76
X_MST	equ	80
X_TST	equ	84
X_LM	equ	88
X_RM	equ	92
ablit_maskx:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	X_H(sp),d2
	subq.w	#1,d2
	bmi	.xout
	move.l	X_D(sp),a2
	move.l	X_S(sp),a3
	move.l	X_M(sp),a4
	move.l	X_T(sp),d7		; t's row
	move.l	X_MST(sp),d6
	cmp.w	#0,a4
	bne.s	.xmo
	lea	xones,a4		; opaque: a row of full words, again
	moveq	#0,d6			;  and again
.xmo:	move.l	d6,xmst
	move.w	X_LM+2(sp),d3
	swap	d3
	move.w	X_RM+2(sp),d3		; d3 = lm : rm
	move.l	X_NG(sp),d6
	subq.w	#1,d6			; groups - 1
	; (rows: first group, the middle ones in their own loop, the last)
.xrow:	move.l	a2,a0
	move.l	a3,a1
	move.l	a4,a5
	move.l	d7,a6
	move.l	d3,d4
	swap	d4			; first group: left mask
	tst.w	d6
	bne.s	.x2
	and.w	d3,d4			; one group: both edges
	XG
	bra	.xrd
.x2:	XG
	move.w	d6,d5
	subq.w	#2,d5			; middle groups - 1
	bmi.s	.xlast
.xm:	move.w	(a6)+,d4		; the middle ones: no edges
	not.w	d4
	and.w	(a5)+,d4
	beq.s	.xmz
	cmp.w	#-1,d4
	beq.s	.xmf
	AMP
	dbra	d5,.xm
	bra.s	.xlast
.xmf:	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	dbra	d5,.xm
	bra.s	.xlast
.xmz:	addq.l	#8,a0
	addq.l	#8,a1
	dbra	d5,.xm
.xlast:	move.w	d3,d4			; last group: right mask
	XG
.xrd:	add.l	X_DST(sp),a2
	add.l	X_SST(sp),a3
	add.l	xmst,a4
	add.l	X_TST(sp),d7
	dbra	d2,.xrow
.xout:	movem.l	(sp)+,d2-d7/a2-a6
	rts
xones:	dcb.w	24,$ffff
	section	.bss,bss
xmst:	ds.l	1
	section	.text,code

; (stage 76) void afill_cvm(uint16 *pl, uint16 *mask, long h, long wpl,
;                           long last, long c01, long c23)
; A whole masked canvas in one pen (agfx.c blit_core: ClearDrawable of
; the subtitle cache, font backings): each row's wpl - 1 groups set to the
; pen (c01 = planes 0:1, c23 = 2:3) and their mask words to $ffff, the
; last group merged through `last' (its mask word ORed with it). By a
; jump into unrolled moves: ~32 cycles a group (gcc's loop ~70). wpl 1..41.
	section	.text,code
	xdef	afill_cvm
afill_cvm:
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	36(sp),a0		; planes
	move.l	40(sp),a1		; mask
	move.l	44(sp),d5		; rows
	move.l	48(sp),d6		; groups a row
	move.w	54(sp),d4		; last
	move.l	56(sp),d0		; c01
	move.l	60(sp),d1		; c23
	subq.w	#1,d5
	bmi	.fout
	move.w	d4,a3
	move.w	d4,d3
	swap	d3
	move.w	d4,d3			; last : last
	move.l	d0,d6
	and.l	d3,d6			; c01 & last
	move.l	d1,d7
	and.l	d3,d7			; c23 & last
	not.l	d3			; ~last : ~last
	move.l	48(sp),d2
	subq.w	#1,d2			; full groups
	mulu	#6,d2			; 6 bytes of moves a group
	lea	.fend(pc),a2
	sub.w	d2,a2
	moveq	#-1,d2
.frow:	jmp	(a2)
	rept	40
	move.l	d0,(a0)+
	move.l	d1,(a0)+
	move.w	d2,(a1)+
	endr
.fend:	move.l	(a0),d4			; the last group
	and.l	d3,d4
	or.l	d6,d4
	move.l	d4,(a0)+
	move.l	(a0),d4
	and.l	d3,d4
	or.l	d7,d4
	move.l	d4,(a0)+
	move.w	a3,d4
	or.w	d4,(a1)+
	dbra	d5,.frow
.fout:	movem.l	(sp)+,d2-d7/a2-a3
	rts
