;
; UQM-M68K - The Ur-Quan Masters for the Atari STE
; Copyright (C) 2026 Nuke Bloodaxe
; This program is free software; you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation; either version 2 of the License, or
; (at your option) any later version.
;
; amod.s - (stage 73) ProTracker MOD replay and a mono mixer for the music
; ring. The replay (mod_init .. mod_ticks) is Iron Seed's kernel/mod.s
; (IronSeed-M68K, Nuke Bloodaxe; a line-by-line port of its
; tools/modref.py), taken as it is but for: no stream (mod_stop), the
; tick table amod_ticktab (amod_rate), the allocator (mod_alloc: a region
; the caller gives, amod_region). The mixer (amod_mix) is new: mono,
; voice-major like Iron Seed's snd_voice (16.16 steps by add/addx, an
; unrolled Duff's device, the first voice written and the rest added),
; into signed bytes with the port's music headroom (|m| <= 58: four voices
; at most +-14 each, amod_vtab).
;
; C calls (registers saved as gcc wants: d2-d7/a2-a6):
;   long amod_region (void *base, long size)       allocator's region
;   long amod_init (const void *mod)                0 ok, -1 not supported
;   void amod_rate (long rate)                      12517 or 6258
;   void amod_mix (signed char *d, long n)          n samples (mod_on: else 0)
;   void amod_mixh (signed char *d, long n)         n samples at half the
;                                                   rate, each written twice
;                                                   (n even)
;   void amod_stop (void)
;   void amod_gain (long g)                         the song's gain, 8.8

	section	.text,code
SMP_ADDR	equ	0	; l  mixing copy (data up to the loop end + padding)
SMP_LEN		equ	4	; l
SMP_LS		equ	8	; l
SMP_LL		equ	12	; l  0 = not looped
SMP_VOL		equ	16	; w
SMP_PRE		equ	20	; l  (stage 77) the copy scaled for SMP_VOL, 0 = none
SMP_PP		equ	24	; l  (stage 86) the scaled copy not finished yet, 0 = none
SMP_PD		equ	28	; l  its bytes done,
SMP_PN		equ	32	; l  of so many (its pad then)
SMP_SIZE	equ	36

CH_SMP		equ	0	; l  -> sample entry, 0 = none
CH_POS		equ	4	; l
CH_PERIOD	equ	8	; w
CH_OUTPER	equ	10	; w
CH_VOL		equ	12	; w
CH_FRAC		equ	14	; w
CH_PTARGET	equ	16	; w
CH_PSPEED	equ	18	; w
CH_VIBPOS	equ	20	; w
CH_VIBSPD	equ	22	; w
CH_VIBDEP	equ	24	; w
CH_EFF		equ	26	; w
CH_PRM		equ	28	; w
CH_OFFSET	equ	30	; w
CH_NSMP		equ	32	; w
CH_NPER		equ	34	; w
CH_DELAY	equ	36	; w
CH_ON		equ	38	; b
CH_SIDE		equ	39	; b
CH_SIZE		equ	40

MOD_PAD		equ	2600	; > longest run of sample bytes one mixing chunk can read

	section	.text,code
; ---------------------------------------------------------------
mod_init:
	movem.l	d3-d7/a3-a5,-(sp)
	clr.w	mod_on
	clr.w	am_pend
	clr.l	mod_zpad
	move.l	a0,a5			; file
	move.l	1080(a5),d0		; signature
	moveq	#4,d1
	cmp.l	#'M.K.',d0
	beq.s	.fmt
	cmp.l	#'M!K!',d0
	beq.s	.fmt
	cmp.l	#'FLT4',d0
	beq.s	.fmt
	moveq	#6,d1
	cmp.l	#'6CHN',d0
	beq.s	.fmt
	moveq	#8,d1
	cmp.l	#'8CHN',d0
	bne	.err
.fmt:	move.w	d1,mod_ch
	move.w	d1,d0
	lsl.w	#8,d0
	move.w	d0,mod_patsize		; 64 rows * ch * 4 bytes
	moveq	#0,d0
	move.b	950(a5),d0
	move.w	d0,mod_npos
	lea	952(a5),a0
	move.l	a0,mod_order
	moveq	#0,d2			; highest pattern number in all 128 entries
	moveq	#128-1,d1
.hp:	move.b	(a0)+,d0
	cmp.b	d2,d0
	bls.s	.nh
	move.b	d0,d2
.nh:	dbf	d1,.hp
	and.l	#$ff,d2
	addq.w	#1,d2
	lea	1084(a5),a0
	move.l	a0,mod_pat
	mulu	mod_patsize,d2
	add.l	d2,a0
	move.l	a0,mod_src		; first sample's data in the file
	lea	mod_smp,a3
	lea	20(a5),a4		; sample headers, 30 bytes each
	moveq	#31-1,d7
.smp:	moveq	#0,d3
	move.w	22(a4),d3
	add.l	d3,d3			; length in bytes
	moveq	#0,d4
	move.b	25(a4),d4		; volume
	cmp.w	#64,d4
	bls.s	.v
	moveq	#64,d4
.v:	move.w	d4,SMP_VOL(a3)
	moveq	#0,d5
	move.w	26(a4),d5
	add.l	d5,d5			; loop start
	moveq	#0,d6
	move.w	28(a4),d6
	add.l	d6,d6			; loop length
	cmp.l	#2,d6
	bhi.s	.lp
	moveq	#0,d6
.lp:	move.l	d5,d0			; ls + ll > len: clamp ll
	add.l	d6,d0
	cmp.l	d3,d0
	bls.s	.lok
	move.l	d3,d6
	sub.l	d5,d6
	bpl.s	.lok
	moveq	#0,d6
.lok:	move.l	d3,SMP_LEN(a3)
	move.l	d5,SMP_LS(a3)
	move.l	d6,SMP_LL(a3)
	move.l	d3,d4			; bytes taken from the file: all, or up to the loop end
	tst.l	d6
	beq.s	.nl
	move.l	d5,d4
	add.l	d6,d4
.nl:	clr.l	SMP_PRE(a3)
	clr.l	SMP_PP(a3)
	tst.l	d4
	bne.s	.ne
	; (stage 77) an empty sample: the one zero pad they all share (it
	; never plays: a trigger needs a length) - before, 2.6 KB each
	move.l	mod_zpad,d0
	bne.s	.zp
	move.l	#MOD_PAD,d0
	bsr	mod_alloc
	bcs	.err
	move.l	a0,mod_zpad
	move.w	#MOD_PAD-1,d1
.zz:	clr.b	(a0)+
	dbf	d1,.zz
	move.l	mod_zpad,d0
.zp:	move.l	d0,SMP_ADDR(a3)
	bra	.next
.ne:	move.l	d4,d0
	add.l	#MOD_PAD,d0
	bsr	mod_alloc
	bcs	.err
	move.l	a0,SMP_ADDR(a3)
	move.l	mod_src,a1
	move.l	a0,a2
	move.l	d4,d1
	bsr	mod_copy		; (stage 77: by longs)
	bsr	mod_pad			; (stage 77: zeros, or the loop again)
	; (stage 77) the copy scaled for the sample's own volume: a voice at
	; that volume (86 % of what MODULES.PAK's tunes play) mixes it with
	; no volume-table look-up (am_chunk). The same bytes as the table's.
.pre:	tst.b	am_nopre
	bne.s	.next
	move.l	d4,d0
	add.l	#MOD_PAD,d0
	bsr	mod_alloc
	bcs.s	.next			; (no room: this one the raw way)
	; (stage 86) its place only: amod_prestep makes it a part at a time
	; while the tune plays already - until then its voices go through
	; the volume table (all of them here were ~0.25 s of a start)
	move.l	a0,SMP_PP(a3)
	clr.l	SMP_PD(a3)
	move.l	d4,SMP_PN(a3)
	addq.w	#1,am_pend
.next:	add.l	d3,mod_src		; next sample in the file
	lea	SMP_SIZE(a3),a3
	lea	30(a4),a4
	dbf	d7,.smp
	bsr	mod_reset
	movem.l	(sp)+,d3-d7/a3-a5
	and.b	#$fe,ccr
	rts
.err:	movem.l	(sp)+,d3-d7/a3-a5
	or.b	#1,ccr
	rts

mod_reset:
	lea	mod_chans,a0
	move.w	#8*CH_SIZE/2-1,d0
.c:	clr.w	(a0)+
	dbf	d0,.c
	lea	mod_chans,a0		; sides L R R L L R R L
	lea	mod_sides,a1
	moveq	#8-1,d0
.s:	move.b	(a1)+,CH_SIDE(a0)
	lea	CH_SIZE(a0),a0
	dbf	d0,.s
	move.w	#6,mod_speed
	move.w	#125,mod_bpm
	clr.w	mod_tickn
	clr.w	mod_row
	clr.w	mod_pos
	move.w	#-1,mod_jump
	move.w	#-1,mod_brk
	clr.l	mod_tickacc
	clr.w	mod_tickleft
	rts

mod_start:
	move.w	#1,mod_on
	rts
mod_stop:
	clr.w	mod_on
	rts

; ---------------------------------------------------------------
; trigger: a3 = channel, d0.l = offset. trashes d0-d2/a0
mod_trigger:
	move.l	d0,CH_POS(a3)
	clr.w	CH_FRAC(a3)
	clr.b	CH_ON(a3)
	move.l	CH_SMP(a3),d1
	beq.s	.x
	move.l	d1,a0
	move.l	SMP_LEN(a0),d1
	beq.s	.x
	cmp.l	d1,d0
	bhs.s	.x
	st	CH_ON(a3)
	move.l	SMP_LL(a0),d1		; looped and started past the loop end: wrap into the loop
	beq.s	.x
	move.l	SMP_LS(a0),d2
	add.l	d1,d2
	cmp.l	d2,d0
	blo.s	.x
	sub.l	SMP_LS(a0),d0		; ls + (off - ls) mod ll
	divu	d1,d0			; (offsets and loops are < 64 KB)
	clr.w	d0
	swap	d0
	add.l	SMP_LS(a0),d0
	move.l	d0,CH_POS(a3)
.x:	rts

; apply_note: a3 = channel, d4 = smp, d5 = per, d6 = eff, d7 = prm (all words)
mod_apply_note:
	tst.w	d4
	beq.s	.nos
	cmp.w	#31,d4
	bhi.s	.nos
	move.w	d4,d0
	subq.w	#1,d0
	mulu	#SMP_SIZE,d0
	lea	mod_smp,a0
	add.l	d0,a0
	move.l	a0,CH_SMP(a3)
	move.w	SMP_VOL(a0),CH_VOL(a3)
.nos:	cmp.w	#3,d6
	beq.s	.porta
	cmp.w	#5,d6
	bne.s	.notp
.porta:	tst.w	d5
	beq.s	.pt2
	move.w	d5,CH_PTARGET(a3)
.pt2:	cmp.w	#3,d6
	bne.s	.vib
	tst.w	d7
	beq.s	.vib
	move.w	d7,CH_PSPEED(a3)
	bra.s	.vib
.notp:	tst.w	d5
	beq.s	.vib
	move.w	d5,CH_PERIOD(a3)
	clr.w	CH_VIBPOS(a3)
	moveq	#0,d0
	cmp.w	#9,d6
	bne.s	.trig
	tst.w	d7
	beq.s	.off
	move.w	d7,d0
	lsl.w	#8,d0
	move.w	d0,CH_OFFSET(a3)
.off:	moveq	#0,d0
	move.w	CH_OFFSET(a3),d0
.trig:	bsr	mod_trigger
.vib:	cmp.w	#4,d6
	bne.s	.x
	move.w	d7,d0
	lsr.w	#4,d0
	beq.s	.vd
	move.w	d0,CH_VIBSPD(a3)
.vd:	move.w	d7,d0
	and.w	#15,d0
	beq.s	.x
	move.w	d0,CH_VIBDEP(a3)
.x:	rts

; ---------------------------------------------------------------
mod_tick:
	tst.w	mod_tickn
	bne.s	.t
	bsr	mod_row_
	bra.s	.adv
.t:	bsr	mod_ticks
.adv:	addq.w	#1,mod_tickn
	move.w	mod_tickn,d0
	cmp.w	mod_speed,d0
	blo	.len
	clr.w	mod_tickn
	tst.w	mod_brk
	bpl.s	.jb
	tst.w	mod_jump
	bpl.s	.jb
	addq.w	#1,mod_row
	cmp.w	#64,mod_row
	blo.s	.wrap
	clr.w	mod_row
	addq.w	#1,mod_pos
	bra.s	.wrap
.jb:	move.w	mod_jump,d0
	bpl.s	.j1
	move.w	mod_pos,d0
	addq.w	#1,d0
.j1:	move.w	d0,mod_pos
	move.w	mod_brk,d0
	bpl.s	.b1
	moveq	#0,d0
.b1:	move.w	d0,mod_row
	move.w	#-1,mod_brk
	move.w	#-1,mod_jump
.wrap:	move.w	mod_pos,d0
	cmp.w	mod_npos,d0
	blo.s	.r64
	clr.w	mod_pos
.r64:	cmp.w	#64,mod_row
	blo.s	.len
	clr.w	mod_row
.len:	move.w	mod_bpm,d0		; tick length (16.16, fraction carried)
	lsl.w	#2,d0
	move.l	amod_ticktab,a0
	move.l	0(a0,d0.w),d0
	add.l	mod_tickacc,d0
	move.l	d0,d1
	swap	d1
	move.w	d1,mod_tickleft
	and.l	#$ffff,d0
	move.l	d0,mod_tickacc
	rts

; tick 0: read the row
mod_row_:
	move.l	mod_order,a0
	move.w	mod_pos,d0
	moveq	#0,d1
	move.b	0(a0,d0.w),d1		; pattern
	mulu	mod_patsize,d1
	move.l	mod_pat,a4
	add.l	d1,a4
	move.w	mod_row,d1
	mulu	mod_ch,d1
	lsl.l	#2,d1
	add.l	d1,a4			; first cell of the row
	lea	mod_chans,a3
	move.w	mod_ch,d2
	subq.w	#1,d2
	move.w	d2,mod_cnt
.ch:	moveq	#0,d4			; smp
	moveq	#0,d5			; per
	moveq	#0,d6			; eff
	moveq	#0,d7			; prm
	move.b	(a4),d4
	and.b	#$f0,d4
	move.b	2(a4),d0
	lsr.b	#4,d0
	or.b	d0,d4
	move.b	(a4),d5
	and.w	#15,d5
	lsl.w	#8,d5
	move.b	1(a4),d5
	move.b	2(a4),d6
	and.w	#15,d6
	move.b	3(a4),d7
	addq.l	#4,a4
	move.w	d6,CH_EFF(a3)
	move.w	d7,CH_PRM(a3)
	cmp.w	#$e,d6			; EDx with x > 0: delay the whole note
	bne.s	.nd
	move.w	d7,d0
	and.w	#$f0,d0
	cmp.w	#$d0,d0
	bne.s	.nd
	move.w	d7,d0
	and.w	#15,d0
	beq.s	.nd
	move.w	d4,CH_NSMP(a3)
	move.w	d5,CH_NPER(a3)
	move.w	d0,CH_DELAY(a3)
	bra	.nextc
.nd:	bsr	mod_apply_note
	; tick-0 effects
	cmp.w	#$c,d6
	bne.s	.e1
	move.w	d7,d0
	cmp.w	#64,d0
	bls.s	.c1
	moveq	#64,d0
.c1:	move.w	d0,CH_VOL(a3)
	bra	.eend
.e1:	cmp.w	#$f,d6
	bne.s	.e2
	tst.w	d7
	beq	.eend
	cmp.w	#32,d7
	bhs.s	.bpm
	move.w	d7,mod_speed
	bra	.eend
.bpm:	move.w	d7,mod_bpm
	bra	.eend
.e2:	cmp.w	#$d,d6
	bne.s	.e3
	move.w	d7,d0
	lsr.w	#4,d0
	mulu	#10,d0
	move.w	d7,d1
	and.w	#15,d1
	add.w	d1,d0
	move.w	d0,mod_brk
	bra	.eend
.e3:	cmp.w	#$b,d6
	bne.s	.e4
	move.w	d7,mod_jump
	bra	.eend
.e4:	cmp.w	#8,d6
	bne.s	.e5
	cmp.w	#$a4,d7		; DMP's 8xx (Phase 6o, modref.py): 00 left, 40 centre,
	beq.s	.pc			; 80 right, A4 surround = centre; above 80 = right
	cmp.w	#64,d7
	beq.s	.pc
	shi	CH_SIDE(a3)		; the nearer side: $ff = right
	and.b	#1,CH_SIDE(a3)
	bra	.eend
.pc:	move.l	a3,d0			; centre: the channel's own side (L R R L)
	sub.l	#mod_chans,d0
	divu	#CH_SIZE,d0
	and.w	#7,d0
	lea	mod_sides,a0
	move.b	0(a0,d0.w),CH_SIDE(a3)
	bra	.eend
.e5:	cmp.w	#$e,d6
	bne	.eend
	move.w	d7,d0
	lsr.w	#4,d0			; x
	move.w	d7,d1
	and.w	#15,d1			; y
	cmp.w	#1,d0
	bne.s	.e52
	move.w	CH_PERIOD(a3),d2
	sub.w	d1,d2
	cmp.w	#113,d2
	bge.s	.e51
	moveq	#113,d2
.e51:	move.w	d2,CH_PERIOD(a3)
	bra.s	.eend
.e52:	cmp.w	#2,d0
	bne.s	.e5a
	move.w	CH_PERIOD(a3),d2
	add.w	d1,d2
	cmp.w	#856,d2
	ble.s	.e53
	move.w	#856,d2
.e53:	move.w	d2,CH_PERIOD(a3)
	bra.s	.eend
.e5a:	cmp.w	#$a,d0
	bne.s	.e5b
	add.w	d1,CH_VOL(a3)
	cmp.w	#64,CH_VOL(a3)
	bls.s	.eend
	move.w	#64,CH_VOL(a3)
	bra.s	.eend
.e5b:	cmp.w	#$b,d0
	bne.s	.e5c
	sub.w	d1,CH_VOL(a3)
	bpl.s	.eend
	clr.w	CH_VOL(a3)
	bra.s	.eend
.e5c:	cmp.w	#$c,d0
	bne.s	.eend
	tst.w	d1
	bne.s	.eend
	clr.w	CH_VOL(a3)
.eend:	move.w	CH_PERIOD(a3),CH_OUTPER(a3)
.nextc:	lea	CH_SIZE(a3),a3
	subq.w	#1,mod_cnt
	bpl	.ch
	rts

; ticks 1..speed-1
mod_ticks:
	lea	mod_chans,a3
	move.w	mod_ch,d0
	subq.w	#1,d0
	move.w	d0,mod_cnt
.ch:	move.w	CH_EFF(a3),d6
	move.w	CH_PRM(a3),d7
	move.w	d7,d4
	lsr.w	#4,d4			; x
	move.w	d7,d5
	and.w	#15,d5			; y
	move.w	CH_PERIOD(a3),CH_OUTPER(a3)
	tst.w	d6
	bne.s	.n0
	tst.w	d7
	beq	.vibt
	moveq	#0,d0			; arpeggio: tick % 3
	move.w	mod_tickn,d0
	divu	#3,d0
	swap	d0
	tst.w	d0
	beq	.vibt
	move.w	d4,d1
	cmp.w	#1,d0
	beq.s	.ar1
	move.w	d5,d1
.ar1:	lea	mod_periods,a0		; find the period in the table
	moveq	#0,d2
	move.w	CH_PERIOD(a3),d0
.ar2:	cmp.w	(a0)+,d0
	beq.s	.ar3
	addq.w	#1,d2
	cmp.w	#36,d2
	bne.s	.ar2
	bra	.vibt			; not a table note: no arpeggio
.ar3:	add.w	d1,d2
	cmp.w	#35,d2
	bls.s	.ar4
	moveq	#35,d2
.ar4:	add.w	d2,d2
	lea	mod_periods,a0
	move.w	0(a0,d2.w),CH_OUTPER(a3)
	bra	.vibt
.n0:	cmp.w	#1,d6
	bne.s	.n1
	move.w	CH_PERIOD(a3),d0
	sub.w	d7,d0
	cmp.w	#113,d0
	bge.s	.s1
	moveq	#113,d0
.s1:	move.w	d0,CH_PERIOD(a3)
	move.w	d0,CH_OUTPER(a3)
	bra	.vibt
.n1:	cmp.w	#2,d6
	bne.s	.n2
	move.w	CH_PERIOD(a3),d0
	add.w	d7,d0
	cmp.w	#856,d0
	ble.s	.s2
	move.w	#856,d0
.s2:	move.w	d0,CH_PERIOD(a3)
	move.w	d0,CH_OUTPER(a3)
	bra.s	.vibt
.n2:	cmp.w	#3,d6
	beq.s	.tp
	cmp.w	#5,d6
	bne.s	.vibt
.tp:	move.w	CH_PTARGET(a3),d1
	beq.s	.tp3
	move.w	CH_PERIOD(a3),d0
	cmp.w	d1,d0
	bge.s	.tpdn
	add.w	CH_PSPEED(a3),d0	; up to the target
	cmp.w	d1,d0
	ble.s	.tp2
	move.w	d1,d0
	bra.s	.tp2
.tpdn:	beq.s	.tp3
	sub.w	CH_PSPEED(a3),d0
	cmp.w	d1,d0
	bge.s	.tp2
	move.w	d1,d0
.tp2:	move.w	d0,CH_PERIOD(a3)
.tp3:	move.w	CH_PERIOD(a3),CH_OUTPER(a3)
.vibt:	cmp.w	#4,d6
	beq.s	.vb
	cmp.w	#6,d6
	bne.s	.vs
.vb:	move.w	CH_VIBPOS(a3),d0
	move.w	d0,d1
	and.w	#31,d1
	lea	mod_sine,a0
	moveq	#0,d2
	move.b	0(a0,d1.w),d2
	mulu	CH_VIBDEP(a3),d2
	lsr.l	#7,d2
	btst	#5,d0
	beq.s	.vp
	neg.w	d2
.vp:	add.w	CH_PERIOD(a3),d2
	move.w	d2,CH_OUTPER(a3)
	add.w	CH_VIBSPD(a3),d0
	and.w	#63,d0
	move.w	d0,CH_VIBPOS(a3)
.vs:	cmp.w	#5,d6			; volume slide for 5, 6, A
	beq.s	.vsl
	cmp.w	#6,d6
	beq.s	.vsl
	cmp.w	#$a,d6
	bne.s	.ee
.vsl:	tst.w	d4
	beq.s	.vdn
	add.w	d4,CH_VOL(a3)
	cmp.w	#64,CH_VOL(a3)
	bls.s	.ee
	move.w	#64,CH_VOL(a3)
	bra.s	.ee
.vdn:	sub.w	d5,CH_VOL(a3)
	bpl.s	.ee
	clr.w	CH_VOL(a3)
.ee:	cmp.w	#$e,d6
	bne	.nextc
	cmp.w	#9,d4
	bne.s	.ec
	tst.w	d5
	beq	.nextc
	moveq	#0,d0
	move.w	mod_tickn,d0
	divu	d5,d0
	swap	d0
	tst.w	d0
	bne	.nextc
	moveq	#0,d0
	bsr	mod_trigger
	bra	.nextc
.ec:	cmp.w	#$c,d4
	bne.s	.ed
	cmp.w	mod_tickn,d5
	bne	.nextc
	clr.w	CH_VOL(a3)
	bra	.nextc
.ed:	cmp.w	#$d,d4
	bne.s	.nextc
	move.w	mod_tickn,d0
	cmp.w	CH_DELAY(a3),d0
	bne.s	.nextc
	move.w	CH_NSMP(a3),d4
	move.w	CH_NPER(a3),d5
	moveq	#0,d6
	moveq	#0,d7
	bsr	mod_apply_note
	move.w	CH_PERIOD(a3),CH_OUTPER(a3)
.nextc:	lea	CH_SIZE(a3),a3
	subq.w	#1,mod_cnt
	bpl	.ch
	rts

	section	.data,data
mod_sides:	dc.b	0,1,1,0,0,1,1,0
mod_sine:	dc.b	0,24,49,74,97,120,141,161,180,197,212,224,235,244,250,253
		dc.b	255,253,250,244,235,224,212,197,180,161,141,120,97,74,49,24
	even
mod_periods:	dc.w	856,808,762,720,678,640,604,570,538,508,480,453
		dc.w	428,404,381,360,339,320,302,285,269,254,240,226
		dc.w	214,202,190,180,170,160,151,143,135,127,120,113

	section	.bss,bss
mod_order:	ds.l	1
mod_pat:	ds.l	1
mod_src:	ds.l	1
mod_tickacc:	ds.l	1
mod_on:		ds.w	1
mod_ch:		ds.w	1
mod_patsize:	ds.w	1
mod_npos:	ds.w	1
mod_speed:	ds.w	1
mod_bpm:	ds.w	1
mod_tickn:	ds.w	1
mod_row:	ds.w	1
mod_pos:	ds.w	1
mod_jump:	ds.w	1
mod_brk:	ds.w	1
mod_tickleft:	ds.w	1
mod_cnt:	ds.w	1
mod_smp:	ds.b	31*SMP_SIZE
mod_chans:	ds.b	8*CH_SIZE
	even

	section	.text,code
; ---------------------------------------------------------------- C entries
	xdef	amod_region,amod_init,amod_rate,amod_mix,amod_mixh,amod_stop,amod_gain
	xdef	amod_cyc
amod_region:
	move.l	4(sp),d0
	move.l	d0,mod_rtop
	add.l	8(sp),d0
	move.l	d0,mod_rlim
	rts
amod_init:
	movem.l	d2-d7/a2-a6,-(sp)
	bsr	amod_vinit
	move.l	48(sp),a0
	bsr	mod_init
	bcs.s	.e
	move.w	#1,mod_on
	moveq	#0,d0
	bra.s	.x
.e:	moveq	#-1,d0
.x:	movem.l	(sp)+,d2-d7/a2-a6
	rts
amod_stop:
	clr.w	am_pend
	clr.w	mod_on
	rts
amod_rate:
	move.l	4(sp),d0
	lea	amod_step12,a0
	lea	amod_tick12,a1
	cmp.l	#9000,d0
	bhs.s	.r
	lea	amod_step6,a0
	lea	amod_tick6,a1
.r:	move.l	a0,amod_steptab
	move.l	a1,amod_ticktab
	rts

; allocator for mod_init: the region (16-byte steps)
mod_alloc:
	move.l	mod_rtop,a0
	add.l	#15,d0
	and.w	#$fff0,d0
	move.l	a0,d1
	add.l	d0,d1
	cmp.l	mod_rlim,d1
	bhi.s	.full
	move.l	d1,mod_rtop
	and.b	#$fe,ccr
	rts
.full:	or.b	#1,ccr
	rts

; (stage 77) mod_copy: d1.l bytes from (a1)+ to (a2)+ - by longs when
; both are even (sample data in a MOD file always is); trashes d0-d1
mod_copy:
	move.w	a1,d0
	btst	#0,d0
	bne.s	.t
	move.w	a2,d0
	btst	#0,d0
	bne.s	.t
	move.l	d1,d0
	lsr.l	#5,d0
	beq.s	.t
	subq.l	#1,d0
.b:	rept	8
	move.l	(a1)+,(a2)+
	endr
	subq.l	#1,d0
	bpl.s	.b
	and.l	#31,d1
.t:	subq.l	#1,d1
	bmi.s	.x
.l:	move.b	(a1)+,(a2)+
	subq.l	#1,d1
	bpl.s	.l
.x:	rts

; (stage 77) mod_pad: MOD_PAD bytes at (a2)+ after a sample's copy: zeros,
; or for a loop (d6 = its length, >= 4) the loop again - a forward copy
; from a2 - d6 (each byte the one a loop length before it: what the old
; byte loop from the loop's start made, ~3x quicker); trashes d0-d1/a1
mod_pad:
	move.l	#MOD_PAD,d1
	tst.l	d6
	bne.s	.cyc
	move.w	a2,d0
	btst	#0,d0
	beq.s	.ze
	clr.b	(a2)+
	subq.l	#1,d1
.ze:	move.w	d1,d0
	lsr.w	#2,d0
	bra.s	.z2
.z1:	clr.l	(a2)+
.z2:	dbf	d0,.z1
	and.w	#3,d1
	bra.s	.z4
.z3:	clr.b	(a2)+
.z4:	dbf	d1,.z3
	rts
.cyc:	move.l	a2,a1
	sub.l	d6,a1
	bra	mod_copy

; (stage 77) mod_scale: d1.l bytes from (a1)+ to (a0)+ through the volume
; row a2; trashes d0-d2
mod_scale:
	moveq	#0,d0
	move.l	d1,d2
	lsr.l	#3,d2
	beq.s	.t
	subq.l	#1,d2
.b:	rept	8
	move.b	(a1)+,d0
	move.b	0(a2,d0.w),(a0)+
	endr
	subq.l	#1,d2
	bpl.s	.b
.t:	and.w	#7,d1
	bra.s	.e
.l:	move.b	(a1)+,d0
	move.b	0(a2,d0.w),(a0)+
.e:	dbf	d1,.l
	rts

; (stage 86) void amod_prestep (long n): n bytes more of the scaled copies
; mod_init left to make (am_pend samples): a sample playing now first. A
; copy is used (SMP_PRE) once whole; the mix is the same bytes either way.
	xdef	amod_prestep,am_pend
amod_prestep:
	tst.w	am_pend
	beq	.no
	move.l	4(sp),d0
	movem.l	d2-d6/a2-a4,-(sp)
	move.l	d0,d5
	lea	mod_chans,a3
	move.w	mod_ch,d1
	bra.s	.ce
.c:	tst.b	CH_ON(a3)
	beq.s	.cn
	move.l	CH_SMP(a3),d0
	beq.s	.cn
	move.l	d0,a4
	tst.l	SMP_PP(a4)
	bne.s	.got
.cn:	lea	CH_SIZE(a3),a3
.ce:	dbf	d1,.c
	lea	mod_smp,a4
	moveq	#31-1,d1
.s:	tst.l	SMP_PP(a4)
	bne.s	.got
	lea	SMP_SIZE(a4),a4
	dbf	d1,.s
	clr.w	am_pend
	bra.s	.x
.got:	move.l	SMP_PN(a4),d1
	move.l	SMP_PD(a4),d3
	sub.l	d3,d1			; left
	cmp.l	d5,d1
	bls.s	.n
	move.l	d5,d1
.n:	add.l	d1,SMP_PD(a4)
	move.w	SMP_VOL(a4),d0
	bsr	am_vneed		; (its volume's row, if not made yet)
	lea	amod_vtab,a2
	lsl.w	#8,d0
	add.w	d0,a2
	move.l	SMP_ADDR(a4),a1
	add.l	d3,a1
	move.l	SMP_PP(a4),a0
	add.l	d3,a0
	bsr	mod_scale
	move.l	SMP_PD(a4),d0
	cmp.l	SMP_PN(a4),d0
	blo.s	.x
	move.l	a0,a2			; the data scaled, its pad as the raw
	move.l	SMP_LL(a4),d6		; one's (a zero is 0 in every row)
	bsr	mod_pad
	move.l	SMP_PP(a4),SMP_PRE(a4)
	clr.l	SMP_PP(a4)
	subq.w	#1,am_pend
.x:	movem.l	(sp)+,d2-d6/a2-a4
.no:	rts

; (stage 77) long amod_size (const void *mod, long pre): the region
; mod_init needs for this file - each sample's mixing copy (data up to its
; loop end + MOD_PAD), one shared pad for the empty ones, and with pre
; the scaled copies too. The C side gives the region (amod_region).
	xdef	amod_size
amod_size:
	movem.l	d2-d6,-(sp)
	move.l	24(sp),a1
	lea	20(a1),a1		; sample headers
	moveq	#0,d2			; bytes
	moveq	#0,d6			; an empty one seen
	moveq	#31-1,d1
.s:	moveq	#0,d3
	move.w	22(a1),d3
	add.l	d3,d3			; length
	moveq	#0,d4
	move.w	26(a1),d4
	add.l	d4,d4			; loop start
	moveq	#0,d5
	move.w	28(a1),d5
	add.l	d5,d5			; loop length
	cmp.l	#2,d5
	bhi.s	.lp
	moveq	#0,d5
.lp:	move.l	d4,d0			; (clamped as mod_init's)
	add.l	d5,d0
	cmp.l	d3,d0
	bls.s	.lok
	move.l	d3,d5
	sub.l	d4,d5
	bpl.s	.lok
	moveq	#0,d5
.lok:	move.l	d3,d0			; used: all, or up to the loop end
	tst.l	d5
	beq.s	.nl
	move.l	d4,d0
	add.l	d5,d0
.nl:	tst.l	d0
	bne.s	.ne
	moveq	#1,d6
	bra.s	.nx
.ne:	add.l	#MOD_PAD+15,d0		; (mod_alloc's rounding)
	and.w	#$fff0,d0
	add.l	d0,d2
	tst.l	28(sp)
	beq.s	.nx
	add.l	d0,d2
.nx:	lea	30(a1),a1
	dbf	d1,.s
	tst.w	d6
	beq.s	.x
	add.l	#(MOD_PAD+15)&$fff0,d2
.x:	move.l	d2,d0
	add.l	#16,d0
	movem.l	(sp)+,d2-d6
	rts

; amod_gain (long g): the volume table for a gain g (8.8):
; vt[v][s] = floor (s * v * 7 * g / 2^20) for the signed byte s, v 0..64
; (g 1.0: four voices at most +-14 each, sums -56..56; MODULES.PAK gives
; each song its own, its peak brought to 54). A running sum: ~60 ms.
amod_gain:
	move.l	4(sp),d0
	bra.s	am_vset
amod_vinit:
	tst.b	amod_vok
	bne.s	.x
	move.l	#256,d0
	bsr.s	am_vset
.x:	rts
; (stage 77) d0 = gain (8.8): the rows are made when first wanted
; (am_vneed: mod_init's scaled copies, am_chunk's table voices) - a song
; uses a few of the 65; all of them at each song's start were ~0.15 s.
; trashes d0-d1/a0
am_vset:
	st	amod_vok
	mulu	#7,d0			; 7 * g (<= 7168)
	move.l	d0,amod_g7
	lea	am_vrowok,a0
	moveq	#65-1,d1
.c:	clr.b	(a0)+
	dbf	d1,.c
	rts
; am_vneed: row d0.w (0..64) made if it is not yet; keeps every register
am_vneed:
	move.l	a0,-(sp)
	lea	am_vrowok,a0
	tst.b	0(a0,d0.w)
	bne.s	.x
	st	0(a0,d0.w)
	movem.l	d0-d4/a1,-(sp)
	move.w	d0,d1
	move.l	amod_g7,d4
	mulu	d1,d4			; x = v * 7 * g
	lea	amod_vtab,a0
	lsl.w	#8,d1
	add.w	d1,a0			; the row
	move.l	d4,d0
	lsl.l	#7,d0			; 128 * x
	neg.l	d0			; s = -128
	lea	128(a0),a1		; s -128..-1 at 128..255
	moveq	#128-1,d2
.n:	move.l	d0,d1
	swap	d1
	asr.w	#4,d1			; >> 20 (as floor)
	move.b	d1,(a1)+
	add.l	d4,d0
	dbf	d2,.n
	move.l	a0,a1			; s 0..127 at 0..127
	moveq	#128-1,d2
.p:	move.l	d0,d1
	swap	d1
	asr.w	#4,d1
	move.b	d1,(a1)+
	add.l	d4,d0
	dbf	d2,.p
	movem.l	(sp)+,d0-d4/a1
.x:	move.l	(sp)+,a0
	rts

; amod_mixh: n samples at half the rate into d, each twice (n even)
amod_mixh:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a6		; d (am_voice keeps a6)
	move.l	52(sp),d0
	lsr.l	#1,d0			; samples to mix
	move.l	d0,am_hleft		; (am_voice trashes d0-d7)
.lp:	move.l	am_hleft,d0
	beq.s	.x
	cmp.l	#AM_CHUNK,d0
	bls.s	.k
	move.l	#AM_CHUNK,d0
.k:	sub.l	d0,am_hleft
	move.l	d0,-(sp)
	lea	amod_hbuf,a0
	bsr	am_fill			; d0 samples to a0
	move.l	(sp)+,d0
	lea	amod_hbuf,a0
	move.w	d0,d2			; (stage 77) 8 at a time: 24 cycles a
	lsr.w	#3,d2			; sample, were 34
	bra.s	.d8e
.d8:	rept	8
	move.b	(a0)+,d1
	move.b	d1,(a6)+
	move.b	d1,(a6)+
	endr
.d8e:	dbf	d2,.d8
	and.w	#7,d0
	bra.s	.dupe
.dup:	move.b	(a0)+,d1
	move.b	d1,(a6)+
	move.b	d1,(a6)+
.dupe:	dbf	d0,.dup
	bra	.lp
.x:	movem.l	(sp)+,d2-d7/a2-a6
	rts

amod_mix:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0
	move.l	52(sp),d0
	bsr	am_fill
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; am_fill: d0.l samples to a0 (the replay's ticks on the way)
am_fill:
	move.l	a0,am_dst
	move.l	d0,am_need
.loop:	tst.l	am_need
	beq.s	.done
	tst.w	mod_on
	beq.s	.zero
	tst.w	mod_tickleft
	bne.s	.mix
	bsr	mod_tick
	bra.s	.loop
.mix:	move.l	am_need,d0
	moveq	#0,d1
	move.w	mod_tickleft,d1
	cmp.l	d1,d0
	bls.s	.m1
	move.l	d1,d0
.m1:	cmp.l	#AM_CHUNK,d0
	bls.s	.m2
	move.l	#AM_CHUNK,d0
.m2:	sub.l	d0,am_need
	sub.w	d0,mod_tickleft
	move.w	d0,am_k
	bsr	am_chunk
	moveq	#0,d0
	move.w	am_k,d0
	add.l	d0,am_dst
	bra.s	.loop
.zero:	move.l	am_dst,a0		; no song: silence
	move.l	am_need,d0
	subq.l	#1,d0
.z:	clr.b	(a0)+
	subq.l	#1,d0
	bpl.s	.z
	clr.l	am_need
.done:	rts

; am_chunk: am_k samples of every voice at am_dst
; (stage 76) The playing voices are listed first and mixed two at a time
; (am_pair: both summed in a register, one store a sample - 80 cycles a
; sample for two voices; one at a time 40 for the first, 48 for each
; other); an odd one by am_voice. The bytes add modulo 256, so the sum
; is the same in any grouping: the output byte for byte as before (tools/
; modtest: OLD=1). NOMODPR.TST (am_nopair): one voice at a time.
; (stage 77) A voice at its sample's own volume reads the sample's scaled
; copy (SMP_PRE: mod_init) - no volume-table look-up, 14 cycles a sample
; less. Those are listed first, so they pair with each other: two of them
; 52 cycles a sample (were 80), one with a table voice 66, alone 26.
; NOMODPRE.TST (am_nopre, asnd_dma.c): no scaled copies.
am_chunk:
	clr.b	am_wrote
	lea	am_vl,a1		; the scaled ones
	lea	am_vr,a2		; the rest (after them, below)
	lea	mod_chans,a3
	move.l	amod_steptab,a4
	move.w	mod_ch,d0
	subq.w	#1,d0
.voice:	tst.b	CH_ON(a3)
	beq.s	.nv
	move.w	CH_OUTPER(a3),d2
	beq.s	.nv
	cmp.w	#1023,d2
	bls.s	.pk
	move.w	#1023,d2
.pk:	lsl.w	#2,d2
	move.l	CH_SMP(a3),a0		; scaled: a copy, and at its volume
	tst.l	SMP_PRE(a0)
	beq.s	.raw
	move.w	CH_VOL(a3),d4
	cmp.w	SMP_VOL(a0),d4
	bne.s	.raw
	move.l	a3,(a1)+		; the voice
	move.l	0(a4,d2.w),(a1)+	; its step 16.16
	bra.s	.nv
.raw:	move.w	CH_VOL(a3),d4		; (stage 77) its volume's row made
	exg	d0,d4
	bsr	am_vneed
	exg	d0,d4
	move.l	a3,(a2)+
	move.l	0(a4,d2.w),(a2)+
.nv:	lea	CH_SIZE(a3),a3
	dbf	d0,.voice
	move.l	a1,d1
	sub.l	#am_vl,d1
	lsr.w	#3,d1
	move.w	d1,am_vnp		; (how many scaled)
	lea	am_vr,a0
	bra.s	.cpe
.cp:	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	addq.w	#1,d1
.cpe:	cmp.l	a2,a0
	blo.s	.cp
.listed:
	move.w	d1,am_vn
	move.l	#am_vl,am_vp
.pairs:	cmp.w	#2,am_vn
	blo.s	.ones
	tst.b	am_nopair
	bne.s	.ones
	move.l	am_vp,a1
	move.l	(a1)+,a3
	move.l	(a1)+,d4
	move.l	(a1)+,am_c2
	move.l	(a1)+,am_s2
	move.l	a1,am_vp
	subq.w	#2,am_vn
	moveq	#0,d0			; the kind: scaled voices in it
	move.w	am_vnp,d1
	beq.s	.pk0
	moveq	#1,d0
	subq.w	#1,d1
	beq.s	.pk0
	moveq	#2,d0
	subq.w	#1,d1
.pk0:	move.w	d1,am_vnp
	move.b	d0,am_pk
	bsr	am_pair
	bra.s	.pairs
.ones:	tst.w	am_vn
	beq.s	.end
	move.l	am_vp,a1
	move.l	(a1)+,a3
	move.l	(a1)+,d4
	move.l	a1,am_vp
	subq.w	#1,am_vn
	tst.w	am_vnp
	beq.s	.o1
	subq.w	#1,am_vnp
	bsr	am_pvoice
	bra.s	.ones
.o1:	bsr	am_voice
	bra.s	.ones
.end:	tst.b	am_wrote		; nobody: silence
	bne.s	.x
	move.l	am_dst,a0
	move.w	am_k,d0
	subq.w	#1,d0
.z:	clr.b	(a0)+
	dbf	d0,.z
.x:	rts

; am_pair (stage 76): am_k samples of the voices a3 (step d4.l) and am_c2
; (step am_s2) at am_dst, written (the first) or added. Keeps a6;
; trashes d0-d7/a0-a5. (stage 77) am_pk: 0 both through the volume
; table, 1 the first scaled, 2 both scaled.
AP_BLK	equ	26			; bytes of code a sample (kind 0)
AM_BLK	equ	22			; (kind 1)
AQ_BLK	equ	18			; (kind 2)
am_pair:
	move.l	a6,-(sp)
	move.l	a3,am_c1
	move.l	CH_SMP(a3),a4		; voice 1
	move.l	SMP_ADDR(a4),a1
	tst.b	am_pk
	beq.s	.r1
	move.l	SMP_PRE(a4),a1
.r1:	add.l	CH_POS(a3),a1
	move.w	CH_VOL(a3),d0
	lsl.w	#8,d0
	lea	amod_vtab,a2
	add.w	d0,a2
	move.w	CH_FRAC(a3),d1
	moveq	#0,d2
	move.w	d4,a5			; frac step (its low word is used)
	swap	d4
	move.w	d4,d3			; int step
	move.l	am_c2,a0		; voice 2
	move.l	am_s2,d7
	move.l	CH_SMP(a0),a4
	move.l	SMP_ADDR(a4),a3
	cmp.b	#2,am_pk
	bne.s	.r2
	move.l	SMP_PRE(a4),a3
.r2:	add.l	CH_POS(a0),a3
	move.w	CH_VOL(a0),d0
	lsl.w	#8,d0
	lea	amod_vtab,a4
	add.w	d0,a4
	move.w	CH_FRAC(a0),d4
	moveq	#0,d5
	move.w	d7,a6			; frac step
	swap	d7			; int step
	move.l	am_dst,a0
	moveq	#0,d6
	move.w	am_k,d6
	move.l	d6,d0
	add.l	a0,d6
	move.l	d6,am_end
	and.w	#7,d0			; the first block: k & 7 (8 if 0)
	bne.s	.r
	moveq	#8,d0
.r:	neg.w	d0
	addq.w	#8,d0			; samples to skip in it
	move.b	am_pk,d6
	beq.s	.k0
	subq.b	#1,d6
	beq	.k1
	bra	.k2
.k0:	mulu	#AP_BLK,d0
	move.w	d0,d6
	moveq	#0,d0
	tst.b	am_wrote
	bne	.add
	st	am_wrote
	jmp	.pw(pc,d6.w)
.pw:
	rept	8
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
	cmp.l	am_end,a0
	bne	.pw
	bra	.done
.add:	jmp	.pa(pc,d6.w)
.pa:
	rept	8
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
	cmp.l	am_end,a0
	bne	.pa
	bra	.done
	; (stage 77) the first voice scaled
.k1:	mulu	#AM_BLK,d0
	move.w	d0,d6
	moveq	#0,d0
	tst.b	am_wrote
	bne	.madd
	st	am_wrote
	jmp	.mw(pc,d6.w)
.mw:
	rept	8
	move.b	0(a1,d2.w),d6
	add.w	a5,d1
	addx.w	d3,d2
	move.b	0(a3,d5.w),d0
	add.b	0(a4,d0.w),d6
	add.w	a6,d4
	addx.w	d7,d5
	move.b	d6,(a0)+
	endr
.mw_e:	cmp.l	am_end,a0
	bne	.mw
	bra	.done
.madd:	jmp	.ma(pc,d6.w)
.ma:
	rept	8
	move.b	0(a1,d2.w),d6
	add.w	a5,d1
	addx.w	d3,d2
	move.b	0(a3,d5.w),d0
	add.b	0(a4,d0.w),d6
	add.w	a6,d4
	addx.w	d7,d5
	add.b	d6,(a0)+
	endr
.ma_e:	cmp.l	am_end,a0
	bne	.ma
	bra	.done
	; (stage 77) both scaled
.k2:	mulu	#AQ_BLK,d0
	move.w	d0,d6
	tst.b	am_wrote
	bne	.qadd
	st	am_wrote
	jmp	.qw(pc,d6.w)
.qw:
	rept	8
	move.b	0(a1,d2.w),d6
	add.w	a5,d1
	addx.w	d3,d2
	add.b	0(a3,d5.w),d6
	add.w	a6,d4
	addx.w	d7,d5
	move.b	d6,(a0)+
	endr
.qw_e:	cmp.l	am_end,a0
	bne	.qw
	bra	.done
.qadd:	jmp	.qa(pc,d6.w)
.qa:
	rept	8
	move.b	0(a1,d2.w),d6
	add.w	a5,d1
	addx.w	d3,d2
	add.b	0(a3,d5.w),d6
	add.w	a6,d4
	addx.w	d7,d5
	add.b	d6,(a0)+
	endr
.qa_e:	cmp.l	am_end,a0
	bne	.qa
	ifne	(.mw_e-.mw)-8*AM_BLK
	fail	"AM_BLK"
	endc
	ifne	(.ma_e-.ma)-8*AM_BLK
	fail	"AM_BLK"
	endc
	ifne	(.qw_e-.qw)-8*AQ_BLK
	fail	"AQ_BLK"
	endc
	ifne	(.qa_e-.qa)-8*AQ_BLK
	fail	"AQ_BLK"
	endc
.done:	move.l	(sp)+,a6
	move.w	d1,d6			; voice 1's frac and offset
	move.w	d2,d7
	move.w	d4,d1			; voice 2
	move.w	d5,d2
	move.l	am_c2,a3
	bsr	am_wb
	move.w	d6,d1
	move.w	d7,d2
	move.l	am_c1,a3
	bra	am_wb

; (stage 77) am_pvoice: am_k samples of the voice a3 (step d4.l 16.16) from
; its scaled copy at am_dst, written (the first) or added. trashes
; d0-d7/a0-a2/a4/a5
AV_WBLK	equ	8
AV_ABLK	equ	10
am_pvoice:
	move.w	d4,d3			; frac step
	swap	d4			; int step
	move.l	CH_SMP(a3),a4
	move.l	SMP_PRE(a4),a1
	add.l	CH_POS(a3),a1
	move.l	am_dst,a0
	move.w	CH_FRAC(a3),d1
	moveq	#0,d2			; offset from a1
	move.w	am_k,d7
	move.w	d7,d5
	and.w	#7,d5
	bne.s	.r
	moveq	#8,d5
.r:	sub.w	d5,d7
	lsr.w	#3,d7			; full passes after the first
	neg.w	d5
	addq.w	#8,d5			; blocks to skip
	tst.b	am_wrote
	bne.s	.add
	st	am_wrote
	mulu	#AV_WBLK,d5
	lea	.wl(pc),a5
	add.w	d5,a5
	jmp	(a5)
.wl:
	rept	8
	move.b	0(a1,d2.w),(a0)+
	add.w	d3,d1
	addx.w	d4,d2
	endr
.wl_e:	dbf	d7,.wl
	bra	am_wb
.add:	mulu	#AV_ABLK,d5
	lea	.al(pc),a5
	add.w	d5,a5
	jmp	(a5)
.al:
	rept	8
	move.b	0(a1,d2.w),d6
	add.b	d6,(a0)+
	add.w	d3,d1
	addx.w	d4,d2
	endr
.al_e:	dbf	d7,.al
	ifne	(.wl_e-.wl)-8*AV_WBLK
	fail	"AV_WBLK"
	endc
	ifne	(.al_e-.al)-8*AV_ABLK
	fail	"AV_ABLK"
	endc
	bra	am_wb

; am_wb: a voice's state after a chunk - a3 the voice, d1 its frac, d2
; its offset from the chunk's start (as am_voice's .done)
am_wb:	move.l	CH_SMP(a3),a4
	move.w	d1,CH_FRAC(a3)
	ext.l	d2
	add.l	CH_POS(a3),d2
	move.l	SMP_LL(a4),d0
	beq.s	.noloop
	move.l	SMP_LS(a4),d1
	add.l	d0,d1			; loop end
.wr:	cmp.l	d1,d2
	blo.s	.st
	sub.l	d0,d2
	bra.s	.wr
.noloop:
	cmp.l	SMP_LEN(a4),d2
	blo.s	.st
	clr.b	CH_ON(a3)
.st:	move.l	d2,CH_POS(a3)
	rts

; am_voice: am_k samples of the voice a3 (step d4.l 16.16) at am_dst,
; written (the first) or added. trashes d0-d7/a0-a2/a4/a5
am_voice:
	move.w	d4,d3			; frac step
	swap	d4			; int step
	move.l	CH_SMP(a3),a4
	move.l	SMP_ADDR(a4),a1
	add.l	CH_POS(a3),a1
	move.w	CH_VOL(a3),d0
	lsl.w	#8,d0
	lea	amod_vtab,a2
	add.w	d0,a2			; volume row
	move.l	am_dst,a0
	move.w	CH_FRAC(a3),d1
	moveq	#0,d2			; offset from a1
	move.w	am_k,d7
	move.w	d7,d5
	and.w	#7,d5
	bne.s	.r
	moveq	#8,d5
.r:	sub.w	d5,d7
	lsr.w	#3,d7			; full passes after the first
	neg.w	d5
	addq.w	#8,d5			; blocks to skip
	moveq	#0,d0
	tst.b	am_wrote
	bne.s	.add
	st	am_wrote
	mulu	#AM_WBLK,d5
	lea	.wl(pc),a5
	add.w	d5,a5
	jmp	(a5)
.wl:
	rept	8
	move.b	0(a1,d2.w),d0
	move.b	0(a2,d0.w),(a0)+
	add.w	d3,d1
	addx.w	d4,d2
	endr
	dbf	d7,.wl
	bra	.done
.add:	mulu	#AM_ABLK,d5
	lea	.al(pc),a5
	add.w	d5,a5
	jmp	(a5)
.al:
	rept	8
	move.b	0(a1,d2.w),d0
	move.b	0(a2,d0.w),d6
	add.b	d6,(a0)+
	add.w	d3,d1
	addx.w	d4,d2
	endr
	dbf	d7,.al
.done:	move.w	d1,CH_FRAC(a3)
	ext.l	d2
	add.l	CH_POS(a3),d2
	move.l	SMP_LL(a4),d0
	beq.s	.noloop
	move.l	SMP_LS(a4),d1
	add.l	d0,d1			; loop end
.wr:	cmp.l	d1,d2
	blo.s	.st
	sub.l	d0,d2
	bra.s	.wr
.noloop:
	cmp.l	SMP_LEN(a4),d2
	blo.s	.st
	clr.b	CH_ON(a3)
.st:	move.l	d2,CH_POS(a3)
	rts
AM_WBLK	equ	12
AM_ABLK	equ	14
AM_CHUNK	equ	512		; samples a chunk (MOD_PAD: 512 * 5 bytes at
					; 6258 Hz, period 113)

	include	"amod_tab.i"

	section	.bss,bss
amod_steptab:	ds.l	1
amod_ticktab:	ds.l	1
mod_rtop:	ds.l	1
mod_rlim:	ds.l	1
am_dst:		ds.l	1
am_need:	ds.l	1
am_hleft:	ds.l	1
amod_cyc:	ds.l	1
am_k:		ds.w	1
am_vc:		ds.w	1
am_wrote:	ds.b	1
	xdef	am_nopair
am_nopair:	ds.b	1		; (stage 76) NOMODPR.TST
	xdef	am_nopre
am_nopre:	ds.b	1		; (stage 77) NOMODPRE.TST, or no room
am_pk:		ds.b	1		; (stage 77) am_pair's kind
	even
mod_zpad:	ds.l	1		; (stage 77) the empty samples' pad
am_pend:	ds.w	1		; (stage 86) scaled copies not finished
am_vnp:		ds.w	1		; (stage 77) scaled voices still listed
am_c1:		ds.l	1
am_c2:		ds.l	1
am_s2:		ds.l	1
am_end:		ds.l	1
am_vp:		ds.l	1
am_vn:		ds.w	1
am_vl:		ds.l	2*32		; the playing voices: (voice, step)
am_vr:		ds.l	2*8		; (stage 77) the table voices, first
amod_vok:	ds.b	1
am_vrowok:	ds.b	65		; (stage 77) the rows made
	even
amod_g7:	ds.l	1		; (stage 77) 7 * the song's gain
amod_vtab:	ds.b	65*256
amod_hbuf:	ds.b	AM_CHUNK
	even
	section	.text,code
