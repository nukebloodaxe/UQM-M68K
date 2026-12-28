	section .text,code
	xdef	kA,kB,kC,kD,kP
; void k(d, n8blocks)  regs preset by self
setup:	macro
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0
	move.l	52(sp),d0
	move.l	d0,cnt
	lea	smp,a1
	lea	smp+4096,a3
	moveq	#0,d1
	moveq	#0,d2
	moveq	#0,d4
	moveq	#0,d5
	moveq	#1,d3
	moveq	#1,d7
	move.w	#$3210,a5
	move.w	#$5678,a6
	endm
; A: today's best case, 4 scaled voices: a written pair + an added pair
kA:	setup
.l:	rept 32
	move.b	0(a1,d2.w),d6
	add.w	a5,d1
	addx.w	d3,d2
	add.b	0(a3,d5.w),d6
	add.w	a6,d4
	addx.w	d7,d5
	move.b	d6,(a0)+
	endr
	moveq	#0,d2
	moveq	#0,d5
	lea	-32(a0),a0
	rept 32
	move.b	0(a1,d2.w),d6
	add.w	a5,d1
	addx.w	d3,d2
	add.b	0(a3,d5.w),d6
	add.w	a6,d4
	addx.w	d7,d5
	add.b	d6,(a0)+
	endr
	moveq	#0,d2
	moveq	#0,d5
	lea	-32(a0),a0
	subq.l	#1,cnt
	bne	.l
	bra	out
; B: 4 table voices today
kB:	setup
	lea	smp,a2
	lea	smp,a4
	moveq	#0,d0
.l:	rept 32
	move.b	0(a1,d2.w),d0
	move.b	0(a2,d0.w),d6
	add.w	a5,d1
	addx.w	d3,d2
	move.b	0(a3,d5.w),d0
	add.b	0(a4,d0.w),d6
	add.w	a6,d4
	addx.w	d7,d5
	move.b	d6,(a0)+
	endr
	moveq	#0,d2
	moveq	#0,d5
	lea	-32(a0),a0
	rept 32
	move.b	0(a1,d2.w),d0
	move.b	0(a2,d0.w),d6
	add.w	a5,d1
	addx.w	d3,d2
	move.b	0(a3,d5.w),d0
	add.b	0(a4,d0.w),d6
	add.w	a6,d4
	addx.w	d7,d5
	add.b	d6,(a0)+
	endr
	moveq	#0,d2
	moveq	#0,d5
	lea	-32(a0),a0
	subq.l	#1,cnt
	bne	.l
	bra	out
; C: patched offsets, 4 scaled voices in one pass, 32 a block, the
; block's four pointer steps with their fractions
kC:	setup
	lea	smp+8192,a2
	lea	smp+12288,a4
.l:
.o	set	0
	rept 32
	move.b	.o(a1),d0
	add.b	.o+1(a2),d0
	add.b	.o+2(a3),d0
	add.b	.o+3(a4),d0
	move.b	d0,(a0)+
.o	set	.o+1
	endr
	add.w	a5,d1
	addx.l	d2,d2
	lea	0(a1,d2.w),a1
	add.w	a5,d4
	addx.l	d2,d2
	lea	0(a2,d2.w),a2
	add.w	a6,d1
	addx.l	d2,d2
	lea	0(a3,d2.w),a3
	add.w	a6,d4
	addx.l	d2,d2
	lea	0(a4,d2.w),a4
	moveq	#0,d2
	lea	smp,a1
	lea	-32(a0),a0
	subq.l	#1,cnt
	bne	.l
	bra	out
; D: the same, all four through a volume table
kD:	setup
	lea	smp+8192,a2
	lea	smp+12288,a4
	lea	smp,a5
	moveq	#0,d1
.l:
.o	set	0
	rept 32
	move.b	.o(a1),d1
	move.b	0(a5,d1.w),d0
	move.b	.o+1(a2),d1
	add.b	0(a5,d1.w),d0
	move.b	.o+2(a3),d1
	add.b	0(a5,d1.w),d0
	move.b	.o+3(a4),d1
	add.b	0(a5,d1.w),d0
	move.b	d0,(a0)+
.o	set	.o+1
	endr
	lea	-32(a0),a0
	subq.l	#1,cnt
	bne	.l
	bra	out
; P: patching one voice's 32 offsets
kP:	setup
	lea	patch,a4
.l:
.o	set	0
	rept 32
	move.w	d2,.o(a4)
	add.w	a5,d1
	addx.w	d3,d2
.o	set	.o+18
	endr
	moveq	#0,d2
	subq.l	#1,cnt
	bne	.l
out:	movem.l	(sp)+,d2-d7/a2-a6
	rts
	section .bss,bss
cnt:	ds.l	1
smp:	ds.b	20000
patch:	ds.b	1024
