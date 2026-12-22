;
; UQM-M68K - The Ur-Quan Masters for the Atari STE
; Copyright (C) 2026 Nuke Bloodaxe
; This program is free software; you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation; either version 2 of the License, or
; (at your option) any later version.
;
; modtest.s - (stage 73) the module mixer's CPU cost (port/src/atari/amod.s).
; Loads C:\TEST.MOD, mixes SECS seconds of it at RATE (HALF = 1: at half the
; rate, each sample written twice - amod_mixh) in 4 KB calls, as the music
; ring's poll would, and times that with the 200 Hz clock. First CAL: a
; loop of known cycles for 2 s - the share TOS's interrupts take.
; C:\RES.BIN: longs ticks for the mix, samples mixed, calibration loops,
; their ticks; C:\OUT.RAW: the first 20 s (signed 8-bit mono at RATE).
; Build: vasmm68k_mot -Ftos -m68000 -DRATE=12517 -DHALF=0 -DSECS=60
;        -I port/src/atari tools/modtest/modtest.s
	ifnd	RATE
RATE	equ	12517
	endc
	ifnd	HALF
HALF	equ	0
	endc
	ifnd	SECS
SECS	equ	60
	endc
CALL	equ	4096
OUTMAX	equ	20*RATE

	section	text
start:	clr.l	-(sp)
	move.w	#$20,-(sp)		; Super
	trap	#1
	addq.l	#6,sp
	; the file
	clr.w	-(sp)
	pea	fn_mod
	move.w	#$3d,-(sp)		; Fopen
	trap	#1
	addq.l	#8,sp
	tst.l	d0
	bmi	failed
	move.w	d0,fh
	pea	modbuf
	move.l	#MODMAX,-(sp)
	move.w	fh,-(sp)
	move.w	#$3f,-(sp)		; Fread
	trap	#1
	lea	12(sp),sp
	move.w	fh,-(sp)
	move.w	#$3e,-(sp)
	trap	#1
	addq.l	#4,sp
	; calibration: 2 s of a 20-cycle loop (subq.l 8, bne 10... + the
	; tick test) - expected loops = 2 * 8021247 / LOOPC
	move.l	$4ba.w,d1
.w0:	cmp.l	$4ba.w,d1
	beq.s	.w0
	move.l	$4ba.w,d1
	add.l	#400,d1
	moveq	#0,d5
.cal:	addq.l	#1,d5			; 8
	cmp.l	$4ba.w,d1		; 18 (abs.w: 4+8+... ) see LOOPC
	bhi.s	.cal			; 10
	move.l	d5,res+8
	move.l	#400,res+12
	; the song
	ifne	HALF
	pea	RATE/2+1		; (the replay at half the rate: 6258)
	else
	pea	RATE
	endc
	jsr	amod_rate
	addq.l	#4,sp
	pea	REGSIZE
	pea	region
	jsr	amod_region
	addq.l	#8,sp
	ifd	GAIN
	pea	GAIN			; (the song's gain from MODULES.PAK)
	jsr	amod_gain
	addq.l	#4,sp
	endc
	ifd	NOPRE			; (stage 77) no scaled copies
	st	am_nopre
	endc
	pea	modbuf
	jsr	amod_init
	addq.l	#4,sp
	tst.l	d0
	bmi	failed
	move.l	$4ba.w,d1
.w1:	cmp.l	$4ba.w,d1
	beq.s	.w1
	move.l	$4ba.w,t0
	lea	outbuf,a3
	move.l	#SECS*RATE,d7
.mix:	move.l	#CALL,d0
	cmp.l	d7,d0
	bls.s	.c1
	move.l	d7,d0
.c1:	sub.l	d0,d7
	add.l	d0,res+4
	move.l	a3,a0
	lea	outbuf+OUTMAX,a1	; past the kept 20 s: mix into the scratch
	cmp.l	a1,a0
	blo.s	.c2
	lea	scratch,a0
.c2:	move.l	d0,-(sp)
	move.l	a0,-(sp)
	ifne	HALF
	jsr	amod_mixh
	else
	jsr	amod_mix
	endc
	addq.l	#4,sp
	move.l	(sp)+,d0
	cmp.l	#outbuf+OUTMAX,a3
	bhs.s	.c3
	add.l	d0,a3
.c3:	ifd	PRESTEP			; (stage 86) the scaled copies made while
	move.l	#PRESTEP,-(sp)		; it plays, PRESTEP bytes a mix call
	jsr	amod_prestep
	addq.l	#4,sp
	endc
	tst.l	d7
	bne.s	.mix
	move.l	$4ba.w,d0
	sub.l	t0,d0
	move.l	d0,res
	; the results
	move.l	#res,a4
	move.l	#16,d4
	lea	fn_res,a5
	bsr	wfile
	move.l	#outbuf,a4
	move.l	a3,d4
	sub.l	#outbuf,d4
	lea	fn_out,a5
	bsr	wfile
quit:	clr.w	-(sp)
	trap	#1
failed:	move.l	#-1,res			; (the runner stops waiting)
	move.l	#res,a4
	move.l	#16,d4
	lea	fn_res,a5
	bsr	wfile
	bra	quit

; a5 = name, a4 = data, d4 = bytes
wfile:	clr.w	-(sp)
	move.l	a5,-(sp)
	move.w	#$3c,-(sp)		; Fcreate
	trap	#1
	addq.l	#8,sp
	move.w	d0,fh
	move.l	a4,-(sp)
	move.l	d4,-(sp)
	move.w	fh,-(sp)
	move.w	#$40,-(sp)		; Fwrite
	trap	#1
	lea	12(sp),sp
	move.w	fh,-(sp)
	move.w	#$3e,-(sp)
	trap	#1
	addq.l	#4,sp
	rts

	include	"amod.s"

	section	data
fn_mod:	dc.b	"C:",92,"TEST.MOD",0
fn_res:	dc.b	"C:",92,"RES.BIN",0
fn_out:	dc.b	"C:",92,"OUT.RAW",0
	even
MODMAX	equ	131072
REGSIZE	equ	262144
	section	bss
fh:	ds.w	1
t0:	ds.l	1
res:	ds.l	4
modbuf:	ds.b	MODMAX
region:	ds.b	REGSIZE
outbuf:	ds.b	OUTMAX
scratch:	ds.b	CALL
