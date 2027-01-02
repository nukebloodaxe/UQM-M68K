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
; hw.s - Atari STE hardware kernel for the UQM port (vasm, -Felf, mot syntax)
; C ABI (m68k SVR4 / gcc): args on the stack (4 bytes each), d0-d1/a0-a1
; scratch, results in d0 (pointers also in a0). Everything here runs in
; supervisor mode (the program calls Super() at start-up).
;
; Provides:
;   hw_init / hw_exit          save/restore vectors, MFP, video, palette
;   hw_set_screen(addr)        video base (any even address, STE)
;   hw_vbl_count               long, incremented every VBL
;   hw_pal_shadow[16]          words, copied to the palette at VBL when
;   hw_pal_dirty               byte != 0
;   hw_border(on)              open the bottom border (240 lines, 50 Hz;
;                              (stage 40) 224 lines at 60 Hz)
;   hw_set_hz(hz60)            (stage 40) 50 or 60 Hz frames
;   hw_set_vofs(bytes)         (stage 40) which 160-byte line of a buffer
;                              is display line 0 (60 Hz: 16 lines spare)
;   kbd_state[128]             bytes, 1 = key down (IKBD scancodes)
;   kbd_fifo / kbd_head/tail   make codes (bit 7 clear) for text input
;   joy_state[2]               bytes: bit0 up 1 down 2 left 3 right 7 fire
;   hw_ticks()                 200 Hz counter ($4ba)

	section	.text,code

	xref	asnd_on,asnd_vbl
	xref	adisk_off,adisk_state	; (stage 65: adisk_state)
	xref	adisk_hook,adisk_fln	; (stage 88, 89)
	xdef	hw_init,hw_exit,hw_set_screen,hw_border,hw_ticks,hw_flip,hw_flip_addr,hw_shown
	xdef	hw_flip_count,hw_vbl_count,hw_pal_shadow,hw_pal_dirty,hw_input_seq
	xdef	kbd_state,kbd_fifo,kbd_head,kbd_tail,joy_state,kbd_latch,joy_latch
	xdef	hw_vbl_lmax,hw_vbl_lwhen,hw_vbl_lcnt
	xdef	hw_vbl_smax,hw_vbl_swhen,hw_vbl_hmax,hw_vbl_hwhen
	xdef	hw_flip_torn,hw_flip_nofix
	xdef	hw_tb_ltgt,hw_tb_larm,hw_tb_lvbl,hw_tb_slack,hw_lean,hw_border_line,hw_vbl_hook,hw_tb_hook,hw_tb_ok,hw_tb_late,hw_tb_last,hw_tb_smax,hw_tb_wrong,hw_tb_wlast,hw_tb_wtgt
	xdef	hw_tb_pmin,hw_tb_pmax,hw_tb_pslow,hw_tb_bhalt,hw_bh_off,hw_blt_hw
	xdef	hw_cb_pend,hw_cb_late,hw_cb_splits,hw_cb_active,hw_cb_lhist,hw_cb_ld
	xdef	hw_border_on,hw_hdsim,hw_hdsim_us,hw_tb_rearm,hw_rearm_off
	xdef	hw_hz60,hw_vofs,hw_set_hz,hw_set_vofs,hw_vis_lines
	; (stage 57) display diagnostics for real hardware (amain.c "video:")
	xdef	hw_bc_ok,hw_bc_late,hw_bc_odd,hw_bc_oddv,hw_bc_oddw,hw_bc_miss
	xdef	hw_bc_mfirst,hw_bc_mlast,hw_bc_skip,hw_bc_dmax,hw_bc_off
	xdef	hw_fp_ok,hw_fp_short,hw_fp_long,hw_fp_min,hw_fp_max,hw_fp_ring
	xdef	hw_fp_ri,hw_fp_exp,hw_fp_off,hw_rw_res,hw_rw_sync,hw_rw_lw,hw_rw_hs
	xdef	hw_rw_last,hw_rw_when,hw_tb_sh,hw_tb_lrd,hw_cb_lrd,hw_cb_lmax
	xdef	hw_rd_busy,hw_old_sync,hw_set_lines,hw_cb_lwhen,hw_tb_lnrd,hw_200
	xdef	hw_bsh,hw_bhold,hw_cb_nowait,hw_cb_tmo
	xdef	hw_cb_lpc,hw_cb_lsr,hw_cb_lpi	; (stage 63)
	xdef	hw_cb_early		; (stage 65)
	xdef	hw_cb_skip,hw_cb_lby,hw_cb_lfl	; (stage 67)
	xdef	cb_left			; (stage 68: asnd_dma.c)
	xdef	cb_chain,cb_full	; (stage 89: adisk.s)
	xdef	hw_cb_wp,hw_cb_wpo,hw_cb_wpmax
	xdef	hw_cb_nomg,hw_cb_mgmin	; (stage 70)
	xdef	hw_cb_chained,hw_cb_chfr,hw_cb_nochain,hw_cb_chlate,hw_cb_chmin	; (stage 71)
	xdef	hw_fp_prev,hw_fp_on,hw_an_ta,hw_an_line,hw_an_vbl	; (stage 58)
	xdef	hw_bt_force,hw_bt_off,hw_bt_fr,hw_bt_n,hw_bt_end,hw_bt_lt	; (stage 82)
	xdef	hw_bt_lmax,hw_bt_arm,old_tdd,old_tdc
	xdef	hw_cb_nmln,hw_cb_nmbl
	xdef	tb_seen
	xdef	hw_ln_fr,hw_ln_n,hw_ln_late,hw_ln_dis,cb_lnmin	; (stage 85)
	xdef	hw_tb_none,hw_tb_nwhen		; (stage 84)

PAL	equ	$ffff8240
VBASEH	equ	$ffff8201
VBASEM	equ	$ffff8203
VBASEL	equ	$ffff820d
SYNC	equ	$ffff820a
VCNTL	equ	$ffff8209
ACIA	equ	$fffffc00
MIDI	equ	$fffffc04
IERA	equ	$fffffa07
IERB	equ	$fffffa09
ISRA	equ	$fffffa0f
ISRB	equ	$fffffa11
IMRA	equ	$fffffa13
IMRB	equ	$fffffa15
TBCR	equ	$fffffa1b
TBDR	equ	$fffffa21
TACR	equ	$fffffa19		; (stage 57) Timer A: the frame timer
TADR	equ	$fffffa1f
TCDCR	equ	$fffffa1d		; (stage 82) Timer C (high) / D (low)
TDDR	equ	$fffffa25		; (stage 82) Timer D: the border's clock
VR	equ	$fffffa17

; ---------------------------------------------------------------- init
hw_init:
	movem.l	d0-d7/a0-a6,-(sp)
	move.w	sr,-(sp)
	move.w	#$2700,sr
	; save state
	; (stage 95) the YM2149 quiet: the desktop's last key click leaves its
	; tone on under a volume of 0 (nothing of the game's uses the chip)
	move.b	#7,$ffff8800.w
	move.b	$ffff8800.w,d0
	or.b	#$3f,d0			; tones and noises off, the ports as they are
	move.b	d0,$ffff8802.w
	move.b	#8,$ffff8800.w
	clr.b	$ffff8802.w
	move.b	#9,$ffff8800.w
	clr.b	$ffff8802.w
	move.b	#10,$ffff8800.w
	clr.b	$ffff8802.w
	move.l	$70.w,old_vbl
	move.l	$118.w,old_acia
	move.l	$120.w,old_tb
	move.l	$114.w,old_tc
	move.b	IERA.w,old_iera
	move.b	IMRA.w,old_imra
	move.b	TBCR.w,old_tbcr
	move.b	TBDR.w,old_tbdr
	move.b	SYNC.w,old_sync
	move.b	SYNC.w,hw_old_sync	; (stage 57) the desktop's rate, for C
	move.b	TACR.w,old_tacr		; (stage 57) Timer A: free-running at
	clr.b	TACR.w			; 2.4576 MHz / 200 (81.4 us a tick),
	bclr	#5,IERA.w		; no interrupt - the VBL reads its count
	bclr	#5,IMRA.w		; (the frame's length, hw_fp_*)
	clr.b	TADR.w			; (0 = 256)
	tst.b	hw_fp_off
	bne.s	.nfp
	move.b	#7,TACR.w
.nfp:	sf	hw_fp_on
	; (stage 82) Timer D free-running at 2.4576 MHz / 4 over 256 ticks:
	; the border switch's clock while the DMA may take the bus. TOS uses
	; it for the serial port's baud rate (no interrupt): its reload value
	; (the largest count seen) and prescaler are put back at hw_exit
	move.b	TCDCR.w,d0
	and.b	#7,d0
	move.b	d0,old_tdc
	moveq	#0,d1
	move.w	#2000,d2
.td:	move.b	TDDR.w,d0
	cmp.b	d1,d0
	bls.s	.td1
	move.b	d0,d1
.td1:	dbf	d2,.td
	move.b	d1,old_tdd
	and.b	#$f0,TCDCR.w		; stopped: the data write loads the count
	clr.b	TDDR.w			; (0 = 256)
	or.b	#1,TCDCR.w		; / 4
	move.b	VBASEH.w,old_vb
	move.b	VBASEM.w,old_vb+1
	move.b	VBASEL.w,old_vb+2
	movem.l	PAL.w,d0-d7
	movem.l	d0-d7,old_pal
	; clear input state
	lea	kbd_state,a0
	moveq	#128/4-1,d0
.c:	clr.l	(a0)+
	dbf	d0,.c
	clr.w	joy_state
	move.b	#1,hw_joy0_ok		; (stage 98)
	clr.w	kbd_head
	clr.w	kbd_tail
	; install handlers
	move.l	#vbl,$70.w
	move.l	#acia,$118.w
	move.l	#timer_b,$120.w
	move.l	#timer_c,$114.w
	clr.b	TBCR.w
	bset	#0,IERA.w		; timer B enabled, masked until used
	bclr	#0,IMRA.w
	; (stage 57) the desktop's rate kept until C chooses (agfx.c
	; atari_set_display: the saved choice, else the desktop's rate) -
	; stage 1-56 forced 50 Hz here, so a 60 Hz desktop's monitor or
	; scaler had to sync to 50 Hz and then perhaps back to 60
	and.b	#2,SYNC.w		; (internal sync)
	btst	#1,SYNC.w
	bne.s	.i50
	st	hw_hz60
	move.w	#205,hw_fp_exp
	move.l	#216*160,flip_lim
	move.w	#224,hw_vis_lines
.i50:	move.w	(sp)+,sr
	; IKBD: joystick event mode, mouse off
	moveq	#$12,d0			; disable mouse
	bsr	ikbd_send
	moveq	#$14,d0			; joystick event reporting
	bsr	ikbd_send
	movem.l	(sp)+,d0-d7/a0-a6
	rts

hw_exit:
	movem.l	d0-d7/a0-a6,-(sp)
	jsr	adisk_off		; (stage 62) a disk read's end, the traps back
	clr.b	$ffff8901.w		; DMA sound off
	move.w	sr,-(sp)
	move.w	#$2700,sr
	clr.b	TBCR.w
	move.b	old_tbdr,TBDR.w
	move.b	old_tbcr,TBCR.w
	clr.b	TACR.w			; (stage 57) Timer A as it was
	move.b	old_iera,IERA.w
	move.b	old_imra,IMRA.w
	move.b	old_tacr,TACR.w
	and.b	#$f0,TCDCR.w		; (stage 82) Timer D as it was
	move.b	old_tdd,TDDR.w
	move.b	old_tdc,d0
	or.b	d0,TCDCR.w
	move.l	old_vbl,$70.w
	move.l	old_acia,$118.w
	move.l	old_tb,$120.w
	move.l	old_tc,$114.w
	move.b	old_sync,SYNC.w
	move.b	old_vb,VBASEH.w
	move.b	old_vb+1,VBASEM.w
	move.b	old_vb+2,VBASEL.w
	movem.l	old_pal,d0-d7
	movem.l	d0-d7,PAL.w
	move.w	(sp)+,sr
	moveq	#$08,d0			; mouse relative mode again
	bsr	ikbd_send
	movem.l	(sp)+,d0-d7/a0-a6
	rts

; d0.b -> IKBD (polled)
ikbd_send:
.w:	btst	#1,ACIA.w
	beq.s	.w
	move.b	d0,ACIA+2.w
	rts

hw_ticks:
	move.l	$4ba.w,d0
	rts

; void hw_set_screen(void *addr)
; (stage 17) The base registers take effect at the next VBL: the border
; target moves only then, through the flip path (flip_armed: the VBL
; moves it once the counter is latched into the new screen). Setting it
; here at once made Timer B wait for an address in a screen not on
; display for the rest of the frame: 50/60 Hz switched on a wrong line,
; the bottom 40 lines shown plane-shifted ("flashing" in the Sol view).
hw_set_screen:
	move.l	4(sp),d0
	move.w	sr,-(sp)
	move.w	#$2700,sr
	move.l	d0,hw_shown
	clr.l	hw_flip_addr		; (a flip still pending is superseded)
	add.l	hw_vofs,d0		; (stage 40) display line 0 of the buffer
	move.l	d0,flip_armed
	move.w	(sp)+,sr
	; (stage 40) mid, high, then low: on the STE a write to the high or
	; mid byte clears the low one (a view offset is not 256-aligned), so
	; low comes last; mid first, so that a base the counter's reload
	; (lines 310-312 / 260-262) catches half written differs from both
	; screens in its middle byte - what hw_flip's torn check looks for
	; (high first: a mix 64 KB from the old base, taken for a carry)
	ror.w	#8,d0
	move.b	d0,VBASEM.w
	rol.w	#8,d0
	swap	d0
	move.b	d0,VBASEH.w
	swap	d0
	move.b	d0,VBASEL.w
	rts

; void hw_flip(void *addr): show addr from the next VBL on (hw_flip_addr
; reads non-zero until then)
hw_flip:
	move.l	4(sp),d0
	move.w	sr,-(sp)
	move.w	#$2700,sr		; (stage 19: nothing in between - the two
					; counter reads below must be ~100 cycles
					; apart; Timer B waits at most ~250 cycles,
					; the border's handler allows for 1300+;
					; stage 63: a band split ~200 since
					; cb_split's lean entry - keep this short)
	move.l	d0,hw_flip_addr
	add.l	hw_vofs,d0		; (stage 40) the base the counter starts at
	; while the video counter is well inside the displayed lines, the
	; next base latch (at the frame's end) is far away: write the base
	; now, so the flip completes at the next VBL. Otherwise (near the
	; end of the display or in the border) the VBL handler writes it.
	move.l	a0,-(sp)
	lea	$ffff8203.w,a0
	movep.l	0(a0),d1
	and.l	#$00ffffff,d1
	sub.l	hw_shown,d1
	sub.l	hw_vofs,d1
	cmp.l	flip_lim,d1		; 236 lines (50 Hz), 216 (60 Hz: 224 shown)
	bhs	.defer
	move.l	d0,flip_armed
	; (stage 40) mid, high, then low: on the STE a write to the high or
	; mid byte clears the low one (a view offset is not 256-aligned), so
	; low comes last; mid first, so that a base the counter's reload
	; (lines 310-312 / 260-262) catches half written differs from both
	; screens in its middle byte - what hw_flip's torn check looks for
	; (high first: a mix 64 KB from the old base, taken for a carry)
	ror.w	#8,d0
	move.b	d0,VBASEM.w
	rol.w	#8,d0
	swap	d0
	move.b	d0,VBASEH.w
	swap	d0
	move.b	d0,VBASEL.w
	; (stage 19) The rare frame without the bottom border, found: on
	; the STE the video counter is reloaded from the base registers all
	; through the frame's last three lines (310-312), so a base written
	; there goes into the counter byte by byte - and the counter reads
	; "at the shown screen's start", so the test above lets it through.
	; When the frame ends between two of the bytes the counter keeps a
	; mix (s02, VBL 24239: 38e800 from 387a00 -> 39e800): one frame
	; shown from 176 lines into the old screen and, the VBL handler
	; not finding the counter in either screen, the next frame's border
	; armed for the wrong one. Seen from here: the counter is not the
	; new base and not where it was (give or take two lines of display).
	; The counter is writable on the STE: it gets the new base whole,
	; and the VBL handler (pending or about to be) finds the flip done.
	tst.b	hw_flip_nofix		; (NOFLIPFX.TST: as before stage 19)
	bne.s	.defer
	move.l	d1,d0			; where the counter was, past hw_shown
	movep.l	0(a0),d1
	and.l	#$00ffffff,d1
	cmp.l	flip_armed,d1
	beq.s	.defer			; reloaded with the new base, whole
	move.l	d1,-(sp)
	sub.l	hw_shown,d1
	sub.l	hw_vofs,d1
	sub.l	d0,d1			; how far it moved since the first read
	; As it was, or the display moving on: fine. A read while the counter
	; counts can be 256 or 65536 off (its three bytes are read one after
	; the other, a carry in between), so: within 1024 of 0, -65536 or
	; +65536. A mix of two bases is none of these (the screens are 46 KB
	; apart and 256-aligned: it differs in the middle byte).
	add.l	#1024,d1
	cmp.l	#2048,d1
	bls.s	.same
	add.l	#65536,d1
	cmp.l	#2048,d1
	bls.s	.same
	sub.l	#131072,d1
	cmp.l	#2048,d1
	bls.s	.same
	movep.l	0(a0),d1		; ... and it must stand still
	and.l	#$00ffffff,d1
	cmp.l	(sp),d1
	bne.s	.same
	move.l	flip_armed,d0
	move.b	d0,$ffff8209.w
	lsr.l	#8,d0
	move.b	d0,$ffff8207.w
	lsr.l	#8,d0
	move.b	d0,$ffff8205.w
	addq.l	#1,hw_flip_torn
.same:	addq.l	#4,sp
.defer:	move.l	(sp)+,a0
	move.w	(sp)+,sr
	rts

; void hw_border(int on)
hw_border:
	tst.l	4(sp)
	sne	border_on
	rts

; (stage 40) void hw_set_hz(int hz60): 50 or 60 Hz frames from now on.
; The GLUE compares its line counter with each rate's values (end of the
; display, end of the frame) for equality: a rate written past the new
; rate's end-of-frame line (a 60 Hz write on lines 263-312) would miss it
; and run the counter round once - a frame of ~770 lines. Written while
; the display is well inside its first 150 lines, the frame just ends at
; the new rate's lines (one short or long frame, no roll). Waits up to two
; frames for that; returns at once when the rate is already set.
hw_set_hz:
	tst.l	4(sp)
	sne	d1
	cmp.b	hw_hz60,d1
	beq	.x
	movem.l	d2-d3/a0,-(sp)
	lea	$ffff8205.w,a0
	move.l	$4ba.w,d3
	add.l	#10,d3			; (50 ms: not our screen - write anyway)
.w:	move.w	sr,-(sp)
	move.w	#$2700,sr
	movep.l	-2(a0),d0		; $ffff8203..9: counter high/mid/low
	and.l	#$00ffffff,d0
	move.l	border_target,d2
	sub.l	#199*160,d2		; display base
	sub.l	d2,d0
	sub.l	#40*160,d0
	cmp.l	#100*160,d0		; display lines 40-140
	blo.s	.go
	move.w	(sp)+,sr
	cmp.l	$4ba.w,d3
	bhi.s	.w
	move.w	sr,-(sp)
	move.w	#$2700,sr
.go:	move.b	d1,hw_hz60
	sf	hw_fp_on		; (stage 57) one frame of the old length
	beq.s	.h50
	clr.b	SYNC.w			; 60 Hz
	move.l	#216*160,flip_lim
	move.w	#224,hw_vis_lines
	move.w	#205,hw_fp_exp		; 263 x 508 cycles: 16.68 ms
	bra.s	.hd
.h50:	move.b	#2,SYNC.w		; 50 Hz
	move.l	#236*160,flip_lim
	move.w	#240,hw_vis_lines
	move.w	#246,hw_fp_exp		; 313 x 512: 20.01 ms
.hd:	tst.b	hw_200			; (stage 57) no overscan: 200 lines
	beq.s	.hd2
	move.l	#196*160,flip_lim
	move.w	#200,hw_vis_lines
.hd2:	move.w	(sp)+,sr
	movem.l	(sp)+,d2-d3/a0
.x:	rts

; (stage 57) void hw_set_lines(int n200): 1 = no overscan - the bottom
; border stays closed (no rate switch at all: 200 lines, the safe picture
; for monitors and scalers that dislike the border trick), 0 = open it.
hw_set_lines:
	move.w	sr,-(sp)
	move.w	#$2700,sr
	tst.l	6(sp)
	sne	hw_200
	seq	border_on
	bne.s	.l200
	move.l	#236*160,flip_lim
	move.w	#240,hw_vis_lines
	tst.b	hw_hz60
	beq.s	.x
	move.l	#216*160,flip_lim
	move.w	#224,hw_vis_lines
	bra.s	.x
.l200:	move.l	#196*160,flip_lim	; the counter stands still from 200
	move.w	#200,hw_vis_lines
.x:	move.w	(sp)+,sr
	rts

; (stage 40) void hw_set_vofs(long bytes): display line 0 shows the
; buffer's byte 'bytes' (a multiple of 160) from the next flip or
; hw_set_screen on; hw_shown stays the buffer's address for C.
hw_set_vofs:
	move.l	4(sp),hw_vofs
	rts

; (stage 38) void hw_hdsim(long bytes) - SLOWHD.TST: what a real hard disk
; read does to interrupts. Iron Seed's HWCHECK on a real STE and Mega STE
; (Project ref-hwcheck-measurements.md): while a hard disk read runs, 80-98 %
; of Timer B interrupts arrive late, by up to ~5 lines - the driver holds
; the interrupt mask. Hatari's and Steem's GEMDOS drives never do. After
; each read the caller makes here: as long as the real STE's reads took
; (3.5 ms + 0.72 us a byte: 16 KB 15 ms, 64 KB 50 ms) the mask at 7 in
; 300 us bursts (4.7 lines) with 20 us open between them.
hw_hdsim:
	move.l	4(sp),d0
	lsr.l	#8,d0
	mulu	#185,d0			; 0.72 us a byte
	add.l	#3500,d0		; microseconds
	bra.s	hdsim_us
; (stage 60) void hw_hdsim_us(long us): the same for a given time (a model
; of a slower disk: SLOWX2 / SLOWX3 / SLOWJIT.TST, asnd_dma.c)
hw_hdsim_us:
	move.l	4(sp),d0
	cmp.l	#320*65000,d0
	blo.s	hdsim_us
	move.l	#320*65000,d0
hdsim_us:	divu	#320,d0			; bursts (bytes < 16 MB)
	tst.w	d0
	beq.s	.z
	move.w	sr,-(sp)
.b:	move.w	#$2700,sr
	move.w	#239,d1			; 240 x 10 cycles = 300 us at 8 MHz
.l:	dbf	d1,.l
	move.w	(sp),sr
	moveq	#15,d1			; 20 us open
.l2:	dbf	d1,.l2
	subq.w	#1,d0
	bne.s	.b
	move.w	(sp)+,sr
.z:	rts

; ---------------------------------------------------------------- VBL
vbl:
	movem.l	d0-d7/a0-a1,-(sp)
	addq.l	#1,hw_vbl_count
	; (stage 57) the frame's length: Timer A's ticks since the last VBL
	; (12288 Hz; 246 a 50 Hz frame, 205 a 60 Hz one). A frame of another
	; length is what makes a monitor or scaler lose its lock (a roll, a
	; black screen while it syncs again) - or a VBL held off (then the
	; next one is short by as much: hw_vbl_lmax says which).
	move.b	TADR.w,d0
	tst.b	hw_fp_on
	beq.s	.fp9
	move.b	hw_fp_prev,d1
	sub.b	d0,d1			; (a down counter)
	and.w	#$ff,d1
	cmp.w	hw_fp_min,d1
	bhs.s	.fp1
	move.w	d1,hw_fp_min
.fp1:	cmp.w	hw_fp_max,d1
	bls.s	.fp2
	move.w	d1,hw_fp_max
.fp2:	move.w	d1,d2
	sub.w	hw_fp_exp,d2
	cmp.w	#-FP_TOL,d2
	blt.s	.fps
	cmp.w	#FP_TOL,d2
	bgt.s	.fpl
	addq.l	#1,hw_fp_ok
	bra.s	.fp9
.fps:	addq.l	#1,hw_fp_short
	bra.s	.fpr
.fpl:	addq.l	#1,hw_fp_long
.fpr:	moveq	#0,d2			; the last 8: VBL number, ticks
	move.b	hw_fp_ri,d2
	addq.b	#1,hw_fp_ri
	and.w	#7,d2
	lsl.w	#3,d2
	lea	hw_fp_ring,a0
	move.l	hw_vbl_count,0(a0,d2.w)
	move.w	d1,4(a0,d2.w)
.fp9:	move.b	d0,hw_fp_prev
	st	hw_fp_on
	; (stage 57) the border check armed by timer_b_border never fired: no
	; display lines below line 199 - the bottom border did not open
	; (stage 84) All of this here, nothing in timer_b_border: with bands
	; below the border it has no cycle to spare (110 more made every
	; frame's second split below it late in Steem).
	move.l	hw_tb_ok,d1		; switches made, late, wrong so far:
	add.l	hw_tb_late,d1		; did the border's interrupt come this
	add.l	hw_tb_wrong,d1		; frame?
	cmp.l	tb_seen,d1
	beq.s	.bs1
	move.l	d1,tb_seen
	; bands below the border were not checked: their splits count display
	; lines, so with the border shut the first never fires and cb_left
	; stands (all done: 0)
	tst.w	cb_left
	bne.s	.bcm
	bra.s	.bs2
.bs1:	tst.b	tb_want			; a frame that should have opened the
	beq.s	.bs2			; border and whose interrupt never came:
	addq.l	#1,hw_tb_none		; none of the counters below saw those
	move.l	hw_vbl_count,hw_tb_nwhen ; (the chain's lost arm, stage 71-83:
					; 25 black-bottomed frames in a row,
					; "NOT opened 0" in the log)
.bs2:	tst.b	bchk_on
	beq.s	.bc9
	sf	bchk_on
	; ...unless the lines came and only the interrupt was held off (a
	; disk read): Timer B then has counted some or all of them
	btst	#0,$fffffa0b.w		; IPRA: its interrupt pending
	bne.s	.bcl
	move.b	TBDR.w,d0
	cmp.b	bchk_n,d0
	beq.s	.bcm
.bcl:	move.b	#$fe,$fffffa0b.w	; (not to fire later, out of place)
	addq.l	#1,hw_bc_late
	bra.s	.bc9
.bcm:	addq.l	#1,hw_bc_miss
	move.b	#BT_ARM,hw_bt_fr	; (stage 82) the timed switch a while
	addq.l	#1,hw_bt_arm
	move.l	hw_vbl_count,hw_bc_mlast
	tst.l	hw_bc_mfirst
	bne.s	.bc9
	move.l	hw_vbl_count,hw_bc_mfirst
.bc9:	move.b	border_on,tb_want
	tst.b	hw_bt_fr		; (stage 82) frames left timed
	beq.s	.bc10
	subq.b	#1,hw_bt_fr
.bc10:
	; (stage 57) the video registers as the game set them: low resolution,
	; the rate, no line offset or fine scroll. Something else changing
	; them (an accessory, a driver, TOS) is counted and put right.
	move.b	hw_vbl_count+3,d0	; (every 8th VBL: a change lasts)
	and.b	#7,d0
	bne	.rw5
	move.b	$ffff8260.w,d0
	and.b	#3,d0
	beq.s	.rw1
	addq.l	#1,hw_rw_res
	moveq	#1,d1
	bsr	rw_note
	clr.b	$ffff8260.w
.rw1:	move.b	SYNC.w,d0
	and.b	#3,d0
	moveq	#2,d1
	tst.b	hw_hz60
	beq.s	.rw2
	moveq	#0,d1
.rw2:	cmp.b	d1,d0
	beq.s	.rw3
	addq.l	#1,hw_rw_sync
	move.b	d1,-(sp)
	moveq	#2,d1
	bsr	rw_note
	move.b	(sp)+,SYNC.w
.rw3:	move.b	$ffff820f.w,d0
	beq.s	.rw4
	addq.l	#1,hw_rw_lw
	moveq	#3,d1
	bsr	rw_note
	clr.b	$ffff820f.w
.rw4:	move.b	$ffff8265.w,d0
	and.b	#15,d0
	beq.s	.rw5
	addq.l	#1,hw_rw_hs
	moveq	#4,d1
	bsr	rw_note
	clr.b	$ffff8265.w
.rw5:
	; (stage 18) how late is this VBL? On time the video counter stands
	; at the base of the screen about to show (the one on display or the
	; armed one); bytes past it = lines already shown. Max and count of
	; VBLs 8+ lines late (hw_vbl_lmax, hw_vbl_lcnt, UQM.LOG at exit).
	lea	$ffff8203.w,a0
	movep.l	0(a0),d1
	and.l	#$00ffffff,d1
	move.l	d1,d2
	move.l	border_target,d0
	sub.l	#199*160,d0
	sub.l	d0,d1			; past the shown screen's base
	move.l	flip_armed,d0
	beq.s	.lt1
	sub.l	d0,d2			; past the armed one's
	cmp.l	d1,d2
	bhs.s	.lt1
	move.l	d2,d1
.lt1:	cmp.l	#290*160,d1		; in neither: not ours (TOS start-up)
	bhs.s	.lt3
	cmp.l	hw_vbl_lmax,d1
	bls.s	.lt2
	move.l	d1,hw_vbl_lmax
	move.l	hw_vbl_count,hw_vbl_lwhen
.lt2:	cmp.l	#160*8,d1
	blo.s	.lt3
	addq.l	#1,hw_vbl_lcnt
.lt3:
	; screen flip, two VBLs: the base registers are copied into the video
	; counter before this handler runs, so a write here shows from the
	; NEXT frame on; Timer B's border target follows one VBL later.
	move.l	flip_armed,d0
	beq.s	.na
	; armed: on display once the latched video counter points into it
	; (the counter does not move before display line 0)
	lea	$ffff8203.w,a0
	movep.l	0(a0),d1
	and.l	#$00ffffff,d1
	sub.l	d0,d1
	cmp.l	#160*8,d1
	bhs.s	.nf			; not latched yet: next VBL
	add.l	#199*160,d0
	move.l	d0,border_target
	move.l	flip_armed,d0
	sub.l	hw_vofs,d0		; (stage 40) C sees the buffer
	move.l	d0,hw_shown
	clr.l	flip_armed
	clr.l	hw_flip_addr		; done: the new screen is on display
	addq.l	#1,hw_flip_count
	bra.s	.nf
.na:	move.l	hw_flip_addr,d0
	beq.s	.nf
	add.l	hw_vofs,d0
	move.l	d0,flip_armed
	; (stage 40) mid, high, then low: on the STE a write to the high or
	; mid byte clears the low one (a view offset is not 256-aligned), so
	; low comes last; mid first, so that a base the counter's reload
	; (lines 310-312 / 260-262) catches half written differs from both
	; screens in its middle byte - what hw_flip's torn check looks for
	; (high first: a mix 64 KB from the old base, taken for a carry)
	ror.w	#8,d0
	move.b	d0,VBASEM.w
	rol.w	#8,d0
	swap	d0
	move.b	d0,VBASEH.w
	swap	d0
	move.b	d0,VBASEL.w
.nf:
	tst.l	hw_cb_active		; bands: the top's colours every frame
	bne.s	.wp
	tst.b	hw_pal_dirty
	beq.s	.np
.wp:	clr.b	hw_pal_dirty
	movem.l	hw_pal_shadow,d0-d7
	movem.l	d0-d7,PAL.w
.np:
	clr.b	TBCR.w
	; (stage 58) the border's Timer B 2 lines earlier while a disk read
	; runs: a real STE's hard disk driver holds the interrupt mask up to
	; ~5 lines (HWCHECK), and the borders lost in Hatari's model of it
	; (SLOWHD.TST) came less than a line past the sync point. 3 lines of
	; slack -> 5; the handler polls the 2 lines at IPL 7 meanwhile
	move.w	hw_border_line,d0
	tst.b	hw_rd_busy
	bne.s	.be0
	cmp.b	#1,adisk_state		; (stage 82) an own read in flight, a
	beq.s	.be0			; slowed CPU, the timed switch on: the
	tst.b	cb_chain		; same 2 lines (at half speed the
	bne.s	.be0			; handler's way to the sync point took
	tst.b	hw_bt_fr		; most of the old slack)
	bne.s	.be0
	tst.b	hw_bt_force
	beq.s	.be
.be0:	subq.w	#2,d0
.be:	move.w	d0,hw_bl_eff
	; raster bands (comm screens): a new table from C takes effect here
	move.l	hw_cb_pend,d0
	beq.s	.cbk
	clr.l	hw_cb_pend
	cmp.l	#-1,d0
	bne.s	.cbs
	moveq	#0,d0
.cbs:	move.l	d0,hw_cb_active
.cbk:	clr.b	cb_tob
	; (stage 85) an own ACSI read whose DMA really runs now: adisk_state
	; says "running" until main code looks, ~25 ms on average after the
	; target's INT (GPIP bit 5 low)
	sf	hw_dma_live
	cmp.b	#1,adisk_state
	bne.s	.dl1
	btst	#5,$fffffa01.w
	sne	hw_dma_live
.dl1:	sf	cb_chain		; (stage 71) chained splits this frame:
	tst.b	cb_chainf		; while a slowed CPU was seen in the
	beq.s	.cbk1			; last CB_CHAIN_FR frames
	subq.b	#1,cb_chainf
	st	cb_chain
	addq.l	#1,hw_cb_chfr
.cbk1:	tst.b	hw_dma_live		; (stage 85) known slowed: chained from
	beq.s	.cbk2			; the first split on, not after a late one
	tst.b	cb_chain
	bne.s	.cbk2
	st	cb_chain
	addq.l	#1,hw_cb_chfr
.cbk2:	move.l	hw_cb_active,d0
	beq	.nocb
	move.l	d0,a0
	move.w	(a0)+,cb_left		; splits this frame
	beq	.nocb
	; (stage 40) entries at line 0: above the display (a view offset):
	; their colours are the top's
.top:	tst.w	CB_LINE(a0)
	bgt.s	.tp1
	lea	CB_COL(a0),a1
	tst.l	(a0)
	bpl.s	.tp0
	lea	hw_pal_shadow,a1
.tp0:	movem.l	(a1),d0-d7
	movem.l	d0-d7,PAL.w
	lea	CB_SIZE(a0),a0
	subq.w	#1,cb_left
	beq	.nocb
	bra.s	.top
.tp1:	move.l	a0,cb_ptr
	move.w	cb_left,cb_full		; (stage 89) splits this frame
	move.l	border_target,d0	; base of the buffer on display
	sub.l	#199*160,d0
	move.l	d0,cb_base
	move.l	#cb_split,cb_vec	; (stage 77) this frame's handler (cb_nxt)
	tst.b	border_on		; (stage 70) 200 lines: stage 69's
	bne.s	.tpv
	move.l	#cb_split2,cb_vec
.tpv:	move.w	hw_vis_lines,d0		; (stage 77) cb_split's anchor check:
	sub.w	#40,d0			; the display's last 40 lines
	move.w	d0,cb_alim
	; (stage 85) lean splits (cb_lnf, cb_lean) for a table that ends above
	; the border (a conversation's window), while nothing slows the CPU
	tst.b	cb_lnoff		; (frames left without, after a late one)
	beq.s	.ln1
	subq.b	#1,cb_lnoff
	bra.s	.nln
.ln1:	tst.b	hw_ln_dis		; NOLEANB.TST
	bne.s	.nln
	tst.b	cb_chain
	bne.s	.nln
	tst.b	hw_rd_busy
	bne.s	.nln
	move.w	cb_left,d0
	cmp.w	#4,d0
	blo.s	.nln
	subq.w	#1,d0
	mulu	#CB_SIZE,d0
	cmp.w	#190,CB_LINE(a0,d0.l)
	bhs.s	.nln
	move.w	cb_left,cb_lnn
	addq.l	#1,hw_ln_fr
	move.l	#cb_lnf,$120.w
	lea	cb_lnt50(pc),a1
	tst.b	hw_hz60
	beq.s	.ln2
	lea	cb_lnt60(pc),a1
.ln2:	move.l	a1,cb_lntab
	move.w	CB_LINE(a0),d0		; fire at the end of line L-3
	subq.w	#2,d0
	bgt.s	.te3
	moveq	#1,d0
	bra.s	.te3
.nln:	move.l	a0,a1			; (stage 63) the first split made ready,
	bsr	cb_nxt			; Timer B's vector set
	move.w	CB_LINE(a0),d0		; first split's line L: fire at the
	subq.w	#1,d0			; end of line L-2 (L-1 DE ends)
	; (stage 65) a line earlier while an ACSI transfer may run; (stage
	; 70) always with the border opened - see cb_split
	tst.b	border_on
	bne.s	.te1
	tst.b	hw_rd_busy
	bne.s	.te1
	cmp.b	#1,adisk_state
	bne.s	.te2
.te1:	cmp.w	#2,d0
	blo.s	.te2
	subq.w	#1,d0
.te2:	tst.b	cb_chain		; (stage 71) chaining: a line earlier
	beq.s	.te3			; still (the first look's prologue at
	cmp.w	#2,d0			; half speed is ~2 lines)
	blo.s	.te3
	subq.w	#1,d0
.te3:	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
	bset	#0,IMRA.w
	bra.s	.nb
.nocb:	clr.w	cb_left
	move.l	#timer_b,$120.w		; (stage 63)
	tst.b	border_on
	beq.s	.nb
	move.b	hw_bl_eff+1,TBDR.w	; lines to count (stage 58: hw_bl_eff)
	move.b	#8,TBCR.w		; event count mode (DE)
	bset	#0,IMRA.w
.nb:
	tst.b	asnd_on			; DMA sound: keep its ring filled
	beq.s	.nsnd
	move.l	$4ba.w,-(sp)		; (stage 19: its time in 200 Hz ticks)
	movem.l	a2-a3,-(sp)		; (asnd_vbl is C: d0-d1/a0-a1 scratch;
	jsr	asnd_vbl		;  its asm helpers keep the rest)
	movem.l	(sp)+,a2-a3
	move.l	$4ba.w,d0
	sub.l	(sp)+,d0
	cmp.l	hw_vbl_smax,d0
	bls.s	.nsnd
	move.l	d0,hw_vbl_smax
	move.l	hw_vbl_count,hw_vbl_swhen
.nsnd:
	move.l	hw_vbl_hook,d0
	beq.s	.nh
	move.l	d0,a0
	move.l	$4ba.w,-(sp)
	jsr	(a0)
	move.l	$4ba.w,d0
	sub.l	(sp)+,d0
	cmp.l	hw_vbl_hmax,d0
	bls.s	.nh
	move.l	d0,hw_vbl_hmax
	move.l	hw_vbl_count,hw_vbl_hwhen
.nh:
	; (stage 72) the last frame's least first-look margin (cb_split's,
	; no work added there: its tail is tight - the next split, armed at
	; the start, fires two lines after the write) into hw_cb_mghist:
	; frames whose least was under 16, 32, 64, 128, 256 bytes, more
	move.w	cb_fmin,d0
	cmp.w	#$7fff,d0
	beq.s	.nm
	move.w	#$7fff,cb_fmin
	cmp.w	hw_cb_mgmin,d0
	bhs.s	.nm0
	move.w	d0,hw_cb_mgmin
.nm0:	lea	hw_cb_mghist,a0
	moveq	#4,d1			; (16 << 4 = 256)
.nm1:	cmp.w	#16,d0
	blo.s	.nm2
	addq.l	#4,a0
	lsr.w	#1,d0
	dbra	d1,.nm1
.nm2:	addq.l	#1,(a0)
.nm:
	; (stage 98) the ACIAs' interrupt line (GPIP 4) low with nobody at it:
	; the MFP wants an edge, so none would ever come again, keys and sticks
	; stay as they were. The ACIA's handler runs at IPL 5: this one never
	; stands over it, and an interrupt just coming is taken by the nops
	btst	#4,$fffffa01.w
	bne.s	.acl
	nop
	nop
	btst	#4,$fffffa01.w
	bne.s	.acl
	move.w	sr,-(sp)
	move.w	#$2600,sr		; (no MFP interrupt inside)
	bsr	acia_drain
	move.w	(sp)+,sr
	addq.l	#1,hw_acia_stuck
	addq.l	#1,hw_input_seq
.acl:	movem.l	(sp)+,d0-d7/a0-a1
	; (stage 98) Control + Alt + Undo held for 4 s: the game did not take
	; it (ainput.c quits at once), so it hangs: out through the crash
	; handler, which logs where (on the stack: SR, PC, as for it)
	tst.b	kbd_state+$61
	bne	.undo
.nhang:	tst.b	hw_lean
	beq.s	.tos
	; lean (battle): TOS's VBL work (floppy, cursor, VBL queue) only
	; every 8th frame; its frame counters still move
	subq.b	#1,vbl_div
	bcs.s	.tos8
	addq.l	#1,$466.w		; _frclock
	addq.l	#1,$462.w		; _vbclock
	rte
.tos8:	move.b	#6,vbl_div		; (7 skipped, then TOS)
.tos:	move.l	old_vbl,-(sp)
	rts

.undo:	tst.b	kbd_state+$1d
	beq.s	.un
	tst.b	kbd_state+$38
	beq.s	.un
	addq.w	#1,hang_n
	cmp.w	#200,hang_n
	blo	.nhang
	move.w	#9,hw_crash_vec
	bra	cr_g1
.un:	clr.w	hang_n
	bra	.nhang

; (stage 57) d1 = which register (1 res, 2 sync, 3 line offset, 4 fine
; scroll), d0 = the value found: kept for UQM.LOG (the last one)
rw_note:
	lsl.w	#8,d1
	move.b	d0,d1
	move.w	d1,hw_rw_last
	move.l	hw_vbl_count,hw_rw_when
	rts

FP_TOL	equ	8			; ticks (0.65 ms, ~10 lines): VBL jitter (TOS's Timer C,
					; ~1100 cycles at IPL 5, holds the VBL off),
					; NTSC v PAL clocks (244.5 v 245.8)

; ---------------------------------------------------------------- Timer C
; 200 Hz. Lean (battle): only the $4ba tick counter (UQM's clock); key
; repeat, sound and etv_timer (GEM) are TOS's and not needed then.
timer_c:
	tst.b	hw_lean
	beq.s	.tct
	addq.l	#1,$4ba.w
	bclr	#5,ISRB.w
	rte
.tct:	move.w	#$2500,sr		; Timer B (border, bands) may interrupt
	move.l	old_tc,-(sp)		; TOS's handler: its 50 Hz part runs
	rts				; ~1100 cycles, twice that under a blit

; ---------------------------------------------------------------- Timer B
; Bottom border: Timer B fires at the end of displayed line 199's DE; we
; wait for the video counter to move into the border and flip to 60 Hz
; for a moment so the 50 Hz vertical-end check is missed.
timer_b:
	tst.b	bchk_on			; (stage 57) the border's check below it
	bne	tb_check
	tst.b	cb_tob			; a band chain handing over to the
	bne.s	timer_b_border		; border (it resumes after it)
	tst.w	cb_left
	bne	cb_split
timer_b_border:
	move.w	#$2700,sr
	movem.l	d0-d3/a0-a1,-(sp)
	moveq	#0,d3			; (stage 58) 1 = the switch was made
	clr.b	cb_tob
	clr.b	TBCR.w
	; (stage 20) A BLiTTER in shared mode takes the bus 64 accesses at a
	; time even here at IPL 7: a burst between the sync and the two SYNC
	; writes made the switch late (no border, or lines below shifted by a
	; plane word). Atari's manual: an ISR may halt it by clearing BUSY and
	; must set it again before it returns.
	sub.l	a1,a1
	tst.b	hw_bh_off		; (NOBHALT.TST: stage 19's way)
	bne.s	.nobl
	tst.b	hw_blt_hw		; (the chip exists: whatever the software
	beq.s	.nobl			; uses it for - astamp has its own test)
	lea	$ffff8a3c.w,a1
	bclr	#7,(a1)			; BUSY: halt a running blit
	bne.s	.nobl			; (it was running: a1 stays set)
	sub.l	a1,a1
.nobl:
	tst.b	border_on		; (stage 57) 200 lines: a band chain's
	beq	.late			; hand-over, but no border to open
	lea	$ffff8203.w,a0
	move.l	border_target,d2	; first word of line 199
	add.l	#SYNC_OFS,d2		; sync point inside line 199
	movep.l	0(a0),d0
	and.l	#$00ffffff,d0
	cmp.l	d2,d0
	bhs	.late0			; already past the sync point: skip
	move.l	d2,d1			; slack: bytes before the sync point
	sub.l	d0,d1
	cmp.l	#TB_SLACK_MAX,d1	; (stage 17) the counter is not near
	bhi	.early			; line 199 of the target: another screen
	cmp.l	hw_tb_slack,d1
	bhs.s	.ns
	move.l	d1,hw_tb_slack
.ns:	cmp.l	hw_tb_smax,d1
	bls.s	.ns2
	move.l	d1,hw_tb_smax
.ns2:	lea	hw_tb_sh,a0		; (stage 57) entry slack: 2+ lines,
	cmp.l	#320,d1			; 1-2 lines, under 1 line (a late
	bhs.s	.sh1			; interrupt that only just made it)
	addq.l	#4,a0
	cmp.l	#160,d1
	bhs.s	.sh1
	addq.l	#4,a0
.sh1:	addq.l	#1,(a0)
	lea	$ffff8207.w,a0		; counter mid/low
	; (stage 82) where the DMA may take the bus now (an own ACSI read in
	; flight, a GEMDOS read, a slowed CPU seen by the bands, a border
	; lost lately), the switch by MFP Timer D's clock instead of counted
	; cycles: DharkStar's STE ran its CPU at ~half speed during a read, so
	; the ~200 cycles from the sync point to the switch took ~400 and the
	; 60 Hz write came after the check at 500 - the bottom 40 lines black
	; that frame (his menus and loads: NOT 6-11 % of their frames)
	tst.b	hw_bt_force
	bne	.bt
	tst.b	hw_bt_off
	bne.s	.ex
	tst.b	hw_rd_busy
	bne	.bt
	cmp.b	#1,adisk_state
	beq	.bt
	tst.b	cb_chain
	bne	.bt
	tst.b	hw_bt_fr
	bne	.bt
.ex:
	tst.b	hw_hz60
	bne	.b60
.w1:	movep.w	0(a0),d0		; wait for the sync point...
	sub.w	d2,d0
	bmi.s	.w1
	; ...then cancel the polling jitter: d0 = bytes past the sync point
	; (1 byte = 2 cycles); lsl.l costs 8+2n cycles, so wait (MAXJ-d0)
	moveq	#MAXJ,d1
	sub.w	d0,d1
	bpl.s	.pos
	moveq	#0,d1
.pos:	add.w	hw_bsh,d1		; (stage 57) UQM.CFG atari_border_shift:
	bpl.s	.pos1			; 2 cycles a step, the hold shorter by as
	moveq	#0,d1			; much (the return stays put)
.pos1:	lsl.l	d1,d3
	dcb.w	BORDER_NOPS,$4e71
	clr.b	SYNC.w			; 60 Hz across the bottom check (~cycle 500)
	move.w	hw_bhold,d1
	lsl.l	d1,d3
	dcb.w	HOLD_NOPS,$4e71
	move.b	#2,SYNC.w		; 50 Hz before line 200's display starts
.bsw:	movep.w	0(a0),d0		; (stage 20) how far past the sync point
	sub.w	d2,d0			; the switch landed: a constant unless
	cmp.w	hw_tb_pmin,d0		; something took the bus in between
	bhs.s	.pm1
	move.w	d0,hw_tb_pmin
.pm1:	cmp.w	hw_tb_pmax,d0
	bls.s	.pm2
	move.w	d0,hw_tb_pmax
.pm2:	move.w	hw_tb_pmin,d1
	add.w	#24,d1
	cmp.w	d1,d0
	bls.s	.pm3
	addq.l	#1,hw_tb_pslow		; (stage 82) a counted switch slowed: the
					; bus was taken - timed for a while
	move.b	#BT_ARM,hw_bt_fr
	addq.l	#1,hw_bt_arm
.pm3:	addq.l	#1,hw_tb_ok
	moveq	#1,d3			; (stage 58) switched: note the beam at .nob
	; (stage 57) did the border open? Count 39 more display lines (23 at
	; 60 Hz): their end comes only if it did (tb_check); the VBL counts a
	; check that never fired. Not where bands follow below the border.
	tst.w	cb_left
	bne.s	.bcs
.bcn:	tst.b	hw_bc_off
	bne	.late
	moveq	#39,d0
	move.l	#40*160,d1
	tst.b	hw_hz60
	beq.s	.bc5
	moveq	#23,d0
	move.l	#24*160,d1
.bc5:	add.l	border_target,d1	; the counter after that line's end
	move.l	d1,bchk_exp
	move.b	d0,bchk_n
	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
	st	bchk_on
	bra	.nob
.bcs:	addq.l	#1,hw_bc_skip		; (stage 84: only the lines' length now)
	bra	.late
	; (stage 38) more than 8 lines early but in this screen, above line
	; 199: a Timer B request left pending by an interrupt held off (a hard
	; disk driver under a band chain - SLOWHD.TST): count again to line
	; 196 and come back, instead of losing this frame's border
.early:	cmp.l	#196*160,d1
	bhi.s	.wrong			; (not in this screen's lines 0-198)
	tst.b	hw_rearm_off		; (NOREARM.TST: stage 37's way)
	bne.s	.wrong
	sub.l	#SYNC_OFS+3*160,d1	; lines from now to the end of line 196
	divu	#160,d1
	tst.w	d1
	bgt.s	.ea
	moveq	#1,d1
.ea:	move.b	d1,TBDR.w
	move.b	#8,TBCR.w
	st	cb_tob			; (the next Timer B is the border's)
	addq.l	#1,hw_tb_rearm
	bra	.nob
.wrong:	addq.l	#1,hw_tb_wrong		; no switch: one frame without
	move.l	d0,hw_tb_wlast		; the bottom border, not a wrong one
	move.l	d2,hw_tb_wtgt
	bra.s	.late
.late0:	addq.l	#1,hw_tb_late
	tst.b	hw_rd_busy		; (stage 57) a disk read running?
	beq.s	.lnr
	addq.l	#1,hw_tb_lrd
	bra.s	.lr2
.lnr:	addq.l	#1,hw_tb_lnrd
.lr2:
	move.l	d0,hw_tb_last		; (diagnostics: counter and target)
	move.l	d2,hw_tb_ltgt
	move.l	flip_armed,hw_tb_larm
	move.l	hw_vbl_count,hw_tb_lvbl
.late:
	tst.w	cb_left			; bands below the border (pictures):
	beq.s	.nob			; the next split fires at the end of
	move.l	cb_ptr,a0		; its line L-3 (stage 70; was L-2)
	move.w	CB_LINE(a0),d0
	sub.w	#202,d0			; (stage 70: a line early, as every
	bgt.s	.arb			; split - Hatari: its first look came
					; at the target itself, no margin)
	moveq	#1,d0
.arb:	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
.arv:	move.l	cb_nx_vec,$120.w	; (stage 63) cb_split again
.nob:	move.l	a1,d0
	beq.s	.nob2
	bset	#7,(a1)			; the halted blit goes on
	addq.l	#1,hw_tb_bhalt
.nob2:	tst.w	d3			; (stage 58) the beam at line 199's
	beq.s	.nob3			; end, for disk reads (as cb_split;
	move.b	TADR.w,hw_an_ta		; after every Timer B set-up above:
	move.w	#200,hw_an_line		; the bands below the border are
	move.l	hw_vbl_count,hw_an_vbl	; armed with little to spare)
.nob3:	movem.l	(sp)+,d0-d3/a0-a1
	bclr	#0,ISRA.w
	cmp.b	#3,adisk_state		; (stage 89) a disk read waits for its
	beq	dsk_brd			; line
	rte

	; (stage 82) The switch timed by MFP Timer D (free-running from
	; hw_init: 2.4576 MHz / 4, a tick ~13.04 CPU cycles, 256 ticks a
	; turn). Timer D is read, then the beam's place, until the beam is
	; past byte BT_REF of line 199 (cycle 104); the bytes past it at that
	; read (a table: ticks) come off both waits. The two SYNC writes then
	; wait for Timer D's ticks from that read, so each lands late by at
	; most one look (~28 cycles; ~60 at half speed) and the burst around
	; it - the cycles the CPU lost before them no longer add up. Hatari 8
	; MHz (BTIMED.TST, video_sync trace): the 60 Hz write at 444-484 (the
	; counted path: 476), the return at 508-548 (counted: 528; at 552 line
	; 200 starts as a 60 Hz line: "odd"); 60 Hz frames 444-488 / 504-544
	; of a 508-cycle line. The return's ticks are rounded 5 cycles on
	; (.btt2) to keep it inside that stretch. Under hatari-slow's
	; HATARI_CPU_BURST=83,40 (the CPU at half speed ~half the time, as a
	; DMA's bursts left DharkStar's), a title + menu session: counted
	; (NOBTIMED) borders lost 196 + odd 19 of ~350, timed when needed 8 +
	; 6 (60 Hz: 217 + 36 -> 12 + 4). A beam already past the line's
	; display (a late
	; entry): the first write at once, the second BT_KEND ticks on.
.bt:	movem.l	d4-d7/a2-a3,-(sp)
	addq.l	#1,hw_bt_n
	moveq	#BT_K1,d1		; 50 Hz: ticks to the 60 Hz write, the
	moveq	#BT_K2,d5		; return; the two values
	moveq	#0,d6
	moveq	#2,d3
	tst.b	hw_hz60
	beq.s	.bt0
	moveq	#BT_K1_60,d1		; 60 Hz: to the 50 Hz write, the return
	moveq	#BT_K2_60,d5
	moveq	#2,d6
	moveq	#0,d3
.bt0:	lea	TDDR.w,a2
	move.w	d2,a3
	add.w	#BT_REF-SYNC_OFS,a3	; byte BT_REF of line 199
	move.w	#1000,d7		; (bounded: IPL 7)
.bt1:	move.b	(a2),d4			; Timer D first, then the beam
	movep.w	0(a0),d0
	sub.w	a3,d0
	dbpl	d7,.bt1
	cmp.w	#BT_PMAX,d0		; (unsigned: past the line's display or
	bls.s	.bt3			; never reached)
	addq.l	#1,hw_bt_end		; the beam already near or past the
	move.b	(a2),d4			; display's end (a late entry): the
	moveq	#0,d1			; first write at once, the second
	moveq	#BT_KEND,d5		; BT_KEND ticks after it
	bra.s	.bt9
.bt3:	lea	.btt2(pc),a3
	move.b	0(a3,d0.w),d7		; (the return's: rounded 5 cycles on)
	lea	.btt(pc),a3
	move.b	0(a3,d0.w),d0		; the beam's bytes past BT_REF at the
	sub.b	d0,d1			; timer's read -> ticks less to wait
	bcc.s	.bt4
	moveq	#0,d1
.bt4:	sub.b	d7,d5
	bcc.s	.bt9
	moveq	#0,d5
.bt9:
.bt7:	move.b	d4,d0			; ticks since the reference
	sub.b	(a2),d0
	cmp.b	d1,d0
	bcs.s	.bt7
	move.b	d6,SYNC.w		; across the check
	move.b	d0,d7
.bt8:	move.b	d4,d0
	sub.b	(a2),d0
	cmp.b	d5,d0
	bcs.s	.bt8
	move.b	d3,SYNC.w		; back before line 200's display start
	; (stage 84) bands below the border: their first split armed here.
	; After this path's counts (.late, ~430 cycles on) line 200's display
	; had ended: the split fired a line late, its first look came at its
	; target - "a slowed CPU" - and turned the chain and this switch on
	; again, for good (t_intro: 8371 of its frames)
	tst.w	cb_left
	beq.s	.bta
	move.l	cb_ptr,a3
	move.w	CB_LINE(a3),d0
	sub.w	#202,d0
	bgt.s	.btb
	moveq	#1,d0
.btb:	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
.bta:	sub.b	d1,d7			; ticks past k1 at the first write
	cmp.b	#3,d7
	blo.s	.bt11
	addq.l	#1,hw_bt_lt		; (3+ ticks: ~40 cycles late)
.bt11:	cmp.b	hw_bt_lmax,d7
	bls.s	.bt10
	move.b	d7,hw_bt_lmax
.bt10:
	movem.l	(sp)+,d4-d7/a2-a3
	; (stage 84) not by .bsw: the counted switch's figures there cost ~130
	; cycles, and the split below the border came late at 60 Hz
	addq.l	#1,hw_tb_ok
	moveq	#1,d3
	tst.w	cb_left
	beq	.bcn
	addq.l	#1,hw_bc_skip
	bra	.arv			; (armed already)
.btt:	; round (2 x bytes / 13.04), bytes 0..BT_PMAX (line 199's display end)
	dc.b	0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,2,3,3,3,3,3,3,4
	dc.b	4,4,4,4,4,4,5,5,5,5,5,5,6,6,6,6,6,6,6,7,7,7,7,7
	dc.b	7,8,8,8,8,8,8,8,9,9,9,9,9,9,10,10,10,10,10,10,10,11,11,11
	dc.b	11,11,11,12,12,12,12,12,12,12,13,13,13,13,13,13,13,14,14,14,14,14,14,15
	dc.b	15,15,15,15,15,15,16,16,16,16,16,16,17,17,17,17,17,17,17,18,18,18,18,18
	dc.b	18,19,19,19,19,19,19,19,20,20,20,20,20,20,21,21,21
	; (the return's: round ((2 x bytes + 5) / 13.04))
.btt2:
	dc.b	0,1,1,1,1,1,1,1,2,2,2,2,2,2,3,3,3,3,3,3,3,4,4,4
	dc.b	4,4,4,5,5,5,5,5,5,5,6,6,6,6,6,6,7,7,7,7,7,7,7,8
	dc.b	8,8,8,8,8,9,9,9,9,9,9,9,10,10,10,10,10,10,11,11,11,11,11,11
	dc.b	11,12,12,12,12,12,12,12,13,13,13,13,13,13,14,14,14,14,14,14,14,15,15,15
	dc.b	15,15,15,16,16,16,16,16,16,16,17,17,17,17,17,17,18,18,18,18,18,18,18,19
	dc.b	19,19,19,19,19,20,20,20,20,20,20,20,21,21,21,21,21
	even

	; (stage 40) A 60 Hz frame: its display ends where the GLUE's line
	; counter equals 234 at 60 Hz (display line 199 + 1), checked at
	; cycle ~500 of line 233 - the same place in the last display line
	; as the 50 Hz check (263, line 262). The same switch with the rates
	; the other way round: 50 Hz across the check, so 234 is missed, and
	; 60 Hz again before line 234's display starts (cycle 52) and its
	; length is set (56). The display then runs until the 60 Hz frame's
	; vertical blank at line 258: 224 lines (Hatari: lines 258-259 still
	; have DE under the blank). A 60 Hz line is 508 cycles, its DE starts
	; at 52 not 56: the same bytes past the sync point are 4 cycles
	; earlier in the line - the switch at ~468, back at ~16 of line 234.
.b60:	movep.w	0(a0),d0
	sub.w	d2,d0
	bmi.s	.b60
	moveq	#MAXJ,d1
	sub.w	d0,d1
	bpl.s	.pos6
	moveq	#0,d1
.pos6:	add.w	hw_bsh,d1		; (stage 57) as above
	bpl.s	.pos7
	moveq	#0,d1
.pos7:	lsl.l	d1,d3
	dcb.w	BORDER_NOPS,$4e71
	move.b	#2,SYNC.w		; 50 Hz across the 60 Hz bottom check
	move.w	hw_bhold,d1
	lsl.l	d1,d3
	dcb.w	HOLD_NOPS,$4e71
	clr.b	SYNC.w			; 60 Hz before line 234's display starts
	bra	.bsw

MAXJ	equ	40
TB_SLACK_MAX	equ	160*8		; normal: under 3 lines (band hand-over)

; (stage 57) the border check: 39 display lines after line 199 (23 at
; 60 Hz) - only if the bottom border opened. The counter then stands at
; the start of the next line: anything else is a late interrupt (moved
; on into that line) or lines of another length (hw_bc_odd).
tb_check:
	move.w	#$2700,sr
	clr.b	TBCR.w
	sf	bchk_on
	; the lines' length (the wait below: up to ~400 cycles) every 8th
	; frame; that the border opened (this interrupt came) every frame
	btst	#2,hw_vbl_count+3	; (bits 0-2: one frame in 8)
	bne.s	.quick
	btst	#1,hw_vbl_count+3
	bne.s	.quick
	btst	#0,hw_vbl_count+3
	beq.s	.full
.quick:	addq.l	#1,hw_bc_ok
	bclr	#0,ISRA.w
	rte
.full:	movem.l	d0-d2/a0-a1,-(sp)
	sub.l	a1,a1			; a blit in shared mode would hold the
	tst.b	hw_bh_off		; bus between the two reads below
	bne.s	.nobl			; (as timer_b_border does)
	tst.b	hw_blt_hw
	beq.s	.nobl
	lea	$ffff8a3c.w,a1
	bclr	#7,(a1)
	bne.s	.nobl
	sub.l	a1,a1
.nobl:	lea	$ffff8203.w,a0
	; wait for the counter to stand still (the blank after a line's
	; display: ~190 cycles a line) - its value is then a line's end
	moveq	#24,d1			; (at most ~3 lines)
.w:	movep.l	0(a0),d0
	movep.l	0(a0),d2
	cmp.l	d0,d2
	dbeq	d1,.w
	bne.s	.skip			; never stood still: not checked
	and.l	#$00ffffff,d0
	sub.l	bchk_exp,d0		; the end of line 238 (60 Hz: 222)
	cmp.l	#160*8,d0		; (unsigned: 0-7 lines on, else odd)
	bhs.s	.odd
	divu	#160,d0
	move.l	d0,d2
	swap	d2
	tst.w	d2			; lines of 160 bytes: no remainder
	bne.s	.odd
	cmp.w	hw_bc_dmax+2,d0		; (the next line's end: the usual)
	bls.s	.d1
	move.w	d0,hw_bc_dmax+2
.d1:	cmp.w	#1,d0
	bls.s	.ok
	addq.l	#1,hw_bc_late		; the interrupt 2+ lines late
	bra.s	.ok2
.skip:	addq.l	#1,hw_bc_skip
	bra.s	.ok2
.odd:	addq.l	#1,hw_bc_odd
	move.l	d0,hw_bc_oddv
	move.l	hw_vbl_count,hw_bc_oddw
	bra.s	.ok2
.ok:	addq.l	#1,hw_bc_ok
.ok2:	move.l	a1,d0
	beq.s	.ok3
	bset	#7,(a1)			; the halted blit goes on
.ok3:	movem.l	(sp)+,d0-d2/a0-a1
	bclr	#0,ISRA.w
	rte

; ---------------------------------------------------------------- raster bands
; A table from C (agfx.c comm bands): word n, then n entries of
;   long  offset of the split line L from the screen base (L * 160);
;         bit 31: the colours are hw_pal_shadow's (the last split)
;   word  L
;   word  DE ends to count after this split until the next one fires
;         (next L - L - 1; the last entry: computed here for the border)
;   16 words colours
; Timer B fires at the end of line L-2; we wait for the video counter to
; reach the end of line L-1 (it stands still in the border) and write the
; 16 colours in the blank (72 cycles of 192). Only pens the frame and the
; status panel do not use on those lines change (agfx.c), so a few cycles
; either way never show.
CB_OFF	equ	0
CB_LINE	equ	4
CB_NEXT	equ	6
CB_COL	equ	8
CB_SIZE	equ	40

;
; (stage 71) The chained splits (cb_split's .ok explains them), a macro
; for both handlers: its local labels are the handler's own. Leaves for
; the handler's .nch (the usual re-arm), .last and .tmo.
CB_CHAIN	macro
	tst.b	cb_chain
	beq	.nc0			; (stage 95: no chain; .nch: one's end)
	tst.b	hw_cb_nochain		; (NOCHAIN.TST: stage 70's way)
	bne	.nch
	tst.b	cb_tob
	bne	.nch
	move.w	CB_NEXT(a3),d0
	bmi	.nch			; (the border comes first)
	cmp.w	#CB_CHAIN_GAP,d0
	bhi	.nch
	move.w	CB_SIZE+CB_LINE(a3),d0
	cmp.w	hw_vis_lines,d0
	bgt	.nch
	clr.b	TBCR.w			; (armed at the start for this one)
	sf	cb_pre			; (stage 84) ...and so no longer: left
					; set, .nch below took the chain's end
					; for "armed at the start" and armed
					; nothing - where bands follow below
					; the border (the title, the menu, the
					; intro's slides) neither the border's
					; interrupt nor theirs came: the bottom
					; 40 lines black for all CB_CHAIN_FR
					; frames after one slow split
	move.b	#$fe,$fffffa0b.w	; (none left pending)
	bra.s	.cn1
	; the chain's own loop (.cn): after a chained write the checks that
	; cannot change within a frame (cb_chain, NOCHAIN, cb_tob) and the
	; timer's stop are not repeated; the catch-up only after a late one
.cn:	move.l	cb_ptr,a3
	subq.w	#1,cb_left
	beq	.last
	move.w	CB_NEXT(a3),d0
	bmi	.nch
	cmp.w	#CB_CHAIN_GAP,d0
	bhi	.nch
	move.w	CB_SIZE+CB_LINE(a3),d0
	cmp.w	hw_vis_lines,d0
	bgt	.nch
	lea	CB_SIZE(a3),a3
	tst.w	d7
	beq.s	.ck9
	bra.s	.ck
.cn1:	lea	CB_SIZE(a3),a3
	; catching up: while the line of the split after the next has come
	; already, the next is skipped (its band shows the one after's
	; colours, as a late split's would) - never the last, nor one the
	; border follows
.ck:	cmp.w	#1,cb_left
	beq.s	.ck9
	tst.w	CB_NEXT(a3)
	bmi.s	.ck9
	move.l	CB_SIZE(a3),d0
	bmi.s	.ck9
	add.w	cb_base+2,d0
	movep.w	0(a2),d1
	sub.w	d0,d1
	bmi.s	.ck9
	lea	CB_SIZE(a3),a3
	subq.w	#1,cb_left
	addq.l	#1,hw_cb_skip
	bra.s	.ck
.ck9:	move.l	a3,cb_ptr
	; the chained split, tight: its target and colours straight from the
	; entry (bit 31: the shadow's, the last), a coarse wait to within
	; CB_CHAIN_WIN bytes (a look every ~54 cycles: 27 bytes of the beam at
	; 8 MHz, 54 at half speed - wider than stage 69's 24), then the
	; counter's low byte; the write; on to .ok (the last: .last there)
	move.l	(a3),d2
	bmi.s	.cs
	movem.l	CB_COL(a3),d0/d1/d3-d5/a0/a1/a4
	bra.s	.cs1
.cs:	movem.l	hw_pal_shadow,d0/d1/d3-d5/a0/a1/a4
.cs1:	add.w	cb_base+2,d2
	move.w	#CB_CHAIN_TMO,d6
	lea	2(a2),a3		; (the low byte, for the last wait)
	movep.w	0(a2),d7		; the chain's slack: bytes short of the
	sub.w	d2,d7			; target on arrival (the least kept)
	beq.s	.cg			; (at it: standing in the blank - on time)
	bpl	.cl
	neg.w	d7
	cmp.w	hw_cb_chmin,d7
	bhs.s	.ca
	move.w	d7,hw_cb_chmin
.ca:	cmp.w	#CB_ACIA_SLACK,d7	; (stage 72) room for the keyboard:
	blo.s	.cw			; a byte waiting is read now (the
	tst.b	acia_busy		; chain holds the ACIA's interrupt
	bne.s	.cw			; out); not inside a drain it broke
	tst.b	hw_nopoll_acia		; (NOACIAPOLL.TST)
	bne.s	.cw
	btst	#0,ACIA.w		; into
	beq.s	.cw
	addq.l	#1,hw_acia_cpoll
	bsr	acia_drain
.cw:	movep.w	0(a2),d7
	sub.w	d2,d7
	beq.s	.cg
	bpl	.cl			; past it already: late
	cmp.w	#-CB_CHAIN_WIN,d7
	dbge	d6,.cw
	blt	.tmo
	move.w	d2,d7
	subq.b	#1,d7
.cf:	cmp.b	(a3),d7			; the end of line L-1: the counter
	dbmi	d6,.cf			; stands still there in the blank
	bpl	.tmo			; (stage 85: or past it, as .fin)
.cg:	moveq	#0,d7
	movem.l	d0/d1/d3-d5/a0/a1/a4,PAL.w
	addq.l	#1,hw_cb_splits
	addq.l	#1,hw_cb_chained
	movep.w	0(a2),d6		; (stage 69) where the write ended
	sub.w	d2,d6
	ble	.cn
	bsr	cb_wpos
	bra	.cn
.cl:	movem.l	d0/d1/d3-d5/a0/a1/a4,PAL.w
	addq.l	#1,hw_cb_splits
	addq.l	#1,hw_cb_chained
	addq.l	#1,hw_cb_late
	addq.l	#1,hw_cb_chlate
	tst.b	hw_rd_busy
	beq	.cn
	addq.l	#1,hw_cb_lrd
	bra	.cn
	endm

cb_split:
	; (stage 63) The handler reaches its first look at the counter only
	; at or after the end of line L-1 (Hatari and Steem SSE alike: the
	; poll below never waited), so its margin is line L's left border:
	; in Steem a 100-cycle movem (memcpy) where the interrupt came made a
	; split late. Now the least before the poll: the vector points here
	; directly (no timer_b dispatch), no IPL 7 (an MFP interrupt is IPL
	; 6: no other can come in), the target and the colours made ready by
	; the split before (cb_nxt) or the VBL - ~190 cycles less.
	movem.l	d0-d7/a0-a4,-(sp)
	clr.b	TBCR.w
	move.l	cb_nx_col,a2
	movem.l	(a2),d0/d1/d3-d5/a0/a1/a4	; the 16 colours
	move.w	cb_nx_tgt,d2		; the counter at the end of line L-1
	lea	$ffff8207.w,a2		; counter mid/low
	; (stage 70) Every split fires a line early (the count one less, as
	; stage 65 did only while an ACSI transfer could run) and Timer B
	; is armed for the next one here, at once. Hatari: 60 cycles more
	; before the first look below made 566 splits in 240k late - the
	; margin was a few dozen cycles, and a real STE's MFP, a long
	; instruction where the interrupt came (the Commander's palette
	; steps: multiplies, movems) or the DMA's bus use took it: late
	; splits and colours in mid-line with no disk read at all
	; (DharkStar, stage 69: the Commander's flicker without music or
	; speech). Now the margin is a whole line, and nothing after the
	; colours' write has a deadline (stage 58: the re-arm had to come
	; before line L's DE end, ~80 cycles to spare). Armed before line
	; L-1's DE end - the first look shows the counter short of its
	; target - the count is next L - L DE ends (- 1 early: from the
	; end of L-1, L, ...); else the old way below (cb_pre clear).
	sf	cb_pre
	cmp.w	#1,cb_left
	beq.s	.npa			; (the last: the border's arm, below)
	tst.b	cb_tob
	bne.s	.npa
	move.l	cb_ptr,a3
	move.w	CB_NEXT(a3),d6
	bmi.s	.npa			; (the border before the next: below)
	cmp.w	#2,d6
	bhs.s	.pe			; early: next L - L - 1 DE ends
	addq.w	#1,d6			; (next L = L + 1 or 2: on its line)
	bra.s	.pa
.pe:	addq.l	#1,hw_cb_early
.pa:	move.b	#$fe,$fffffa0b.w	; (no Timer B left pending)
	move.b	d6,TBDR.w
	move.b	#8,TBCR.w
	st	cb_pre
.npa:	moveq	#CB_TMO,d6		; (and at most ~2.5 lines in any case)
	movep.w	0(a2),d7		; the first look
	sub.w	d2,d7
	bmi.s	.w1
	sf	cb_pre			; (at or past the target: maybe armed
	addq.l	#1,hw_cb_nomg		; after L-1's DE end - the old way)
	move.l	cb_ptr,a3		; (stage 84) which: the frame's top, the
	move.w	CB_LINE(a3),d6		; middle, or below the border
	move.w	d6,hw_cb_nmln
	cmp.w	#200,d6
	blo.s	.nmb
	addq.l	#1,hw_cb_nmbl
.nmb:
	bsr	cb_starved		; (stage 71) chain the rest of the frame
	clr.b	TBCR.w			; stopped again: a TBDR write to a
					; running MFP timer only sets its
					; reload - the pre-armed count ran on
					; (Hatari, 50Hz 200: the frame's first
					; splits each at their target, the
					; third late)
	tst.w	d7			; (.rdy branches on it)
	bra.s	.rdy
.w1:	neg.w	d7			; (stage 70) the margin: bytes short of
	cmp.w	cb_fmin,d7		; the target at the first look (stage 72:
	bhs.s	.w1a			; this frame's least; the VBL keeps the
	move.w	d7,cb_fmin		; least of all and the histogram)
.w1a:	cmp.w	cb_chain_mg,d7		; (stage 71) little margin: the CPU is
	bhs.s	.w1d			; slowed (the DMA's bus use, a long
	bsr	cb_starved		; instruction) - chain the next splits
.w1d:	neg.w	d7
	bra.s	.w0
.w:	movep.w	0(a2),d7		; wait for the end of line L-1
	sub.w	d2,d7
	bpl.s	.rdy
.w0:	cmp.w	#-24,d7			; (stage 69) within 24 bytes: the
	bge.s	.fin			; tight wait below
	dbra	d6,.w
	bra	.tmo
	; (stage 57) late, line L already showing (an interrupt held off: a
	; real STE's disk read, HWCHECK): written now, the colours change
	; part-way along the line - a streak whose start moves from frame to
	; frame. Wait for line L's end instead: the whole line in the band
	; above's colours, the band's edge one line lower for that frame.
.rdy:	beq.s	.wr
	cmp.w	#160,d7
	bhs.s	.wr			; (past line L's end already: now)
	tst.b	hw_cb_nowait		; (NOCBWAIT.TST: write at once)
	bne.s	.wr
	moveq	#CB_TMO,d6
.w2:	movep.w	0(a2),d7
	sub.w	d2,d7
	cmp.w	#160,d7			; (signed: a torn read loops)
	dbge	d6,.w2
	bra.s	.wr
	; (stage 69) The 16 colours must be in before line L's pixels start
	; (~190 cycles of blank after L-1's last fetch). The old wait looked
	; every 30 cycles and took 30 more to reach the write: up to ~130
	; cycles with the write, ~260 at the half speed DharkStar's CPU has
	; while the DMA brings data in (stage 67's measure) - colours landing
	; up to ~70 pixels into line L, a different amount each frame: the
	; "streaks moving from left to right" no late count could see. Now
	; the last 24 bytes are waited out on the counter's low byte alone:
	; a look every 18 cycles, 12 to the write.
.fin:	lea	$ffff8209.w,a3
	move.w	d2,d7			; (stage 85) at the target or up to 127
	subq.b	#1,d7			; bytes past it: waiting for the very byte,
.f:	cmp.b	(a3),d7			; a CPU held off longer than the blank ran
	dbmi	d6,.f			; on to the next same low byte, 256 bytes
	moveq	#0,d7			; (1.6 lines) and more too late
.wr:	movem.l	d0/d1/d3-d5/a0/a1/a4,PAL.w
	movep.w	0(a2),d6		; (stage 69) where the write ended
	addq.l	#1,hw_cb_splits
	tst.w	d7			; the counter stands still in the
	bne.s	.lt			; blank: moved = line L already shows
	sub.w	d2,d6			; (stage 69) on time: bytes of line L
	ble	.ok			; fetched before the colours were in
	bsr	cb_wpos
	bra	.ok
.lt:	addq.l	#1,hw_cb_late
	tst.b	hw_rd_busy		; (stage 57) during a disk read
	beq.s	.nrd
	addq.l	#1,hw_cb_lrd
.nrd:	; (stage 63) what the split interrupted: the stacked SR and PC (the
	; 13 registers above them) in a ring of 32 - a held mask shows as
	; the instruction after the code that lowered it again
	move.w	hw_cb_lpi,d0
	addq.w	#1,hw_cb_lpi
	and.w	#31,d0
	lsl.w	#2,d0
	lea	hw_cb_lpc,a0
	move.l	54(sp),0(a0,d0.w)
	lea	hw_cb_lsr,a0
	lsr.w	#1,d0
	move.w	52(sp),0(a0,d0.w)
	lea	hw_cb_lby,a0		; (stage 67) how late (bytes past
	move.w	d7,0(a0,d0.w)		; line L-1's end at the first look)
	moveq	#0,d1			; and what was going on: bit 0 an
	cmp.b	#1,adisk_state		; own read in flight, 1 the driver's
	bne.s	.f1			; read, 2 the BLiTTER busy
	bset	#0,d1
.f1:	tst.b	hw_rd_busy
	beq.s	.f2
	bset	#1,d1
.f2:	tst.b	$ffff8a3c.w
	bpl.s	.f3
	bset	#2,d1
.f3:	lsr.w	#1,d0
	lea	hw_cb_lfl,a0
	move.b	d1,0(a0,d0.w)
	cmp.w	hw_cb_lmax,d7
	bls.s	.nlm
	move.w	d7,hw_cb_lmax
	move.l	hw_vbl_count,hw_cb_lwhen
.nlm:	move.w	cb_left,d0		; (diagnostics: which split, how far)
	add.w	d0,d0
	lea	hw_cb_lhist,a0
	addq.w	#1,(a0,d0.w)
	move.w	d7,hw_cb_ld
	; (stage 58) NB the on-time path from the write to the re-arm below
	; must stay as short as it is: the next split's count (agfx.c: L' -
	; L - 1 DE ends) assumes Timer B is armed before line L's DE end -
	; ~40 bytes (80 cycles) to spare. 60 cycles more there (a frame-timer
	; note) made a split in ten a line late.
.ok:	move.l	cb_ptr,a3		; (stage 63: loaded after the write)
	subq.w	#1,cb_left
	beq	.last
	; (stage 71) Chained splits. Each split costs ~570 CPU cycles from
	; the interrupt to its first look (exception, the MFP, 13 registers,
	; colours and target loaded, the arm) and as much again to return:
	; with 4-line bands (2048 cycles) a CPU slowed to half (the DMA's
	; bus use; Hatari built with HATARI_CPU_DIV=2: a 4 MHz 68000) has no
	; room left - 92 815 of 101 459 splits late in st_cmd, every one
	; at or past its target at the first look. Once a frame shows that
	; (cb_starved: a first look under CB_CHAIN_MG bytes short, or past
	; it), the handler stays here for every next split up to
	; CB_CHAIN_GAP lines away: Timer B stopped, the next split's wait
	; and write right here (.ck9) - a poll instead of an interrupt. The CPU is held
	; across the bands, but no split is late. Not across the border's
	; hand-over (bit 15, cb_tob) nor past the display's last line. A
	; chained split is armed after its write (.npr), as before stage 70.
	CB_CHAIN			; (stage 71) the chain: macro below
.nc0:
.nch:	tst.w	d7			; (stage 70) on time and armed at the
	bne.s	.npr			; start: the next made ready only
	tst.b	cb_pre
	beq.s	.npr
	; (stage 77) cb_nxt inline (the colours' entry: the usual case) and
	; the anchor's line test against the frame's cb_alim: ~90 cycles a
	; split less (~24 splits a frame in a conversation)
	move.w	CB_LINE(a3),d0		; (this split's line L)
	lea	CB_SIZE(a3),a3
	move.l	a3,cb_ptr
	move.l	(a3),d1
	bmi.s	.nxs			; (the shadow's colours: cb_nxt)
	add.w	cb_base+2,d1
	move.w	d1,cb_nx_tgt
	move.w	CB_LINE(a3),d1
	cmp.w	hw_vis_lines,d1
	bgt.s	.nxs			; (past the display: cb_nxt's cb_stop)
	lea	CB_COL(a3),a1
	move.l	a1,cb_nx_col
	move.l	cb_vec,d1
	move.l	d1,cb_nx_vec
	tst.b	cb_tob
	bne.s	.nxs
	move.l	d1,$120.w
	cmp.w	cb_alim,d0		; on time: the beam is at line L
	blt	.out
	bsr	cb_anchor
	bra	.out
.nxs:	move.l	a3,a1
	bsr	cb_nxt
	bra	.anl
.npr:
	moveq	#0,d0
	move.w	CB_NEXT(a3),d0
	lea	CB_SIZE(a3),a3
	move.l	a3,cb_ptr
	bclr	#15,d0			; bit 15: the bottom border comes first
	beq.s	.ear
	st	cb_tob
	bra.s	.nbd
.ear:	; (stage 65) While an ACSI transfer may be running (an own read in
	; flight, or the driver's read) the DMA chip takes the bus for every
	; 16 bytes: on DharkStar's STE that slowed this handler past line
	; L's left border (late splits interrupting adisk_wait and any main
	; code, IPL 3). Then fire a line earlier: the poll waits that line
	; out (~512 cycles a split, only then).
	; (stage 70: always with the border opened, as at the start)
	tst.b	border_on
	bne.s	.ea1
	tst.b	hw_rd_busy
	bne.s	.ea1
	cmp.b	#1,adisk_state
	bne.s	.nbd
.ea1:	cmp.w	#2,d0
	blo.s	.nbd
	subq.w	#1,d0
	addq.l	#1,hw_cb_early
	; (stage 91) From the chain (a gap wider than CB_CHAIN_GAP ends it)
	; the arm comes ~500 cycles after the write: line L's DE end is just
	; past, the count a line longer than meant, and the next first look
	; stood at its target - "a slowed CPU", so three more frames chained,
	; and so on for as long as the table stayed: the intro's slide with
	; its text's band at line 176 (from 160) ran ~1900 frames so, at full
	; speed (DharkStar's stage 90 log, Pack). One line earlier still, as
	; the VBL does for a chained frame's first split.
	tst.b	cb_chain
	beq.s	.nbd
	cmp.w	#4,d0
	blo.s	.nbd
	subq.w	#1,d0
.nbd:	cmp.w	#160,d7			; late (line L's end passed): (stage
	blo.s	.arm			; 58) a DE end less for each whole
	bsr	cb_lines		; line now past L's start - before,
	sub.w	d7,d0			; only one: a split held off q lines
	cmp.w	#2,d0			; made the next q - 1 late, and a disk
	bge.s	.arml			; read's holds added up down the chain
	; (stage 67) The next split's line is (nearly) past already: it
	; would come at once, late too, and the next... - DharkStar's log:
	; one long hold, then every split to the frame's end late, the main
	; code not running between them (the same PC 30 times). Skip such
	; entries (their bands keep this frame's colours, as a late split's
	; would): never the last (the restore and the border's arm), never
	; one before which the border comes (bit 15), not when the border is
	; next (cb_tob: d0 is its count).
	tst.b	cb_tob
	bne.s	.sk1
.sk:	cmp.w	#1,cb_left
	beq.s	.sk1
	move.w	CB_NEXT(a3),d1
	bmi.s	.sk1
	addq.w	#1,d1
	add.w	d1,d0
	lea	CB_SIZE(a3),a3
	subq.w	#1,cb_left
	addq.l	#1,hw_cb_skip
	cmp.w	#2,d0
	blt.s	.sk
	move.l	a3,cb_ptr
	move.b	#$fe,$fffffa0b.w
	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
	move.l	a3,a1
	bsr	cb_nxt
	bra	.out			; (no anchor: a3 is not L's entry)
.sk1:	tst.w	d0
	bgt.s	.arml
	moveq	#1,d0
.arml:	move.b	#$fe,$fffffa0b.w	; (stage 65) no Timer B left pending
	move.b	d0,TBDR.w		; (a real STE's log: 20 lines late)
	move.b	#8,TBCR.w
	move.l	a3,a1			; (stage 63) the next one made ready
	bsr	cb_nxt
	bra.s	.anl			; (the beam: line L + the lines late)
.arm:	move.b	#$fe,$fffffa0b.w	; (stage 65) IPRA: a split fired a line
	move.b	d0,TBDR.w		; early could leave one pending (Hatari:
					; the border then came at once)
	move.b	#8,TBCR.w
	move.l	a3,a1			; (stage 63) the next one made ready
	bsr	cb_nxt
	tst.w	d7			; (stage 58) on time, armed, in the
	bne	.out			; display's last 40 lines: note where
.anl:	move.w	CB_LINE-CB_SIZE(a3),d0	; the beam was, for disk reads (only
	add.w	d7,d0			; there: a read starts after the
	move.w	hw_vis_lines,d1		; display; late splits too - during
	sub.w	#40,d1			; a run of reads every split may be)
	cmp.w	d1,d0
	blt	.out
	bsr	cb_anchor
	bra	.out
.last:	move.l	#timer_b,$120.w		; (stage 63) the border's next
	tst.b	border_on		; on to the bottom border
	beq.s	.la
	move.w	hw_bl_eff,d0		; (stage 58: 2 lines less in a read)
	sub.w	CB_LINE(a3),d0
	cmp.w	#160,d7			; (stage 57) late: (stage 58) a DE end
	blo.s	.l2			; less for each whole line
	bsr	cb_lines
	sub.w	d7,d0
.l2:	tst.w	d0
	ble.s	.la
	move.b	#$fe,$fffffa0b.w	; (stage 65) no Timer B left pending
	move.b	d0,TBDR.w
	move.b	#8,TBCR.w		; (stage 58: it fell into .tmo -
					; "given up" counted these)
.la:	cmp.w	#160,d7			; (stage 58) the beam: line L, + the
	blo.s	.la1			; lines late (bytes before: whole
	bsr	cb_lines		; lines now)
.la1:	cmp.w	#40,d7			; (a poll that timed out: bytes)
	bhs.s	.out
	move.w	CB_LINE(a3),d0
	add.w	d7,d0
	bsr	cb_anchor
	bra.s	.out
.tmo:	addq.l	#1,hw_cb_tmo		; (stage 57) the line never came
	clr.b	TBCR.w			; (stage 70: armed at the start)
	move.b	#$fe,$fffffa0b.w
.stop:	clr.w	cb_left			; no more splits this frame
.out:	movem.l	(sp)+,d0-d7/a0-a4
	bclr	#0,ISRA.w
	cmp.b	#3,adisk_state		; (stage 89) a disk read waits for its
	beq	dsk_spl			; split
	rte
; (stage 71) a slowed CPU seen at a split's first look: chain the splits
; from here to the frame's end and in the next CB_CHAIN_FR frames (the
; first split then fires a line earlier still, at the VBL)
cb_starved:
	tst.b	cb_chain
	bne.s	.c
	addq.l	#1,hw_cb_chfr		; (frames that chained)
.c:	st	cb_chain
	move.b	#CB_CHAIN_FR,cb_chainf
	rts
; (stage 70) 50Hz 200 (no border opened): stage 69's handler as it was.
; In Hatari the new one's early fire and arming at the start gained that
; mode nothing (its first looks stayed at their targets, the colours went
; in mid-line) for reasons not yet found; this one had 0 late there.
cb_split2:
	; (stage 63) The handler reaches its first look at the counter only
	; at or after the end of line L-1 (Hatari and Steem SSE alike: the
	; poll below never waited), so its margin is line L's left border:
	; in Steem a 100-cycle movem (memcpy) where the interrupt came made a
	; split late. Now the least before the poll: the vector points here
	; directly (no timer_b dispatch), no IPL 7 (an MFP interrupt is IPL
	; 6: no other can come in), the target and the colours made ready by
	; the split before (cb_nxt) or the VBL - ~190 cycles less.
	movem.l	d0-d7/a0-a4,-(sp)
	clr.b	TBCR.w
	move.l	cb_nx_col,a2
	movem.l	(a2),d0/d1/d3-d5/a0/a1/a4	; the 16 colours
	move.w	cb_nx_tgt,d2		; the counter at the end of line L-1
	lea	$ffff8207.w,a2		; counter mid/low
	moveq	#CB_TMO,d6		; (and at most ~2.5 lines in any case)
	; (stage 71) the first look: past the target (late) - a slowed CPU,
	; the splits chain (.ok). Not a small margin, as cb_split: fired
	; without the line's head start, this one's first looks come close
	; to their targets anyway (Hatari, 8 MHz: within 64 bytes always)
	movep.w	0(a2),d7
	sub.w	d2,d7
	bmi.s	.wc
	beq.s	.rdy
	bsr	cb_starved
	tst.w	d7
	bra.s	.rdy
.w:	movep.w	0(a2),d7		; wait for the end of line L-1
	sub.w	d2,d7
	bpl.s	.rdy
.wc:	cmp.w	#-24,d7			; (stage 69) within 24 bytes: the
	bge.s	.fin			; tight wait below
	dbra	d6,.w
	bra	.tmo
	; (stage 57) late, line L already showing (an interrupt held off: a
	; real STE's disk read, HWCHECK): written now, the colours change
	; part-way along the line - a streak whose start moves from frame to
	; frame. Wait for line L's end instead: the whole line in the band
	; above's colours, the band's edge one line lower for that frame.
.rdy:	beq.s	.wr
	cmp.w	#160,d7
	bhs.s	.wr			; (past line L's end already: now)
	tst.b	hw_cb_nowait		; (NOCBWAIT.TST: write at once)
	bne.s	.wr
	moveq	#CB_TMO,d6
.w2:	movep.w	0(a2),d7
	sub.w	d2,d7
	cmp.w	#160,d7			; (signed: a torn read loops)
	dbge	d6,.w2
	bra.s	.wr
	; (stage 69) The 16 colours must be in before line L's pixels start
	; (~190 cycles of blank after L-1's last fetch). The old wait looked
	; every 30 cycles and took 30 more to reach the write: up to ~130
	; cycles with the write, ~260 at the half speed DharkStar's CPU has
	; while the DMA brings data in (stage 67's measure) - colours landing
	; up to ~70 pixels into line L, a different amount each frame: the
	; "streaks moving from left to right" no late count could see. Now
	; the last 24 bytes are waited out on the counter's low byte alone:
	; a look every 18 cycles, 12 to the write.
.fin:	lea	$ffff8209.w,a3
	move.w	d2,d7			; (stage 85) at the target or up to 127
	subq.b	#1,d7			; bytes past it: waiting for the very byte,
.f:	cmp.b	(a3),d7			; a CPU held off longer than the blank ran
	dbmi	d6,.f			; on to the next same low byte, 256 bytes
	moveq	#0,d7			; (1.6 lines) and more too late
.wr:	movem.l	d0/d1/d3-d5/a0/a1/a4,PAL.w
	movep.w	0(a2),d6		; (stage 69) where the write ended
	addq.l	#1,hw_cb_splits
	tst.w	d7			; the counter stands still in the
	bne.s	.lt			; blank: moved = line L already shows
	sub.w	d2,d6			; (stage 69) on time: bytes of line L
	ble	.ok			; fetched before the colours were in
	bsr	cb_wpos
	bra	.ok
.lt:	addq.l	#1,hw_cb_late
	tst.b	hw_rd_busy		; (stage 57) during a disk read
	beq.s	.nrd
	addq.l	#1,hw_cb_lrd
.nrd:	; (stage 63) what the split interrupted: the stacked SR and PC (the
	; 13 registers above them) in a ring of 32 - a held mask shows as
	; the instruction after the code that lowered it again
	move.w	hw_cb_lpi,d0
	addq.w	#1,hw_cb_lpi
	and.w	#31,d0
	lsl.w	#2,d0
	lea	hw_cb_lpc,a0
	move.l	54(sp),0(a0,d0.w)
	lea	hw_cb_lsr,a0
	lsr.w	#1,d0
	move.w	52(sp),0(a0,d0.w)
	lea	hw_cb_lby,a0		; (stage 67) how late (bytes past
	move.w	d7,0(a0,d0.w)		; line L-1's end at the first look)
	moveq	#0,d1			; and what was going on: bit 0 an
	cmp.b	#1,adisk_state		; own read in flight, 1 the driver's
	bne.s	.f1			; read, 2 the BLiTTER busy
	bset	#0,d1
.f1:	tst.b	hw_rd_busy
	beq.s	.f2
	bset	#1,d1
.f2:	tst.b	$ffff8a3c.w
	bpl.s	.f3
	bset	#2,d1
.f3:	lsr.w	#1,d0
	lea	hw_cb_lfl,a0
	move.b	d1,0(a0,d0.w)
	cmp.w	hw_cb_lmax,d7
	bls.s	.nlm
	move.w	d7,hw_cb_lmax
	move.l	hw_vbl_count,hw_cb_lwhen
.nlm:	move.w	cb_left,d0		; (diagnostics: which split, how far)
	add.w	d0,d0
	lea	hw_cb_lhist,a0
	addq.w	#1,(a0,d0.w)
	move.w	d7,hw_cb_ld
	; (stage 58) NB the on-time path from the write to the re-arm below
	; must stay as short as it is: the next split's count (agfx.c: L' -
	; L - 1 DE ends) assumes Timer B is armed before line L's DE end -
	; ~40 bytes (80 cycles) to spare. 60 cycles more there (a frame-timer
	; note) made a split in ten a line late.
.ok:	move.l	cb_ptr,a3		; (stage 63: loaded after the write)
	subq.w	#1,cb_left
	beq	.last
	CB_CHAIN			; (stage 71)
.nch:	; (stage 95) a chain's end (a gap over CB_CHAIN_GAP): stage 91's fix,
	; never made here - the arm comes after line L's DE end, the count a
	; line longer than meant, the split late, "a slowed CPU", and chained
	; on for as long as the table stayed (an intro slide's band one line
	; late for 12 s). Two lines less, on this path only: the usual one
	; has not a cycle to spare (24 more: 19 late in Hatari, 73 in Steem)
	move.w	CB_NEXT(a3),d0
	bmi.s	.nc0
	lea	CB_SIZE(a3),a3
	move.l	a3,cb_ptr
	cmp.w	#4,d0
	blo	.nbd
	subq.w	#2,d0
	addq.l	#1,hw_cb_early
	bra	.nbd
.nc0:	moveq	#0,d0
	move.w	CB_NEXT(a3),d0
	lea	CB_SIZE(a3),a3
	move.l	a3,cb_ptr
	bclr	#15,d0			; bit 15: the bottom border comes first
	beq.s	.ear
	st	cb_tob
	bra.s	.nbd
.ear:	; (stage 65) While an ACSI transfer may be running (an own read in
	; flight, or the driver's read) the DMA chip takes the bus for every
	; 16 bytes: on DharkStar's STE that slowed this handler past line
	; L's left border (late splits interrupting adisk_wait and any main
	; code, IPL 3). Then fire a line earlier: the poll waits that line
	; out (~512 cycles a split, only then).
	tst.b	hw_rd_busy
	bne.s	.ea1
	cmp.b	#1,adisk_state
	bne.s	.nbd
.ea1:	cmp.w	#2,d0
	blo.s	.nbd
	subq.w	#1,d0
	addq.l	#1,hw_cb_early
.nbd:	cmp.w	#160,d7			; late (line L's end passed): (stage
	blo.s	.arm			; 58) a DE end less for each whole
	bsr	cb_lines		; line now past L's start - before,
	sub.w	d7,d0			; only one: a split held off q lines
	cmp.w	#2,d0			; made the next q - 1 late, and a disk
	bge.s	.arml			; read's holds added up down the chain
	; (stage 67) The next split's line is (nearly) past already: it
	; would come at once, late too, and the next... - DharkStar's log:
	; one long hold, then every split to the frame's end late, the main
	; code not running between them (the same PC 30 times). Skip such
	; entries (their bands keep this frame's colours, as a late split's
	; would): never the last (the restore and the border's arm), never
	; one before which the border comes (bit 15), not when the border is
	; next (cb_tob: d0 is its count).
	tst.b	cb_tob
	bne.s	.sk1
.sk:	cmp.w	#1,cb_left
	beq.s	.sk1
	move.w	CB_NEXT(a3),d1
	bmi.s	.sk1
	addq.w	#1,d1
	add.w	d1,d0
	lea	CB_SIZE(a3),a3
	subq.w	#1,cb_left
	addq.l	#1,hw_cb_skip
	cmp.w	#2,d0
	blt.s	.sk
	move.l	a3,cb_ptr
	move.b	#$fe,$fffffa0b.w
	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
	move.l	a3,a1
	bsr	cb_nxt
	bra	.out			; (no anchor: a3 is not L's entry)
.sk1:	tst.w	d0
	bgt.s	.arml
	moveq	#1,d0
.arml:	move.b	#$fe,$fffffa0b.w	; (stage 65) no Timer B left pending
	move.b	d0,TBDR.w		; (a real STE's log: 20 lines late)
	move.b	#8,TBCR.w
	move.l	a3,a1			; (stage 63) the next one made ready
	bsr	cb_nxt
	bra.s	.anl			; (the beam: line L + the lines late)
.arm:	move.b	#$fe,$fffffa0b.w	; (stage 65) IPRA: a split fired a line
	move.b	d0,TBDR.w		; early could leave one pending (Hatari:
					; the border then came at once)
	move.b	#8,TBCR.w
	move.l	a3,a1			; (stage 63) the next one made ready
	bsr	cb_nxt
	tst.w	d7			; (stage 58) on time, armed, in the
	bne	.out			; display's last 40 lines: note where
.anl:	move.w	CB_LINE-CB_SIZE(a3),d0	; the beam was, for disk reads (only
	add.w	d7,d0			; there: a read starts after the
	move.w	hw_vis_lines,d1		; display; late splits too - during
	sub.w	#40,d1			; a run of reads every split may be)
	cmp.w	d1,d0
	blt.s	.out
	bsr	cb_anchor
	bra.s	.out
.last:	move.l	#timer_b,$120.w		; (stage 63) the border's next
	tst.b	border_on		; on to the bottom border
	beq.s	.la
	move.w	hw_bl_eff,d0		; (stage 58: 2 lines less in a read)
	sub.w	CB_LINE(a3),d0
	cmp.w	#160,d7			; (stage 57) late: (stage 58) a DE end
	blo.s	.l2			; less for each whole line
	bsr	cb_lines
	sub.w	d7,d0
.l2:	tst.w	d0
	ble.s	.la
	move.b	#$fe,$fffffa0b.w	; (stage 65) no Timer B left pending
	move.b	d0,TBDR.w
	move.b	#8,TBCR.w		; (stage 58: it fell into .tmo -
					; "given up" counted these)
.la:	cmp.w	#160,d7			; (stage 58) the beam: line L, + the
	blo.s	.la1			; lines late (bytes before: whole
	bsr	cb_lines		; lines now)
.la1:	cmp.w	#40,d7			; (a poll that timed out: bytes)
	bhs.s	.out
	move.w	CB_LINE(a3),d0
	add.w	d7,d0
	bsr	cb_anchor
	bra.s	.out
.tmo:	addq.l	#1,hw_cb_tmo		; (stage 57) the line never came
.stop:	clr.w	cb_left			; no more splits this frame
.out:	movem.l	(sp)+,d0-d7/a0-a4
	bclr	#0,ISRA.w
	cmp.b	#3,adisk_state		; (stage 89) a disk read waits for its
	beq	dsk_spl			; split
	rte
; (stage 58) d7 = whole lines from line L's start (d2: the counter at
; line L-1's end) to now, read again just before Timer B is armed: a DE
; end that passed after the split's own reading of the counter (a late
; split written near its line's end) is counted - else the next split
; came one line late. a2 = the counter's mid/low bytes. Late splits only.
cb_lines:
	movep.w	0(a2),d7
	sub.w	d2,d7
	bpl.s	.p
	moveq	#0,d7
.p:	ext.l	d7
	divu	#160,d7
	rts

; (stage 63) a1 = the next split's entry: its counter target (low word)
; and its colours for cb_split, and Timer B's vector - cb_split itself,
; or cb_stop when line L-1 is not displayed (200 lines; the counter would
; stand still: before, cb_split checked at its start), or timer_b when the
; bottom border comes first (timer_b_border then puts cb_nx_vec back).
; Uses d0-d1.
cb_nxt:
	move.l	(a1),d0			; the offset (bit 31: shadow colours)
	bmi.s	.sh
	move.l	a1,d1
	addq.l	#CB_COL,d1
	move.l	d1,cb_nx_col
	add.w	cb_base+2,d0		; (low words: the poll reads 16 bits)
	move.w	d0,cb_nx_tgt
	move.w	CB_LINE(a1),d0
	cmp.w	hw_vis_lines,d0
	bgt.s	.st
	move.l	cb_vec,d1		; (stage 77) the frame's handler, set at
.c2:	move.l	d1,cb_nx_vec		; the VBL (cb_split, or cb_split2 for
	tst.b	cb_tob			; 200 lines) - was chosen here each time
	bne.s	.c3
	move.l	d1,$120.w
	rts
.c3:	move.l	#timer_b,$120.w
	rts
.sh:	move.l	#hw_pal_shadow,cb_nx_col
	add.w	cb_base+2,d0
	move.w	d0,cb_nx_tgt
	move.w	CB_LINE(a1),d0
	cmp.w	hw_vis_lines,d0
	bgt.s	.st
	move.l	cb_vec,d1
	bra.s	.c2
.st:	move.l	#cb_stop,d1
	bra.s	.c2

; (stage 69) an on-time split whose colours went in after line L had
; started: d6 = bytes of L fetched (x 2 = pixels). Buckets 1-3, 4-11,
; 12-31, 32+ bytes; the most; how many with an own read in flight.
cb_wpos:
	cmp.w	hw_cb_wpmax,d6
	bls.s	.m
	move.w	d6,hw_cb_wpmax
.m:	cmp.b	#1,adisk_state
	bne.s	.n
	addq.l	#1,hw_cb_wpo
.n:	lea	hw_cb_wp,a0
	cmp.w	#4,d6
	blo.s	.b
	addq.w	#4,a0
	cmp.w	#12,d6
	blo.s	.b
	addq.w	#4,a0
	cmp.w	#32,d6
	blo.s	.b
	addq.w	#4,a0
.b:	addq.l	#1,(a0)
	rts

; (stage 85) Lean splits. cb_split costs ~1840 cycles a split - of the
; 2048 a 4-line band has: Timer B counts whole lines, so to be sure of the
; colours it fires at the end of line L-3 (stage 70) and polls the beam to
; the end of L-1. 31 % of the CPU in a conversation; with the module mixer's
; 34 % a quarter was left for the game (DharkStar: "frozen frames"). Here
; Timer B runs in delay mode (2.4576 MHz / 4: 13.04 cycles a tick) from one
; split to the next and fires CB_LN_LEAD cycles before the line's end: only
; the entry and the jitter of what it interrupts are waited out. The first
; split (cb_lnf) still comes by the line count and starts the timer from
; the beam. A gap of 4 lines is 156.87 ticks (60 Hz: 155.6): the reload
; is the whole ticks, + 1 while the first look is earlier than it
; needs to be (CB_LN_MG) - so the phase holds itself. MFP: a data
; register write while the timer runs only sets its next reload, so a
; split sets the gap after the next one's. Gaps of 4-6 lines; others are
; counted in lines again. Only while no DMA runs and nothing was late
; (cb_lnoff): else cb_split and its chain, with their margin of lines.
CB_LN_LEAD	equ	CB_LN_TK*13
	ifnd	CB_LN_TK
CB_LN_TK	equ	47		; ticks before the end of line L-1
	endif
	ifnd	CB_LN_E
CB_LN_E	equ	18			; ticks from line L-1's end to cb_lnf's start
	endif				; of the timer
CB_LN_MG	equ	125		; bytes short at the first look, wanted
CB_LN_OFF	equ	3		; frames of cb_split after a late one
cb_lnt50:	dc.b	0,0,0,156,196,235	; by CB_NEXT (gap - 1)
cb_lnt60:	dc.b	0,0,0,155,194,233
	even
cb_lnf:	; the frame's first split, or one after a gap counted in lines
	movem.l	d0-d7/a0-a2,-(sp)
	clr.b	TBCR.w
	lea	$ffff8209.w,a2
.ag:	move.l	cb_ptr,a0
	move.l	(a0),d7
	add.w	cb_base+2,d7		; the counter at the end of line L-1
	move.w	#CB_TMO*3,d1
.cw:	movep.w	-2(a2),d0		; coarse: to within 64 bytes
	sub.w	d7,d0
	bpl.s	.cw1
	cmp.w	#-64,d0
	dbge	d1,.cw
	blt	.tmo
.cw1:	bsr	cb_lnwr
	subq.w	#1,cb_left
	beq	cb_lnlast
	move.w	CB_NEXT(a0),d0
	lea	CB_SIZE(a0),a0
	move.l	a0,cb_ptr
	moveq	#5,d1
	cmp.w	d1,d0
	bhi.s	.ev
	cmp.w	#3,d0
	blo.s	.ev
	move.l	cb_lntab,a1
	move.b	0(a1,d0.w),d1
	sub.b	#CB_LN_TK+CB_LN_E,d1
	tst.w	d7			; (late: written a line on)
	beq.s	.nl
	sub.b	#39,d1
.nl:	move.b	d1,TBDR.w
	move.b	#1,TBCR.w		; delay mode, / 4
	move.l	#cb_lean,$120.w
	moveq	#0,d1
	bsr	cb_lnre
	bra.s	.x
.ev:	cmp.w	#2,d0			; a gap in lines: fire at the end of the
	blo	.ag			; next one's L-3 (under 3: wait here)
	subq.w	#1,d0
	move.b	#$fe,$fffffa0b.w
	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
.x:	movem.l	(sp)+,d0-d7/a0-a2
	bclr	#0,ISRA.w
	cmp.b	#3,adisk_state		; (stage 89)
	beq	dsk_spl
	rte
.tmo:	addq.l	#1,hw_cb_tmo
	clr.w	cb_left
	bra.s	.x

; the next reload (a0 = the split the timer now runs to; d1 = 1: a tick more)
cb_lnre:
	move.w	CB_NEXT(a0),d0
	cmp.w	#5,d0
	bhi.s	.d
	move.l	cb_lntab,a1
	add.b	0(a1,d0.w),d1
	cmp.b	#2,d1
	blo.s	.d
	move.b	d1,TBDR.w
.d:	rts

; d0 = the counter less the target (first look), d7 = the target, a0 = the
; entry: waits, writes; d7 = 0 on time, else late
cb_lnwr:
	tst.w	d0
	bgt.s	.late
	subq.b	#1,d7			; the low byte: >= the target, within 127
	move.l	(a0),d0			; bytes of it on either side
	bmi.s	.sh
	movem.l	CB_COL(a0),d0-d6/a1
.f:	cmp.b	(a2),d7
	bpl.s	.f
	movem.l	d0-d6/a1,PAL.w
	moveq	#0,d7
	rts
.sh:	movem.l	hw_pal_shadow,d0-d6/a1
	bra.s	.f
.late:	; line L shows already: its end, as cb_split
	move.w	#CB_TMO,d1
.l1:	cmp.w	#160,d0
	bge.s	.l2
	movep.w	-2(a2),d0
	sub.w	d7,d0
	dbra	d1,.l1
.l2:	move.l	(a0),d0
	bmi.s	.lsh
	movem.l	CB_COL(a0),d0-d6/a1
	bra.s	.lw
.lsh:	movem.l	hw_pal_shadow,d0-d6/a1
.lw:	movem.l	d0-d6/a1,PAL.w
	addq.l	#1,hw_cb_late
	addq.l	#1,hw_ln_late
	move.b	#CB_LN_OFF,cb_lnoff
	moveq	#1,d7
	rts

cb_lean:	; a split by the delay timer
	movem.l	d0-d7/a0-a2,-(sp)
	lea	$ffff8209.w,a2
	move.l	cb_ptr,a0
	move.l	(a0),d7
	add.w	cb_base+2,d7
	movep.w	-2(a2),d0		; the first look: bytes short of it
	sub.w	d7,d0
	move.w	d0,cb_lnmg
	bpl	.sl			; (at it or past)
	subq.b	#1,d7
	move.l	(a0),d0
	bmi.s	.sh
	movem.l	CB_COL(a0),d0-d6/a1
.f:	cmp.b	(a2),d7
	bpl.s	.f
	movem.l	d0-d6/a1,PAL.w
	moveq	#0,d7
.wr:	subq.w	#1,cb_left
	beq	cb_lnlast
	move.w	CB_NEXT(a0),d0		; the gap the timer runs now
	lea	CB_SIZE(a0),a0
	move.l	a0,cb_ptr
	cmp.w	#5,d0
	bhi.s	.ev
	cmp.w	#3,d0
	blo.s	.ev
	moveq	#0,d1
	move.w	cb_lnmg,d0		; (negative: bytes short)
	cmp.w	cb_lnmin,d0
	blt.s	.m1
	move.w	d0,cb_lnmin		; the least margin
.m1:	cmp.w	#-CB_LN_MG,d0
	bgt.s	.m2
	moveq	#1,d1			; early enough: a tick later
.m2:	bsr	cb_lnre
.x:	movem.l	(sp)+,d0-d7/a0-a2
	bclr	#0,ISRA.w
	cmp.b	#3,adisk_state		; (stage 89)
	beq	dsk_spl
	rte
.sh:	movem.l	hw_pal_shadow,d0-d6/a1
	bra.s	.f
.sl:	bsr	cb_lnwr
	bra.s	.wr
.ev:	clr.b	TBCR.w			; a gap counted in lines (cb_lnf's .ev)
	move.l	#cb_lnf,$120.w
	cmp.w	#2,d0
	bhs.s	.ev1
	moveq	#2,d0			; (under 3 lines: its first look is late)
.ev1:	subq.w	#1,d0
	move.b	#$fe,$fffffa0b.w
	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
	bra.s	.x

cb_lnlast:	; the last split written: on to the bottom border, as cb_split
	clr.b	TBCR.w
	move.l	#timer_b,$120.w
	moveq	#0,d0
	move.w	cb_lnn,d0
	add.l	d0,hw_cb_splits
	add.l	d0,hw_ln_n
	tst.b	border_on
	beq.s	.nb
	move.w	hw_bl_eff,d0
	sub.w	CB_LINE(a0),d0
	sub.w	d7,d0			; (late: a line on)
	ble.s	.nb
	move.b	#$fe,$fffffa0b.w
	move.b	d0,TBDR.w
	move.b	#8,TBCR.w
.nb:	move.w	CB_LINE(a0),d0
	bsr	cb_anchor
	movem.l	(sp)+,d0-d7/a0-a2
	bclr	#0,ISRA.w
	cmp.b	#3,adisk_state		; (stage 89)
	beq.s	dsk_spl
	rte

; (stage 89) A disk read asked for (adisk.s, state 3) begins at the split,
; or the border's switch, that brings its bytes in where nothing on the
; screen is timed: adisk_fln = the splits left then (asnd_dma.c
; atari_beam_win), -1 = the border. Up to two splits late (the first was
; over another interrupt's handler); else the next frame.
dsk_spl:
	move.w	d0,-(sp)
	move.w	adisk_fln,d0
	bmi.s	.n
	sub.w	cb_left,d0
	cmp.w	#2,d0
	bhi.s	.n
	move.w	(sp)+,d0
	jmp	adisk_hook
.n:	move.w	(sp)+,d0
	rte
dsk_brd:
	tst.w	adisk_fln
	bpl.s	.n
	jmp	adisk_hook
.n:	rte

; (stage 63) a split whose line L-1 is not displayed: the chain stops
cb_stop:
	clr.b	TBCR.w
	clr.w	cb_left
	move.l	#timer_b,$120.w
	bclr	#0,ISRA.w
	rte

; (stage 58) d0 = the display line the beam is at: the frame timer (MFP
; Timer A, free-running) noted with it and the VBL - asnd_dma.c's disk
; reads find the beam from it in the borders, where the video counter
; stands still. Called after Timer B is armed.
cb_anchor:
	move.b	TADR.w,hw_an_ta
	move.w	d0,hw_an_line
	move.l	hw_vbl_count,hw_an_vbl
	rts

	ifnd	SYNC_OFS
SYNC_OFS	equ	110
	endif
	; (stage 57) the switch 4 cycles later than stage 1-56's: 476 (60 Hz
	; frames: 472), the middle of the safe stretch - after HSYNC's start
	; (460 at 50 Hz, 456 at 60: written before it, the pulse starts 4
	; cycles early - a phase jump the monitor sees every frame) and before
	; HSYNC's end at 60 Hz (496: written between 496 and 500, the GLUE
	; misses the end of the pulse - a line-long HSYNC). Hatari 2.4.1's STE
	; timings (video.c), measured on real STEs. The return stays at ~16.
	; Adding hw_bsh (add.w 16 + bpl 12 on the ST bus v the old 12 NOPs. 48)
	; hold's move.w + lsl.l (16 + 8 + 2 x HOLDJ) keep the old total.
	; (stage 82) the timed switch (.bt): the beam's reference byte in line
	; 199, cycles from it to each write (less the polls' own time), frames
	; it stays on after a lost border or a slow counted switch
BT_REF	equ	24			; (cycle 56 + 48 = 104; 60 Hz: 100)
BT_PMAX	equ	160-BT_REF-1
	ifnd	BT_K1
BT_K1	equ	26
	endif
	ifnd	BT_K2
BT_K2	equ	31
	endif
	ifnd	BT_K1_60
BT_K1_60	equ	26
	endif
	ifnd	BT_K2_60
BT_K2_60	equ	31
	endif
BT_KEND	equ	4
BT_ARM	equ	200
	ifnd	BORDER_NOPS
BORDER_NOPS	equ	6
	endif
	ifnd	HOLD_NOPS
HOLD_NOPS	equ	1
	endif
HOLDJ	equ	6
CB_TMO	equ	80			; (stage 57) cb_split's polls: ~2.5 lines
CB_CHAIN_MG	equ	32		; (stage 71: 64; stage 72: 32) a first look under this many
					; bytes short of its target: chain
CB_CHAIN_GAP	equ	8		; chained only to a split this many lines on
CB_CHAIN_TMO	equ	400		; a chained split's polls
CB_CHAIN_WIN	equ	64		; then the low byte's wait within this
CB_CHAIN_FR	equ	3		; frames chained after a slowed CPU is seen
					; (stage 85: 25 - a read's DMA is known now)
				; (stage 71: 50)
CB_ACIA_SLACK	equ	256		; (stage 72) the chain reads the ACIA with this
				; many bytes to spare (a drain: ~80 bytes at 8 MHz, ~160 at 4)

; ---------------------------------------------------------------- ACIA
; Keyboard ACIA: make/break codes and joystick packets ($fe/$ff + byte).
; (stage 72) The work is acia_drain's: the interrupt and the band chain
; (CB_CHAIN, which holds Timer B's in-service bit - and so the ACIA - for
; the whole band region, ~7 ms against a byte every ~1.3 ms) both call it;
; acia_busy keeps the chain out of a drain it interrupted.
acia:
	move.w	#$2500,sr		; Timer B (raster splits, border) first
	bsr.s	acia_drain
	bclr	#6,ISRB.w
	rte
acia_drain:
	st	acia_busy
	movem.l	d0-d1/a0,-(sp)
.again:
	move.b	MIDI.w,d0		; MIDI ACIA: just drain it
	bpl.s	.kb
	move.b	MIDI+2.w,d0
.kb:	move.b	ACIA.w,d0
	bpl	.done			; no interrupt request
	; (stage 98) the overrun first: it may stand there with the register
	; empty (read already; TOS's handler knows that too). Left alone - as
	; until now - the ACIA holds its interrupt line low for good, the MFP
	; sees no new edge, and keyboard and sticks are dead as they last were
	btst	#5,d0			; (stage 72) overrun: bytes were lost
	bne	.ovr
	btst	#0,d0
	beq	.done			; receive register empty
	move.b	ACIA+2.w,d0
	addq.l	#1,hw_input_seq		; anything from the IKBD: inputs may change
	move.b	pkt_left,d1
	bne	.inpkt
	cmp.b	#$f6,d0
	bhs.s	.header
	tst.b	pkt_lost		; (stage 98) the first byte after an
	beq.s	.key			; overrun may be a packet's second, its
	sf	pkt_lost		; header lost: not a key
	bra	.again
.key:	; plain key: d0 bit7 = break
	moveq	#$7f,d1
	and.w	d0,d1
	lea	kbd_state,a0
	tst.b	d0
	bmi.s	.brk
	move.b	#1,(a0,d1.w)
	lea	kbd_latch,a0		; pressed since the last poll (taps)
	move.b	#1,(a0,d1.w)
	; FIFO
	move.w	kbd_head,d1
	lea	kbd_fifo,a0
	move.b	d0,(a0,d1.w)
	addq.w	#1,d1
	and.w	#63,d1
	cmp.w	kbd_tail,d1
	beq	.again			; full: drop
	move.w	d1,kbd_head
	bra	.again
.brk:	clr.b	(a0,d1.w)
	bra	.again
.header:
	sf	pkt_lost
	move.b	d0,pkt_type
	cmp.b	#$fe,d0
	blo.s	.other
	move.b	#1,pkt_left		; joystick: one byte follows
	bra	.again
.other:	; status/mouse/time packets: skip their payload
	moveq	#0,d1
	cmp.b	#$f6,d0
	bne.s	.o1
	moveq	#7,d1
.o1:	cmp.b	#$f7,d0
	bne.s	.o2
	moveq	#5,d1
.o2:	cmp.b	#$fc,d0
	bhs.s	.o3
	cmp.b	#$f8,d0
	blo.s	.o4
	moveq	#2,d1			; relative mouse
	bra.s	.o4
.o3:	cmp.b	#$fc,d0
	bne.s	.o5
	moveq	#6,d1			; time-of-day
	bra.s	.o4
.o5:	moveq	#2,d1			; $fd: both joysticks (2 bytes)
	move.b	#$fd,pkt_type
.o4:	move.b	d1,pkt_left
	bra	.again
.inpkt:
	subq.b	#1,d1
	move.b	d1,pkt_left
	move.b	pkt_type,d1
	cmp.b	#$fe,d1
	bne.s	.j1
	bsr	joy_port0		; joystick 0
	bra	.again
.j1:	cmp.b	#$ff,d1
	bne.s	.j2
.j1s:	move.l	HZ200T.w,joy_heard	; (stage 98) when, for hw_acia_resync
	move.b	d0,joy_state+1		; joystick 1
	or.b	d0,joy_latch+1
	bra	.again
.j2:	cmp.b	#$fd,d1			; (stage 72) both sticks (interrogate's
	bne	.again			; answer): joystick 0, then 1
	tst.b	pkt_left
	beq.s	.j1s
	bsr	joy_port0
	bra	.again
	; (stage 72) Overrun: a byte came before the last was read, so at
	; least one is gone - a joystick packet's header (its direction then
	; read as a key: up = $01 = Esc) or a release (a key or the stick
	; held for ever). Everything is let go, the packet decoder restarts,
	; and the input pump (hw_acia_resync) asks the IKBD for both sticks.
.ovr:	move.b	ACIA+2.w,d0		; (clears it; this byte is no use)
	addq.l	#1,hw_acia_ovr
	addq.l	#1,hw_input_seq
	clr.b	pkt_left
	st	pkt_lost
	clr.b	joy_state
	clr.b	joy_state+1
	lea	kbd_state,a0
	moveq	#127,d1
.ov1:	clr.b	(a0)+
	dbra	d1,.ov1
	st	acia_resync
	bra	.again
.done:
	movem.l	(sp)+,d0-d1/a0
	sf	acia_busy
	rts

; (stage 98) The mouse port's lines (d0) as a stick, d0 / d1 / a0 free.
; The mouse reporting is off and the IKBD in joystick mode, so what is in
; port 0 is reported as a stick - a mouse too: each step of its balls'
; wheels opens or closes an "up / down" or "left / right" contact, and where
; it comes to rest one or two often stay closed: a direction held for ever
; (DharkStar, stage 94b: the starbase menu's selector ran round, no stopping
; it). A stick never closes two opposite contacts; a turning mouse does at
; every fourth step. So: opposite contacts = a mouse, its directions count
; no more; and a direction counts only from a port that has shown itself a
; stick: a clean push (60 ms and more, then back to the middle) or the fire
; button in the middle position - once; three times if a mouse was there.
; A player who chose the mouse port in Setup has it at once (joy0_force).
; The fire button (the left mouse button) always counts.
JOY0_PUSH	equ	12		; 200 Hz ticks
	xdef	joy0_force,hw_joy0_mouse,hw_joy0_ok
joy_port0:
	moveq	#3,d1
	and.w	d0,d1
	subq.w	#3,d1
	beq.s	.mouse
	moveq	#12,d1
	and.w	d0,d1
	cmp.w	#12,d1
	beq.s	.mouse
	moveq	#15,d1
	and.w	d0,d1
	bne.s	.dir
	tst.b	d0			; the middle: with fire, or the end of a
	bmi.s	.good			; push?
	tst.b	joy0_raw
	beq.s	.set
	move.l	HZ200T.w,d1
	sub.l	joy0_t,d1
	cmp.l	#JOY0_PUSH,d1
	blo.s	.set
.good:	tst.b	hw_joy0_ok
	beq.s	.set
	subq.b	#1,hw_joy0_ok
	bra.s	.set
.dir:	tst.b	joy0_raw		; (a push's begin; joy0_raw: directions)
	bne.s	.set
	move.l	HZ200T.w,joy0_t
.set:	moveq	#15,d1
	and.b	d0,d1
	move.b	d1,joy0_raw
	tst.b	hw_joy0_ok		; 0: a stick
	beq.s	.take
	tst.b	joy0_force
	bne.s	.take
.fire:	and.b	#$80,d0
.take:	move.b	d0,joy_state
	or.b	d0,joy_latch
	rts
.mouse:	addq.l	#1,hw_joy0_mouse
	move.b	#3,hw_joy0_ok
	move.b	#15,joy0_raw
	move.l	HZ200T.w,joy0_t		; (no push's end from here)
	bra.s	.fire

; (stage 72) after an overrun: the IKBD asked for both sticks (its $FD
; answer sets joy_state) - from the input pump, as the send may wait for
; the ACIA's last byte out (~1.3 ms)
; (stage 98) Also, so that no lost byte can leave a direction held for good:
; a stick held for half a second without a word is asked about, every half
; second (an answer is three bytes). NOSTKASK.TST: not.
	xdef	hw_acia_resync,hw_acia_ovr,hw_nopoll_acia,hw_acia_cpoll,hw_cb_mghist,cb_chain_mg
	xdef	hw_acia_stuck,hw_joy_asked,hw_nostkask
HZ200T	equ	$4ba
JOY_ASK	equ	100
hw_acia_resync:
	tst.b	acia_resync
	bne.s	.ask
	move.b	joy_state+1,-(sp)
	tst.b	(sp)+
	beq.s	.x
	tst.b	hw_nostkask
	bne.s	.x
	move.l	d0,-(sp)
	move.l	HZ200T.w,d0
	sub.l	joy_heard,d0
	cmp.l	#JOY_ASK,d0
	movem.l	(sp)+,d0		; (the flags kept)
	blo.s	.x
	addq.l	#1,hw_joy_asked
.ask:	sf	acia_resync
	move.l	HZ200T.w,joy_heard
	move.l	d0,-(sp)
	moveq	#$16,d0			; joystick interrogate
	bsr	ikbd_send
	move.l	(sp)+,d0
.x:	rts

; ---------------------------------------------------------------- crash
; (stage 55) A CPU exception in the game (bus / address error, illegal
; instruction, divide by zero, privilege violation) used to go to TOS's
; bombs with the game's VBL, Timer B, Timer C and keyboard handlers still
; installed: the machine hung. Now: the exception vectors and the
; hardware are put back (hw_exit), interrupts at TOS's level again, and
; amain.c atari_crash logs the fault to UQM.LOG, shows it and quits
; through exit () (the atexit handlers: the log, atari_shutdown).
; Line-A and line-F ($28 / $2c) are TOS's own: not taken.
	xdef	hw_crash_on,hw_crash_off,hw_crash_vec,hw_crash_pc,hw_crash_sr
	xdef	hw_crash_addr,hw_crash_regs
	xref	atari_crash,atari_planet_pool,atari_planet_pool_size
hw_crash_on:
	move.w	sr,-(sp)
	move.w	#$2700,sr
	move.l	$8.w,old_exc
	move.l	$c.w,old_exc+4
	move.l	$10.w,old_exc+8
	move.l	$14.w,old_exc+12
	move.l	$20.w,old_exc+16
	move.l	#cr_bus,$8.w
	move.l	#cr_adr,$c.w
	move.l	#cr_ill,$10.w
	move.l	#cr_div,$14.w
	move.l	#cr_prv,$20.w
	st	cr_hooked
	move.w	(sp)+,sr
	rts

hw_crash_off:
	tst.b	cr_hooked
	beq.s	.x
	move.w	sr,-(sp)
	move.w	#$2700,sr
	move.l	old_exc,$8.w
	move.l	old_exc+4,$c.w
	move.l	old_exc+8,$10.w
	move.l	old_exc+12,$14.w
	move.l	old_exc+16,$20.w
	sf	cr_hooked
	move.w	(sp)+,sr
.x:	rts

cr_bus:	move.w	#2,hw_crash_vec
	bra.s	cr_g0
cr_adr:	move.w	#3,hw_crash_vec
cr_g0:	; bus / address error: function code, access address, IR, SR, PC
	move.w	#$2700,sr
	move.l	2(sp),hw_crash_addr
	move.w	8(sp),hw_crash_sr
	move.l	10(sp),hw_crash_pc
	bra.s	cr_all
cr_ill:	move.w	#4,hw_crash_vec
	bra.s	cr_g1
cr_div:	move.w	#5,hw_crash_vec
	bra.s	cr_g1
cr_prv:	move.w	#8,hw_crash_vec
cr_g1:	; SR, PC
	move.w	#$2700,sr
	clr.l	hw_crash_addr
	move.w	(sp),hw_crash_sr
	move.l	2(sp),hw_crash_pc
	bra	cr_all

; (stage 55) long hw_mste_speed(int set): the Mega STE's speed / cache
; register ($ffff8e21: bit 0 = 16 MHz, bit 1 = cache). Returns its old
; value, or -1 where there is none (an STE: the read is a bus error,
; caught here). set >= 0: written when present. The border and the band
; splits are timed in 8 MHz cycles: a Mega STE must run at 8 MHz, cache
; off. Supervisor mode.
	xdef	hw_mste_speed
hw_mste_speed:
	move.w	sr,-(sp)
	move.w	#$2700,sr
	move.l	$8.w,a1
	move.l	sp,a0
	move.l	#.no,$8.w
	moveq	#0,d0
	move.b	$ffff8e21.w,d0
	and.w	#3,d0
	move.l	6(sp),d1		; (sr on the stack: set is 4 + 2)
	bmi.s	.ok
	move.b	d1,$ffff8e21.w
	bra.s	.ok
.no:	move.l	a0,sp
	moveq	#-1,d0
.ok:	move.l	a1,$8.w
	move.w	(sp)+,sr
	rts

cr_all:
	movem.l	d0-d7/a0-a7,hw_crash_regs
	; (the game's stack may be the fault) a stack of our own: the end of
	; the planet views' pool (amain.c: 120 KB taken at start, nothing
	; in it is needed now), else 1 KB below the fault's stack
	move.l	atari_planet_pool,d0
	beq.s	.np
	add.l	atari_planet_pool_size,d0
	and.w	#-4,d0
	move.l	d0,sp
	bra.s	.sp
.np:	lea	-1024(sp),sp
.sp:
	bsr	hw_crash_off		; a fault from here on: TOS's bombs
	clr.b	$ffff8901.w		; DMA sound off
	; a fault inside one of the game's handlers (VBL, Timer B, ACIA)
	; leaves its MFP in-service bit set (software end of interrupt):
	; TOS's Timer C, lower in priority, would never run again. Nothing
	; else is in service at IPL 7 here: clear them all (0 clears).
	clr.b	ISRA.w
	clr.b	ISRB.w
	bsr	hw_exit			; vectors, MFP, video, palette back
	move.w	#$2300,sr		; TOS's VBL, Timer C, keyboard again
	jsr	atari_crash		; (does not return)
.h:	bra.s	.h

	section	.data,data
cb_lnmin:	dc.w	-$7fff		; (stage 85) lean: the least margin, negative
hw_cb_mgmin:	dc.w	$7fff		; (stage 70) the least margin at a first
hw_cb_chmin:	dc.w	$7fff		; (stage 71) the chain's least slack
cb_fmin:	dc.w	$7fff		; (stage 72) this frame's least first-look margin
cb_chain_mg:	dc.w	CB_CHAIN_MG	; (stage 72) CHAIN.TST: $7FFF (always)
				; look (bytes short of the target)
	even
hw_tb_pmin:	dc.w	$7fff		; (stage 20) switch: bytes past the sync point, least
	even
hw_border_line:	dc.w	196		; Timer B 3 lines early: slack for IRQ latency
hw_bl_eff:	dc.w	196		; (stage 58) this frame's: 194 in a disk read
flip_lim:	dc.l	236*160		; (stage 40) hw_flip writes the base now below
hw_vis_lines:	dc.w	240		; (stage 40) lines on display: 240, 224 at 60 Hz
hw_fp_exp:	dc.w	246		; (stage 57) Timer A ticks a frame (50 Hz)
hw_bsh:		dc.w	0		; (stage 57) the switch's shift, 2 cycles a step
hw_bhold:	dc.w	HOLDJ		; HOLDJ - hw_bsh
hw_fp_min:	dc.w	$7fff
	section	.bss,bss
	even
hw_vbl_count:	ds.l	1
hw_flip_addr:	ds.l	1
hw_flip_count:	ds.l	1
hw_shown:	ds.l	1
hw_input_seq:	ds.l	1
flip_armed:	ds.l	1
hw_vbl_hook:	ds.l	1
hw_tb_hook:	ds.l	1
hw_tb_ok:	ds.l	1
hw_tb_late:	ds.l	1
hw_tb_last:	ds.l	1
hw_tb_slack:	ds.l	1
hw_tb_ltgt:	ds.l	1
hw_tb_larm:	ds.l	1
hw_tb_lvbl:	ds.l	1
hw_tb_smax:	ds.l	1		; largest slack seen (bytes)
hw_tb_wrong:	ds.l	1		; target in a screen not on display
hw_tb_pmax:	ds.w	1		; (stage 20) switch: bytes past the sync point, most
hw_tb_rearm:	ds.l	1		; (stage 38) border Timer B early: counted again
hw_rearm_off:	ds.b	1
hw_hz60:	ds.b	1		; (stage 40) 60 Hz frames
	even
hw_vofs:	ds.l	1		; (stage 40) display line 0's byte in a buffer
hw_tb_none:	ds.l	1		; (stage 84) frames with no border interrupt
hw_tb_nwhen:	ds.l	1
hw_tb_pslow:	ds.l	1		; switches 24+ bytes later than the least
hw_tb_bhalt:	ds.l	1		; borders with a blit halted around them
hw_bh_off:	ds.w	1		; NOBHALT.TST
hw_blt_hw:	ds.w	1		; a BLiTTER is fitted (XBIOS Blitmode)
hw_vbl_lmax:	ds.l	1		; latest VBL: bytes of display already shown
hw_vbl_lwhen:	ds.l	1		; (at that VBL)
hw_vbl_lcnt:	ds.l	1		; VBLs 8+ lines late
hw_flip_nofix:	ds.w	1
hw_flip_torn:	ds.l	1		; flips whose base write the frame's end split
hw_vbl_smax:	ds.l	1		; longest asnd_vbl in a VBL, 200 Hz ticks
hw_vbl_swhen:	ds.l	1
hw_vbl_hmax:	ds.l	1		; longest VBL hook
hw_vbl_hwhen:	ds.l	1
hw_tb_wlast:	ds.l	1
hw_tb_wtgt:	ds.l	1
hw_pal_shadow:	ds.w	16
hw_cb_pend:	ds.l	1		; table from C (-1: bands off)
hw_cb_active:	ds.l	1
hw_cb_late:	ds.l	1
hw_cb_splits:	ds.l	1
cb_ptr:		ds.l	1
cb_base:	ds.l	1
cb_left:	ds.w	1
cb_tob:		ds.b	1
	even
hw_cb_ld:	ds.w	1
hw_an_vbl:	ds.l	1		; (stage 58) the beam's anchor: VBL,
hw_an_line:	ds.w	1		; display line (its start),
hw_an_ta:	ds.b	1		; Timer A then
	even
hw_cb_lhist:	ds.w	72
hw_cb_lpc:	ds.l	32		; (stage 63) late splits: the PCs they interrupted
hw_cb_lsr:	ds.w	32		; ... and the SRs
hw_cb_lpi:	ds.w	1
hw_cb_early:	ds.l	1
hw_cb_nomg:	ds.l	1		; (stage 70) first looks at/past the target
hw_ln_fr:	ds.l	1		; (stage 85) lean frames, splits, late ones
hw_ln_n:	ds.l	1
hw_ln_late:	ds.l	1
cb_lntab:	ds.l	1
cb_lnn:		ds.w	1
cb_lnmg:	ds.w	1
cb_full:	ds.w	1
cb_lnoff:	ds.b	1
hw_ln_dis:	ds.b	1
hw_dma_live:	ds.b	1
	even
tb_seen:	ds.l	1		; (stage 84) borders handled up to the last VBL
hw_cb_nmbl:	ds.l	1		; (stage 84) first looks past, below the border
hw_cb_nmln:	ds.w	1		; ... the last one's line
tb_want:	ds.b	1		; ... and should have
cb_pre:		ds.b	1		; armed at the handler's start
cb_chain:	ds.b	1		; (stage 71) chain splits this frame
cb_chainf:	ds.b	1		; (stage 71) frames left to chain
hw_cb_nochain:	ds.b	1		; (stage 71) NOCHAIN.TST
	even
hw_cb_chained:	ds.l	1		; (stage 71) splits reached by the chain
hw_cb_chfr:	ds.l	1		; (stage 71) frames that chained
hw_cb_chlate:	ds.l	1		; (stage 71) chained splits late
	even
hw_cb_wp:	ds.l	4		; (stage 69) colours in after line L began
hw_cb_wpo:	ds.l	1		; ... of them with an own read in flight
hw_cb_wpmax:	ds.w	1		; the most bytes
	even
hw_cb_skip:	ds.l	1		; (stage 67) splits skipped (line past)
hw_cb_lby:	ds.w	32		; (stage 67) late splits: bytes late
hw_cb_lfl:	ds.b	32		; and flags		; (stage 65) splits fired a line early (DMA)
cb_nx_col:	ds.l	1		; (stage 63) the next split's colours,
cb_nx_vec:	ds.l	1		; its vector (cb_split / cb_stop)
cb_nx_tgt:	ds.w	1		; and its counter target (low word)
cb_alim:	ds.w	1		; (stage 77) hw_vis_lines - 40
	even
cb_vec:		ds.l	1		; (stage 77) the frame's split handler
hw_pal_dirty:	ds.b	1
hw_lean:	ds.b	1
vbl_div:	ds.b	1
border_on:
hw_border_on:	ds.b	1
	even
border_target:	ds.l	1
acia_busy:	ds.b	1		; (stage 72) acia_drain running
hw_nopoll_acia:	ds.b	1		; (stage 72) NOACIAPOLL.TST
	even
hw_cb_mghist:	ds.l	6		; (stage 72) first-look margins
acia_resync:	ds.b	1		; (stage 72) ask the IKBD for the sticks
pkt_lost:	ds.b	1		; (stage 98) the next byte may be half a packet
joy0_raw:	ds.b	1		; (stage 98) the mouse port's directions
joy0_force:	ds.b	1		; 1: chosen in Setup, a stick for sure
hw_joy0_ok:	ds.b	1		; clean pushes wanted before it is one
hw_nostkask:	ds.b	1
	even
joy0_t:		ds.l	1
hang_n:		ds.w	1		; frames Control + Alt + Undo is held
joy_heard:	ds.l	1		; the joystick port's last word
hw_joy0_mouse:	ds.l	1		; opposite contacts seen
hw_acia_stuck:	ds.l	1		; the line low with no interrupt
hw_joy_asked:	ds.l	1
	even
hw_acia_ovr:	ds.l	1		; (stage 72) ACIA overruns
hw_acia_cpoll:	ds.l	1		; (stage 72) bytes the band chain read
pkt_left:	ds.b	1
pkt_type:	ds.b	1
kbd_state:	ds.b	128
kbd_latch:	ds.b	128
joy_latch:	ds.b	2
kbd_fifo:	ds.b	64
	even
kbd_head:	ds.w	1
kbd_tail:	ds.w	1
joy_state:	ds.b	2
	even
old_vbl:	ds.l	1
old_acia:	ds.l	1
old_tb:		ds.l	1
old_tc:		ds.l	1
old_pal:	ds.w	16
old_vb:		ds.b	4
old_iera:	ds.b	1
old_imra:	ds.b	1
old_tbcr:	ds.b	1
old_tbdr:	ds.b	1
old_sync:	ds.b	1
old_tacr:	ds.b	1
hw_old_sync:	ds.b	1		; (stage 57) $ff820a as the desktop had it
hw_rd_busy:	ds.b	1		; (stage 57) set by C around a disk read
hw_bt_force:	ds.b	1		; (stage 82) BTIMED.TST: always timed
hw_bt_off:	ds.b	1		; NOBTIMED.TST: never
hw_bt_fr:	ds.b	1		; frames left timed (a lost border...)
hw_bt_lmax:	ds.b	1
old_tdd:	ds.b	1		; Timer D's reload and prescaler as TOS had
old_tdc:	ds.b	1
	even
hw_bt_n:	ds.l	1		; switches timed by Timer D
hw_bt_end:	ds.l	1		; ...the beam already at the line's end
hw_bt_lt:	ds.l	1		; ...the first write 3+ ticks late
hw_bt_arm:	ds.l	1
hw_200:		ds.b	1		; (stage 57) no overscan (200 lines)
hw_bc_off:	ds.b	1		; NOBCHK.TST
hw_cb_nowait:	ds.b	1		; NOCBWAIT.TST
	even
hw_cb_tmo:	ds.l	1		; (stage 57) band splits given up
hw_fp_off:	ds.b	1		; NOFPCHK.TST
hw_fp_on:	ds.b	1
hw_fp_prev:	ds.b	1
hw_fp_ri:	ds.b	1
bchk_on:	ds.b	1
bchk_n:		ds.b	1
	even
bchk_exp:	ds.l	1
hw_bc_ok:	ds.l	1		; border opened, lines of 160 bytes
hw_bc_late:	ds.l	1		; opened, the check's interrupt late
hw_bc_odd:	ds.l	1		; opened, the counter off by more
hw_bc_oddv:	ds.l	1
hw_bc_oddw:	ds.l	1
hw_bc_dmax:	ds.l	1
hw_bc_miss:	ds.l	1		; switched, but no lines below 199
hw_bc_mfirst:	ds.l	1
hw_bc_mlast:	ds.l	1
hw_bc_skip:	ds.l	1		; not checked (bands below the border)
hw_fp_ok:	ds.l	1		; frames of the expected length
hw_fp_short:	ds.l	1
hw_fp_long:	ds.l	1
hw_fp_max:	ds.w	1
hw_fp_ring:	ds.l	16		; 8 x (VBL, ticks.w, pad.w)
hw_rw_res:	ds.l	1		; video registers found changed
hw_rw_sync:	ds.l	1
hw_rw_lw:	ds.l	1
hw_rw_hs:	ds.l	1
hw_rw_when:	ds.l	1
hw_rw_last:	ds.w	1
hw_cb_lmax:	ds.w	1		; latest band split, bytes
hw_cb_lwhen:	ds.l	1
hw_cb_lrd:	ds.l	1		; late band splits during a disk read
hw_tb_lrd:	ds.l	1		; late borders during a disk read
hw_tb_lnrd:	ds.l	1		; ... and not
hw_tb_sh:	ds.l	3		; border Timer B's slack: 2+ / 1-2 / <1 line
; (stage 55) the crash handler's record
old_exc:	ds.l	5
hw_crash_regs:	ds.l	16
hw_crash_pc:	ds.l	1
hw_crash_addr:	ds.l	1
hw_crash_sr:	ds.w	1
hw_crash_vec:	ds.w	1
cr_hooked:	ds.b	1
