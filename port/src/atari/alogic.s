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
; long abp_build(ELEMENT *head, const BYTE *tab, unsigned char *from,
;                struct bp_ent *v)
; (stage 81) process.c bp_build: the queue walked once - -1 if an element
; is not pre-processed yet; else, for every element, from[its key] = the
; count of solid elements before it, and each solid element into v
; {element, x0, x1}: its swept box's columns as acoll_skip takes them
; ([min(org, end) - hot, max(org, end) - hot + width]; no frame: the
; widest range, the box test then left to acoll_vec's frame check).
; Returns the elements' count << 16 | the solid ones'. key = ((element -
; tab) >> 1) & 255 (process.c).
	xdef	abp_build
abp_build:
	movem.l	d2-d5/a2-a3,-(sp)
	move.l	28(sp),a0		; element
	move.l	32(sp),d2		; tab
	move.l	36(sp),a1		; from
	move.l	40(sp),a2		; v
	moveq	#0,d3			; n
	move.l	a0,d0
	beq.s	.bdone
.bl:	add.l	#$10000,d3		; (the elements: high word)
	move.w	E_FLAGS(a0),d1
	btst	#11,d1			; PRE_PROCESS
	beq.s	.bnot
	move.l	a0,d0
	sub.l	d2,d0
	lsr.l	#1,d0
	and.w	#255,d0
	move.b	d3,(a1,d0.w)
	and.w	#SKIP_COLLISION,d1
	bne.s	.bnext
	move.l	a0,(a2)+
	move.l	E_FRAME(a0),d0
	beq.s	.bwide
	move.l	d0,a3
	move.w	E_ORG(a0),d4
	move.w	E_END(a0),d5
	cmp.w	d5,d4
	ble.s	.bx
	exg	d4,d5
.bx:	move.w	FR_HOT(a3),d0
	sub.w	d0,d4
	sub.w	d0,d5
	add.w	FR_BOUNDS(a3),d5
	move.w	d4,(a2)+
	move.w	d5,(a2)+
	addq.w	#1,d3
	bra.s	.bnext
.bwide:	move.l	#$80007fff,(a2)+
	addq.w	#1,d3
.bnext:	move.l	E_SUCC(a0),d0
	move.l	d0,a0
	bne.s	.bl
.bdone:	move.l	d3,d0
	movem.l	(sp)+,d2-d5/a2-a3
	rts
.bnot:	moveq	#-1,d0
	movem.l	(sp)+,d2-d5/a2-a3
	rts

;-------------------------------------------------------------------------
; ELEMENT *acoll_vec(const ELEMENT *e, const struct bp_ent *v, long n)
; (stage 81) acoll_skip's tests for the solid elements v[0..n-1] (abp_build:
; the queue's solid elements in its order, all pre-processed, from the
; test element on; their columns kept, as nothing moves until process.c's
; generation does): the first that is not e, whose swept box touches e's
; and that passes CollisionPossible and the finite-life rule - what
; acoll_skip returns walking the queue itself (the non-solid ones it
; passes over are not in v). NULL: none. e has a frame (the caller).
	xdef	acoll_vec
	xref	atari_bp_gen
acoll_vec:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a4		; e
	move.l	52(sp),a6		; v
	move.l	56(sp),d3		; n
	move.l	E_FRAME(a4),a2
	move.w	E_ORG(a4),d6
	move.w	E_END(a4),d7
	cmp.w	d7,d6
	ble.s	.ve1
	exg	d6,d7
.ve1:	move.w	FR_HOT(a2),d2
	sub.w	d2,d6
	sub.w	d2,d7
	add.w	FR_BOUNDS(a2),d7
	subq.l	#1,d3
	bmi	.vnone
.vloop:	move.l	(a6)+,a5
	move.w	(a6)+,d4		; x0
	move.w	(a6)+,d5		; x1
	cmp.w	d4,d7
	blt	.vnext
	cmp.w	d6,d5
	blt	.vnext
	cmp.l	a4,a5
	beq	.vnext
	move.l	E_FRAME(a5),d0
	beq.s	.vrules
	move.l	d0,a3
	move.w	E_ORG+2(a4),d0
	move.w	E_END+2(a4),d2
	cmp.w	d2,d0
	ble.s	.vy1
	exg	d0,d2
.vy1:	sub.w	FR_HOT+2(a2),d0
	sub.w	FR_HOT+2(a2),d2
	add.w	FR_BOUNDS+2(a2),d2
	move.w	E_ORG+2(a5),d4
	move.w	E_END+2(a5),d5
	cmp.w	d5,d4
	ble.s	.vy2
	exg	d4,d5
.vy2:	sub.w	FR_HOT+2(a3),d4
	cmp.w	d4,d2
	blt	.vnext
	sub.w	FR_HOT+2(a3),d5
	add.w	FR_BOUNDS+2(a3),d5
	cmp.w	d0,d5
	blt	.vnext
.vrules:
	move.w	E_FLAGS(a5),d1
	move.w	E_FLAGS(a4),d2
	move.w	d2,d0
	and.w	d1,d0
	btst	#B_COLLISION,d0
	bne	.vnext
	btst	#B_IGNORE_SIMILAR,d0
	beq.s	.vc1
	move.l	E_PARENT(a4),d4
	cmp.l	E_PARENT(a5),d4
	beq	.vnext
.vc1:	tst.b	E_MASS(a4)
	bne.s	.vc2
	tst.b	E_MASS(a5)
	beq	.vnext
.vc2:	move.w	d2,d0
	or.w	d1,d0
	btst	#B_FINITE_LIFE,d0
	beq.s	.vret
	btst	#B_APPEARING,d2
	beq.s	.vf1
	cmp.w	#1,E_LIFE(a4)
	bhi	.vnext
.vf1:	btst	#B_APPEARING,d1
	beq.s	.vret
	cmp.w	#1,E_LIFE(a5)
	bls.s	.vret
.vnext:	dbf	d3,.vloop
.vnone:	moveq	#0,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.vret:	move.l	a5,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

;-------------------------------------------------------------------------
; void auntarget (ELEMENT *e, ELEMENT *head) - (stage 25) Untarget's walk:
; every element whose hTarget is e gets 0
E_TARGET equ	98
	xdef	auntarget
auntarget:
	move.l	4(sp),d1
	move.l	8(sp),d0
	beq.s	.ux
.ul:	move.l	d0,a0
	cmp.l	E_TARGET(a0),d1
	bne.s	.un
	clr.l	E_TARGET(a0)
.un:	move.l	E_SUCC(a0),d0
	bne.s	.ul
.ux:	rts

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
; (stage 5) An element that still needs PreProcess gets it here (apre1)
; instead of being handed back for it: e's box is then taken again, as
; anything may have moved, and the tests go on.
acoll_skip:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	44(sp),a4		; e
	move.l	48(sp),a5		; t
	move.w	54(sp),d3
.box:	move.l	E_FRAME(a4),d0
	beq	.ret			; no frame: the C loop sees them all
	move.l	d0,a2
	; e's x range: [min(org, end) - hot, max(org, end) - hot + width]
	move.w	E_ORG(a4),d6
	move.w	E_END(a4),d7
	cmp.w	d7,d6
	ble.s	.e1
	exg	d6,d7
.e1:	move.w	FR_HOT(a2),d2
	sub.w	d2,d6
	sub.w	d2,d7
	add.w	FR_BOUNDS(a2),d7
; (stage 25) non-solid elements (ion trails, explosions: most of the
; last battle's queue) take the short path: flags, process bit, next
.loop:	move.w	E_FLAGS(a5),d1
	moveq	#SKIP_COLLISION,d0
	and.w	d1,d0
	beq.s	.solid
	and.w	d3,d1
	beq.s	.unpr
.next:	move.l	E_SUCC(a5),d0
	move.l	d0,a5
	bne.s	.loop
	movem.l	(sp)+,d2-d7/a2-a5
	rts
.solid:	move.w	d1,d0
	and.w	d3,d0
	bne.s	.proc
.unpr:	move.l	a5,a1			; not processed yet
	bsr	apre1
	bra.s	.box
.proc:	cmp.l	a4,a5
	beq.s	.next
	move.l	E_FRAME(a5),d0
	beq	.rules
	move.l	d0,a3
	move.w	E_ORG(a5),d4
	move.w	E_END(a5),d5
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
	move.w	E_ORG+2(a4),d0
	move.w	E_END+2(a4),d2
	cmp.w	d2,d0
	ble.s	.y1
	exg	d0,d2
.y1:	sub.w	FR_HOT+2(a2),d0
	sub.w	FR_HOT+2(a2),d2
	add.w	FR_BOUNDS+2(a2),d2
	move.w	E_ORG+2(a5),d4
	move.w	E_END+2(a5),d5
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
.rules:	move.w	E_FLAGS(a4),d2
	move.w	d2,d0
	and.w	d1,d0
	btst	#B_COLLISION,d0
	bne	.next
	btst	#B_IGNORE_SIMILAR,d0
	beq.s	.cp1
	move.l	E_PARENT(a4),d4
	cmp.l	E_PARENT(a5),d4
	beq	.next
.cp1:	tst.b	E_MASS(a4)
	bne.s	.cp2
	tst.b	E_MASS(a5)
	beq	.next
.cp2:	move.w	d2,d0
	or.w	d1,d0
	btst	#B_FINITE_LIFE,d0
	beq	.ret
	btst	#B_APPEARING,d2
	beq.s	.fl1
	cmp.w	#1,E_LIFE(a4)
	bhi	.next
.fl1:	btst	#B_APPEARING,d1
	beq	.ret
	cmp.w	#1,E_LIFE(a5)
	bls	.ret
.ret:	move.l	a5,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts

; ELEMENT *apost(ELEMENT *e, const struct apost_job *j)
;
; PostProcessQueue's loop body (process.c) for the usual battle element:
; already pre-processed, not disappearing, a STAMP_PRIM, step zoom. Same
; work in the same order: collision/defy flags, wrapped next position and
; display coordinates, zoom-level frame (SetEquFrameIndex), the element's
; postprocess function, current = next, intersect points, flags, and the
; primitive appended to DisplayLinks unless its stamp is outside the cull
; window. Returns the first element it does not handle (the C loop does
; that one and calls again) or NULL at the end of the list.
; Offsets and flag values are _Static_assert'ed in process.c.
E_POSTF	equ	12
E_ICEND	equ	56
E_ICORG	equ	60
E_PRIM	equ	68
E_CUR	equ	70
E_NEXT	equ	82
E_NFRM	equ	86
E_NFARR	equ	90
PR_TYPE	equ	4
PR_ORG	equ	10
PR_FRM	equ	14
FR_INDEX equ	2
FR_BND	equ	8
FR_PAR	equ	16
DR_MAX	equ	2
DR_FRAME equ	4
; struct apost_job (words)
J_SX	equ	0
J_SY	equ	2
J_VIEW	equ	4
J_RED	equ	6
J_ZOOM	equ	8
J_OX	equ	10
J_OY	equ	12
J_W	equ	14
J_H	equ	16
J_CULL	equ	18
J_CX0	equ	20
J_CY0	equ	22
J_CX1	equ	24
J_CY1	equ	26

	xdef	apost
	xref	DisplayArray,DisplayLinks
apost:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a2
	move.l	52(sp),a4
	lea	DisplayArray,a5
	lea	DisplayLinks,a6
.ploop:	move.w	E_FLAGS(a2),d7
	move.w	d7,d0
	and.w	#$0810,d0		; PRE_PROCESS, DISAPPEARING
	cmp.w	#$0800,d0
	bne	.pout
	move.w	E_PRIM(a2),d0
	mulu	#24,d0
	lea	(a5,d0.l),a3		; the primitive
	move.b	PR_TYPE(a3),d3		; (as it is now: the C code decides
	cmp.b	#3,d3			;  with the type from before postprocess)
	bcs.s	.ptok			; POINT, STAMP, STAMPFILL
	cmp.b	#7,d3
	bcs	.pout			; lines, text, rectangles: C
.ptok:
	; collided: clear COLLISION, else clear DEFY_PHYSICS
	move.w	d7,d0
	tst.b	d0
	bmi.s	.pcol
	and.w	#$fdff,d0
	bra.s	.pfl
.pcol:	and.w	#$ff7f,d0
.pfl:	move.w	d0,E_FLAGS(a2)
	move.w	d7,d6
	and.w	#$0028,d6		; APPEARING | CHANGING
	bne.s	.pupd
	tst.w	J_VIEW(a4)		; VIEW_STABLE
	beq	.ppost
.pupd:	move.w	E_NEXT(a2),d4
	move.w	E_NEXT+2(a2),d5
	btst	#12,d7			; POST_PROCESS: already in new coordinates
	bne.s	.pwrap
	add.w	J_SX(a4),d4
	add.w	J_SY(a4),d5
.pwrap:	tst.w	d4
	bpl.s	.pw1
	add.w	J_W(a4),d4
	bra.s	.pw2
.pw1:	cmp.w	J_W(a4),d4
	blt.s	.pw2
	sub.w	J_W(a4),d4
.pw2:	tst.w	d5
	bpl.s	.pw3
	add.w	J_H(a4),d5
	bra.s	.pw4
.pw3:	cmp.w	J_H(a4),d5
	blt.s	.pw4
	sub.w	J_H(a4),d5
.pw4:	move.w	J_RED(a4),d1
	move.w	d4,d0
	sub.w	J_OX(a4),d0
	asr.w	d1,d0
	move.w	d0,PR_ORG(a3)
	move.w	d5,d0
	sub.w	J_OY(a4),d0
	asr.w	d1,d0
	move.w	d0,PR_ORG+2(a3)
	move.b	d3,d0
	subq.b	#1,d0
	cmp.b	#1,d0
	bhi.s	.pnost			; not a stamp / stamp fill
	tst.w	d6
	bne.s	.pfrm
	cmp.w	#2,J_VIEW(a4)		; VIEW_CHANGE
	bne.s	.pnofrm
.pfrm:	; next.image.frame = SetEquFrameIndex (farray[zoom], frame)
	move.w	J_ZOOM(a4),d0
	lsl.w	#2,d0
	move.l	E_NFARR(a2),a0
	move.l	(a0,d0.w),d0		; dst
	beq.s	.pset
	move.l	E_NFRM(a2),d1		; src
	bne.s	.peq
	moveq	#0,d0
	bra.s	.pset
.peq:	move.l	d0,a0
	move.l	d1,a1
	move.l	FR_PAR(a0),a0		; dst's drawable
	move.w	FR_INDEX(a1),d2
	cmp.w	DR_MAX(a0),d2
	bhi.s	.pmod
	move.l	a1,d0			; the same frame if it is one of dst's
	cmp.l	FR_PAR(a1),a0
	beq.s	.pset
.pidx:	mulu	#20,d2
	move.l	DR_FRAME(a0),d0
	add.l	d2,d0
	bra.s	.pset
.pmod:	moveq	#0,d1
	move.w	DR_MAX(a0),d1
	addq.l	#1,d1
	and.l	#$ffff,d2
	divu	d1,d2
	swap	d2
	bra.s	.pidx
.pset:	move.l	d0,E_NFRM(a2)
.pnofrm:
	move.l	E_NFRM(a2),PR_FRM(a3)
.pnost:	move.w	d4,E_NEXT(a2)
	move.w	d5,E_NEXT+2(a2)
.ppost:	move.l	E_POSTF(a2),d0
	beq.s	.pnofn
	move.l	d0,a0
	move.l	a2,-(sp)
	jsr	(a0)
	addq.l	#4,sp
.pnofn:	lea	E_NEXT(a2),a0
	lea	E_CUR(a2),a1
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0),(a1)
	move.w	E_FLAGS(a2),d0
	move.w	d0,d1
	and.w	#$0050,d1		; SKIP_COLLISION
	bne.s	.pnoic
	move.w	E_CUR(a2),d1
	asr.w	#2,d1
	move.w	d1,E_ICORG(a2)
	move.w	d1,E_ICEND(a2)		; (next == current now)
	move.w	E_CUR+2(a2),d1
	asr.w	#2,d1
	move.w	d1,E_ICORG+2(a2)
	move.w	d1,E_ICEND+2(a2)
.pnoic:	and.w	#$f7d7,d0		; ~(PRE_PROCESS | CHANGING | APPEARING)
	or.w	#$1000,d0		; POST_PROCESS
	move.w	d0,E_FLAGS(a2)
	; stamps outside the arena never reach DrawBatch
	cmp.b	#1,d3
	bne.s	.pnstp
	tst.w	J_CULL(a4)
	beq.s	.papp
	move.l	PR_FRM(a3),d0
	beq.s	.papp
	move.l	d0,a0
	move.w	PR_ORG(a3),d0
	sub.w	FR_HOT(a0),d0
	cmp.w	J_CX1(a4),d0
	bge.s	.pnext
	move.w	PR_ORG+2(a3),d1
	sub.w	FR_HOT+2(a0),d1
	cmp.w	J_CY1(a4),d1
	bge.s	.pnext
	add.w	FR_BND(a0),d0
	cmp.w	J_CX0(a4),d0
	ble.s	.pnext
	add.w	FR_BND+2(a0),d1
	cmp.w	J_CY0(a4),d1
	ble.s	.pnext
	bra.s	.papp
.pnstp:	cmp.b	#7,d3			; NO_PRIM: not in the list
	bcc.s	.pnext
.papp:	; InsertPrim (&DisplayLinks, index, END_OF_LIST)
	move.w	E_PRIM(a2),d0
	move.w	(a6),d2			; tail (succ link of the list)
	cmp.w	#$ffff,d2
	bne.s	.pa1
	move.w	d0,2(a6)		; empty: head = tail = index
	bra.s	.pa2
.pa1:	move.w	d2,d1
	mulu	#24,d1
	move.w	d0,(a5,d1.l)		; old tail's succ
.pa2:	move.w	d0,(a6)
	move.w	#$ffff,(a3)		; succ
	move.w	d2,2(a3)		; pred
.pnext:	move.l	E_SUCC(a2),d0
	move.l	d0,a2
	bne	.ploop
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.pout:	move.l	a2,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; ELEMENT *apreq(ELEMENT *e, HELEMENT *pnext)
;
; PreProcessQueue's loop (process.c): PreProcess for an element not yet
; pre-processed - in line for the ordinary one (alive, neither appearing
; nor disappearing), else the C function - then ProcessCollisions against
; its successors. Stops at a PLAYER_SHIP element (after both steps): it is
; returned, *pnext = its successor as read before the collisions, and the
; C loop does the camera work for it. NULL at the end of the list.
E_PREF	equ	8
V_VEC	equ	38
V_FRACT	equ	42
V_ERR	equ	46
V_INCR	equ	50
	xdef	apreq
	xref	PreProcess,ProcessCollisions
apreq:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a2
.qloop:	btst	#3,E_FLAGS(a2)		; PRE_PROCESS (bit 11)
	bne.s	.qdone
	move.l	a2,a1
	bsr	apre1
.qdone:	move.l	E_SUCC(a2),a3
	move.w	E_FLAGS(a2),d0
	and.w	#$00d0,d0		; not colliding, or collided already
	bne.s	.qnoc
	pea	$0800.w			; PRE_PROCESS
	pea	$0101.w			; MAX_TIME_VALUE
	move.l	a2,-(sp)
	move.l	a3,-(sp)
	jsr	ProcessCollisions
	lea	16(sp),sp
.qnoc:	btst	#2,E_FLAGS+1(a2)	; PLAYER_SHIP
	bne.s	.qship
	move.l	a3,d0
	move.l	d0,a2
	bne	.qloop
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.qship:	move.l	52(sp),a0
	move.l	a3,(a0)
	move.l	a2,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; PreProcess (process.c) for the element in a1: in line for the ordinary
; one (alive, neither appearing nor disappearing), else the C function.
; d0-d1/a0-a1 are scratch, the other registers are kept.
apre1:
	addq.l	#1,atari_bp_gen		; (stage 80b: process.c's solid list)
	movem.l	d2/d4-d5/d7/a2,-(sp)
	move.l	a1,a2
	move.w	E_FLAGS(a2),d7
	tst.w	E_LIFE(a2)
	beq	.qslow
	moveq	#$18,d0			; APPEARING | DISAPPEARING
	and.w	d7,d0
	bne	.qslow
	move.l	E_PREF(a2),d0
	beq.s	.qvel
	move.l	d0,a0
	move.l	a2,-(sp)
	jsr	(a0)
	addq.l	#4,sp
	move.w	E_FLAGS(a2),d7
	btst	#5,d7			; CHANGING
	beq.s	.qvel
	moveq	#SKIP_COLLISION,d0
	and.w	d7,d0
	bne.s	.qvel
	; InitIntersectFrame: SetEquFrameIndex (farray[0], next frame)
	move.l	E_NFARR(a2),a0
	move.l	(a0),d0
	beq.s	.qsetf
	move.l	E_NFRM(a2),d1
	bne.s	.qeq
	moveq	#0,d0
	bra.s	.qsetf
.qeq:	move.l	d0,a0
	move.l	d1,a1
	move.l	FR_PAR(a0),a0
	move.w	FR_INDEX(a1),d2
	cmp.w	DR_MAX(a0),d2
	bhi.s	.qmod
	move.l	a1,d0
	cmp.l	FR_PAR(a1),a0
	beq.s	.qsetf
.qidx:	mulu	#20,d2
	move.l	DR_FRAME(a0),d0
	add.l	d2,d0
	bra.s	.qsetf
.qmod:	moveq	#0,d1
	move.w	DR_MAX(a0),d1
	addq.l	#1,d1
	and.l	#$ffff,d2
	divu	d1,d2
	swap	d2
	bra.s	.qidx
.qsetf:	move.l	d0,E_FRAME(a2)
.qvel:	btst	#13,d7			; IGNORE_VELOCITY
	bne.s	.qend
	; GetNextVelocityComponents (.., 1)
	move.w	V_ERR(a2),d0
	add.w	V_FRACT(a2),d0
	move.w	V_VEC(a2),d4
	cmp.w	#32,d0
	bcs.s	.qv1
	move.b	V_INCR+1(a2),d1
	ext.w	d1
	add.w	d1,d4
.qv1:	and.w	#31,d0
	move.w	d0,V_ERR(a2)
	move.w	V_ERR+2(a2),d0
	add.w	V_FRACT+2(a2),d0
	move.w	V_VEC+2(a2),d5
	cmp.w	#32,d0
	bcs.s	.qv2
	move.b	V_INCR+3(a2),d1
	ext.w	d1
	add.w	d1,d5
.qv2:	and.w	#31,d0
	move.w	d0,V_ERR+2(a2)
	move.w	d4,d0
	or.w	d5,d0
	beq.s	.qend
	or.w	#$0020,d7		; CHANGING
	add.w	d4,E_NEXT(a2)
	add.w	d5,E_NEXT+2(a2)
.qend:	moveq	#SKIP_COLLISION,d0
	and.w	d7,d0
	bne.s	.qlife
	move.w	E_NEXT(a2),d0
	asr.w	#2,d0
	move.w	d0,E_ICEND(a2)
	move.w	E_NEXT+2(a2),d0
	asr.w	#2,d0
	move.w	d0,E_ICEND+2(a2)
.qlife:	btst	#10,d7			; FINITE_LIFE
	beq.s	.qfl
	subq.w	#1,E_LIFE(a2)
.qfl:	and.w	#$ef7f,d7		; ~(POST_PROCESS | COLLISION)
	or.w	#$0800,d7
	move.w	d7,E_FLAGS(a2)
	movem.l	(sp)+,d2/d4-d5/d7/a2
	rts
.qslow:	move.l	a2,-(sp)
	jsr	PreProcess
	addq.l	#4,sp
	movem.l	(sp)+,d2/d4-d5/d7/a2
	rts

; ---------------------------------------------------------------------
; int aisect (ra, rb, sha, shb, ng, rows, stra, strb, last)
; Pixel collision test through two 1-bit masks (TFB_DrawCanvas_Intersect):
; ra/rb = the mask word holding each sprite's first column of the common
; rectangle, sha/shb = that column's bit in the word (0-15), ng = 16-pixel
; groups across the rectangle, last = mask of the last group's valid
; pixels, stra/strb = bytes from row to row (0: an opaque sprite's row of
; ones). Returns 1 at the first group where both have a pixel.
; Reads one word past each row's last group (masked off by "last").
	xdef	aisect
aisect:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	44(sp),a0
	move.l	48(sp),a1
	move.l	52(sp),d4
	move.l	56(sp),d5
	move.l	60(sp),d6
	move.l	64(sp),d7
	move.l	68(sp),a5
	move.l	72(sp),a4
	move.l	76(sp),d3
	subq.w	#1,d6
	subq.w	#1,d7
.row:	move.l	a0,a2
	move.l	a1,a3
	move.w	d6,d2
	bra.s	.nxt
.grp:	move.l	(a2),d0
	lsl.l	d4,d0
	swap	d0
	move.l	(a3),d1
	lsl.l	d5,d1
	swap	d1
	and.w	d1,d0
	bne.s	.hit
	addq.l	#2,a2
	addq.l	#2,a3
.nxt:	dbf	d2,.grp
	move.l	(a2),d0
	lsl.l	d4,d0
	swap	d0
	move.l	(a3),d1
	lsl.l	d5,d1
	swap	d1
	and.w	d1,d0
	and.w	d3,d0
	bne.s	.hit
	adda.l	a5,a0
	adda.l	a4,a1
	dbf	d7,.row
	moveq	#0,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts
.hit:	moveq	#1,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts
