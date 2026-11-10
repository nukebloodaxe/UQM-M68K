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
;   hw_border(on)              open the bottom border (240 lines, 50 Hz)
;   kbd_state[128]             bytes, 1 = key down (IKBD scancodes)
;   kbd_fifo / kbd_head/tail   make codes (bit 7 clear) for text input
;   joy_state[2]               bytes: bit0 up 1 down 2 left 3 right 7 fire
;   hw_ticks()                 200 Hz counter ($4ba)

	section	.text,code

	xref	asnd_on,asnd_vbl
	xdef	hw_init,hw_exit,hw_set_screen,hw_border,hw_ticks,hw_flip,hw_flip_addr,hw_shown
	xdef	hw_flip_count,hw_vbl_count,hw_pal_shadow,hw_pal_dirty,hw_input_seq
	xdef	kbd_state,kbd_fifo,kbd_head,kbd_tail,joy_state,kbd_latch,joy_latch
	xdef	hw_tb_ltgt,hw_tb_larm,hw_tb_lvbl,hw_tb_slack,hw_lean,hw_border_line,hw_vbl_hook,hw_tb_hook,hw_tb_ok,hw_tb_late,hw_tb_last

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
VR	equ	$fffffa17

; ---------------------------------------------------------------- init
hw_init:
	movem.l	d0-d7/a0-a6,-(sp)
	move.w	sr,-(sp)
	move.w	#$2700,sr
	; save state
	move.l	$70.w,old_vbl
	move.l	$118.w,old_acia
	move.l	$120.w,old_tb
	move.l	$114.w,old_tc
	move.b	IERA.w,old_iera
	move.b	IMRA.w,old_imra
	move.b	TBCR.w,old_tbcr
	move.b	TBDR.w,old_tbdr
	move.b	SYNC.w,old_sync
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
	move.b	#2,SYNC.w		; force 50 Hz
	move.w	(sp)+,sr
	; IKBD: joystick event mode, mouse off
	moveq	#$12,d0			; disable mouse
	bsr	ikbd_send
	moveq	#$14,d0			; joystick event reporting
	bsr	ikbd_send
	movem.l	(sp)+,d0-d7/a0-a6
	rts

hw_exit:
	movem.l	d0-d7/a0-a6,-(sp)
	clr.b	$ffff8901.w		; DMA sound off
	move.w	sr,-(sp)
	move.w	#$2700,sr
	clr.b	TBCR.w
	move.b	old_tbdr,TBDR.w
	move.b	old_tbcr,TBCR.w
	move.b	old_iera,IERA.w
	move.b	old_imra,IMRA.w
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
hw_set_screen:
	move.l	4(sp),d0
	move.l	d0,hw_shown
	move.l	d0,-(sp)
	add.l	#199*160,d0
	move.l	d0,border_target
	move.l	(sp)+,d0
	move.b	d0,VBASEL.w
	lsr.l	#8,d0
	move.b	d0,VBASEM.w
	lsr.l	#8,d0
	move.b	d0,VBASEH.w
	rts

; void hw_flip(void *addr): show addr from the next VBL on (hw_flip_addr
; reads non-zero until then)
hw_flip:
	move.l	4(sp),d0
	move.w	sr,-(sp)
	move.w	#$2500,sr		; no VBL meanwhile; Timer B still on time
	move.l	d0,hw_flip_addr
	; while the video counter is well inside the displayed lines, the
	; next base latch (at the frame's end) is far away: write the base
	; now, so the flip completes at the next VBL. Otherwise (near the
	; end of the display or in the border) the VBL handler writes it.
	move.l	a0,-(sp)
	lea	$ffff8203.w,a0
	movep.l	0(a0),d1
	and.l	#$00ffffff,d1
	sub.l	hw_shown,d1
	cmp.l	#236*160,d1
	bhs.s	.defer
	move.l	d0,flip_armed
	move.b	d0,VBASEL.w
	lsr.l	#8,d0
	move.b	d0,VBASEM.w
	lsr.l	#8,d0
	move.b	d0,VBASEH.w
.defer:	move.l	(sp)+,a0
	move.w	(sp)+,sr
	rts

; void hw_border(int on)
hw_border:
	tst.l	4(sp)
	sne	border_on
	rts

; ---------------------------------------------------------------- VBL
vbl:
	movem.l	d0-d7/a0-a1,-(sp)
	addq.l	#1,hw_vbl_count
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
	move.l	flip_armed,hw_shown
	clr.l	flip_armed
	clr.l	hw_flip_addr		; done: the new screen is on display
	addq.l	#1,hw_flip_count
	bra.s	.nf
.na:	move.l	hw_flip_addr,d0
	beq.s	.nf
	move.l	d0,flip_armed
	move.b	d0,VBASEL.w
	lsr.l	#8,d0
	move.b	d0,VBASEM.w
	lsr.l	#8,d0
	move.b	d0,VBASEH.w
.nf:
	tst.b	hw_pal_dirty
	beq.s	.np
	clr.b	hw_pal_dirty
	movem.l	hw_pal_shadow,d0-d7
	movem.l	d0-d7,PAL.w
.np:
	clr.b	TBCR.w
	tst.b	border_on
	beq.s	.nb
	move.b	hw_border_line+1,TBDR.w	; lines to count
	move.b	#8,TBCR.w		; event count mode (DE)
	bset	#0,IMRA.w
.nb:
	tst.b	asnd_on			; DMA sound: keep its ring filled
	beq.s	.nsnd
	movem.l	a2-a3,-(sp)		; (asnd_vbl is C: d0-d1/a0-a1 scratch;
	jsr	asnd_vbl		;  its asm helpers keep the rest)
	movem.l	(sp)+,a2-a3
.nsnd:
	move.l	hw_vbl_hook,d0
	beq.s	.nh
	move.l	d0,a0
	jsr	(a0)
.nh:
	movem.l	(sp)+,d0-d7/a0-a1
	tst.b	hw_lean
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

; ---------------------------------------------------------------- Timer C
; 200 Hz. Lean (battle): only the $4ba tick counter (UQM's clock); key
; repeat, sound and etv_timer (GEM) are TOS's and not needed then.
timer_c:
	tst.b	hw_lean
	beq.s	.tct
	addq.l	#1,$4ba.w
	bclr	#5,ISRB.w
	rte
.tct:	move.l	old_tc,-(sp)
	rts

; ---------------------------------------------------------------- Timer B
; Bottom border: Timer B fires at the end of displayed line 199's DE; we
; wait for the video counter to move into the border and flip to 60 Hz
; for a moment so the 50 Hz vertical-end check is missed.
timer_b:
	move.w	#$2700,sr
	movem.l	d0-d3/a0,-(sp)
	clr.b	TBCR.w
	lea	$ffff8203.w,a0
	move.l	border_target,d2	; first word of line 199
	add.l	#SYNC_OFS,d2		; sync point inside line 199
	movep.l	0(a0),d0
	and.l	#$00ffffff,d0
	cmp.l	d2,d0
	bhs	.late0			; already past the sync point: skip
	move.l	d2,d1			; slack: bytes before the sync point
	sub.l	d0,d1
	cmp.l	hw_tb_slack,d1
	bhs.s	.ns
	move.l	d1,hw_tb_slack
.ns:	addq.l	#4,a0			; $ffff8207: counter mid/low
.w1:	movep.w	0(a0),d0		; wait for the sync point...
	sub.w	d2,d0
	bmi.s	.w1
	; ...then cancel the polling jitter: d0 = bytes past the sync point
	; (1 byte = 2 cycles); lsl.l costs 8+2n cycles, so wait (MAXJ-d0)
	moveq	#MAXJ,d1
	sub.w	d0,d1
	bpl.s	.pos
	moveq	#0,d1
.pos:	lsl.l	d1,d3
	dcb.w	BORDER_NOPS,$4e71
	clr.b	SYNC.w			; 60 Hz across the bottom check (~cycle 502)
	dcb.w	HOLD_NOPS,$4e71
	move.b	#2,SYNC.w		; 50 Hz before line 200's display starts
	addq.l	#1,hw_tb_ok
	bra.s	.late
.late0:	addq.l	#1,hw_tb_late
	move.l	d0,hw_tb_last		; (diagnostics: counter and target)
	move.l	d2,hw_tb_ltgt
	move.l	flip_armed,hw_tb_larm
	move.l	hw_vbl_count,hw_tb_lvbl
.late:
	movem.l	(sp)+,d0-d3/a0
	bclr	#0,ISRA.w
	rte

MAXJ	equ	40
	ifnd	SYNC_OFS
SYNC_OFS	equ	110
	endif
	ifnd	BORDER_NOPS
BORDER_NOPS	equ	12
	endif
	ifnd	HOLD_NOPS
HOLD_NOPS	equ	11
	endif

; ---------------------------------------------------------------- ACIA
; Keyboard ACIA: make/break codes and joystick packets ($fe/$ff + byte).
acia:
	movem.l	d0-d1/a0,-(sp)
.again:
	move.b	MIDI.w,d0		; MIDI ACIA: just drain it
	bpl.s	.kb
	move.b	MIDI+2.w,d0
.kb:	move.b	ACIA.w,d0
	bpl	.done			; no interrupt request
	btst	#0,d0
	beq	.done			; receive register empty
	move.b	ACIA+2.w,d0
	addq.l	#1,hw_input_seq		; anything from the IKBD: inputs may change
	move.b	pkt_left,d1
	bne	.inpkt
	cmp.b	#$f6,d0
	bhs.s	.header
	; plain key: d0 bit7 = break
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
	move.b	d0,joy_state		; joystick 0
	or.b	d0,joy_latch
	bra	.again
.j1:	cmp.b	#$ff,d1
	bne	.again
	move.b	d0,joy_state+1		; joystick 1
	or.b	d0,joy_latch+1
	bra	.again
.done:
	movem.l	(sp)+,d0-d1/a0
	bclr	#6,ISRB.w
	rte

	section	.data,data
hw_border_line:	dc.w	196		; Timer B 3 lines early: slack for IRQ latency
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
hw_pal_shadow:	ds.w	16
hw_pal_dirty:	ds.b	1
hw_lean:	ds.b	1
vbl_div:	ds.b	1
border_on:	ds.b	1
	even
border_target:	ds.l	1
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
