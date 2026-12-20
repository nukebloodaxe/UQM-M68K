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
; alibgcc.s (stage 76) - gcc's 32-bit multiply / divide helpers for the
; 68000, linked ahead of libgcc so every C caller takes these. The same
; results as libgcc's (lb1sf68.S) for every input - tools/hostcheck/
; divtest checks them against libgcc on the STE - only quicker:
; - __mulsi3: one mulu when both high words are 0, two when one is
;   (libgcc: always three);
; - __udivsi3: one divu when the dividend's high word is 0; a divisor of
;   2^16 or more brought under 2^16 by a shift found in steps of 8/4/2/1
;   (libgcc: one bit at a time, up to 16 rounds of ~40 cycles);
; - __umodsi3 / __modsi3: the remainder straight from the divu (libgcc:
;   a call to the divide, then one to __mulsi3, then a subtract - ~1270
;   cycles for a small divisor, here ~300);
; - __divsi3 / __modsi3: the signs around the same core, no nested call.
; A divisor of 0 traps (divu), as libgcc's does.
; Registers: d0/d1/a0/a1 as gcc allows; d2 saved where used.

	section	.text,code
	xdef	__mulsi3,__udivsi3,__umodsi3,__divsi3,__modsi3
	xdef	__mulsi3_internal,__udivsi3_internal,__divsi3_internal

; ---- unsigned long __mulsi3 (unsigned long a, unsigned long b)
__mulsi3:
__mulsi3_internal:
	move.w	4(sp),d0		; a hi
	beq.s	.ahz
	move.w	8(sp),d1		; b hi
	beq.s	.bhz
	mulu	10(sp),d0		; a hi * b lo
	mulu	6(sp),d1		; b hi * a lo
	add.w	d1,d0
	swap	d0
	clr.w	d0
	move.w	6(sp),d1
	mulu	10(sp),d1		; a lo * b lo
	add.l	d1,d0
	rts
.bhz:	mulu	10(sp),d0		; a hi * b lo (b hi = 0)
	swap	d0
	clr.w	d0
	move.w	6(sp),d1
	mulu	10(sp),d1
	add.l	d1,d0
	rts
.ahz:	move.w	8(sp),d0		; b hi (a hi = 0)
	beq.s	.both
	mulu	6(sp),d0		; b hi * a lo
	swap	d0
	clr.w	d0
	move.w	6(sp),d1
	mulu	10(sp),d1
	add.l	d1,d0
	rts
.both:	move.w	6(sp),d0
	mulu	10(sp),d0
	rts

; ---- the core: d0 = d0 / d1 (unsigned), d1 = the remainder.
; Uses d2 (the caller saves it) and a0.
udiv_core:
	cmp.l	#$10000,d1
	bcc.s	.big
	; divisor under 2^16: one or two divu
	move.l	d0,d2
	swap	d2
	tst.w	d2
	beq.s	.one			; dividend under 2^16 too
	moveq	#0,d2
	move.w	d0,a0			; (low word)
	swap	d0
	move.w	d0,d2			; high word
	divu	d1,d2			; high quotient : high rest
	move.w	d2,d0			; d0 = .. : hq
	swap	d0			; d0 = hq : ..
	move.w	a0,d2			; rest : low word
	divu	d1,d2			; low quotient : remainder
	move.w	d2,d0			; d0 = hq : lq
	clr.w	d2
	swap	d2
	move.l	d2,d1			; remainder
	rts
.one:	divu	d1,d0			; (its high word is 0)			; rest : quotient
	move.l	d0,d1
	clr.w	d1
	swap	d1			; remainder
	and.l	#$ffff,d0
	rts
.big:	; divisor of 2^16 or more: the quotient fits 16 bits. Shift the
	; divisor under 2^16 (and the dividend with it), divu for an
	; estimate - libgcc's method and estimate, the shift found faster
	move.l	d1,a0			; the divisor
	move.l	d0,-(sp)		; the dividend
	move.l	d1,d2
	swap	d2			; d2.w = divisor's high word (> 0)
	cmp.w	#$100,d2
	bcs.s	.s4
	lsr.l	#8,d1
	lsr.l	#8,d0
	lsr.w	#8,d2
.s4:	cmp.w	#$10,d2
	bcs.s	.s2
	lsr.l	#4,d1
	lsr.l	#4,d0
	lsr.w	#4,d2
.s2:	cmp.w	#4,d2
	bcs.s	.s1
	lsr.l	#2,d1
	lsr.l	#2,d0
	lsr.w	#2,d2
.s1:	tst.w	d2
	beq.s	.sd
	lsr.l	#1,d1
	lsr.l	#1,d0
	lsr.w	#1,d2
	beq.s	.sd
	lsr.l	#1,d1			; (d2 was 3 or 2 at .s1: one more)
	lsr.l	#1,d0
.sd:	divu	d1,d0			; the estimate (no overflow: d1 >= 2^15)
	and.l	#$ffff,d0
	; product of the estimate and the divisor (may be 33 bits)
	move.l	a0,d1
	mulu	d0,d1			; low part
	move.l	a0,d2
	swap	d2
	mulu	d0,d2			; high part (at most 17 bits)
	swap	d2
	tst.w	d2
	bne.s	.dec			; 17 bits: the estimate was too large
	add.l	d2,d1
	bcs.s	.dec			; 33 bits: too large
	cmp.l	(sp),d1
	bls.s	.ok
.dec:	subq.l	#1,d0
	move.l	a0,d1			; product again for the remainder
	mulu	d0,d1
	move.l	a0,d2
	swap	d2
	mulu	d0,d2
	swap	d2
	clr.w	d2
	add.l	d2,d1
.ok:	move.l	(sp)+,d2		; the dividend
	sub.l	d1,d2
	move.l	d2,d1			; remainder
	rts

; ---- unsigned long __udivsi3 (unsigned long a, unsigned long b)
__udivsi3:
__udivsi3_internal:
	move.l	d2,-(sp)
	move.l	8(sp),d0
	move.l	12(sp),d1
	bsr	udiv_core
	move.l	(sp)+,d2
	rts

; ---- unsigned long __umodsi3 (unsigned long a, unsigned long b)
__umodsi3:
	move.l	d2,-(sp)
	move.l	8(sp),d0
	move.l	12(sp),d1
	bsr	udiv_core
	move.l	d1,d0
	move.l	(sp)+,d2
	rts

; ---- long __divsi3 (long a, long b): the quotient truncated toward 0
__divsi3:
__divsi3_internal:
	move.l	d2,-(sp)
	move.l	8(sp),d0
	move.l	12(sp),d1
	bpl.s	.dpb
	neg.l	d1
.dpb:	tst.l	d0
	bpl.s	.dpa
	neg.l	d0
.dpa:	bsr	udiv_core
	move.l	8(sp),d1
	move.l	12(sp),d2
	eor.l	d2,d1			; the signs differ: negative
	bpl.s	.dpos
	neg.l	d0
.dpos:	move.l	(sp)+,d2
	rts

; ---- long __modsi3 (long a, long b): the remainder, with a's sign
__modsi3:
	move.l	d2,-(sp)
	move.l	8(sp),d0
	move.l	12(sp),d1
	bpl.s	.mpb
	neg.l	d1
.mpb:	tst.l	d0
	bpl.s	.mpa
	neg.l	d0
.mpa:	bsr	udiv_core
	move.l	d1,d0
	tst.b	8(sp)			; a's sign
	bpl.s	.mpos
	neg.l	d0
.mpos:	move.l	(sp)+,d2
	rts
