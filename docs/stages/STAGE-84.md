# Stage 84

## Status entry

- **Stage 84 (22 Dec 2026): the bottom border lost after a slow moment;
  the New Game intro.**
  David (82 v 83, Steem SSE, TOS 1.62): the border wrong on the splash
  picture, seen on a second run in the same emulator session - as
  DharkStar's second run. Then: "dive into optimizing the intro that
  starts after starting a new game".

  **The border: what it was.** Not the second run as such. Reproduced here
  in Steem (tools/steemtwice.sh: two runs in one session, filmed): the
  bottom 40 lines black for exactly 25 frames at a time on the title and
  the main menu, in first and second runs.
  - Stage 71's chain: when one band split finds the CPU slow, the splits
    are polled in one go for the next CB_CHAIN_FR (25) frames. The chain
    stops Timer B, armed at the handler's start (stage 70) - but left
    `cb_pre` ("armed at the start") set. Where bands go on below the
    border (title, menu, intro and ending slides), the chain ends at the
    border's hand-over, `.nch` took that flag for an armed Timer B and
    armed nothing: no border and no bands below it for all 25 frames.
    Conversations (no bands below) were never hit.
  - The log could not show it: timer_b_border never ran, and "NOT opened"
    counts only frames where it did ("not checked" with bands below).
    David's UQM.LOG: "52 frames chained" = 2 x 26, UQMOLD.LOG none.
  - DharkStar's STE sees a slowed CPU at every disk read: his "bottom of
    the screen in the first menus keeps appearing and disappearing" (and
    0 in conversations) is this, on top of what stage 82 fixed.

  **A second fault behind it.** With the border opened again, the first
  split below it came late in the frames whose switch Timer D times (stage
  82): ~430 cycles of counts before it was armed, ~350 to line 200's
  display end. A late first look means "a slowed CPU": the chain and the
  timed switch renewed themselves for good (t_intro: 8371 of ~8400
  frames; no picture fault, ~2/3 of the CPU).

  **What it is now** (hw.s):
  - CB_CHAIN clears `cb_pre` when it stops Timer B.
  - The timed switch (`.bt`) arms the split below the border right after
    its last SYNC write and skips the counted switch's figures (.bsw).
  - The VBL counts frames that should have opened the border and whose
    interrupt never came (`hw_tb_none`; UQM.LOG "video total: N frames
    without the border's interrupt"), and a border that stayed shut with
    bands below it (cb_left not 0 at the VBL: into "NOT opened", turning
    the timed switch on). Nothing is added to timer_b_border itself: it
    has no cycle to spare there (110 more made each frame's second split
    below the border late in Steem - an intermediate build).
  - UQM.LOG "first looks at or past it (N below the border; the last at
    line L)"; the counted switch's figures no longer include timed ones.

  **Results** (title + 300 menu frames):
  | | stage 83 | stage 84 |
  |---|---|---|
  | Hatari, CHAIN.TST: borders made of ~1870 / 2011 frames | 255 | all |
  | hatari-slow, DharkStar's DMA (HATARI_CPU_BURST=83,40), 50 Hz | ~450 of ~2050 | 2437 of 2563 |
  | the same at 60 Hz | ~520 of ~3100 | 5296 of 5445 |
  | Steem, TOS 1.62, natural (26 frames chained) | black for 25 | 0 lost |

  **The intro: what was measured** (INTROTIME.TST, Hatari 8 MHz):
  - A text's fade-in (TFI) held the STE 0.17-0.75 s (mean 0.40) painting
    the lines twice, letter by letter, on the screen on display; the
    fade-out (TFO) 0.09-0.38 s once more; then DRAW copied the whole 320 x
    200 slide again (45 ms) to take two lines of text away. The PC's
    half-second cross-fade was never there (stage 1).
  - After the last slide 5.5 s to the solar system, 1.5 of them fades on
    a black screen.
  - The splash (and any picture after "FadeScreen (to black, 1/120 s)")
    showed 2-3 frames in the plain palette at 40 %: the fade's last step
    waited for the next pump.

  **What it is now:**
  - **Subtitles as masks** (agfx.c atari_slt_*, amisc.s aslt_rows): the
    strings go through stage 48's string masks into two 1-plane masks,
    letters and outline, nothing drawn; then ScreenTransition runs for the
    PC's time again with a hook (atari_trans_hook) that sets the masks'
    pixels in 10 steps from the fade colour to white on black, each
    palette band of the slide with its own nearest pens. The fade-out has
    its masks already. The masks are made during the WAIT / SYNC before
    the text (intro.c ste_text_prep), in idle time.
  - **DRAW of the slide on display** redraws the text's rows only
    (intro.c ste_slide).
  - The tune fades with the last slide (ste_last_op), not for a second
    after it; half a second when the intro is skipped; no half second of
    fading a black screen. New Game's wait after the intro 5.5 -> 4.1 s
    (both with INTROTIME.TST; 3.3-3.4 s without it).
  - The fade as it is now goes to the hardware before a picture with other
    colours is drawn (agfx.c pic_palette): the splash fades in from black.
  - The loader's last-palette memo is let go at a show's end
    (atari_last_pal_drop): a 92-byte block had stood in the middle of the
    heap in some of this stage's builds (it varied from build to build;
    stage 83 not measured) - largest free block after a watched intro 553
    KB there, 1067 KB now.
  - The intro takes ~11 s longer than stage 83's as a whole: the 63 fades
    now last as on the PC (0.52 s each).

### How it works
- hw.s: CB_CHAIN (`sf cb_pre`), `.bt` / `.bta` / `.arv` / `.bcn`, the VBL's
  tb_seen / tb_want / hw_tb_none, hw_cb_nmbl / hw_cb_nmln.
- agfx.c: `slt`, atari_slt_begin / _end / _have / _colors / _step / _free,
  slt_line (called by atari_text_line_end while slt.cap), slt_near;
  atari_text_begin_on skips its pen search then.
- gfx_common.c ScreenTransition: atari_trans_hook (real clock: the loop
  runs only with it; 48 ticks shorter, the first and last step lie
  outside). On the virtual clock the loop always ran: same frames.
- intro.c: Present_LayoutText, ste_text_masks / _prep / _fade, ste_slide,
  ste_last_op, it_* (INTROTIME.TST).
- tools: steemtwice.sh, steem/lost.py, autoplay/rt_menu300.txt.

### Tried and dropped
- Loading the game's first pictures (LoadSC2Data's, LoadIPData's) during
  the last slides: only 0.26 s sooner, and the heap less whole.

### Test hooks (stage 84)
- NOSLT.TST: subtitles and slides drawn the old way.
- INTROTIME.TST: every script operation's time in UQM.LOG.
- (CHAIN.TST, stage 72: the way to see the border fault in stage 71-83.)

### Checks
- prgcmp.sh, stage 83's PRG v this one, ALT=CHAIN.TST: s01, s02, s03,
  t_intro, t_menus, t_comm, t_victory, t_ip **IDENTICAL both ways, 47
  shots identical**; s04_hyper the same on the build before the last
  border rework.
- rt_menu300 with BTIMED / CHAIN, 50 and 60 Hz: 0 late splits, 0 frames
  without the border's interrupt.
- Steem (TOS 1.62, filmed): title and menu, 0 frames without the bottom;
  the intro's first two slides looked at frame by frame.
- rt_intro: 0 starved fills, 0 resyncs.

## Next
- DharkStar: the title, the menu and the intro with disk reads: does the
  bottom stay? UQM.LOG "frames without the border's interrupt".
- 60 Hz under heavy DMA still has late splits below the border
  (hatari-slow: 4.8k of 136k, line 203).
- 60 Hz: a band edge on display lines 196-202 is moved to 195 / 203 (the
  border's lines): up to 3 rows in the other band's colours - one line of
  odd pixels on the title. Choosing the 0-16 line view offset so that no
  edge of the picture falls there would avoid it.
- After the intro: the first system's loads (~2.2 s) and
  InitGameStructures (~0.9 s) are what is left.
- Stage 83's list (cb_split's polling - it is what the chain costs too).
