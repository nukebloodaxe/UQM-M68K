# Stage 72

## Status entry

- **Stage 72 (20 Dec 2026): the band chain no longer starves the
  keyboard; the stick steps once in menus; a margin histogram.**
  DharkStar tested stages 70 and 71 on his STE (TOS 1.62, 4 MB, ACSI
  hard disk). Stage 70: no change he could see. Stage 71: streaks and
  flicker clearly better, but "menu skipping when using the joystick,
  input repetition, delays, odd graphical artifacts; menus and cutscenes
  very sluggish". Flicker mostly at the bottom of the screen, which he
  links to the hard disk's constant loading.

  **His stage 71 log:** the chain ran in 8 262 of 17 328 frames
  (193 661 splits by the chain, 149 late); the least first-look margin
  2 bytes, 79 first looks at or past their target. Late splits 212 of
  292 922 in all (stage 70's log: 344 late of 29 053 in the Ur-Quan
  conversation alone). The bands were better; the chain was on most of
  the time.

  **The input fault (the chain's):** the ACIA's interrupt (MFP channel
  6) waits while Timer B's in-service bit is set (software end of
  interrupt, VR $48). Stage 70's handler returns between splits, so the
  ACIA got in every ~2 lines. Stage 71's chain stays in the interrupt
  across the whole band region, ~7 ms, and the IKBD sends a byte every
  ~1.3 ms: the 6850 overruns and bytes are lost. A lost joystick header
  ($FF) makes its direction byte read as a key - up ($01) is scancode
  1, **Esc**: the menu cancels ("menu skipping"). A lost release keeps a
  key or the stick held ("input repetition").
  Measured in Hatari (the command FIFO's `hatari-event keypress 0x2b`
  every ~20 ms, st_cmd, chaining forced at 8 MHz with CHAIN.TST): **228
  overruns** without the new polling, **0** with it, 0 late either way.

  **Fixes:**
  - **`acia_drain`**: the ACIA handler's work as a subroutine (flag
    `acia_busy`); the interrupt calls it, and the chain calls it on
    arriving at a split with at least `CB_ACIA_SLACK` = 256 bytes to spare
    and a byte waiting (a drain: ~80 bytes at 8 MHz, ~160 at 4).
  - **Overruns** (status bit 5): counted; every key and both sticks let
    go, the packet decoder restarted, and the input pump
    (`hw_acia_resync`, not the interrupt: a send can wait ~1.3 ms) sends
    the IKBD $16 (joystick interrogate). Its $FD answer (both sticks) is
    now decoded.
  - **The stick in menus** (David's suggestion): a menu direction held by
    a stick and no key gets its first repeat after a second, not UQM's
    half second (gameinp.c, from `atari_menu_stick`, ainput.c): a push
    steps once, a new push steps again, a long hold still scrolls. The
    held state is untouched (the planet scan's cursor moves while held).
    The keys are as before.
  - **The chain less eager**: it starts under 32 bytes of margin (was
    64), and lasts 25 frames (was 50). With chaining forced, the setup
    menu's slow page builds took ~13 % longer (11.7 s v 10.4 s over
    t_setup); the conversations' frames did not change (42.0 v 42.1 ms:
    paced by the animation's clock).
  - **The margin histogram**: frames by their least first-look margin
    (under 16, 16-31, 32-63, 64-127, 128-255, 256+ bytes), from a
    per-frame minimum (`cb_fmin`) that the VBL buckets; the overall least
    (`hw_cb_mgmin`) is kept there too.

  **Found on the way - cb_split's tail has a deadline.** A first try
  bucketed the histogram after the write (at `.ok`, then at `.out`):
  2 243 first looks came at or past their targets and the chain started
  at 8 MHz (it never had). With Timer B armed at the start (stage 70)
  the next split fires two lines after this one's write; if this
  handler is still running then, the next waits and its first look comes
  late. ~70 cycles more in the tail did that in Hatari. **On a real STE a
  slower tail (wait states, a DMA burst) would do the same - maybe the
  2-byte margins in DharkStar's log.** The histogram now adds nothing to
  the handler.

  **The 4 MHz model** (tools/hatari-slow): 393 late of 275 476 (stage 71:
  188) - the chain's ACIA test each band; with keys hammered, 153
  overruns (the chain rarely has 256 bytes to spare at half speed), each
  recovered. Not a real machine's case.

### DharkStar's question: why so much loading?
Music (MUSIC.PAK, 12517 Hz mono: ~12 KB a second) and speech (6258 Hz:
~6 KB a second) are streamed; the graphics come from UQM.PAK (32 MB)
screen by screen. A 4 MB STE has ~1.3 MB free after the kernel and
~0.8 MB in a conversation (his log: 826 KB, largest block 552 KB) -
about a minute of 12517 Hz music, and a conversation's own pictures
and text need it. Less streaming: the 6258 Hz music pack (half the
reads), or no speech (its own reads). A future option: keep a short
tune whole in RAM when it fits.

### How it works
- hw.s `acia` -> `acia_drain` (rts); `.ovr`; `.j2` ($FD); `hw_acia_resync`
  (xdef, no underscore); data `acia_busy`, `acia_resync`, `hw_acia_ovr`,
  `hw_acia_cpoll`, `hw_nopoll_acia`.
- CB_CHAIN macro: `.ca` after the slack's note: `CB_ACIA_SLACK`,
  `acia_busy`, NOACIAPOLL.TST, `btst #0,ACIA.w`, `bsr acia_drain`.
- cb_split `.w1`: `cmp.w cb_fmin,d7` (was hw_cb_mgmin), `.w1a`: `cmp.w
  cb_chain_mg,d7` (a variable: CHAIN.TST sets $7FFF).
- VBL `.nh`: cb_fmin -> hw_cb_mgmin and hw_cb_mghist.
- ainput.c: `atari_menu_stick`; TFB_ProcessEvents calls
  `hw_acia_resync`. gameinp.c: after the pulse loop (__ATARI__).
- UQM.LOG: "input: keyboard ACIA overruns N ...; bytes read by the band
  chain M"; "bands: frames by their least first-look margin ...".

### Test hooks
- `NOACIAPOLL.TST`: the chain does not read the ACIA (stage 71's way).
- `CHAIN.TST`: chain every split that can (the margin threshold $7FFF).
- Keys from outside: `HARGS="--cmd-fifo /tmp/ff"` and a writer of
  `hatari-event keypress 0x2b` lines (STAGE-72's runs: /tmp/feed.sh, a
  20 ms loop).

## Checks
- Hatari 8 MHz st_cmd: 232 458 splits, 0 late, margin 146 bytes, no
  chaining, 0 overruns.
- Hatari 8 MHz st_cmd, CHAIN.TST + keys every 20 ms: 250 272 splits, 0
  late, 0 overruns, 421 bytes read by the chain (NOACIAPOLL.TST: 228
  overruns).
- Hatari 8 MHz ACSITEST + DDCHK + SLOWACSI: 263 092 splits, 0 late, margin
  144; 687 own reads, 0 errors; DDCHK 366 + 252, 0 differ; 0 starved.
- s03_starbase: DUMPS and the 11 shots identical to stage 71's; 0 late,
  margin 150.
- Hatari 4 MHz st_cmd: 393 late of 275 476.
- Steem SSE 4.2.1 st_cmd: 232 356 splits, 1 late (the title, as before),
  margin 126; the chain 26 frames (that split), 0 late.
- The stick rule: not driven by autoplay (it works above the IKBD);
  reviewed by hand.

## Next
- DharkStar, stage 72: menus with the joystick (one step a push); any
  input repetition left; the UQM.LOG lines "input: keyboard ACIA
  overruns" (should be 0 or near), "bands: frames by their least
  first-look margin" (where his STE's margins really sit) and "bands:
  CPU slowed ... chained".
- If his margins sit under 32 most frames: the tail's deadline (above) -
  arm the next split later than the write's start, or fire earlier.
- The bottom-of-screen flicker: his log's border lines (NOT opened 232
  of 17 328, the switch 50-86 bytes past its sync point).
- RAM: a short tune kept whole when it fits.
