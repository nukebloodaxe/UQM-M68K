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
;   afit     (stage 94) process.c ste_fit_prims: a display list's lines
;            squeezed into the 200-line layout, kept and put back (afit_back)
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

; ---------------------------------------------------------------------------
; void atext_run (struct atr_job *j)
; (stage 79) font.c _text_blt's character loop for a plain string, with
; agfx.c atari_text_char's usual path inline (agfx.c atari_text_run sets
; the job up; its comment says when). From j->p, j->n characters at most:
; a NUL ends the string (n = 0), a byte over 127 hands the rest back to
; font.c's loop (p, n, ox where it stopped). Per character, as the C:
; the ASCII page's frame (none: nothing, no advance), no display width:
; nothing; BoxIntersect against the string's clip; then the glyph:
; clamped to the backing, clipped sideways or not cached -> atr_char_c
; (atari_text_char itself), else rows clipped, atr_mark (domark), the
; canvas' solid = -1, atext. Then ox += the display width.
	xdef	atext_run
	xref	atext,atr_char_c,atr_mark
J_P	equ	0
J_N	equ	4
J_OX	equ	8
J_OY	equ	10
J_CX	equ	12
J_CY	equ	14
J_CLX	equ	16
J_CLY	equ	18
J_CLW	equ	20
J_CLH	equ	22
J_CD	equ	24
J_FIRST	equ	28
J_NUM	equ	32
J_X0	equ	36
J_Y0	equ	38
J_X1	equ	40
J_Y1	equ	42
J_BW	equ	44
J_BH	equ	46
J_PEN	equ	48
J_TWPL	equ	50
J_PL	equ	52
J_GC	equ	60
J_MARK	equ	64
J_SOLID	equ	68
; TFB_Char
C_EW	equ	0
C_EH	equ	2
C_DW	equ	4
C_DH	equ	6
C_HX	equ	8
C_HY	equ	10
C_DATA	equ	12
RA	equ	4+44
atext_run:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	RA(sp),a5
	move.l	J_P(a5),a4
	move.l	J_N(a5),d7
	move.w	J_OX(a5),d6
.rl:	tst.l	d7
	ble	.rdone
	moveq	#0,d0
	move.b	(a4),d0
	beq	.rnul
	bmi	.rdone			; (over 127: font.c's loop)
	addq.l	#1,a4
	subq.l	#1,d7
	move.l	J_CD(a5),d1
	beq.s	.rl			; no ASCII page: no frame
	sub.l	J_FIRST(a5),d0
	bcs.s	.rl			; ch < firstChar
	cmp.l	J_NUM(a5),d0
	bcc.s	.rl			; charIndex >= numChars
	move.l	d0,d2			; 20 bytes a TFB_Char
	lsl.l	#2,d0
	lsl.l	#4,d2
	add.l	d2,d0
	add.l	d1,d0
	move.l	d0,a3
	tst.l	C_DATA(a3)
	beq.s	.rl
	move.w	C_DW(a3),d5
	beq.s	.rl			; no display width: nothing at all
; BoxIntersect (r, clip): r = (ox - hx, oy - hy, dw, dh)
	move.w	d6,d0
	sub.w	C_HX(a3),d0
	sub.w	J_CLX(a5),d0		; d
	move.w	d5,d1			; n
	move.w	J_CLW(a5),d2
	sub.w	d0,d2
	cmp.w	d1,d2
	bgt.s	.b1
	move.w	d2,d1
.b1:	tst.w	d0
	bpl.s	.b2
	add.w	d0,d1
.b2:	tst.w	d1
	ble	.radv
	move.w	J_OY(a5),d0
	sub.w	C_HY(a3),d0
	sub.w	J_CLY(a5),d0
	move.w	C_DH(a3),d1
	move.w	J_CLH(a5),d2
	sub.w	d0,d2
	cmp.w	d1,d2
	bgt.s	.b3
	move.w	d2,d1
.b3:	tst.w	d0
	bpl.s	.b4
	add.w	d0,d1
.b4:	tst.w	d1
	ble	.radv
; atari_text_char's usual path
	move.w	C_EW(a3),d0		; w
	cmp.w	J_BW(a5),d0
	ble.s	.c1
	move.w	J_BW(a5),d0
.c1:	move.w	C_EH(a3),d1		; h
	cmp.w	J_BH(a5),d1
	ble.s	.c2
	move.w	J_BH(a5),d1
.c2:	tst.w	d0
	ble	.radv
	tst.w	d1
	ble	.radv
	move.w	d6,d3
	add.w	J_CX(a5),d3
	sub.w	C_HX(a3),d3		; gx
	move.w	J_OY(a5),d4
	add.w	J_CY(a5),d4
	sub.w	C_HY(a3),d4		; gy
	cmp.w	J_X0(a5),d3
	blt	.rcall			; clipped sideways: the general path
	move.w	d3,d2
	add.w	d0,d2
	cmp.w	J_X1(a5),d2
	bgt	.rcall
	cmp.w	J_Y1(a5),d4
	bge	.radv
	move.w	d4,d2
	add.w	d1,d2
	cmp.w	J_Y0(a5),d2
	ble	.radv
	move.l	a3,d2			; the glyph cache: (fc >> 2) & 1023
	lsr.l	#2,d2
	and.w	#1023,d2
	lsl.w	#4,d2
	move.l	J_GC(a5),a0
	add.w	d2,a0
	cmp.l	(a0),a3
	bne	.rcall
	move.l	4(a0),d2
	cmp.l	C_DATA(a3),d2
	bne	.rcall
	cmp.w	8(a0),d0
	bne	.rcall
	cmp.w	10(a0),d1
	bne	.rcall
	move.l	12(a0),d2
	beq	.radv			; (no mask: nothing, as the C)
	move.l	d2,a1			; m
	move.w	d0,d5
	add.w	#15,d5
	lsr.w	#4,d5			; wpl
	moveq	#0,d2			; sy
	cmp.w	J_Y0(a5),d4
	bge.s	.c3
	move.w	J_Y0(a5),d2
	sub.w	d4,d2
	sub.w	d2,d1
	move.w	J_Y0(a5),d4
.c3:	move.w	d4,a0
	add.w	d1,a0
	cmp.w	J_Y1(a5),a0
	ble.s	.c4
	move.w	J_Y1(a5),d1
	sub.w	d4,d1
.c4:	tst.w	d1
	ble	.radv
	tst.w	J_MARK(a5)
	beq.s	.c5
	movem.l	d0-d2/a1,-(sp)
	move.w	d1,a0
	move.l	a0,-(sp)		; h
	move.w	d0,a0
	move.l	a0,-(sp)		; w
	move.w	d4,a0
	move.l	a0,-(sp)		; gy
	move.w	d3,a0
	move.l	a0,-(sp)		; gx
	jsr	atr_mark
	lea	16(sp),sp
	movem.l	(sp)+,d0-d2/a1
.c5:	move.l	J_SOLID(a5),a0
	move.w	#-1,(a0)
	; atext (pl + (gy * twpl + (gx >> 4)) * 4, m + sy * wpl, h, wpl,
	;        gx & 15, twpl * 8, pen)
	move.w	J_PEN(a5),a0
	move.l	a0,-(sp)
	moveq	#0,d0
	move.w	J_TWPL(a5),d0
	lsl.l	#3,d0
	move.l	d0,-(sp)		; dstride
	moveq	#15,d0
	and.w	d3,d0
	move.l	d0,-(sp)		; shift
	moveq	#0,d0
	move.w	d5,d0
	move.l	d0,-(sp)		; words
	move.w	d1,a0
	move.l	a0,-(sp)		; rows
	mulu.w	d5,d2
	add.l	d2,d2
	add.l	d2,a1
	move.l	a1,-(sp)		; mask + sy * wpl
	move.w	d4,d0
	mulu.w	J_TWPL(a5),d0
	asr.w	#4,d3
	ext.l	d3
	add.l	d3,d0
	lsl.l	#3,d0
	add.l	J_PL(a5),d0
	move.l	d0,-(sp)		; dst
	jsr	atext
	lea	28(sp),sp
.radv:	add.w	C_DW(a3),d6
	bra	.rl
.rcall:	move.w	J_OY(a5),a0
	add.w	J_CY(a5),a0
	move.l	a0,-(sp)		; y
	move.w	d6,a0
	add.w	J_CX(a5),a0
	move.l	a0,-(sp)		; x
	move.l	a3,-(sp)
	jsr	atr_char_c
	lea	12(sp),sp
	bra.s	.radv
.rnul:	moveq	#0,d7
.rdone:	move.l	a4,J_P(a5)
	move.l	d7,J_N(a5)
	move.w	d6,J_OX(a5)
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; ---------------------------------------------------------------------------
; void atextrect_run (struct atrr_job *j)
; (stage 79) font.c TextRect's loop over ASCII characters: the same state
; (the character read ahead, the count, the read position) in and out;
; it stops before a step that would need a character over 127 (ch or
; the one read ahead) - font.c's loop goes on from there. Per step as the
; C: the count down; the next character read ahead (a NUL: the count
; taken off CharCount, no more steps); the frame's rows from and to the
; baseline into top / bottom, its display width into width (no frame or
; no width: nothing); the step's advance into *pdelta++.
	xdef	atextrect_run
R_P	equ	0
R_NEXT	equ	4
R_N	equ	8
R_W	equ	12
R_TOP	equ	14
R_BOT	equ	16
R_PD	equ	20
R_CD	equ	24
R_FIRST	equ	28
R_NUM	equ	32
R_CC	equ	36
TR	equ	4+44
atextrect_run:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	TR(sp),a5
	move.l	R_P(a5),a4
	move.l	R_NEXT(a5),d6
	move.l	R_N(a5),d7
	move.w	R_W(a5),d5
	move.w	R_TOP(a5),d4
	move.w	R_BOT(a5),d3
	move.l	R_PD(a5),a3
	move.l	R_CD(a5),a2
.tl:	tst.w	d7
	beq	.tdone
	cmp.l	#$80,d6
	bcc	.tdone			; (a character over 127: the C)
	cmp.w	#1,d7
	beq.s	.t1
	tst.b	(a4)
	bmi	.tdone			; (its look-ahead would be)
.t1:	subq.w	#1,d7
	move.l	d6,d2			; ch
	tst.w	d7
	beq.s	.t3
	moveq	#0,d6
	move.b	(a4),d6
	beq.s	.tnul
	addq.l	#1,a4
	bra.s	.t3
.tnul:	move.l	R_CC(a5),a0
	sub.w	d7,(a0)			; CharCount -= num_chars
	moveq	#0,d7
.t3:	move.w	d5,d1			; last width
	move.l	a2,d0
	beq.s	.tnf
	sub.l	R_FIRST(a5),d2
	bcs.s	.tnf
	cmp.l	R_NUM(a5),d2
	bcc.s	.tnf
	move.l	d2,d0
	lsl.l	#2,d0
	lsl.l	#4,d2
	add.l	d2,d0
	lea	(a2,d0.l),a0
	tst.l	C_DATA(a0)
	beq.s	.tnf
	move.w	C_DW(a0),d2
	beq.s	.tnf
	moveq	#0,d0
	sub.w	C_HY(a0),d0		; y = -HotSpot.y
	cmp.w	d4,d0
	bge.s	.t4
	move.w	d0,d4
.t4:	add.w	C_DH(a0),d0
	cmp.w	d3,d0
	ble.s	.t5
	move.w	d0,d3
.t5:	add.w	d2,d5
.tnf:	move.w	d5,d0
	sub.w	d1,d0
	move.b	d0,(a3)+
	bra	.tl
.tdone:	move.l	a4,R_P(a5)
	move.l	d6,R_NEXT(a5)
	move.l	d7,R_N(a5)
	move.w	d5,R_W(a5)
	move.w	d4,R_TOP(a5)
	move.w	d3,R_BOT(a5)
	move.l	a3,R_PD(a5)
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void afit (PRIMITIVE *base, long first, COORD *save, long mul, long pivot,
;            long centre): y = centre + ((y - pivot) * mul + 128 >> 8) for the
; list from primitive first on, a line's both ends; the old ones to save
	xdef	afit,afit_back
P_Y	equ	12			; Object.Point.y / Line.first.y
P_Y2	equ	16			; Line.second.y
LINEPRIM equ	3
	section	.text,code
afit:
	movem.l	d2-d5/a2,-(sp)
	move.l	24(sp),a0		; base
	move.l	28(sp),d0		; first
	move.l	32(sp),a1		; save
	move.l	36(sp),d2		; mul
	move.l	40(sp),d3		; pivot
	move.l	44(sp),d4		; centre
	move.l	#128,d5
	bra.s	.next
.loop:
	move.w	d0,d1
	add.w	d1,d1
	add.w	d0,d1
	lsl.w	#3,d1			; * 24
	lea	(a0,d1.w),a2
	move.w	(a2),d0			; the next one's index
	move.w	P_Y(a2),d1
	move.w	d1,(a1)+
	sub.w	d3,d1
	muls	d2,d1
	add.l	d5,d1
	asr.l	#8,d1
	add.w	d4,d1
	move.w	d1,P_Y(a2)
	cmp.b	#LINEPRIM,4(a2)
	bne.s	.next
	move.w	P_Y2(a2),d1
	move.w	d1,(a1)+
	sub.w	d3,d1
	muls	d2,d1
	add.l	d5,d1
	asr.l	#8,d1
	add.w	d4,d1
	move.w	d1,P_Y2(a2)
.next:
	cmp.w	#-1,d0			; END_OF_LIST
	bne.s	.loop
	movem.l	(sp)+,d2-d5/a2
	rts

afit_back:
	move.l	a2,-(sp)
	move.l	8(sp),a0
	move.l	12(sp),d0
	move.l	16(sp),a1
	bra.s	.next
.loop:
	move.w	d0,d1
	add.w	d1,d1
	add.w	d0,d1
	lsl.w	#3,d1
	lea	(a0,d1.w),a2
	move.w	(a2),d0
	move.w	(a1)+,P_Y(a2)
	cmp.b	#LINEPRIM,4(a2)
	bne.s	.next
	move.w	(a1)+,P_Y2(a2)
.next:
	cmp.w	#-1,d0
	bne.s	.loop
	move.l	(sp)+,a2
	rts
