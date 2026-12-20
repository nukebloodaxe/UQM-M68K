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
; astamp.s - battle sprite path for agfx.c (68000, vasm -Felf)
;
; long astamp(const Canvas *p, long x, long y)
;
; Draws the planar canvas p (4 interleaved planes + optional 1-plane mask)
; at screen position (x, y) into the arena back buffer: clip to ast_win,
; record the group-aligned dirty rectangle, then either program the STE
; BLiTTER (4 mask passes "d &= ~m" + 4 plane passes "d |= s", or 4 plain
; copies for opaque sources) or call the CPU routine ablit_mask for tiny
; ones. The same blits as blt_masked()/atari_stamp_fast() in agfx.c, which
; remain as the reference (NOASTAMP.TST) - pixel output must be identical.
;
; Returns 1 when done (also when clipped away), 0 when the rectangle list
; of the back buffer is full (nothing drawn: the C path marks row masks).
;
; Set by agfx.c:
;   ast_win       x0, y0, x1, y1 (words): clip window
;   ast_dst       back buffer (160 bytes per line)
;   ast_dr        back buffer's rectangle list {g0, ng, y, h} (words)
;   ast_drn       -> its count (long)
;   ast_blit_min  smallest groups*rows for the blitter (word; 32767 = no
;                 blitter)
; Canvas offsets are _Static_assert'ed in agfx.c.

C_W	equ	2
C_H	equ	4
C_WPL	equ	6
C_PL	equ	8
C_MASK	equ	12
C_MFULL	equ	74
C_PRE	equ	82
RECT_MAX equ	160

	xdef	astamp
	xref	ablit_mask,ast_win,ast_dst,ast_dr,ast_drn,ast_blit_min

	section	.text,code
ARG	equ	48			; 11 registers + return address

astamp:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARG(sp),a0		; p
	move.w	ARG+6(sp),d0		; x
	move.w	ARG+10(sp),d1		; y
	bsr	astamp_core
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; long abatch(PRIMITIVE *base, long index, long ox, long oy, long stop)
;
; DrawBatch's loop for the battle arena, for as long as the display list
; holds STAMP_PRIMs whose image has a current screen form: frame -> image
; -> canvas (planar, or the cache of an indexed one when its ok_serial is
; atari_gfx_serial), then astamp_core at origin + (ox, oy) - hot spot
; (astamp clips; off-screen ones cost the clip test only).
; Returns the index of the first primitive it did not draw: another type,
; no frame/image, a cache to (re)build, a full rectangle list, the index
; `stop` (the stars) or END_OF_LIST. The C loop draws that one itself.
; Offsets are _Static_assert'ed in agfx.c.
P_TYPE	equ	4
P_ORG	equ	10
P_FRAME	equ	14
F_HOT	equ	4
F_IMAGE	equ	12
F_BND	equ	8
I_CMAP	equ	16
I_HS	equ	24
C_KIND	equ	0
C_CACHE	equ	30
C_OKSER	equ	76
C_OKCM	equ	80
	xdef	abatch
	xref	atari_gfx_serial,atari_stat_img
AB_BASE	equ	ARG
AB_CUR	equ	ARG+4			; (upper half of index: scratch)
AB_IDX	equ	ARG+6
AB_OX	equ	ARG+10
AB_OY	equ	ARG+14
AB_STOP	equ	ARG+18
abatch:
	movem.l	d2-d7/a2-a6,-(sp)
	; (stage 36) the loop's state in registers: d3 index, d2 stop, a4 base,
	; d6/d7 = ox/oy, the window x0/x1 in d5/d4, y0/y1 in a5/a6 (astamp_core
	; uses every register: reloaded after each stamp drawn). ~450 -> ~190
	; cycles a primitive looked at (hyperspace: ~90 a frame, ~70 culled)
.breload:
	move.w	AB_IDX(sp),d3
	move.w	AB_STOP(sp),d2
	move.l	AB_BASE(sp),a4
	move.w	AB_OX(sp),d6
	move.w	AB_OY(sp),d7
	lea	ast_win,a0
	move.w	(a0),d5			; x0
	move.w	2(a0),a5		; y0
	move.w	4(a0),d4		; x1
	move.w	6(a0),a6		; y1
.bloop:	cmp.w	d2,d3
	beq	.bret
	move.w	d3,d0			; the primitive: base + 24 index
	add.w	d0,d0
	add.w	d3,d0
	lsl.w	#3,d0
	lea	0(a4,d0.w),a1
	cmp.b	#1,P_TYPE(a1)		; STAMP_PRIM
	bne	.bret
	move.l	P_FRAME(a1),d1
	beq	.bret
	move.l	d1,a2
	; outside the window: next (hyperspace: ~70 of 90 star stamps)
	move.w	P_ORG(a1),d0
	add.w	d6,d0
	sub.w	F_HOT(a2),d0		; left
	cmp.w	d4,d0
	bge.s	.bcull
	add.w	F_BND(a2),d0		; right
	cmp.w	d5,d0
	ble.s	.bcull
	move.w	P_ORG+2(a1),d0
	add.w	d7,d0
	sub.w	F_HOT+2(a2),d0		; top
	cmp.w	a6,d0
	bge.s	.bcull
	add.w	F_BND+2(a2),d0		; bottom
	cmp.w	a5,d0
	bgt.s	.bvis
.bcull:	move.w	(a1),d3			; the next one (succ link)
	cmp.w	#$ffff,d3
	bne	.bloop
	bra	.bret
.bvis:	move.w	d3,AB_CUR(sp)
	move.w	d3,AB_IDX(sp)
	move.l	F_IMAGE(a2),d1
	beq	.bret
	move.l	d1,a3
	move.l	(a3),a0			; NormalImg
	cmp.w	#1,C_KIND(a0)		; CV_PLANAR
	beq	.bhave
	move.l	C_OKSER(a0),d1
	cmp.l	atari_gfx_serial,d1
	bne	.bret
	move.w	I_CMAP+2(a3),d1
	cmp.w	C_OKCM(a0),d1
	bne	.bret
	move.l	C_CACHE(a0),d1
	beq	.bret
	move.l	d1,a0
.bhave:	move.l	F_HOT(a2),I_HS(a3)	; img->NormalHs = frame->HotSpot
	move.w	P_ORG(a1),d0
	add.w	d6,d0
	sub.w	F_HOT(a2),d0
	move.w	P_ORG+2(a1),d1
	add.w	d7,d1
	sub.w	F_HOT+2(a2),d1
	move.w	(a1),AB_IDX(sp)		; the next one (succ link)
	addq.l	#1,atari_stat_img
	bsr	astamp_core
	tst.l	d0
	beq	.bfull
	cmp.w	#$ffff,AB_IDX(sp)
	bne	.breload
	moveq	#0,d0
	move.w	AB_IDX(sp),d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.bret:	move.w	d3,AB_IDX(sp)
	moveq	#0,d0
	move.w	d3,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.bfull:	moveq	#0,d0			; rectangle list full: C draws it
	move.w	AB_CUR(sp),d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; long astars_mix (const struct star_hit *hit, const unsigned char *at,
;                  long j, PRIMITIVE *base, long ox, long oy)
; (stage 78) frame.c atari_stars_draw's hyperspace stars (each with its own
; frame): from j down, the layer's stars whose slot at[j] holds a hit, in
; the list's order - frame -> image -> current canvas (as abatch), then
; astamp_core at the hit + (ox, oy) - hot spot. Returns -1 when all are
; drawn, else the j the C loop must do itself (no fast stamping, no
; image, a cache to (re)build, a full rectangle list) - it goes on from
; j - 1 after. NOAMIX.TST: the C loop alone.
	xdef	astars_mix
	xref	ast_on
MX_HIT	equ	ARG
MX_AT	equ	ARG+4
MX_J	equ	ARG+8
MX_BASE	equ	ARG+12
MX_OX	equ	ARG+16
MX_OY	equ	ARG+20
astars_mix:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	MX_J(sp),d3
	tst.l	ast_on
	beq	.mc
.mreload:
	move.l	MX_J(sp),d3
	move.l	MX_AT(sp),a3
	add.l	d3,a3
	addq.l	#1,a3			; at + j + 1
	move.l	MX_HIT(sp),a4
	move.l	MX_BASE(sp),a5
.mloop:	tst.w	d3
	bmi	.mdone
.mscan:	cmp.b	#$ff,-(a3)		; the empty slots: 24 cycles each
	dbne	d3,.mscan
	beq	.mdone			; (none left)
	moveq	#0,d0
	move.b	(a3),d0
	move.w	d0,d1			; the hit: 6 bytes each
	add.w	d1,d1
	add.w	d0,d1
	add.w	d1,d1
	lea	(a4,d1.w),a6
	move.w	(a6),d0			; its primitive: base + 24 prim
	move.w	d0,d1
	add.w	d1,d1
	add.w	d0,d1
	lsl.w	#3,d1
	lea	(a5,d1.w),a1
	move.l	P_FRAME(a1),d1
	beq	.mnext			; no frame: nothing (as C)
	move.l	d1,a2
	move.l	F_IMAGE(a2),d1
	beq.s	.mc
	move.l	d1,a1
	move.l	(a1),a0			; NormalImg
	cmp.w	#1,C_KIND(a0)		; CV_PLANAR
	beq.s	.mhave
	move.l	C_OKSER(a0),d1
	cmp.l	atari_gfx_serial,d1
	bne.s	.mc
	move.w	I_CMAP+2(a1),d1
	cmp.w	C_OKCM(a0),d1
	bne.s	.mc
	move.l	C_CACHE(a0),d1
	beq.s	.mc
	move.l	d1,a0
.mhave:	move.w	2(a6),d0
	add.w	MX_OX+2(sp),d0
	sub.w	F_HOT(a2),d0
	move.w	4(a6),d1
	add.w	MX_OY+2(sp),d1
	sub.w	F_HOT+2(a2),d1
	move.l	d3,MX_J(sp)
	move.l	a2,-(sp)
	move.l	a1,-(sp)
	bsr	astamp_core
	move.l	(sp)+,a1
	move.l	(sp)+,a2
	tst.l	d0
	beq.s	.mful
	move.l	F_HOT(a2),I_HS(a1)	; img->NormalHs = frame->HotSpot
	subq.l	#1,MX_J(sp)
	bra	.mreload
.mnext:	subq.w	#1,d3
	bra	.mloop
.mful:	move.l	MX_J(sp),d3
.mc:	move.l	d3,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.mdone:	moveq	#-1,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; a0 = canvas, d0.w = x, d1.w = y; returns d0 = 1 (done) / 0 (list full);
; all other registers are used
astamp_core:
	move.w	C_W(a0),d2		; w
	move.w	C_H(a0),d3		; h
	moveq	#0,d4			; sx
	moveq	#0,d5			; sy
	lea	ast_win,a1
	move.w	(a1)+,d6		; x0
	cmp.w	d6,d0
	bge.s	.c1
	move.w	d6,d4
	sub.w	d0,d4
	sub.w	d4,d2
	move.w	d6,d0
.c1:	move.w	(a1)+,d6		; y0
	cmp.w	d6,d1
	bge.s	.c2
	move.w	d6,d5
	sub.w	d1,d5
	sub.w	d5,d3
	move.w	d6,d1
.c2:	move.w	(a1)+,d6		; x1
	sub.w	d0,d6
	cmp.w	d6,d2
	ble.s	.c3
	move.w	d6,d2
.c3:	move.w	(a1)+,d6		; y1
	sub.w	d1,d6
	cmp.w	d6,d3
	ble.s	.c4
	move.w	d6,d3
.c4:	tst.w	d2
	ble	.done
	tst.w	d3
	ble	.done

	; ---- dirty rectangle
	move.l	ast_drn,a1
	move.l	(a1),d6
	cmp.w	#RECT_MAX,d6
	bhs	.fail
	addq.l	#1,(a1)
	lsl.w	#3,d6
	move.l	ast_dr,a1
	add.w	d6,a1
	move.w	d0,d6
	lsr.w	#4,d6			; g0
	and.w	#15,d0			; dxl
	move.w	d0,d7
	add.w	d2,d7
	subq.w	#1,d7			; e = dxl + w - 1
	move.w	d7,a5
	lsr.w	#4,d7
	addq.w	#1,d7			; nd
	move.w	d6,(a1)+
	move.w	d7,(a1)+
	move.w	d1,(a1)+
	move.w	d3,(a1)
	; ---- destination
	mulu	#160,d1
	move.l	ast_dst,a2
	add.l	d1,a2
	lsl.w	#3,d6
	add.w	d6,a2
	; ---- small sprite with pre-shifted data, not clipped?
	move.l	C_PRE(a0),d6
	beq.s	.nopre
	cmp.w	C_W(a0),d2
	bne.s	.nopre
	cmp.w	C_H(a0),d3
	beq	.pre
.nopre:	move.w	d7,d6
	mulu	d3,d6
	cmp.w	ast_blit_min,d6
	blo	.cpu

	; ---- BLiTTER: source and mask rows
	mulu	C_WPL(a0),d5		; sy * wpl
	moveq	#0,d6
	move.w	d4,d6
	lsr.w	#4,d6
	add.l	d6,d5			; + sg0
	sub.l	a4,a4
	tst.w	C_MFULL(a0)
	bne.s	.m0
	move.l	C_MASK(a0),d6
	beq.s	.m0
	move.l	d6,a4
	add.l	d5,a4
	add.l	d5,a4
.m0:	lsl.l	#3,d5
	move.l	C_PL(a0),a3
	add.l	d5,a3
	and.w	#15,d4			; sxl
	add.w	d4,d2
	subq.w	#1,d2
	lsr.w	#4,d2
	addq.w	#1,d2			; ns
	moveq	#-1,d5
	lsr.w	d0,d5			; left mask
	move.w	a5,d6
	not.w	d6
	and.w	#15,d6
	moveq	#-1,d1
	lsl.w	d6,d1			; right mask
	moveq	#0,d6			; skew + flags
	cmp.w	d0,d4
	ble.s	.f0
	move.w	#$80,d6			; FXSR: source starts right of dest
.f0:	cmp.w	#1,d7
	bne.s	.f1
	and.w	d1,d5
	tst.b	d6
	beq.s	.f1
	moveq	#2,d7			; X count 1 + FXSR: widen (see agfx.c)
	moveq	#0,d1
.f1:	sub.w	d4,d0
	and.w	#15,d0
	move.w	d7,d4
	tst.b	d6
	beq.s	.f2
	addq.w	#1,d4
.f2:	or.b	d0,d6
	cmp.w	d2,d4
	ble.s	.f3
	or.b	#$40,d6			; NFSR
	subq.w	#1,d4
.f3:	subq.w	#1,d4			; source words read per line - 1
	lea	$ffff8a00.w,a6
	move.w	d5,$28(a6)
	move.w	#-1,$2a(a6)
	move.w	d1,$2c(a6)
	move.w	#8,$2e(a6)
	move.w	d7,d5
	lsl.w	#3,d5
	neg.w	d5
	add.w	#168,d5
	move.w	d5,$30(a6)		; dest Y inc
	move.w	d7,$36(a6)
	move.b	#2,$3a(a6)
	move.b	d6,$3d(a6)
	move.w	C_WPL(a0),d1
	sub.w	d4,d1			; wpl - (reads - 1)
	lea	$3c(a6),a1
	move.l	a4,d0
	beq.s	.opq
	move.w	#2,$20(a6)
	move.w	d1,d5
	add.w	d5,d5
	move.w	d5,$22(a6)
	move.b	#4,$3b(a6)		; d &= ~m
	move.l	a2,a5
	moveq	#3,d5
.mp:	move.l	a4,$24(a6)
	move.l	a5,$32(a6)
	move.w	d3,$38(a6)
	move.b	#$80,(a1)
.w1:	tas	(a1)
	nop
	bmi.s	.w1
	addq.l	#2,a5
	dbra	d5,.mp
	move.b	#7,$3b(a6)		; d |= s
	bra.s	.src
.opq:	move.b	#3,$3b(a6)		; d = s
.src:	move.w	#8,$20(a6)
	lsl.w	#3,d1
	move.w	d1,$22(a6)
	moveq	#3,d5
.sp:	move.l	a3,$24(a6)
	move.l	a2,$32(a6)
	move.w	d3,$38(a6)
	move.b	#$80,(a1)
.w2:	tas	(a1)
	nop
	bmi.s	.w2
	addq.l	#2,a3
	addq.l	#2,a2
	dbra	d5,.sp
.done:	moveq	#1,d0
	rts
.fail:	moveq	#0,d0
	rts

	; ---- pre-shifted: block dxl of h rows x 10 words:
	; AND mask group 1, AND mask group 2, 4 planes group 1, 4 planes group 2
PREW	macro
	move.w	(a2),d6
	and.w	\1,d6
	or.w	(a1)+,d6
	move.w	d6,(a2)+
	endm
.pre:	move.l	d6,a1
	move.w	d3,d6
	mulu	#20,d6
	mulu	d0,d6
	add.l	d6,a1
	subq.w	#1,d3
	cmp.w	#1,d7
	beq.s	.pre1
.pre2:	move.w	(a1)+,d0
	move.w	(a1)+,d1
	PREW	d0
	PREW	d0
	PREW	d0
	PREW	d0
	PREW	d1
	PREW	d1
	PREW	d1
	PREW	d1
	lea	144(a2),a2
	dbra	d3,.pre2
	bra	.done
.pre1:	move.w	(a1)+,d0
	addq.l	#2,a1
	PREW	d0
	PREW	d0
	PREW	d0
	PREW	d0
	addq.l	#8,a1
	lea	152(a2),a2
	dbra	d3,.pre1
	bra	.done

	; ---- CPU: ablit_mask (d, s, m, h, ng, sh, 160, wpl*8, wpl*2, lm, rm)
.cpu:	move.w	a5,d6
	not.w	d6
	and.w	#15,d6
	moveq	#0,d1
	not.w	d1
	lsl.w	d6,d1
	move.l	d1,-(sp)		; right mask
	moveq	#0,d1
	not.w	d1
	lsr.w	d0,d1
	move.l	d1,-(sp)		; left mask
	moveq	#0,d1
	move.w	C_WPL(a0),d1
	add.l	d1,d1
	move.l	d1,-(sp)		; mask stride
	lsl.l	#2,d1
	move.l	d1,-(sp)		; source stride
	pea	160.w
	sub.w	d0,d4			; first source bit = sx - dxl
	moveq	#15,d6
	and.w	d4,d6
	move.l	d6,-(sp)		; shift
	ext.l	d7
	move.l	d7,-(sp)		; groups
	ext.l	d3
	move.l	d3,-(sp)		; rows
	asr.w	#4,d4			; source group (may be -1)
	ext.l	d4
	mulu	C_WPL(a0),d5
	add.l	d4,d5
	move.l	d5,d6
	add.l	d6,d6
	lsl.l	#3,d5
	moveq	#0,d1
	tst.w	C_MFULL(a0)
	bne.s	.pm
	move.l	C_MASK(a0),d1
	beq.s	.pm
	add.l	d6,d1
.pm:	move.l	d1,-(sp)
	add.l	C_PL(a0),d5
	move.l	d5,-(sp)
	move.l	a2,-(sp)
	jsr	ablit_mask
	lea	44(sp),sp
	bra	.done

;-------------------------------------------------------------------------
; void aerase_rects(const short *list, long n, uint16 *base, long hw)
; Clears (pen 0) the group-aligned rectangles {g0, ng, y, h} of a 160
; byte per line buffer: one BLiTTER fill each (the 4 planes as consecutive
; words) when hw != 0 and it pays, else clr.l loops.
	xdef	aerase_rects
aerase_rects:
	movem.l	d2-d5/a2-a3/a6,-(sp)
	move.l	32(sp),a0
	move.l	36(sp),d5
	move.l	40(sp),a2
	subq.w	#1,d5
	bmi	.eout
	tst.l	44(sp)
	beq.s	.ecl
	lea	$ffff8a00.w,a6
	moveq	#-1,d0
	move.w	d0,$28(a6)
	move.w	d0,$2a(a6)
	move.w	d0,$2c(a6)
	move.w	#2,$2e(a6)
	moveq	#0,d0
	move.b	d0,$3a(a6)
	move.b	d0,$3b(a6)		; OP 0: zeros
	move.b	d0,$3d(a6)
	lea	$3c(a6),a1
.el:	bsr.s	.eaddr
	move.w	d1,d4
	mulu	d3,d4
	cmp.w	#4,d4
	bhs.s	.ehw
	bsr.s	.efill
	dbra	d5,.el
	bra.s	.eout
.ehw:	lsl.w	#2,d1			; words per line
	move.w	d1,$36(a6)
	add.w	d1,d1
	neg.w	d1
	add.w	#162,d1			; 160 - (words - 1) * 2
	move.w	d1,$30(a6)
	move.l	a3,$32(a6)
	move.w	d3,$38(a6)
	move.b	#$80,(a1)
.ew:	tas	(a1)
	nop
	bmi.s	.ew
	dbra	d5,.el
.eout:	movem.l	(sp)+,d2-d5/a2-a3/a6
	rts
.ecl:	bsr.s	.eaddr
	bsr.s	.efill
	dbra	d5,.ecl
	bra.s	.eout

; next rectangle: a3 = address, d1 = groups, d3 = rows
.eaddr:	move.w	(a0)+,d0
	move.w	(a0)+,d1
	move.w	(a0)+,d2
	move.w	(a0)+,d3
	mulu	#160,d2
	lsl.w	#3,d0
	lea	(a2,d2.l),a3
	add.w	d0,a3
	rts
.efill:	subq.w	#1,d3
	bmi.s	.ef9
	move.w	d1,d0
	lsl.w	#3,d0
	move.w	#160,d4
	sub.w	d0,d4
.ef1:	move.w	d1,d0
	subq.w	#1,d0
.ef2:	clr.l	(a3)+
	clr.l	(a3)+
	dbra	d0,.ef2
	add.w	d4,a3
	dbra	d3,.ef1
.ef9:	rts

;-------------------------------------------------------------------------
; void c2p_row_op(const uint8 *src, uint16 *pl, long groups,
;                 const uint32 *ptab)
; c2p_row (ablit.s) for images without a transparent index: the same
; plane words, no mask lane (the caller sets the mask words to $ffff).
	xdef	c2p_row_op
C2PX	macro
	moveq	#0,d0
	move.b	(a0)+,d0
	add.w	d0,d0
	add.w	d0,d0
	add.l	\1,\1
	or.l	(a1,d0.w),\1
	endm
c2p_row_op:
	movem.l	d2-d4/a2-a3,-(sp)
	move.l	24(sp),a0
	move.l	28(sp),a3
	move.l	32(sp),d1
	move.l	36(sp),a1
	subq.w	#1,d1
	bmi	.oout
	; (stage 77) A group of 16 pixels of one index (backgrounds: 56-73 %
	; of the setup menu's pages' groups - their conversion was 54 % of a
	; page's 1 s build): its four plane words straight from the index's
	; plane bits, ~200 cycles, not ~750. Found by three long compares and
	; the first long against the index repeated (c2p_rep); a different
	; group costs ~40 cycles more. Only with the source even (its longs):
	; else every group the usual way. NOC2PUNI.TST: never.
	move.w	a0,d0
	btst	#0,d0
	bne	.og
	tst.b	c2p_nouni
	bne	.og
	lea	c2p_rep,a2
.ug:	move.l	(a0),d3
	cmp.l	4(a0),d3
	bne.s	.um
	cmp.l	8(a0),d3
	bne.s	.um
	cmp.l	12(a0),d3
	bne.s	.um
	moveq	#0,d0
	move.b	d3,d0
	add.w	d0,d0
	add.w	d0,d0
	cmp.l	0(a2,d0.w),d3
	bne.s	.um
	move.l	0(a1,d0.w),d2		; the pen's plane bits (bit 0 a byte)
	move.l	d2,d4
	lsl.l	#8,d4
	sub.l	d2,d4			; x 255: each byte 0 or $ff
	movep.l	d4,0(a3)
	movep.l	d4,1(a3)
	lea	16(a0),a0
	addq.l	#8,a3
	dbf	d1,.ug
	bra	.oout
.um:	moveq	#0,d2
	moveq	#0,d4
	rept	8
	C2PX	d2
	endr
	rept	8
	C2PX	d4
	endr
	movep.l	d2,0(a3)
	movep.l	d4,1(a3)
	addq.l	#8,a3
	dbf	d1,.ug
	bra	.oout
.og:	moveq	#0,d2
	moveq	#0,d4
	rept	8
	C2PX	d2
	endr
	rept	8
	C2PX	d4
	endr
	movep.l	d2,0(a3)
	movep.l	d4,1(a3)
	addq.l	#8,a3
	dbf	d1,.og
.oout:	movem.l	(sp)+,d2-d4/a2-a3
	rts

	xdef	c2p_nouni
	section	.data,data
c2p_rep:				; (stage 77) the index in all four bytes
C2PN	set	0
	rept	256
	dc.l	C2PN*$01010101
C2PN	set	C2PN+1
	endr
c2p_nouni:	dc.b	0		; NOC2PUNI.TST
	even
	section	.text,code

;-------------------------------------------------------------------------
; (stage 33) void adither_c2p(const uint8 *src, uint16 *pl, long groups,
;                             const uint32 *ptab, const uint8 *t4)
; c2p_row_op for an ordered-dither canvas (planet maps): each pixel's
; index goes through the table of its column phase (t4 = 4 x 256 bytes,
; this row's phases 0..3, entries pen * 4) before the pen's plane bits;
; was a C loop to a row buffer (~80 cycles a pixel) and c2p_row_op on it.
ADX	macro
	move.b	(a0)+,d0
	move.b	(\2,d0.w),d0
	add.l	\1,\1
	or.l	(a1,d0.w),\1
	endm
	xdef	adither_c2p
adither_c2p:
	movem.l	d2-d4/a2-a6,-(sp)
	move.l	36(sp),a0
	move.l	40(sp),a3
	move.l	44(sp),d1
	move.l	48(sp),a1
	move.l	52(sp),a4
	lea	256(a4),a5
	lea	512(a4),a6
	lea	768(a4),a2
	moveq	#0,d0
	subq.w	#1,d1
	bmi	.dout
.dg:	moveq	#0,d2
	moveq	#0,d4
	rept	2
	ADX	d2,a4
	ADX	d2,a5
	ADX	d2,a6
	ADX	d2,a2
	endr
	rept	2
	ADX	d4,a4
	ADX	d4,a5
	ADX	d4,a6
	ADX	d4,a2
	endr
	movep.l	d2,0(a3)
	movep.l	d4,1(a3)
	addq.l	#8,a3
	dbf	d1,.dg
.dout:	movem.l	(sp)+,d2-d4/a2-a6
	rts
