# Stage 82

## Status entry

- **Stage 82 (21 Dec 2026): the bottom border during disk reads; the
  setup pages' key presses from kept rows.**
  DharkStar's two stage-77 logs (1040STE, SD4ST+ Mini, 50Hz 240; Music
  = Pack and Music = Mod 6 kHz) and his forum report: "very playable",
  the streaks much reduced, but the bottom of the screen in the first
  menus "keeps appearing and disappearing", and some flicker along the
  bottom edge while the hard disk loads.

  **What the logs say:**
  - The late band splits are down to 0.03 % (Pack: 86 of 324 893) and
    0.06 % (Mod 6 kHz: 120 of 188 203) - the streaks are nearly gone.
  - The bottom border is what flickers: "NOT opened" (the switch was
    made, no display lines came below line 199: the bottom 40 lines
    black for that frame) in 156 of 19 976 frames (Pack) and 134 of
    13 884 (Mod 6 kHz) - but bunched: 44 of 399 frames while the kernel
    loads, 6 of 54 and 7 of 52 checked frames at the title and the main
    menu, 42 in the intro; 0 in every conversation, ~1 in thousands of
    IP and hyperspace frames.
  - Where it happened is where the DMA ran: the loads (UQM.PAK's 64 KB
    own reads), the title and the menu (the music's own reads, which
    stage 68 starts right after the frame's last band split - a few
    lines before the border). The conversations hold their tune and
    speech in RAM (stage 74): no reads, no lost border.
  - The switch never came "too late" by the counter, and Timer B always
    had 2+ lines to spare - but the switch is timed in counted CPU
    cycles: ~200 from the sync point (byte 110 of line 199, cycle 276)
    to the 60 Hz write at 476, which must be in force at the GLUE's
    check at 500. His STE's CPU runs at ~half speed while a read's DMA
    moves ("the DMA's bus use leaves the CPU 48 %"), so those 200 cycles
    took ~400 and the write came after the check. Stage 71 noted the
    same at a uniform 4 MHz ("the border never opens") and set it aside
    as not a real machine's case; with DMA it is.
  - His own ACSI reads failed four times in ~700 ("no end" after 2 s),
    at the same few sectors in both runs, each chunk then fine through
    GEMDOS; the third failure, a minute after the first two, sent the
    music through the driver for good (its reads hold the interrupts:
    the late splits marked "d").

  **What it is now:**
  - **The switch timed by MFP Timer D** (hw.s `timer_b_border` `.bt`)
    whenever the DMA may take the bus: an own ACSI read in flight
    (adisk_state 1), a GEMDOS read (hw_rd_busy), a slowed CPU seen by the
    bands (cb_chain), or for 200 frames after a lost border or a counted
    switch that landed 24+ bytes late. Timer D runs free at 2.4576 MHz /
    4 (a tick ~13.04 cycles; hw_init, put back at exit - TOS uses it for
    the serial port's baud rate only). The handler reads Timer D and the
    beam until the beam is past byte 24 of line 199, takes the bytes past
    off both waits (a table), and each SYNC write waits for its tick
    (BT_K1 26 / BT_K2 31, the same at 60 Hz): a DMA burst delays a write by its own length
    only, not by every cycle lost before it. Otherwise the counted path
    as before (Hatari: 476 / 16 exactly). The return's ticks are rounded
    5 cycles on (a second table): its stretch is narrow - at 500-508 the
    border is lost, from 552 line 200 starts as a 60 Hz line (162 bytes:
    the bottom plane-shifted, "odd").
  - The border's Timer B two lines earlier in those frames too (stage 58
    did it for GEMDOS reads only).
  - Own ACSI read failures are strikes forgiven one a 32 good reads: the
    music and speech go to GEMDOS for the rest of a tune only after three
    failures close together. UQM.LOG: "failed (n close together, m in
    all)".

  **Results** (Hatari 2.4.1, title + menu session, ~1500 frames):
  - 8 MHz, the timed switch forced (BTIMED.TST), video_sync trace: the 60
    Hz write at 444-484, the return at 508-548 (counted: 476 / 16); 60 Hz
    frames 444-488 / 504-544 of a 508-cycle line. t_menus: borders lost 0
    (but the start-up's first frame), odd 0; 60 Hz 0 / 0.
  - **A DMA model** (tools/hatari-slow, new env `HATARI_CPU_BURST=83,40`:
    the CPU at half speed for 40 of every 83 cycles, ~his 48 %), title +
    menu, ~350 border frames: the counted switch (NOBTIMED.TST, = stage
    81) **196 lost + 19 odd**; the default (timed after a loss) **8 + 6**;
    always timed (BTIMED.TST) 15 + 9. At 60 Hz: 217 + 36 -> 12 + 4.
  - A uniform 4 MHz CPU (HATARI_CPU_DIV=2): stage 81 0 opened; now ~70 %
    opened (the handler's own entry is late there - harsher than a DMA).
  - Sessions against stage 81: identical (Checks).

  **And the setup pages' key presses** (David, the same day: "draw
  once, store as a buffered screen, draw the glyphs again only on
  change"). The setup pages were never drawn every frame - only after a
  key, and since stage 21 only the row bands of the widgets that look
  different (a probe pass hashes every widget's draws, then those bands
  get the background, the title and their widgets again). What each key
  still paid was drawing those bands' text. Now a band's rows are kept
  under its look (its rows, and the probe signature and place of every
  widget drawn into it - the same thing the partial redraw already
  trusts), and the same band with the same look later is copied in:
  no stamp, no text (agfx.c atari_mb_get / atari_mb_put, widgets.c).
  Up to 64 bands / 48 KB, kept only with 128 KB of the heap's largest
  block to spare (a failed malloc would squeeze the lander surface and
  the pre-shifted sprites), all freed when Setup ends.
  - tools/menuwalk.sh (main page down 5 / up 5 three times, a sub page
    down 4 / up 4 three times; ticks of 1/840 s): main page key presses
    **54-97 -> 12-13** once each look has been seen (the first time 63-101,
    the copy kept), sub page **84-156 -> 29-34** (first 76-164). What is
    left is the probe pass.
  - MBCHK.TST (drawn anyway, compared with the kept rows): 129 compared,
    0 differ; the four shots byte for byte stage 82's first build's.
    UQM.LOG at Setup's end: "setup menu: N bands put back, M drawn and
    kept ...". NOMBC.TST: off.

### How it works
- hw.s: `.bt` in timer_b_border (BT_REF 24, BT_K1 / BT_K2, the 60 Hz
  pair, the tables .btt / .btt2 (bytes past BT_REF -> ticks), BT_KEND 4 for a late entry, BT_ARM 200 frames); Timer D in
  hw_init / hw_exit (old_tdd: its reload, the largest count seen; old_tdc
  its prescaler); `hw_bt_fr` armed in the VBL at a lost border and in
  `.pm2` at a slow counted switch; `bt_now`; the VBL's hw_bl_eff.
- adiag.c: "border at <where>: N switches timed by Timer D" with the
  video lines; amain.c the run's line at exit.
- asnd_dma.c: ar_fails / ar_goods / ar_fails_all (AR_GOODS 32).
- tools/hatari-slow/cpu-burst.patch (build.sh applies it).
- agfx.c atari_mb_get / atari_mb_put / atari_mb_flush (MB_MAX 64,
  MB_BYTES 48 KB, MB_KEEP 128 KB); widgets.c Widget_DrawMenuScreen's band
  loop (the band's key); setupmenu.c SetupMenu (the flush and its log
  line); tools/menuwalk.sh.

### Test hooks (stage 82)
- BTIMED.TST: every border switch by Timer D.
- NOBTIMED.TST: never (stage 81's counted switch only).
- NOMBC.TST: the setup pages' bands always drawn (no kept rows).
- MBCHK.TST: drawn and compared with the kept rows.

### Checks
- tools/autoplay/prgcmp.sh, stage 81's PRG against stage 82's, ALT =
  BTIMED.TST (every switch timed): **10 sessions IDENTICAL both ways, 63
  shots identical** (s01, s02, s03, s04, s12_victory, t_comm, t_menus,
  t_intro, t_ip, t_hyper). The BTIMED runs: ~280 000 timed switches,
  borders lost 1 each (the start-up's first frame, as stage 81), odd 0.
- The own read failure rule is not exercised by Hatari (its ACSI never
  fails); the change is the counter only.
- DISPTEST.PRG rebuilt with the new hw.s.
- With the band cache: t_menus, t_menus2, s01 identical to the first
  build (dumps and shots, MBCHK.TST too); menuwalk's shots identical.

## Next
- DharkStar: the bottom edge at the title, the main menu and during
  loads; UQM.LOG's "border: N switches timed by Timer D ..." line and
  the "NOT" counts at his Alt+Help marks (were 6-11 % of a menu's frames).
  His second Mod 6 kHz run ("serious graphical issues") left no log -
  ask for it (UQMOLD.LOG keeps the run before).
- If borders are still lost under reads: the reads' start after the
  border switch in band frames (stage 68 starts them at the chain's end,
  just before line 199), or BT_K1 one tick earlier.
- The setup pages: what a key press still costs (12-34 ticks) is the
  probe pass over every widget; keying the bands by the widgets' own
  state (focus, value) would skip it, but each widget type's look would
  have to be listed by hand - the probe is what keeps the cache exact.
