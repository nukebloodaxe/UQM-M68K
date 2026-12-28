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
; adisk.s - (stage 61) the game's own ACSI read, for the music and speech
; streams (adisk.c). A hard disk driver holds the interrupt mask while it
; reads (Iron Seed's HWCHECK: 80-98 % of Timer B interrupts late during a
; read; a real STE's UQM.LOG: 96 % of the late raster splits in a disk
; read). Nothing in an ACSI read needs that: the command bytes are a
; handshake (a byte written, the target's INT on GPIP 5), and the DMA chip
; moves the data by itself. Here the interrupts stay as they are, so the
; raster splits and the border run on time; the DMA only takes the bus
; for its 16-byte bursts. Reads only - this file never writes a sector.
; The sequence is the BIOS's (Hitchhiker's Guide, dmaread): flock, the DMA
; address low / mid / high, $098 / $198 / $098 (the FIFO cleared, read),
; the sector count, $088, the command bytes as long writes to $FF8604
; (data in the high word, the mode in the low: $88 for the first byte -
; A1 low - $8A for the rest, $0A for the last, which starts the
; transfer), the end (GPIP 5 low), the status byte ($08A), $080, flock off.
;
; long adisk_cmd (long target, long lba, long count, void *buf)
;   supervisor mode, main code (never from an interrupt). count 1..255
;   512-byte sectors into buf (even, ST RAM). READ(6) for an LBA under 2^21,
;   else ICD's extended form ($1F, then READ(10)) as AHDI / HDDriver /
;   UltraSatan / ACSI2STM take it. Returns 0 = done, the status byte (1..255)
;   = the target refused, -1 = no answer to a command byte (50 ms), -2 = no
;   end of the transfer (2 s), -3 = bytes missing (stage 64: the DMA's
;   address counter short of the buffer's end; was the status's bit 0), -4 = flock
;   already held (another disk access running: not now).
;
; (stage 62) In the background: adisk_start sends the command and returns
; with the transfer running (flock held); adisk_poll looks once - still
; running, or ended (the status read, flock off, adisk_state 2 and the
; result in adisk_res); adisk_wait spins to the end. While a read runs
; nothing else may touch the DMA chip: TOS's floppy VBL keeps off while
; flock is set, and every GEMDOS, BIOS and XBIOS call goes through a guard
; here (adisk_guard: trap #1, #13, #14 - XBRA "UQMD") that first waits for
; the read to end. adisk_off (hw_exit, the crash handler) waits and puts
; the three vectors back.
;
;   long adisk_start (long target, long lba, long count, void *buf)
;       0 = running (adisk_state 1), else as adisk_cmd's result
;   long adisk_poll (void)   0 idle, 1 running, 2 ended (adisk_res)
;   long adisk_wait (void)   the same, after the end
;   void adisk_guard (void)  the trap guards on (once)
;   void adisk_off (void)    the end of any read, the vectors back


	section	.text,code
	xref	cb_chain,cb_left,cb_full
	xdef	adisk_cmd,adisk_start,adisk_poll,adisk_wait,adisk_guard,adisk_off
	xdef	adisk_state,adisk_res,adisk_critic_on,adisk_critic_off

DISKCTL	equ	$ffff8604
DMAMODE	equ	$ffff8606
GPIP	equ	$fffffa01
FLOCK	equ	$43e
HZ200	equ	$4ba

; the synchronous read (adisk.c's mapping and proof)
adisk_cmd:
	move.l	16(sp),-(sp)
	move.l	16(sp),-(sp)
	move.l	16(sp),-(sp)
	move.l	16(sp),-(sp)
	bsr	adisk_start
	lea	16(sp),sp
	tst.l	d0
	bne.s	.r
	bsr	adisk_wait
	move.l	adisk_res,d0
	clr.b	adisk_state
.r:	rts

; (stage 89) MFP channel 7, once: a read's end
ad_end:	move.b	$fffffa1f.w,adisk_ta1
	move.l	HZ200.w,adisk_hz1
	; not in a frame whose splits were chained: the chain keeps every
	; interrupt off to its end, this one came late then
	tst.b	cb_chain
	beq.s	.ok
	move.l	d0,-(sp)		; (fine before its first split)
	move.w	cb_left,d0
	cmp.w	cb_full,d0
	movem.l	(sp)+,d0		; (the flags kept)
	bne.s	.no
.ok:	st	adisk_tok
.no:
	bclr	#7,$fffffa09.w
	bclr	#7,$fffffa11.w		; ISRB
	rte

adisk_start:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	44(sp),d4		; target 0..7
	move.l	48(sp),d5		; LBA
	move.l	52(sp),d6		; count
	move.l	56(sp),d7		; buffer
	move.b	d4,ad_tgt
	lea	DISKCTL.w,a5
	lea	DMAMODE.w,a4
	lea	GPIP.w,a3
	tst.b	adisk_state
	bne	.busy			; (one at a time)
	tst.w	FLOCK.w
	bne	.busy
	st	FLOCK.w
	move.b	$fffffa1f.w,adisk_ta0	; (stage 89) when: the frame timer and
	move.l	HZ200.w,adisk_hz0	; the 200 Hz clock
	sf	adisk_tok
	; (stage 66) The MFP's FDC/HDC interrupt (IERB bit 7, vector $11C)
	; off while our command runs, back on at its end: a driver that
	; takes the target's INT by interrupt (DharkStar's PP ACSI driver?)
	; would otherwise run its handler at IPL 6 on each of our command
	; bytes' and the end's INT - holding Timer B off - or take the INT
	; that ends our read ("no end"). Disabling a channel clears its
	; pending bit: the driver sees nothing of our commands.
	move.b	$fffffa09.w,d0
	and.b	#$80,d0
	move.b	d0,ad_ierb
	beq.s	.gi
	bclr	#7,$fffffa09.w
	addq.l	#1,adisk_gpoff
.gi:	move.l	d6,d0			; (stage 64) where the DMA's address
	lsl.l	#8,d0			; counter must end: the buffer + count
	add.l	d0,d0			; x 512 (24 bits)
	add.l	d7,d0
	and.l	#$ffffff,d0
	move.l	d0,adisk_end
	move.l	d6,ad_cnt
	move.b	d7,$ffff860d.w		; DMA address: low, mid, high
	lsr.l	#8,d7
	move.b	d7,$ffff860b.w
	lsr.l	#8,d7
	move.b	d7,$ffff8609.w
	move.w	#$098,(a4)		; FIFO cleared, direction: read
	move.w	#$198,(a4)
	move.w	#$098,(a4)
	move.w	d6,(a5)			; DMA sector count
	move.w	#$088,(a4)
	lsl.b	#5,d4			; the target in bits 5-7
	cmp.l	#$200000,d5
	bhs.s	.icd
	; READ(6): t<<5|$08, LBA 20-16, 15-8, 7-0, count, control
	moveq	#8,d0
	or.b	d4,d0
	bsr	.mid
	bne	.end
	move.l	d5,d0
	swap	d0
	and.w	#$1f,d0			; (LUN 0)
	bsr	.mid
	bne	.end
	move.w	d5,d0
	lsr.w	#8,d0
	bsr	.mid
	bne	.end
	move.b	d5,d0
	bsr	.mid
	bne	.end
	move.b	d6,d0
	bsr	.mid
	bne	.end
	moveq	#0,d0			; control: the last byte
	bra.s	.last
.icd:	; ICD: t<<5|$1F, then READ(10): $28, 0, LBA 31-0, 0, count 15-0, 0
	moveq	#$1f,d0
	or.b	d4,d0
	bsr	.mid
	bne	.end
	moveq	#$28,d0
	bsr	.mid
	bne	.end
	moveq	#0,d0
	bsr	.mid
	bne	.end
	move.l	d5,d0
	rol.l	#8,d0			; LBA 31-24
	bsr	.mid
	bne	.end
	move.l	d5,d0
	swap	d0			; 23-16
	bsr	.mid
	bne	.end
	move.w	d5,d0
	lsr.w	#8,d0			; 15-8
	bsr	.mid
	bne	.end
	move.b	d5,d0			; 7-0
	bsr	.mid
	bne	.end
	moveq	#0,d0
	bsr	.mid
	bne	.end
	moveq	#0,d0			; count 15-8 (1..255)
	bsr	.mid
	bne	.end
	move.b	d6,d0
	bsr	.mid
	bne	.end
	moveq	#0,d0
.last:	; the last command byte starts the transfer; the target's INT then
	; comes at its end (the status phase). (Stage 62) Not waited for here:
	; adisk_poll / adisk_wait see it.
	and.l	#$ff,d0
	swap	d0
	move.w	#$000a,d0
	move.l	HZ200.w,ad_t0
	sf	ad_eset
	move.l	#400,adisk_tmo		; (adisk_begin: 120)
	move.b	#1,adisk_state
	; (stage 89) the target's INT at the read's end notes the time
	; (ad_end), for how long the drive takes to answer: not where a
	; driver has that interrupt on (ad_ierb)
	tst.b	ad_ierb
	bne.s	.noi
	move.l	$11c.w,ad_ovec
	move.l	#ad_end,$11c.w
	st	ad_ion
	bset	#7,$fffffa15.w		; IMRB
	move.l	d0,(a5)
	move.b	#$7f,$fffffa0d.w	; IPRB: none left from the command's bytes
	bset	#7,$fffffa09.w		; IERB
	moveq	#0,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts
.noi:	move.l	d0,(a5)
	moveq	#0,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts
.end:	move.l	d0,-(sp)
	bsr	ad_sync			; (stage 90) not left in mid-command
	move.l	(sp)+,d0
	move.w	#$080,(a4)		; as the floppy driver expects it
	tst.b	ad_ierb			; (stage 66) the HDC interrupt back on
	beq.s	.gr
	bset	#7,$fffffa09.w
	sf	ad_ierb
.gr:	sf	FLOCK.w
	movem.l	(sp)+,d2-d7/a2-a5
	rts
.busy:	moveq	#-4,d0
	movem.l	(sp)+,d2-d7/a2-a5
	rts

; a command byte d0.b, then the target's acknowledge (GPIP 5 low) within
; 10 ticks (50 ms); NE (d0 = -1) = no answer. A long write to $FF8604 is two
; word writes, $8604 then $8606: the byte goes out with the mode already
; there, and the low word sets the mode for the next byte. So $088 is
; written before the first byte (A1 low: a command starts) and every long
; write carries $8A (A1 high for the bytes after it); the last one $0A (the
; DMA on). (Stage 61's first try put $88 with the first byte, as the BIOS
; listing reads: the second byte then went out with A1 low - a new command
; to a target that only tolerates it at byte 2 (Hatari's hdc.c says real
; ones do too). With ICD's marker byte first, the command byte $28 then
; started a command of its own, for target 1.)
.mid:	and.l	#$ff,d0
	swap	d0
	move.w	#$008a,d0
	move.l	d0,(a5)
	move.l	HZ200.w,d1
	addq.l	#8,d1
	addq.l	#2,d1
.wack:	btst	#5,(a3)
	beq.s	.ack
	cmp.l	HZ200.w,d1
	bhi.s	.wack
	moveq	#-1,d0
	rts
.ack:	moveq	#0,d0
	rts

; (stage 88) A read as a request: DharkStar's stage 87 logs - while the
; DMA moves bytes his CPU runs at 57 %, and the band splits of those frames
; went in up to a line late (4571 of 123,894 with Music = Pack), the lean
; ones too (34) when a read began after the VBL had looked. So a read runs
; only where the beam has no colour and no border to change: from the
; bottom border's switch (or a picture's last split below it) to the next
; frame's first split. The interrupt that ends the frame's work starts it
; (adisk_hook, hw.s), with as many sectors as fit (win, asnd_dma.c
; beam_win); a longer read goes on so, a piece a frame, without a poll.
; adisk_state 3: a piece waits for its place. ad_lock: main code or the
; hook is at the chip.
; long adisk_req (int target, long lba, long count, void *buf, long win,
; long now): now = sectors that may start at once, 0 = wait for the hook.
; 0, or -4 the chip is held; all else shows in adisk_poll / _wait.
	xdef	adisk_req,adisk_hook,adisk_cancel,adisk_qtmo,adisk_qpc,adisk_qlate
adisk_req:
	tst.b	adisk_state
	bne.s	.busy
	tst.w	FLOCK.w
	bne.s	.busy
	move.l	4(sp),ad_q_t
	move.l	8(sp),ad_q_l
	move.l	12(sp),ad_q_n
	move.l	16(sp),ad_q_b
	move.l	20(sp),ad_q_w
	move.l	HZ200.w,ad_q_at
	clr.l	adisk_res
	move.l	24(sp),d0
	beq.s	.w
	st	ad_lock
	move.b	#3,adisk_state
	bsr.s	adisk_fire
	sf	ad_lock
	moveq	#0,d0
	rts
.w:	move.b	#3,adisk_state
	moveq	#0,d0
	rts
.busy:	moveq	#-4,d0
	rts

; the next piece, at most d0 sectors (ad_lock held). Uses d0-d1/a0-a1
adisk_fire:
	cmp.l	ad_q_n,d0
	bls.s	.m
	move.l	ad_q_n,d0
.m:	move.l	d0,ad_q_c
	sf	adisk_state
	move.l	ad_q_b,-(sp)
	move.l	d0,-(sp)
	move.l	ad_q_l,-(sp)
	move.l	ad_q_t,-(sp)
	bsr	adisk_start
	lea	16(sp),sp
	tst.l	d0
	beq.s	.ok
	addq.l	#4,d0
	bne.s	.bad
	move.b	#3,adisk_state		; (the chip held: the next frame)
	rts
.bad:	subq.l	#4,d0
	move.l	d0,adisk_res
	clr.l	ad_q_n
	move.b	#2,adisk_state
	rts
.ok:	move.l	adisk_qtmo,adisk_tmo
	addq.l	#1,adisk_qpc
	move.l	ad_q_c,d0
	sub.l	d0,ad_q_n
	add.l	d0,ad_q_l
	lsl.l	#8,d0
	add.l	d0,d0
	add.l	d0,ad_q_b
	rts

; long adisk_cancel (void): no more pieces after the one running: the
; sectors not read; one waiting ends the request here (state 2)
adisk_cancel:
	move.w	sr,-(sp)
	or.w	#$0700,sr
	move.l	ad_q_n,d0
	clr.l	ad_q_n
	cmp.b	#3,adisk_state
	bne.s	.n
	clr.l	adisk_res
	move.b	#2,adisk_state
.n:	move.w	(sp)+,sr
	rts

; a Timer B handler's end instead of its rte (registers back, in-service
; bit clear), where the frame's work is done: IPL 3 for the ~0.8 ms the
; command's bytes take. Not over an interrupt handler (IPL 4+).
adisk_hook:
	btst	#0,adisk_state		; (1 running, 3 waiting)
	beq.s	.r
	btst	#2,(sp)
	bne.s	.r
	tst.b	ad_lock
	bne.s	.r
	st	ad_lock
	move.w	#$2300,sr
	movem.l	d0-d1/a0-a1,-(sp)
	cmp.b	#1,adisk_state
	bne.s	.q
	bsr	ad_poll0		; (the last piece ended?)
.q:	cmp.b	#3,adisk_state
	bne.s	.x
	move.l	ad_q_w,d0
	bsr	adisk_fire
.x:	movem.l	(sp)+,d0-d1/a0-a1
	sf	ad_lock
.r:	rte

; a look from main code; a piece no hook took for 50 ms (no display
; interrupts now) starts here. d0 = adisk_state; uses d0-d1/a0-a1
adisk_poll:
	st	ad_lock
	bsr.s	ad_poll0
	cmp.b	#3,d0
	bne.s	.r
	move.l	HZ200.w,d1
	sub.l	ad_q_at,d1
	cmp.l	#16,d1			; (stage 89: 80 ms, was 50)
	blo.s	.r
	addq.l	#1,adisk_qlate
	move.l	ad_q_w,d0
	bsr	adisk_fire
	moveq	#0,d0
	move.b	adisk_state,d0
.r:	sf	ad_lock
	rts

; (stage 62) one look at a running read: d0 = adisk_state. Uses d0, d1, a0
; only (the trap guards keep those).
AD_WRREC	equ	1200		; (stage 91) 6 s, 200 Hz ticks
AD_WRMAX	equ	800		; 4 s (the longest seen: 3.37)
ad_poll0:
	moveq	#0,d0
	move.b	adisk_state,d0
	subq.b	#1,d0
	bne	.st			; (idle or ended)
	btst	#5,GPIP.w
	beq	.fin			; the target's INT: the status phase
	; (stage 90) every byte there and no INT for 4 ticks: it will not
	; come (DharkStar's drive, one read in ~400: "no end, 0 bytes
	; short"). The data is whole; the target is asked again below.
	moveq	#0,d0
	move.b	$ffff8609.w,d0
	swap	d0
	move.b	$ffff860b.w,d0
	lsl.w	#8,d0
	move.b	$ffff860d.w,d0
	move.l	HZ200.w,d1
	cmp.l	adisk_end,d0
	bne	.nall
	tst.b	ad_eset
	bne.s	.es
	st	ad_eset
	move.l	d1,ad_eat
.es:	; (stage 91) Not after a disk write: DharkStar's drive says "done"
	; to a WRITE and saves it afterwards, for up to 3.4 s, and a read
	; in that time brings its bytes but not its end signal. Whoever
	; stops that read (after 2 s, from stage 85 0.6 s, stage 90 20 ms)
	; and sends new commands loses what the drive had not yet saved:
	; the holes in those logs - it could be a saved game. So for
	; AD_WRREC a read may take AD_WRMAX
	bsr	ad_wrec
	blo.s	.wlim
	move.l	HZ200.w,d1
	sub.l	ad_eat,d1
	subq.l	#4,d1
	blo	.run
.whole:	move.l	d0,adisk_got
	addq.l	#1,adisk_noint
	bsr	ad_quiet
	bsr	ad_sync
	moveq	#0,d0
	bra	.off
.wlim:	move.l	HZ200.w,d1
	sub.l	ad_t0,d1
	cmp.l	#AD_WRMAX,d1
	blo.s	.run
	tst.b	ad_eset			; (its bytes are all there: good)
	bne.s	.whole
	bra.s	.tmo
.nall:	sf	ad_eset
	bsr	ad_wrec			; (stage 91)
	blo.s	.wlim
	move.l	HZ200.w,d1
	sub.l	ad_t0,d1
	cmp.l	adisk_tmo,d1		; 2 s; a stream's read 0.6 s (stage 85:
					; whatever wanted the disk next stood still
					; for the 2 s) - (stage 66) was stage 65's
	bhs.s	.tmo			; 8 s - no read that missed 2 s ended
.run:	moveq	#1,d0			; by 8 s on DharkStar's STE, and the
	rts				; music starved meanwhile)
.tmo:	moveq	#0,d0			; (stage 88) how far the DMA came: for
	move.b	$ffff8609.w,d0		; UQM.LOG (DharkStar's: the same sector in
	swap	d0			; four runs)
	move.b	$ffff860b.w,d0
	lsl.w	#8,d0
	move.b	$ffff860d.w,d0
	move.l	d0,adisk_got
	bsr	ad_quiet		; (stage 65) the DMA stopped
	bsr	ad_sync
	moveq	#-2,d0
	bra	.off
.fin:	; (stage 64) The end is told by the DMA's address counter: every
	; byte in place when it stands at the buffer's end. The status
	; register's bit 0 ("DMA error": over- or underrun) is only noted -
	; on DharkStar's STE every 2-sector read had it low with the target's
	; status 0, while 1-sector reads did not; TOS's own dmaread and AHDI
	; never look at it. A last 16-byte burst may still be on its way when
	; the target's INT comes: up to ~1 ms for the counter (no mode write
	; before - a write to $FF8606 ends a DMA). Reading the counter does
	; not disturb the chip (Linux's ACSI driver counts lost bytes so).
	move.w	#300,d1
.cw:	moveq	#0,d0
	move.b	$ffff8609.w,d0
	swap	d0
	move.b	$ffff860b.w,d0
	lsl.w	#8,d0
	move.b	$ffff860d.w,d0
	cmp.l	adisk_end,d0
	dbeq	d1,.cw
	beq.s	.cwe
	; (stage 92) Bytes missing and the signal gone again: that was no end.
	; DharkStar's stage 91 logs, once a run: "status 255", a bus nobody
	; drives - a target that has ended holds the line until its status is
	; read. Stopping here left the drive in the middle of a read, and the
	; next write to it (the log's, from TOS's buffer) was lost. It runs on
	btst	#5,GPIP.w
	beq.s	.cwe
	addq.l	#1,adisk_glitch
	bra	.run
.cwe:
	tst.b	ad_eset			; (stage 91) an end signal that came
	beq.s	.nle			; late: counted, the longest
	move.l	HZ200.w,d1
	sub.l	ad_eat,d1
	subq.l	#4,d1
	blo.s	.nle
	addq.l	#4,d1
	addq.l	#1,adisk_late
	cmp.l	adisk_latem,d1
	bls.s	.nle
	move.l	d1,adisk_latem
.nle:
	tst.b	adisk_tshort		; (stage 64, SHORTDMA.TST: a drive that
	beq.s	.nts			; brings one sector of several, as
	cmp.l	#1,ad_cnt		; DharkStar's may)
	beq.s	.nts
	sub.l	#512,d0
.nts:	move.l	d0,adisk_got
	lea	DMAMODE.w,a0
	move.w	#$090,(a0)		; the DMA status (bit 0: 1 = no error)
	move.w	(a0),d1
	move.w	d1,adisk_dst
	move.w	#$08a,(a0)		; the target's status byte
	move.w	DISKCTL.w,d0
	and.l	#$ff,d0
	bne.s	.bad			; (stage 92)
	move.l	adisk_got,d1
	cmp.l	adisk_end,d1
	beq.s	.all
	moveq	#-3,d0			; short: bytes missing
.bad:	; (stage 92) a read that failed: the target asked until it answers
	; before anyone else sends it something (a WRITE above all)
	move.l	d0,-(sp)
	bsr	ad_quiet
	bsr	ad_sync
	move.l	(sp)+,d0
	bra.s	.off
.all:	btst	#0,adisk_dst+1
	bne.s	.off
	addq.l	#1,adisk_dbit		; complete, bit 0 low: counted only
.off:	move.w	#$080,DMAMODE.w		; as the floppy driver expects it
	tst.b	ad_ion			; (stage 89)
	beq.s	.nio
	bclr	#7,$fffffa09.w
	move.l	ad_ovec,$11c.w
	sf	ad_ion
.nio:
	tst.b	ad_ierb			; (stage 66) the HDC interrupt back on
	beq.s	.gr2
	bset	#7,$fffffa09.w
	sf	ad_ierb
.gr2:	move.l	d0,adisk_res
	sf	FLOCK.w
	tst.l	d0			; (stage 88) more of it to come?
	bne.s	.done
	tst.l	ad_q_n
	beq.s	.done
	move.l	HZ200.w,ad_q_at
	move.b	#3,adisk_state
	moveq	#3,d0
	rts
.done:	clr.l	ad_q_n
	move.b	#2,adisk_state
	moveq	#2,d0
	rts
.st:	move.b	adisk_state,d0
	rts

; (stage 91) C clear: no disk write in the last 6 s. Uses d1
ad_wrec:
	move.l	HZ200.w,d1
	sub.l	ad_wr,d1
	cmp.l	#AD_WRREC,d1
	bcs.s	.y
	tst.b	ad_on			; (no guard yet: writes not seen - as if
	bne.s	.y			; there had been one)
	or.b	#1,ccr
.y:	rts

; the DMA stopped: a toggle of the direction clears its count, so a late
; transfer lands nowhere. Uses a0
ad_quiet:
	lea	DMAMODE.w,a0
	move.w	#$190,(a0)
	move.w	#$090,(a0)
	rts

; (stage 90) After a command that did not end as it should the target may
; still stand in it, and takes the next command's bytes for something else:
; DharkStar's stage 89 logs have holes of 0.8 and 2.6 KB with the disk's old
; bytes, each where the line on such a read was written - the driver's
; WRITE went to a target that did not listen, and came back as done. It
; could be a saved game. So: TEST UNIT READY until it is answered properly
; twice in a row, 10 at most, before anyone else has the disk (FLOCK is
; ours). Uses d0-d1/a0
; (stage 91) The reason above was wrong: the holes came back in stage 90's
; Pack log. What lost the write was giving up on a read while the drive was
; still saving it - this very routine's commands, and stage 89's (ad_poll0,
; ad_wrec). ad_sync is only for a read with no write before it now, or one
; that did not end in AD_WRMAX.
ad_sync:
	movem.l	d2-d4/a1,-(sp)
	bclr	#7,$fffffa09.w		; (no ad_end for these)
	addq.l	#1,adisk_syncs
	lea	DMAMODE.w,a0
	lea	DISKCTL.w,a1
	bsr	ad_wrec			; (stage 92) after a write the drive may
	moveq	#21,d1			; be saving: a byte is waited for 4 s then
	bcc.s	.tw			; (else 100 ms), not given up in it
	move.l	#AD_WRMAX,d1
.tw:	move.l	d1,ad_stw
	moveq	#9,d2			; tries
	moveq	#0,d3			; good ones in a row
.t:	move.w	#$088,(a0)
	moveq	#0,d0
	move.b	ad_tgt,d0
	lsl.w	#5,d0			; target << 5 | 0 (TEST UNIT READY)
	moveq	#5,d4
.b:	swap	d0
	move.w	#$008a,d0
	move.l	d0,(a1)
	move.l	HZ200.w,d1
	add.l	ad_stw,d1		; (100 ms a byte; the last: the end)
.a:	btst	#5,GPIP.w
	beq.s	.k
	cmp.l	HZ200.w,d1
	bhi.s	.a
	moveq	#0,d3
	bra.s	.n
.k:	moveq	#0,d0
	dbra	d4,.b
	move.w	#$08a,(a0)
	move.w	(a1),d0			; the status byte
	addq.w	#1,d3
	tst.b	d0
	beq.s	.g
	moveq	#0,d3
.g:	cmp.w	#2,d3
	beq.s	.x
.n:	dbra	d2,.t
	addq.l	#1,adisk_nosync
.x:	movem.l	(sp)+,d2-d4/a1
	rts

adisk_wait:
	; (stage 67) also measures the CPU while it waits: loops a 200 Hz
	; tick while the DMA's address counter moves (data coming in) and
	; while it stands (the drive working, nothing on the bus). Same loop,
	; same interrupts: the ratio is what the DMA's bus use costs the CPU.
	movem.l	d2-d6,-(sp)
	moveq	#0,d2			; loops, counter standing
	moveq	#0,d3			; loops, counter moving
	moveq	#0,d5			; ticks standing
	moveq	#0,d6			; ticks moving
	move.b	$ffff860d.w,d4
	swap	d4
	move.w	HZ200+2.w,d4		; (low word: the tick before)
.w:	bsr	adisk_poll
	btst	#0,d0			; (1, or 3: a piece waits, stage 88)
	beq.s	.x
	move.w	HZ200+2.w,d0
	move.w	d0,d1
	sub.w	d4,d1			; ticks since the last loop
	move.w	d0,d4
	swap	d4
	move.b	$ffff860d.w,d0
	cmp.b	d4,d0
	beq.s	.st
	move.b	d0,d4
	swap	d4
	addq.l	#1,d3
	add.w	d1,d6
	bra.s	.w
.st:	swap	d4
	addq.l	#1,d2
	add.w	d1,d5
	bra.s	.w
.x:	add.l	d2,adisk_lst
	add.l	d3,adisk_lmv
	add.l	d5,adisk_tst
	add.l	d6,adisk_tmv
	movem.l	(sp)+,d2-d6
	rts

; the trap guards: a call to GEMDOS / BIOS / XBIOS while a read runs waits
; for its end first (the driver, the floppy, TOS's own DMA uses)
	dc.l	'XBRA','UQMD'
g1old:	dc.l	0
g1:	btst	#0,adisk_state
	beq.s	.go
	bsr	gwait
.go:	; (stage 91) when something was last written (ad_poll0)
	move.l	a0,-(sp)
	move.w	d0,-(sp)
	move.l	usp,a0
	btst	#5,6(sp)		; (the caller's SR)
	beq.s	.us
	lea	12(sp),a0
.us:	move.w	(a0),d0
	cmp.w	#$40,d0			; Fwrite
	beq.s	.wr
	cmp.w	#$3c,d0			; Fcreate
	beq.s	.wr
	cmp.w	#$3e,d0			; Fclose
	beq.s	.wr
	cmp.w	#$41,d0			; Fdelete
	beq.s	.wr
	cmp.w	#$56,d0			; Frename
	bne.s	.nw
.wr:	move.l	HZ200.w,ad_wr
.nw:	move.w	(sp)+,d0
	move.l	(sp)+,a0
	move.l	g1old(pc),-(sp)
	rts
	dc.l	'XBRA','UQMD'
g13old:	dc.l	0
g13:	btst	#0,adisk_state
	beq.s	.go
	bsr	gwait
.go:	move.l	g13old(pc),-(sp)
	rts
	dc.l	'XBRA','UQMD'
g14old:	dc.l	0
g14:	btst	#0,adisk_state
	beq.s	.go
	bsr	gwait
.go:	move.l	g14old(pc),-(sp)
	rts
gwait:	movem.l	d0-d1/a0-a1,-(sp)
	addq.l	#1,adisk_gwaits
	bsr	adisk_wait
	movem.l	(sp)+,d0-d1/a0-a1
	rts

adisk_guard:
	tst.b	ad_on
	bne.s	.r
	move.w	sr,-(sp)
	or.w	#$0700,sr
	move.l	$84.w,g1old
	move.l	$b4.w,g13old
	move.l	$b8.w,g14old
	move.l	#g1,$84.w
	move.l	#g13,$b4.w
	move.l	#g14,$b8.w
	move.l	HZ200.w,ad_wr		; (stage 91: written before, perhaps)
	st	ad_on
	move.w	(sp)+,sr
.r:	rts

adisk_off:
	movem.l	d0-d1/a0-a1,-(sp)
	bsr	adisk_wait
	clr.b	adisk_state
	tst.b	ad_on
	beq.s	.r
	move.w	sr,-(sp)
	or.w	#$0700,sr
	cmp.l	#g1,$84.w		; (put back only where still ours)
	bne.s	.a
	move.l	g1old,$84.w
.a:	cmp.l	#g13,$b4.w
	bne.s	.b
	move.l	g13old,$b4.w
.b:	cmp.l	#g14,$b8.w
	bne.s	.c
	move.l	g14old,$b8.w
.c:	sf	ad_on
	move.w	(sp)+,sr
.r:	movem.l	(sp)+,d0-d1/a0-a1
	rts

; (stage 62b) TOS's critical error handler while adisk.c asks the BIOS about
; a drive (Getbpb, Rwabs): an error returns at once. TOS's own disk code
; (no hard disk driver) fails a drive it has no device for through
; etv_critic - with the desktop running that is a GEM alert, invisible
; behind the game's screen, waiting for a click the game's keyboard
; handler never passes on (David's Steem: the sigil spinning for ever).
adisk_critic_on:
	move.l	$404.w,ad_oldcrit
	move.l	#ad_critic,$404.w
	rts
adisk_critic_off:
	move.l	ad_oldcrit,$404.w
	rts
ad_critic:
	move.w	4(sp),d0		; the error: no retry, no alert
	ext.l	d0
	rts

	section	.bss,bss
	xdef	adisk_glitch
	xdef	adisk_gwaits,adisk_end,adisk_got,adisk_dbit,adisk_dst,adisk_tshort
	xdef	adisk_tmo		; (stage 85) this read's limit, 200 Hz ticks
	xdef	adisk_gpoff		; (stage 66)
	xdef	adisk_lst,adisk_lmv,adisk_tst,adisk_tmv	; (stage 67)
adisk_state:	ds.b	1	; 0 idle, 1 running, 2 ended (adisk_res)
ad_on:		ds.b	1
	even
adisk_res:	ds.l	1
ad_t0:		ds.l	1
adisk_tmo:	ds.l	1
adisk_end:	ds.l	1	; (stage 64) where the DMA counter must stop
adisk_got:	ds.l	1	; where it stopped
adisk_dbit:	ds.l	1	; complete reads with the DMA status's bit 0 low
adisk_dst:	ds.w	1	; the DMA status at the last read's end
adisk_gpoff:	ds.l	1	; (stage 66) commands run with the HDC interrupt off
adisk_lst:	ds.l	1	; (stage 67) adisk_wait's loops / ticks,
adisk_lmv:	ds.l	1	; the DMA counter standing / moving
adisk_tst:	ds.l	1
adisk_tmv:	ds.l	1
ad_ierb:	ds.b	1
	even
ad_cnt:		ds.l	1
adisk_tshort:	ds.b	1	; SHORTDMA.TST
	even
adisk_gwaits:	ds.l	1	; guards that waited
ad_oldcrit:	ds.l	1
	xdef	adisk_gap,adisk_fln,adisk_ta0,adisk_ta1,adisk_hz0,adisk_hz1,adisk_tok
adisk_ta0:	ds.b	1	; (stage 89) this read's start and end
adisk_ta1:	ds.b	1
adisk_tok:	ds.b	1	; the end is noted
ad_ion:		ds.b	1
adisk_hz0:	ds.l	1
adisk_hz1:	ds.l	1
ad_ovec:	ds.l	1
	xdef	adisk_noint,adisk_syncs,adisk_nosync	; (stage 90)
adisk_noint:	ds.l	1	; reads whole without the target's INT
adisk_glitch:	ds.l	1	; (stage 92) ends that were none
ad_stw:	ds.l	1
adisk_syncs:	ds.l	1	; ad_sync's calls
adisk_nosync:	ds.l	1	; ... in vain
ad_eat:		ds.l	1	; every byte there since
ad_wr:		ds.l	1	; (stage 91) HZ200 at the last GEMDOS write
	xdef	adisk_late,adisk_latem
adisk_late:	ds.l	1	; ends that came 20 ms+ after the bytes
adisk_latem:	ds.l	1	; the longest, ticks
ad_eset:	ds.b	1
ad_tgt:		ds.b	1
adisk_fln:	ds.w	1	; where a waiting read begins (hw.s dsk_spl)
ad_lock:	ds.b	1	; (stage 88)
adisk_gap:	ds.b	1	; reads keep to the frame's free lines
	even
ad_q_t:		ds.l	1	; the request: target,
ad_q_l:		ds.l	1	; next sector,
ad_q_n:		ds.l	1	; sectors left,
ad_q_b:		ds.l	1	; where to,
ad_q_w:		ds.l	1	; sectors a piece from the hook,
ad_q_c:		ds.l	1	; this piece's
ad_q_at:	ds.l	1	; waiting since
adisk_qtmo:	ds.l	1	; a piece's limit, 200 Hz ticks (C)
adisk_qpc:	ds.l	1	; pieces begun
adisk_qlate:	ds.l	1	; ... by a poll after 50 ms
