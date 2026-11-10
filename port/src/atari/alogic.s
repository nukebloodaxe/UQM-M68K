; alogic.s - battle logic helpers (68000, vasm -Felf)
; Structure offsets are _Static_assert'ed in uqm/process.c.

E_SUCC	equ	4
E_FLAGS	equ	26
E_LIFE	equ	28
E_MASS	equ	32
E_END	equ	56			; IntersectControl.EndPoint
E_ORG	equ	60			; IntersectControl.IntersectStamp.origin
E_FRAME	equ	64			; IntersectControl.IntersectStamp.frame
E_PARENT equ	94
FR_HOT	equ	4
FR_BOUNDS equ	8

B_APPEARING equ	3
B_COLLISION equ	7
B_IGNORE_SIMILAR equ 8
B_FINITE_LIFE equ 10
SKIP_COLLISION equ $50			; NONSOLID | DISAPPEARING

	section	.text,code
;-------------------------------------------------------------------------
; ELEMENT *acoll_skip(const ELEMENT *e, ELEMENT *t, long process_flags)
; ProcessCollisions' loop over the test elements t, t->succ, ...: skips
; every element the C loop would do nothing for and returns the first one
; it has to look at (or NULL at the end of the queue). Skipped are, in the
; C code's order of tests:
;   - t == e
;   - !CollisionPossible (t, e)
;   - the "appearing with a finite life" case (time_val = 0)
;   - swept_apart (e, t): the boxes swept this frame cannot touch
; (the box test comes first here: the C code does nothing for a pair that
; is apart, whichever of its tests says so)
; An element that still needs PreProcess (no process_flags bit set) is
; always returned.
	xdef	acoll_skip
acoll_skip:
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	36(sp),a0
	move.l	40(sp),a1
	move.w	46(sp),d3
	move.l	E_FRAME(a0),d0
	beq	.ret			; no frame: the C loop sees them all
	move.l	d0,a2
	; e's x range: [min(org, end) - hot, max(org, end) - hot + width]
	move.w	E_ORG(a0),d6
	move.w	E_END(a0),d7
	cmp.w	d7,d6
	ble.s	.e1
	exg	d6,d7
.e1:	move.w	FR_HOT(a2),d2
	sub.w	d2,d6
	sub.w	d2,d7
	add.w	FR_BOUNDS(a2),d7
.loop:	move.w	E_FLAGS(a1),d1
	move.w	d1,d0
	and.w	d3,d0
	beq	.ret			; not processed yet
	cmp.l	a0,a1
	beq	.next
	moveq	#SKIP_COLLISION,d0
	and.w	d1,d0
	bne	.next
	move.l	E_FRAME(a1),d0
	beq	.rules
	move.l	d0,a3
	move.w	E_ORG(a1),d4
	move.w	E_END(a1),d5
	cmp.w	d5,d4
	ble.s	.x2
	exg	d4,d5
.x2:	move.w	FR_HOT(a3),d2
	sub.w	d2,d4
	cmp.w	d4,d7
	blt	.next
	sub.w	d2,d5
	add.w	FR_BOUNDS(a3),d5
	cmp.w	d6,d5
	blt	.next
	; y
	move.w	E_ORG+2(a0),d0
	move.w	E_END+2(a0),d2
	cmp.w	d2,d0
	ble.s	.y1
	exg	d0,d2
.y1:	sub.w	FR_HOT+2(a2),d0
	sub.w	FR_HOT+2(a2),d2
	add.w	FR_BOUNDS+2(a2),d2
	move.w	E_ORG+2(a1),d4
	move.w	E_END+2(a1),d5
	cmp.w	d5,d4
	ble.s	.y2
	exg	d4,d5
.y2:	sub.w	FR_HOT+2(a3),d4
	cmp.w	d4,d2
	blt	.next
	sub.w	FR_HOT+2(a3),d5
	add.w	FR_BOUNDS+2(a3),d5
	cmp.w	d0,d5
	blt	.next
	; the swept boxes touch: CollisionPossible and the finite-life rule
.rules:	move.w	E_FLAGS(a0),d2
	move.w	d2,d0
	and.w	d1,d0
	btst	#B_COLLISION,d0
	bne	.next
	btst	#B_IGNORE_SIMILAR,d0
	beq.s	.cp1
	move.l	E_PARENT(a0),d4
	cmp.l	E_PARENT(a1),d4
	beq	.next
.cp1:	tst.b	E_MASS(a0)
	bne.s	.cp2
	tst.b	E_MASS(a1)
	beq	.next
.cp2:	move.w	d2,d0
	or.w	d1,d0
	btst	#B_FINITE_LIFE,d0
	beq	.ret
	btst	#B_APPEARING,d2
	beq.s	.fl1
	cmp.w	#1,E_LIFE(a0)
	bhi	.next
.fl1:	btst	#B_APPEARING,d1
	beq	.ret
	cmp.w	#1,E_LIFE(a1)
	bls	.ret
.next:	move.l	E_SUCC(a1),d0
	move.l	d0,a1
	bne	.loop
	movem.l	(sp)+,d2-d7/a2-a3
	rts
.ret:	move.l	a1,d0
	movem.l	(sp)+,d2-d7/a2-a3
	rts
