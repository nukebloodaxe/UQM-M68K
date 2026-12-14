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
;   end of the transfer (2 s), -3 = the DMA chip's error bit, -4 = flock
;   already held (another disk access running: not now).

	section	.text,code
	xdef	adisk_cmd

DISKCTL	equ	$ffff8604
DMAMODE	equ	$ffff8606
GPIP	equ	$fffffa01
FLOCK	equ	$43e
HZ200	equ	$4ba

adisk_cmd:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	44(sp),d4		; target 0..7
	move.l	48(sp),d5		; LBA
	move.l	52(sp),d6		; count
	move.l	56(sp),d7		; buffer
	lea	DISKCTL.w,a5
	lea	DMAMODE.w,a4
	lea	GPIP.w,a3
	tst.w	FLOCK.w
	bne	.busy
	st	FLOCK.w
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
	bsr	.first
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
	bsr	.first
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
	; comes at its end (the status phase)
	and.l	#$ff,d0
	swap	d0
	move.w	#$000a,d0
	move.l	d0,(a5)
	move.l	HZ200.w,d1
	add.l	#400,d1			; 2 s
.wend:	btst	#5,(a3)
	beq.s	.done
	cmp.l	HZ200.w,d1
	bhi.s	.wend
	moveq	#-2,d0
	bra.s	.end
.done:	move.w	#$090,(a4)		; the DMA status: bit 0 = no error
	move.w	(a4),d1
	move.w	#$08a,(a4)		; the target's status byte
	move.w	(a5),d0
	and.l	#$ff,d0
	bne.s	.end
	btst	#0,d1
	bne.s	.end
	moveq	#-3,d0
.end:	move.w	#$080,(a4)		; as the floppy driver expects it
	sf	FLOCK.w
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
.first:
.mid:	and.l	#$ff,d0
	swap	d0
	move.w	#$008a,d0
.put:	move.l	d0,(a5)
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
