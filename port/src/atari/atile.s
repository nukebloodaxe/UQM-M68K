;
; UQM-M68K - The Ur-Quan Masters for the Atari STE
; Copyright (C) 2026 Nuke Bloodaxe
; This program is free software; you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation; either version 2 of the License, or
; (at your option) any later version.
;
; atile.s - (stage 92) a module "compiled" by tools/mktiles.py: its rows
; are sums of 0-4 tiles, pieces of finished sound a row long. Nothing of a
; replay is left (no notes, pitches, volumes, loops): four samples a long,
; added as longs. Cycles for four samples, unrolled: 1 tile 20, 2: 40, 3:
; 56, 4: 72 (amod.s: 490-750 for a module's four voices). At half the
; ring's rate each sample twice, by two movep.l: 68 + 16 a tile more, for
; eight bytes.
;
; C calls (registers saved as gcc wants: d2-d7/a2-a6):
;   long atile_init (unsigned char **chunk)   the data in blocks of 32 KB;
;                                             1 = it is a tile set
;   void atile_mix (signed char *d, long n)   n bytes, a multiple of 4
;   void atile_mixh (signed char *d, long n)  the same, each sample twice:
;                                             n a multiple of 8

	section	.text,code
	xdef	atile_init,atile_mix,atile_mixh

TS_ROWS	equ	6
TS_LOOP	equ	8
TS_SEQ	equ	20

atile_init:
	move.l	4(sp),a0
	move.l	a0,at_chunk
	move.l	(a0),a0
	cmp.l	#'UQTL',(a0)
	bne.s	.no
	move.l	a0,at_base
	move.w	TS_ROWS(a0),d0
	move.w	d0,at_rows
	clr.w	at_row
	clr.w	at_left
	add.w	d0,d0
	lea	TS_SEQ(a0,d0.w),a0
	move.l	a0,at_types
	moveq	#1,d0
	rts
.no:	moveq	#0,d0
	rts

; the next row: at_left (longs), at_k tiles, at_p. Uses d0-d2/a1-a4
at_next:
	move.l	at_base,a1
	move.w	at_row,d0
	cmp.w	at_rows,d0
	blo.s	.in
	move.w	TS_LOOP(a1),d0
.in:	move.w	d0,d1
	addq.w	#1,d1
	move.w	d1,at_row
	add.w	d0,d0
	move.w	TS_SEQ(a1,d0.w),d0	; its type
	mulu	#10,d0
	move.l	at_types,a1
	add.l	d0,a1
	move.w	(a1)+,d0
	lsr.w	#2,d0
	move.w	d0,at_left
	lea	at_p,a2
	move.l	at_chunk,a3
	moveq	#0,d2
.t:	moveq	#0,d0
	move.w	(a1)+,d0		; offset / 16
	cmp.w	#$ffff,d0
	beq.s	.e
	move.w	d0,d1			; its block: / 32768
	rol.w	#7,d1
	and.w	#$1f<<2,d1
	and.w	#$7ff,d0
	lsl.w	#4,d0
	move.l	(a3,d1.w),a4
	add.l	d0,a4			; (d0's high word is clear)
	move.l	a4,(a2)+
	addq.w	#4,d2
	cmp.w	#16,d2
	bne.s	.t
.e:	move.w	d2,at_k
	rts

; common to both: a5 = the loops
atile_mixh:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	52(sp),d7
	lsr.l	#3,d7			; source longs
	lea	at_half(pc),a5
	bra.s	at_go
atile_mix:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	52(sp),d7
	lsr.l	#2,d7
	lea	at_full(pc),a5
at_go:	move.l	48(sp),a0
	bra	at_m
at_l:	moveq	#0,d5
	move.w	at_left,d5
	bne.s	.have
	movem.l	d7/a0,-(sp)
	bsr	at_next
	movem.l	(sp)+,d7/a0
	move.w	at_left,d5
.have:	cmp.l	d5,d7			; longs now: the row's or what is asked
	bhs.s	.k
	move.w	d7,d5
.k:	sub.w	d5,at_left
	sub.l	d5,d7
	movem.l	at_p,a1-a4
	move.w	at_k,d0
	move.w	(a5,d0.w),d1		; the loop's end, from the table
	move.w	2(a5,d0.w),d2		; bytes of code a long
	moveq	#15,d3			; the first pass: d5 & 15 of 16
	and.w	d5,d3
	neg.w	d3
	muls	d2,d3
	lsr.w	#4,d5			; whole passes after it
	lea	(a5,d1.w),a6
	moveq	#0,d4
	jmp	(a6,d3.w)
at_back:	; (a loop's end)
	movem.l	a1-a4,at_p
at_m:	tst.l	d7
	bne	at_l
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; k = 0..4 tiles (at_k = 4 k): the loop's end, its code's size a long
at_full:
	dc.w	.f0-at_full,AF0
	dc.w	.f1-at_full,AF1
	dc.w	.f2-at_full,AF2
	dc.w	.f3-at_full,AF3
	dc.w	.f4-at_full,AF4
AF0	equ	2
AF1	equ	2
AF2	equ	6
AF3	equ	8
AF4	equ	10
.l0:	rept	16
	move.l	d4,(a0)+
	endr
.f0:	dbf	d5,.l0
	bra	at_back
.l1:	rept	16
	move.l	(a1)+,(a0)+
	endr
.f1:	dbf	d5,.l1
	bra	at_back
.l2:	rept	16
	move.l	(a1)+,d0
	add.l	(a2)+,d0
	move.l	d0,(a0)+
	endr
.f2:	dbf	d5,.l2
	bra	at_back
.l3:	rept	16
	move.l	(a1)+,d0
	add.l	(a2)+,d0
	add.l	(a3)+,d0
	move.l	d0,(a0)+
	endr
.f3:	dbf	d5,.l3
	bra	at_back
.l4:	rept	16
	move.l	(a1)+,d0
	add.l	(a2)+,d0
	add.l	(a3)+,d0
	add.l	(a4)+,d0
	move.l	d0,(a0)+
	endr
.f4:	dbf	d5,.l4
	bra	at_back

; the same at half the ring's rate: b0 b0 b1 b1 b2 b2 b3 b3
at_half:
	dc.w	.h0-at_half,AH0
	dc.w	.h1-at_half,AH1
	dc.w	.h2-at_half,AH2
	dc.w	.h3-at_half,AH3
	dc.w	.h4-at_half,AH4
AH0	equ	4
AH1	equ	12
AH2	equ	14
AH3	equ	16
AH4	equ	18
.g0:	rept	16
	move.l	d4,(a0)+
	move.l	d4,(a0)+
	endr
.h0:	dbf	d5,.g0
	bra	at_back
.g1:	rept	16
	move.l	(a1)+,d0
	movep.l	d0,0(a0)
	movep.l	d0,1(a0)
	addq.l	#8,a0
	endr
.h1:	dbf	d5,.g1
	bra	at_back
.g2:	rept	16
	move.l	(a1)+,d0
	add.l	(a2)+,d0
	movep.l	d0,0(a0)
	movep.l	d0,1(a0)
	addq.l	#8,a0
	endr
.h2:	dbf	d5,.g2
	bra	at_back
.g3:	rept	16
	move.l	(a1)+,d0
	add.l	(a2)+,d0
	add.l	(a3)+,d0
	movep.l	d0,0(a0)
	movep.l	d0,1(a0)
	addq.l	#8,a0
	endr
.h3:	dbf	d5,.g3
	bra	at_back
.g4:	rept	16
	move.l	(a1)+,d0
	add.l	(a2)+,d0
	add.l	(a3)+,d0
	add.l	(a4)+,d0
	movep.l	d0,0(a0)
	movep.l	d0,1(a0)
	addq.l	#8,a0
	endr
.h4:	dbf	d5,.g4
	bra	at_back

	section	.bss,bss
	even
at_chunk:	ds.l	1		; the blocks' table
at_base:	ds.l	1		; the first block
at_types:	ds.l	1
at_p:		ds.l	4		; where the row's tiles are read
at_rows:	ds.w	1
at_row:		ds.w	1		; the next row
at_left:	ds.w	1		; longs left in this one
at_k:		ds.w	1		; its tiles x 4
