; UQM-M68K - The Ur-Quan Masters for the Atari STE
; Copyright (C) 2026 Nuke Bloodaxe
; This program is free software; you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation; either version 2 of the License, or
; (at your option) any later version.
;
; sndtest.s - (stage 95) SNDTEST.PRG: DharkStar hears crackle on his STE.
; Fixed sounds in RAM, played by the DMA chip alone in a loop - no mixing,
; no interrupts - to tell the game's sound from the machine's, with and
; without disk reads. Next to UQM.PAK (key D reads it).

SPLEN	equ	25600			; speech.bin

	section	.text,code
start:	move.l	4(sp),a5
	move.l	$c(a5),d0		; text + data + bss + stack
	add.l	$14(a5),d0
	add.l	$1c(a5),d0
	add.l	#$1100,d0
	lea	stack,sp
	move.l	d0,-(sp)
	move.l	a5,-(sp)
	clr.w	-(sp)
	move.w	#$4a,-(sp)		; Mshrink
	trap	#1
	lea	12(sp),sp
	clr.l	-(sp)
	move.w	#$20,-(sp)		; Super
	trap	#1
	addq.l	#6,sp
	move.l	d0,oldssp
	move.b	$484.w,oldcon		; no key clicks (louder than all of it)
	bclr	#0,$484.w

	; the buffers: a tone of 28 samples (447 Hz), quiet and full
	lea	b_quiet,a0
	lea	b_loud,a1
	moveq	#100-1,d7
.t:	lea	sine,a2
	moveq	#28-1,d6
.t1:	move.b	(a2)+,d0
	move.b	d0,(a1)+
	asr.b	#2,d0
	move.b	d0,(a0)+
	dbf	d6,.t1
	dbf	d7,.t
	; the speech: each sample twice; smoothed; smoothed at half level
	lea	speech,a0
	lea	b_raw,a1
	lea	b_smo,a2
	lea	b_half,a3
	move.w	#SPLEN-1,d7
	moveq	#0,d1
.s:	move.b	(a0)+,d0
	move.b	d0,(a1)+
	move.b	d0,(a1)+
	ext.w	d0
	move.w	d0,d2
	add.w	d1,d2
	asr.w	#1,d2
	move.w	d0,d1
	move.b	d2,(a2)+
	move.b	d0,(a2)+
	asr.w	#1,d2
	move.b	d2,(a3)+
	asr.w	#1,d0
	move.b	d0,(a3)+
	dbf	d7,.s

	clr.w	-(sp)			; UQM.PAK, for D
	pea	pakname
	move.w	#$3d,-(sp)		; Fopen
	trap	#1
	addq.l	#8,sp
	move.w	d0,pak
	pea	menu
	bsr	say
	moveq	#0,d0
	bsr	play

loop:	tst.b	reading
	beq.s	.key
	move.w	pak,d3
	bmi.s	.key
	pea	diskbuf			; 32 KB more of UQM.PAK
	move.l	#32768,-(sp)
	move.w	d3,-(sp)
	move.w	#$3f,-(sp)		; Fread
	trap	#1
	lea	12(sp),sp
	cmp.l	#32768,d0
	beq.s	.key
	clr.w	-(sp)			; its end (or an error): from the start
	move.w	d3,-(sp)
	clr.l	-(sp)
	move.w	#$42,-(sp)		; Fseek
	trap	#1
	lea	10(sp),sp
.key:	move.w	#$b,-(sp)		; Cconis
	trap	#1
	addq.l	#2,sp
	tst.w	d0
	beq	loop
	move.w	#8,-(sp)		; Cnecin
	trap	#1
	addq.l	#2,sp
	and.w	#$ff,d0
	cmp.b	#27,d0
	beq	quit
	cmp.b	#'1',d0
	blo.s	.n1
	cmp.b	#'6',d0
	bhi.s	.n1
	sub.b	#'1',d0
	bsr	play
	bra	loop
.n1:	or.b	#$20,d0
	cmp.b	#'d',d0
	bne.s	.n2
	not.b	reading
	bsr	status
	bra	loop
.n2:	cmp.b	#'v',d0
	bne	loop
	not.b	low
	move.w	#$4c0|40,d1		; master volume 0 dB
	tst.b	low
	beq.s	.v
	move.w	#$4c0|34,d1		; -12 dB
.v:	bsr	mw
	bsr	status
	bra	loop

quit:	clr.b	$ffff8901.w
	move.b	oldcon,$484.w
	move.w	#$4c0|40,d1
	bsr	mw
	move.l	oldssp,-(sp)
	move.l	sp,a0
	move.l	a0,usp			; (back to user mode on this stack)
	subq.l	#2,sp
	move.w	#$20,(sp)
	move.l	sp,a0
	move.l	a0,usp
	trap	#1
	addq.l	#6,sp
	clr.w	-(sp)
	trap	#1

; sound d0 = 0..5, looped
play:	and.w	#7,d0
	move.w	d0,cur
	lsl.w	#3,d0
	lea	sounds(pc),a0
	add.w	d0,a0
	clr.b	$ffff8901.w
	move.l	(a0)+,d0
	move.l	d0,d1
	add.l	(a0),d1
	lea	$ffff8901.w,a1
	movep.l	d0,0(a1)		; off, start
	lea	$ffff890d.w,a1
	movep.l	d1,0(a1)		; end
	move.b	#$81,$ffff8921.w	; mono, 12517 Hz
	move.b	#3,$ffff8901.w
; which sound, disk, volume: one line
status:	pea	t_line
	bsr	say
	move.w	cur,d0
	lsl.w	#2,d0
	lea	names(pc),a0
	move.l	(a0,d0.w),-(sp)
	bsr	say
	lea	t_nodisk,a0
	tst.b	reading
	beq.s	.d
	lea	t_disk,a0
	tst.w	pak
	bpl.s	.d
	lea	t_nopak,a0
.d:	move.l	a0,-(sp)
	bsr	say
	lea	t_full,a0
	tst.b	low
	beq.s	.v
	lea	t_low,a0
.v:	move.l	a0,-(sp)
	bsr	say
	rts

; say (text): callee pops it
say:	move.l	4(sp),-(sp)
	move.w	#9,-(sp)		; Cconws
	trap	#1
	addq.l	#6,sp
	move.l	(sp)+,(sp)
	rts

; d1 to the LMC1992
mw:	move.w	#20000,d0
.w:	cmp.w	#$7ff,$ffff8924.w
	dbeq	d0,.w
	move.w	#$7ff,$ffff8924.w
	move.w	d1,$ffff8922.w
	rts

	even
sounds:	dc.l	b_zero,2800
	dc.l	b_quiet,2800
	dc.l	b_loud,2800
	dc.l	b_raw,2*SPLEN
	dc.l	b_smo,2*SPLEN
	dc.l	b_half,2*SPLEN
names:	dc.l	n0,n1,n2,n3,n4,n5

	section	.data,data
sine:	dc.b	0,28,54,78,98,113,122,125,122,113,98,78,54,28
	dc.b	0,-28,-54,-78,-98,-113,-122,-125,-122,-113,-98,-78,-54,-28
pakname: dc.b	'UQM.PAK',0
menu:	dc.b	27,'E',27,'f'
	dc.b	'UQM-M68K sound test (stage 95)',13,10,10
	dc.b	' 1 silence (the DMA sound running)',13,10
	dc.b	' 2 a quiet tone',13,10
	dc.b	' 3 a loud tone',13,10
	dc.b	' 4 speech, as up to stage 94',13,10
	dc.b	' 5 speech, as from stage 95',13,10
	dc.b	' 6 the same, half as loud',13,10,10
	dc.b	' D disk reads on / off',13,10
	dc.b	' V volume: full / 12 dB less',13,10
	dc.b	' Esc quit',13,10,10
	dc.b	'Which of them crackle? Does D or V',13,10
	dc.b	'change it?',13,10,0
t_line:	dc.b	27,'Y',32+18,32,27,'K',0
n0:	dc.b	'1 silence',0
n1:	dc.b	'2 quiet tone',0
n2:	dc.b	'3 loud tone',0
n3:	dc.b	'4 speech, old',0
n4:	dc.b	'5 speech, new',0
n5:	dc.b	'6 speech, half',0
t_disk:	dc.b	', disk READS',0
t_nodisk: dc.b	', no disk',0
t_nopak: dc.b	', no UQM.PAK!',0
t_full:	dc.b	', full vol.',0
t_low:	dc.b	', -12 dB',0
	even
speech:	incbin	"speech.bin"
	even

	section	.bss,bss
	even
oldssp:	ds.l	1
pak:	ds.w	1
cur:	ds.w	1
reading: ds.b	1
oldcon:	ds.b	1
low:	ds.b	1
	even
b_zero:	ds.b	2800
b_quiet: ds.b	2800
b_loud:	ds.b	2800
b_raw:	ds.b	2*SPLEN
b_smo:	ds.b	2*SPLEN
b_half:	ds.b	2*SPLEN
diskbuf: ds.b	32768
	ds.b	4096
stack:	ds.l	1
