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
; asnd.s - inner loops of the DMA-sound kernel (see asnd_dma.c)
; C ABI: args on the stack, d0-d1/a0-a1 scratch. All counts are bytes,
; multiples of 4 and > 0 (the C side guarantees it).
;
;   asnd_dmapos ()                      DMA frame counter (24 bits)
;   asnd_copy (dst, src, n)             music -> DMA ring (long aligned)
;   asnd_copyvol (dst, src, n, table)   the same through a volume table
;   asnd_zero (dst, n)
;   asnd_mix1 (dst, mus, fx, n)         music + one effect
;   asnd_mix2 (dst, mus, fx1, fx2, n)   music + two effects
;   asnd_mixz1 (dst, fx, n)             one effect, no music
;   asnd_mixz2 (dst, fx1, fx2, n)       two effects, no music
;   asnd_addsat (dst, fx, n)            a further effect, saturating
;
; Levels (tools/sndconv.py): music is signed, |m| <= 58; an effect is stored
; as s + 34 with |s| <= 34, so 0..68. Four samples are mixed by one long
; add: with the music moved to 70..186 (eor $80) no byte can carry into its
; neighbour for music + two effects, and the bias is taken off again
; without a borrow. mus may be dst (music already there).
;   asnd_dma_on (start, end, mode) / asnd_dma_off ()

	section	.text,code
	xdef	asnd_copyhalf
	xdef	asnd_dmapos,asnd_copy,asnd_copyvol,asnd_zero,asnd_addsat
	xdef	asnd_mix1,asnd_mix2,asnd_mixz1,asnd_mixz2
	xdef	asnd_dma_on,asnd_dma_off,asnd_spk_add,asnd_spk_fast

SNDCTL	equ	$ffff8901
SNDMODE	equ	$ffff8921

asnd_dmapos:
	lea	$ffff8907.w,a0
.r:	movep.l	0(a0),d0		; (start lo) cnt hi, mid, lo
	movep.l	0(a0),d1
	cmp.l	d0,d1
	bne.s	.r
	and.l	#$00ffffff,d0
	rts

; asnd_dma_on (start, end, mode): loop [start, end) for ever
asnd_dma_on:
	clr.b	SNDCTL.w
	move.l	4(sp),d0
	lea	$ffff8901.w,a0
	movep.l	d0,0(a0)		; 8901 <- 0 (off), 8903/05/07 <- start
	move.l	8(sp),d0
	lea	$ffff890d.w,a0
	movep.l	d0,0(a0)		; 890d (counter lo, read-only), 890f/11/13 <- end
	move.b	15(sp),SNDMODE.w
	move.b	#3,SNDCTL.w
	rts

asnd_dma_off:
	clr.b	SNDCTL.w
	rts

asnd_copy:
	move.l	4(sp),a1
	move.l	8(sp),a0
	move.l	12(sp),d0
	lsr.l	#2,d0
	moveq	#7,d1
	and.w	d0,d1
	lsr.w	#3,d0
	add.w	d1,d1
	neg.w	d1
	jmp	.e(pc,d1.w)
.l:	rept	8
	move.l	(a0)+,(a1)+
	endr
.e:	dbf	d0,.l
	rts

asnd_zero:
	move.l	4(sp),a1
	move.l	8(sp),d0
	lsr.l	#2,d0
	moveq	#7,d1
	and.w	d0,d1
	lsr.w	#3,d0
	add.w	d1,d1
	neg.w	d1
	jmp	.e(pc,d1.w)
.l:	rept	8
	clr.l	(a1)+
	endr
.e:	dbf	d0,.l
	rts

asnd_copyvol:
	move.l	a2,-(sp)
	move.l	8(sp),a1
	move.l	12(sp),a0
	move.l	16(sp),d1
	move.l	20(sp),a2
	lsr.l	#2,d1
	subq.w	#1,d1
	moveq	#0,d0
.l:	rept	4
	move.b	(a0)+,d0
	move.b	(a2,d0.w),(a1)+
	endr
	dbf	d1,.l
	move.l	(sp)+,a2
	rts

; (stage 92) asnd_copyhalf (dst, src, n): at half volume, the music under
; speech - what asnd_copyvol does with that table, four samples at a time:
; the long shifted, the bits from the next byte off, then bit 6 (the sign)
; copied into bit 7: + $40 (no carry leaves a byte), and bit 6 turned back.
; 16 cycles a sample instead of 28
asnd_copyhalf:
	movem.l	d2-d4,-(sp)
	move.l	16(sp),a1
	move.l	20(sp),a0
	move.l	24(sp),d1
	move.l	#$7f7f7f7f,d2
	move.l	#$40404040,d3
	lsr.l	#2,d1
	moveq	#3,d4
	and.w	d1,d4
	lsr.w	#2,d1
	mulu	#6*2,d4			; (a sample group: 6 words)
	neg.w	d4
	jmp	.e(pc,d4.w)
.l:	rept	4
	move.l	(a0)+,d0
	lsr.l	#1,d0
	and.l	d2,d0
	add.l	d3,d0
	eor.l	d3,d0
	move.l	d0,(a1)+
	endr
.e:	dbf	d1,.l
	movem.l	(sp)+,d2-d4
	rts

; loop skeleton: d1 = byte count; the body handles one long. First the
; (count/4) & 3 odd longs, then four a turn.
MIXLOOP	macro
	lsr.l	#2,d1
	moveq	#3,d0
	and.w	d1,d0
	lsr.w	#2,d1
	move.w	d0,d2
	beq.s	.m4\@
	subq.w	#1,d2
.m1\@:	\1
	dbf	d2,.m1\@
.m4\@:	subq.w	#1,d1
	bmi.w	.mx\@
.ml\@:	\1
	\1
	\1
	\1
	dbf	d1,.ml\@
.mx\@:
	endm

B1	macro				; music + one effect
	move.l	(a0)+,d0
	eor.l	d7,d0
	add.l	(a2)+,d0
	sub.l	d6,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm
B2	macro				; music + two effects
	move.l	(a0)+,d0
	eor.l	d7,d0
	sub.l	d6,d0
	add.l	(a2)+,d0
	add.l	(a3)+,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm
BZ1	macro				; one effect (d6: 128 - 34 a byte)
	move.l	(a2)+,d0
	add.l	d6,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm
BZ2	macro				; two effects (d6: 128 - 68 a byte)
	move.l	(a2)+,d0
	add.l	(a3)+,d0
	add.l	d6,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm

asnd_mix1:
	movem.l	d2/d6-d7/a2,-(sp)
	move.l	20(sp),a1		; dst
	move.l	24(sp),a0
	move.l	28(sp),a2
	move.l	32(sp),d1
	move.l	#$80808080,d7
	move.l	#$22222222,d6
	MIXLOOP	B1
	movem.l	(sp)+,d2/d6-d7/a2
	rts

asnd_mix2:
	movem.l	d2/d6-d7/a2-a3,-(sp)
	move.l	24(sp),a1
	move.l	28(sp),a0
	move.l	32(sp),a2
	move.l	36(sp),a3
	move.l	40(sp),d1
	move.l	#$80808080,d7
	move.l	#$44444444,d6
	MIXLOOP	B2
	movem.l	(sp)+,d2/d6-d7/a2-a3
	rts

asnd_mixz1:
	movem.l	d2/d6-d7/a2,-(sp)
	move.l	20(sp),a1
	move.l	24(sp),a2
	move.l	28(sp),d1
	move.l	#$80808080,d7
	move.l	#$5e5e5e5e,d6
	MIXLOOP	BZ1
	movem.l	(sp)+,d2/d6-d7/a2
	rts

asnd_mixz2:
	movem.l	d2/d6-d7/a2-a3,-(sp)
	move.l	24(sp),a1
	move.l	28(sp),a2
	move.l	32(sp),a3
	move.l	36(sp),d1
	move.l	#$80808080,d7
	move.l	#$3c3c3c3c,d6
	MIXLOOP	BZ2
	movem.l	(sp)+,d2/d6-d7/a2-a3
	rts

; a further effect, byte by byte with saturation: on overflow N is the
; wrong way round (N set = the true sum was above +127)
asnd_addsat:
	movem.l	d2-d3,-(sp)
	move.l	12(sp),a1
	move.l	16(sp),a0
	move.l	20(sp),d1
	lsr.l	#2,d1
	subq.w	#1,d1
	moveq	#-128,d2
	moveq	#34,d3
.l:	rept	4
	move.b	(a0)+,d0
	sub.b	d3,d0
	add.b	d0,(a1)+
	bvc.s	*+10
	smi	d0			; $ff: +127, $00: -128
	eor.b	d2,d0
	move.b	d0,-1(a1)
	endr
	dbf	d1,.l
	movem.l	(sp)+,d2-d3
	rts

; ---------------------------------------------------------------- stereo
; The DMA plays interleaved L R bytes. Music is stored that way; an effect
; is mono, one byte per frame, pre-doubled at load (2 * (s + 34), an even
; table offset) and expanded through its pan table: 69 words, (L, R) each
; as s' + 34 with |s'| <= 34, so the long-add bounds above still hold.
;   asnd_smix1 (dst, mus, fx, n, tab)              n = output bytes
;   asnd_smix2 (dst, mus, fx1, fx2, n, tab1, tab2)
;   asnd_saddsat (dst, fx, n, tab)                 a further effect
; An effect advances n/2 bytes. mus may be dst.
	xdef	asnd_smix1,asnd_smix2,asnd_saddsat

SB1	macro
	move.b	(a2)+,d3
	move.w	0(a4,d3.w),d4
	swap	d4
	move.b	(a2)+,d3
	move.w	0(a4,d3.w),d4
	move.l	(a0)+,d0
	eor.l	d7,d0
	add.l	d4,d0
	sub.l	d6,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm
SB2	macro
	move.b	(a2)+,d3
	move.w	0(a4,d3.w),d4
	swap	d4
	move.b	(a2)+,d3
	move.w	0(a4,d3.w),d4
	move.b	(a3)+,d3
	move.w	0(a5,d3.w),d5
	swap	d5
	move.b	(a3)+,d3
	move.w	0(a5,d3.w),d5
	move.l	(a0)+,d0
	eor.l	d7,d0
	sub.l	d6,d0
	add.l	d4,d0
	add.l	d5,d0
	eor.l	d7,d0
	move.l	d0,(a1)+
	endm

asnd_smix1:
	movem.l	d2-d4/d6-d7/a2/a4,-(sp)
	move.l	32(sp),a1
	move.l	36(sp),a0
	move.l	40(sp),a2
	move.l	44(sp),d1
	move.l	48(sp),a4
	moveq	#0,d3
	move.l	#$80808080,d7
	move.l	#$22222222,d6
	MIXLOOP	SB1
	movem.l	(sp)+,d2-d4/d6-d7/a2/a4
	rts

asnd_smix2:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	44(sp),a1
	move.l	48(sp),a0
	move.l	52(sp),a2
	move.l	56(sp),a3
	move.l	60(sp),d1
	move.l	64(sp),a4
	move.l	68(sp),a5
	moveq	#0,d3
	move.l	#$80808080,d7
	move.l	#$44444444,d6
	MIXLOOP	SB2
	movem.l	(sp)+,d2-d7/a2-a5
	rts

asnd_saddsat:
	movem.l	d2-d5/a2,-(sp)
	move.l	24(sp),a1
	move.l	28(sp),a0
	move.l	32(sp),d1
	move.l	36(sp),a2
	lsr.l	#1,d1
	subq.w	#1,d1
	moveq	#-128,d2
	moveq	#0,d3
	moveq	#34,d5
.l:	move.b	(a0)+,d3
	move.b	0(a2,d3.w),d0
	move.b	1(a2,d3.w),d4
	sub.b	d5,d0
	add.b	d0,(a1)+
	bvc.s	.r
	smi	d0
	eor.b	d2,d0
	move.b	d0,-1(a1)
.r:	sub.b	d5,d4
	add.b	d4,(a1)+
	bvc.s	.n
	smi	d4
	eor.b	d2,d4
	move.b	d4,-1(a1)
.n:	dbf	d1,.l
	movem.l	(sp)+,d2-d5/a2
	rts

; ------------------------------------------------------------ speech
; asnd_spk_add (d, s, n, rep, tab): n speech bytes s through the volume
; table tab (256 signed bytes, indexed by the unsigned byte) are added to
; the mix d with saturation, each to rep (1, 2 or 4) bytes of d: mono or
; stereo (L = R), and a speech pack at half the DMA rate (stage 16).
asnd_spk_add:
	movem.l	d2-d4/a2,-(sp)
	move.l	20(sp),a0
	move.l	24(sp),a1
	move.l	28(sp),d0
	move.l	32(sp),d1
	move.l	36(sp),a2
	subq.w	#1,d1
	moveq	#0,d2
	tst.l	d0
	ble.s	.x
.l:	move.b	(a1)+,d2
	move.b	(a2,d2.w),d4
	move.w	d1,d3
.r:	add.b	d4,(a0)+
	bvc.s	.ok
	tst.b	d4		; overflow: both had this sign
	smi	-1(a0)		; negative: $ff -> $80, positive: $00 -> $7f
	eori.b	#$7f,-1(a0)
.ok:	dbf	d3,.r
	subq.l	#1,d0
	bne.s	.l
.x:	movem.l	(sp)+,d2-d4/a2
	rts

; asnd_spk_fast (d, s, n, rep, tab): the same without saturation, for when
; the sum cannot leave a byte (music at its comm level + speech, no effect
; sounding: asnd_dma.c decides). rep 1 or 2; tab = 0: full volume (rep 1
; only). ~21 cycles a byte (mono, full volume) instead of ~80.
; (stage 95) speech at half the ring's rate, smoothed: of each sample's two
; bytes the first is the middle between the sample before and this one. Each
; twice the same (asnd_spk_fast) mirrors the voice at 6258 Hz - f: a fizz at
; 4.5 - 6.3 kHz 17 dB under it, crackle in a small loudspeaker. 66 cycles a
; sample, was 46 (1.6 % of the CPU).
; void asnd_spk_dbl (signed char *d, const signed char *s, long n,
;		const signed char *tab)   n samples, 2 n bytes, plain adds
	xdef	asnd_spk_dbl
SPKDBL	macro
	move.b	(a1)+,d2
	move.b	(a2,d2.w),d3
	move.b	d3,d0
	asr.b	#1,d0
	add.b	d0,d1
	add.b	d1,(a0)+
	add.b	d3,(a0)+
	move.b	d0,d1
	endm
asnd_spk_dbl:
	movem.l	d2-d5/a2,-(sp)
	move.l	24(sp),a0
	move.l	28(sp),a1
	move.l	32(sp),d4
	move.l	36(sp),a2
	move.b	spk_prev,d1		; half the sample before
	moveq	#0,d2
	moveq	#3,d5
	and.w	d4,d5
	lsr.l	#2,d4
	bra.s	.1e
.1:	SPKDBL
.1e:	dbf	d5,.1
	bra.s	.4e
.4:	rept	4
	SPKDBL
	endr
.4e:	dbf	d4,.4
	move.b	d1,spk_prev
	movem.l	(sp)+,d2-d5/a2
	rts

; (stage 95) the same for music at half the rate, on the bytes made (each
; sample twice): four samples at a time, 158 cycles for 8 bytes (3 %).
; Bytes' middles in one long: (a & b) + ((a ^ b) >> 1), signs turned over.
; void asnd_smooth (signed char *d, long n)   n a multiple of 8
	xdef	asnd_smooth
SMOOTH	macro
	movep.l	1(a0),d0		; the samples
	eor.l	d6,d0
	move.l	d0,d1
	move.b	d3,d1
	move.b	d0,d3
	ror.l	#8,d1			; and each one's before
	move.l	d0,d2
	and.l	d1,d0
	eor.l	d1,d2
	lsr.l	#1,d2
	and.l	d7,d2
	add.l	d2,d0
	eor.l	d6,d0
	movep.l	d0,0(a0)
	addq.l	#8,a0
	endm
asnd_smooth:
	movem.l	d2-d7,-(sp)
	move.l	28(sp),a0
	move.l	32(sp),d4
	lsr.l	#3,d4
	move.b	smo_prev,d3
	move.l	#$80808080,d6
	move.l	#$7f7f7f7f,d7
	moveq	#3,d5
	and.w	d4,d5
	lsr.l	#2,d4
	bra	.1e
.1:	SMOOTH
.1e:	dbf	d5,.1
	bra	.4e
.4:	rept	4
	SMOOTH
	endr
.4e:	dbf	d4,.4
	move.b	d3,smo_prev
	movem.l	(sp)+,d2-d7
	rts

	section	.bss,bss
spk_prev:	ds.b	1
smo_prev:	ds.b	1
	even
	section	.text,code

asnd_spk_fast:
	movem.l	d2-d3/a2,-(sp)
	move.l	16(sp),a0
	move.l	20(sp),a1
	move.l	24(sp),d0
	ble	.fx
	move.l	32(sp),d3
	move.l	d3,a2
	moveq	#0,d2
	moveq	#3,d1
	and.w	d0,d1			; singles first
	lsr.l	#2,d0			; then fours
	moveq	#2,d3
	cmp.l	28(sp),d3
	beq.s	.st
	move.l	a2,d3
	bne.s	.mt
	bra.s	.m1e
.m1:	move.b	(a1)+,d2
	add.b	d2,(a0)+
.m1e:	dbf	d1,.m1
	bra.s	.m4e
.m4:
	rept	4
	move.b	(a1)+,d2
	add.b	d2,(a0)+
	endr
.m4e:	dbf	d0,.m4
	bra.s	.fx
.mt:	bra.s	.t1e
.t1:	move.b	(a1)+,d2
	move.b	(a2,d2.w),d3
	add.b	d3,(a0)+
.t1e:	dbf	d1,.t1
	bra.s	.t4e
.t4:
	rept	4
	move.b	(a1)+,d2
	move.b	(a2,d2.w),d3
	add.b	d3,(a0)+
	endr
.t4e:	dbf	d0,.t4
	bra.s	.fx
.st:	bra.s	.s1e
.s1:	move.b	(a1)+,d2
	move.b	(a2,d2.w),d3
	add.b	d3,(a0)+
	add.b	d3,(a0)+
.s1e:	dbf	d1,.s1
	bra.s	.s4e
.s4:
	rept	4
	move.b	(a1)+,d2
	move.b	(a2,d2.w),d3
	add.b	d3,(a0)+
	add.b	d3,(a0)+
	endr
.s4e:	dbf	d0,.s4
.fx:	movem.l	(sp)+,d2-d3/a2
	rts
