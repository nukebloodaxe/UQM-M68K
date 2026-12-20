; UQM-M68K - The Ur-Quan Masters for the Atari STE
; Copyright (C) 2026 Nuke Bloodaxe
; This program is free software, under the GNU General Public License,
; version 2 or (at your option) any later version; see COPYING.
;
; agame.s (stage 78) - game logic loops gcc made slow, by hand. Each has
; its C original kept as the reference behind a test hook.
;
;   agrav    gravity.c CalculateGravity's scan of the display queue
;            (NOAGRAV.TST: CalculateGravity_c)
;
; ELEMENT offsets (_Static_assert'ed in gravity.c)
E_SUCC	equ	4
E_FLAGS	equ	26
E_MASS	equ	32
SKIP_COLLISION equ $50		; NONSOLID | DISAPPEARING

	xdef	agrav
	xref	agrav_pull

	section	.text,code

; long agrav (ELEMENT *e, ELEMENT *head, long lw, long lh, long hasgrav,
;             long ofs)
; ofs: the offset of the location both elements are compared at (current
; or next, by e's PRE_PROCESS). Returns 1 when a body with gravity is in
; reach (CalculateGravity's TRUE), else 0 - having pulled every body
; without gravity in e's reach towards e (agrav_pull: ARCTAN and the
; velocity change in C, as rare as it is).
GA	equ	4+40			; 10 registers + return address
agrav:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	GA(sp),a3		; e
	move.l	GA+4(sp),a2		; the queue's head
	move.l	GA+8(sp),d5		; LOG_SPACE_WIDTH
	move.l	GA+12(sp),d6		; LOG_SPACE_HEIGHT
	move.l	GA+16(sp),d2
	neg.b	d2			; HasGravity: 0 / $ff
	move.l	GA+20(sp),d7		; the location's offset
	move.w	(a3,d7.w),d3		; e's x
	move.w	2(a3,d7.w),d4		; e's y
	move.l	d5,a4
	move.l	d6,a5
	asr.l	#1,d5			; half widths
	asr.l	#1,d6
	bra	.next0
.loop:
	cmp.l	a2,a3
	beq	.next
	moveq	#SKIP_COLLISION,d0
	and.w	E_FLAGS(a2),d0
	bne	.next			; not CollidingElement
	cmp.b	#99,E_MASS(a2)
	shi	d0			; TestHasGravity (mass + 1 > 100)
	cmp.b	d0,d2
	beq	.next			; the same as e's
	move.w	d3,d0
	sub.w	(a2,d7.w),d0
	ext.l	d0			; dx (SIZE)
	bpl.s	.xpos
	move.l	d0,d1
	neg.l	d1
	cmp.l	d5,d1
	ble.s	.xok
	add.l	a4,d0			; LOG_SPACE_WIDTH + dx
	bra.s	.xok
.xpos:	cmp.l	d5,d0
	ble.s	.xok
	sub.l	a4,d0			; dx - LOG_SPACE_WIDTH
.xok:	move.w	d0,a0			; dx, (SIZE) again
	tst.w	d0
	bpl.s	.xabs
	neg.w	d0
.xabs:	lsr.w	#2,d0			; WORLD_TO_DISPLAY (abs_dx)
	cmp.w	#255,d0
	bhi	.next
	mulu.w	d0,d0
	move.l	d0,a1			; abs_dx^2
	move.w	d4,d0
	sub.w	2(a2,d7.w),d0
	ext.l	d0			; dy
	bpl.s	.ypos
	move.l	d0,d1
	neg.l	d1
	cmp.l	d6,d1
	ble.s	.yok
	add.l	a5,d0
	bra.s	.yok
.ypos:	cmp.l	d6,d0
	ble.s	.yok
	sub.l	a5,d0
.yok:	ext.l	d0			; dy (SIZE)
	move.l	d0,d1
	bpl.s	.yabs
	neg.w	d0
.yabs:	lsr.w	#2,d0			; abs_dy
	cmp.w	#255,d0
	bhi	.next
	mulu.w	d0,d0
	add.l	a1,d0
	cmp.l	#255*255,d0
	bhi	.next			; beyond GRAVITY_THRESHOLD
	cmp.b	#99,E_MASS(a2)
	bhi.s	.found			; it has gravity: TRUE
	move.l	d1,-(sp)		; dy
	move.l	a0,-(sp)		; dx
	move.l	a2,-(sp)
	jsr	agrav_pull
	lea	12(sp),sp
.next:	move.l	E_SUCC(a2),a2
.next0:	move.l	a2,d0
	bne	.loop
	moveq	#0,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts
.found:	moveq	#1,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts


; ---------------------------------------------------------------------------
; long atw_steps (PRIMITIVE *p, long n, const char *b, const char *e,
;                 long kb)
; galaxy.c ste_tw_steps' k twinkle steps at once for n star stamps whose
; frames are in [b, e) (one cycle of 32 frames): frame + k frames (kb
; bytes), less the cycle when past its end. Returns how many it did: it
; stops at a star whose frame is outside [b, e) (the C loop does the
; rest, one step at a time). NOTWJUMP.TST: the C loop for all.
P_FRAME	equ	14			; PRIMITIVE.Object.Stamp.frame
	xdef	atw_steps
TA	equ	4+16
atw_steps:
	movem.l	d2-d5,-(sp)
	move.l	TA(sp),a0
	move.l	TA+4(sp),d1
	move.l	TA+8(sp),d2		; b
	move.l	TA+12(sp),d3		; e
	move.l	TA+16(sp),d4		; k frames in bytes
	move.l	d3,d5
	sub.l	d2,d5			; the cycle in bytes
	lea	P_FRAME(a0),a0
	move.l	d1,a1
	subq.w	#1,d1
	bmi.s	.tdone
.tl:	move.l	(a0),d0
	cmp.l	d2,d0
	bcs.s	.tout
	cmp.l	d3,d0
	bcc.s	.tout
	add.l	d4,d0
	cmp.l	d3,d0
	bcs.s	.tst
	sub.l	d5,d0
.tst:	move.l	d0,(a0)
	lea	24(a0),a0
	dbf	d1,.tl
.tdone:	move.l	a1,d0
	movem.l	(sp)+,d2-d5
	rts
.tout:	addq.w	#1,d1			; the ones left
	move.l	a1,d0
	sub.w	d1,d0			; done = n - left
	ext.l	d0
	movem.l	(sp)+,d2-d5
	rts

; ---------------------------------------------------------------------------
; BYTE getGameState (BYTE *state, int startBit, int endBit)
; globdata.c's (getGameState_c, the reference): bits startBit..endBit of
; state, low bit first. A field of up to 8 bits lies in the two bytes from
; startBit >> 3: that word >> (startBit & 7), masked - the same bits as
; the C's (its second byte's are masked off when the field does not reach
; it). Wider fields (or ags_off: NOAGSTATE.TST): the C.
	xdef	getGameState
	xref	getGameState_c,ags_off
getGameState:
	move.l	12(sp),d0
	sub.l	8(sp),d0		; endBit - startBit
	cmp.l	#8,d0
	bcc.s	.gc			; (also negative: unsigned)
	tst.b	ags_off
	bne.s	.gc
	moveq	#2,d1
	lsl.w	d0,d1
	subq.w	#1,d1
	move.w	d1,a1			; (1 << (endBit - startBit + 1)) - 1
	move.l	4(sp),a0
	move.l	8(sp),d0
	move.l	d0,d1
	lsr.l	#3,d1
	add.l	d1,a0
	move.b	1(a0),d1
	lsl.w	#8,d1
	move.b	(a0),d1			; the two bytes, the first low
	and.w	#7,d0
	lsr.w	d0,d1
	move.w	a1,d0
	and.w	d1,d0
	and.l	#$ff,d0
	rts
.gc:	jmp	getGameState_c
