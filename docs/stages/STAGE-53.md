# Stage 53

## Status entry

- **Stage 53 (5-6 Dec 2026): the heap step solved for good (cold code
  -Os: 116 KB less text, the heap at start 2239 -> 2349 KB; the first
  heap chunk taken exactly, no 8 KB steps); a sale's start 1.53 -> 0.64 s;
  hyperspace's erase in assembler; every frame with input ~2k cycles
  cheaper (and ~6k with a key held in real play); a conversation start's
  hash tables in integers; the status frame of every big transition put
  back from its rows (-47 ms each).** (**UQM.PRG and UQM.PAK**; MUSIC.PAK,
  SURF.PAK unchanged.)
  1. **Cold code -Os** (port/build.sh): the conversations' scripts
     (uqm/comm/*), the menus and setup pages, save / load, the intro and
     credits, the starbase's screens' logic, Super Melee's menus, the
     planet reports / devices / roster / cargo screens, game events,
     encounters, the planets' generators, start-up - built with -Os, the
     rest -O2 as before: text 1086 -> 968 KB. `NOOS=1 port/build.sh`:
     everything -O2. **uqm/autoplay.c stays -O2**: it runs every frame
     under autoplay and its cost is counted by the virtual clock (with it
     -Os every session was ~0.2 % slower, all of it the test driver's).
     The sessions' work under the virtual clock: s03 849950 -> 849880 ms.
  2. **The heap's first chunk taken exactly** (tc/cmini malloc.c: the
     chunk the program sets with __mallocChunkSize is rounded to 16
     bytes, not 8 KB; amain.c keeps 52 KB back for TOS, the low end of
     stage 52's 52-60): code size now moves the heap byte for byte - no
     more 8 KB cliffs (stage 52's PRG was ~40 bytes from one). UQM.LOG
     "start: TOS had N bytes free, the heap M (52 KB kept back)".
  3. **A sale's start** (Hayes', the Melnorme's: the cargo display beside
     the comm bands, stage 52): 1.53 -> 0.64 s (profile from
     atari_comm_panel_pens to atari_comm_rescan_done; a third of what is
     left is the bands' own interrupts). (a) The panel's pens counted in
     assembler (amisc.s `acb_count`: a group in one pen ~150 cycles, a
     mixed one ~1100; the C ~5000; PCNTCHK.TST counts both ways and logs
     "pcntchk: done" / any band that differs). (b) The full fix pass
     (every pixel outside the window to its band's nearest kept pen) in
     assembler (`acb_remap`, the pens as p ^ the kept pen). (c) The
     nearest-pen table from one 16 x 16 distance table, not per band
     (~1M cycles). (d) **The alien's frames for the sale's pens from
     UQM.PAK** (`_cbps/<race>`, tools/cbplan.py `build_sale`, for the
     commander and the Melnorme: their kept pens once the cargo display
     shows - the same in t_sell and s14_trade, CBCONV.TST's "the panel's
     pens (grew), resv ..."): checked pen by pen as stage 48's `_cbpl`
     (NOCBPS.TST: converted in C as stage 52). t_sell: DoCommunication
     4830 -> 3880 ms, the sale's units 11910 -> 11000 ms (DoTalkSegue).
  4. **Hyperspace's erase** (agfx.c arena_erase's pristine path: a window
     with a border - hyperspace, the lander): the star entries in
     assembler (`aprist_pts`), the rectangles clipped into a copy list and
     a black list by `aclip_rects` and done in one acopy_rects /
     aerase_rects call each - where there are 10 or more rectangles (the
     IP view's few cost more set-up than they saved: +600 cycles a frame
     before the threshold). PRISTC.TST: the C as before. t_hyper DoBattle
     57.8 -> 56.5 ms a frame (-2.3 %); s03's lander -95 ms. With item 5,
     rt_hyper on the real clock: 14.3-15.1 -> 14.6-15.9 frames drawn a
     second (autoplay's own work included, logic 24 a second).
  5. **Input every frame**: BeginInputFrame's high words cleared as words
     (ainput.c: ~3.7k -> ~1.7k cycles a frame - t_comm -1.1 s over the
     session, -0.8 s of it in the conversations); and in real play
     (gameinp.c UpdateInputState) when the IKBD sent nothing for two
     frames but a control is held (thrust in a battle, in hyperspace), the
     three state copies and BeginInputFrame are skipped - they would
     change nothing; the held controls' repeat pulses still run (~6k
     cycles a frame). gameinp.c's own resets (_clear_menu_state) count as
     a change. NOSTILL.TST: never skipped; STILLAP.TST: the same shortcut
     under autoplay where autoplay set the same controls as the frame
     before (memcmp) - the sessions' check of it.
  6. **A conversation's string tables**: the hash tables' sizes from the
     quotients 0.85 / 0.9 in integers (libs/uio/hashtable.c: ceil (n /
     0.9) = ceil (10 n / 9) and the two fill limits - checked on the host
     for every n up to 2 million; the doubles were ~56k cycles a table,
     two a conversation start). The heap identical.
  7. **DrawSISFrame's frame put back** (border.c sis_frame_part: the
     same full screen - grey borders, the boxes, the black window - at
     every big transition: a conversation, a system, hyperspace, an
     orbit's exit, the starbase's screens; ~0.6M cycles of fills): its 240
     rows are kept as 7 distinct ones (agfx.c `atari_fsnap_try` / `_take`,
     FS_MAXU 16 rows of 160 bytes, allocated at start) and put back by
     amisc.s `arows_put` (~0.22M: 47 ms less a transition) while what the
     drawing depends on is as it was: the palette version, the canvas,
     ScreenContext's clip rectangle and draw mode (the canvas's own
     scissor flag is not: the draws sync it from the context's clip). The
     hit sets the frame's last foreground colour. FSCHK.TST: drawn every
     time and compared with what would have been put back ("frame
     snapshot: N put back, M taken (7 distinct rows), K checked, J differ"
     at exit); NOFSNAP.TST: drawn; FSLOG.TST: each call's key. First tried
     with stage 45's probe: the probe walks the whole C draw chain of ~45
     primitives (~0.38M) and the rows went through libcmini's memcpy
     (~1k cycles a row) - a hit cost 0.70M against 0.60M drawn. s03: 13
     of 17 frames put back; t_sbase2 15 of 19.
  8. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 53).** David: copy **UQM.PRG and UQM.PAK** (the
  pack has the commander's and the Melnorme's frames for a sale's pens;
  with stage 52's pack the sale starts ~0.5 s later, as stage 52 minus
  the counting). In Steem: sell minerals to Hayes (the sale starts ~0.9 s
  sooner than stage 52's); fly in hyperspace and in a battle holding
  thrust - it should feel as before (if anything about held keys is odd,
  NOSTILL.TST next to UQM.PRG turns item 5's real-play shortcut off - and
  say so). From stage 40: the 60 Hz picture. Real STE with a hard disk:
  UQM.LOG's "disk:", "border:", "bands:" lines; a save, a load, a
  conversation's start, an orbit entry, a system entry; the clean quit.
  Then: hyperspace's drawn frame (~395k cycles: the stamps ~65k - the
  hyperspace stars are real sprites up to 63 x 57 -, the stars' C ~30k,
  the radar 95k of which the memo's replay 28k and the coordinates 15k);
  a frame not shown (~95k: input ~10k with autoplay, MoveSIS's
  divisions 3.7k, SeedUniverse's logic 19k); the conversation start
  (~6.3M: the status panel's probe and gauges 0.7M, the frames 1.3M, the string tables 0.8M - hash entries
  0.23M, copies 0.23M -, the font 0.56M, cb_pens 0.58M); the orbit
  entry (SURF.PAK's decode 5.6M at ~117 cycles a point - its multi-symbol
  tables are near the floor; a faster format would need a new SURF.PAK);
  the comm bands' splits (~15 % of the CPU while a conversation shows -
  real hardware first); known issues 0c, 0d.

## Details: Stage 53

Measured under autoplay's virtual clock (pure 8 MHz work) unless the real
clock is named. Reference: stage 52's source rebuilt here (the same bytes
as the shipped PRG but its build time) with stage 52's UQM.PAK
(/home/claude/ref52).

- **-Os, what it saves and costs**: compiled both ways file by file, the
  candidates' text 1086 KB -> 968 KB in the PRG (-118 KB; save.c alone
  15 KB, the 27 race scripts ~95 KB). Bisected: with uqm/autoplay.c -Os
  s03 was ~1.9 s slower over 862 s (the test driver's per-frame work), the
  conversation scripts, the starbase files and save / load at -Os made no
  measurable difference. Left at -O2 on purpose: the IP display
  (ipdisp.c), group info, the clock, the game state's bit access, the
  Starmap (pstarmap.c), the lander, plangen.
- **The heap**: "start: TOS had 2725222 bytes free" (t4, with the sale's
  code) - 2239 -> 2351 KB at start with stage 52's rounding; with the
  exact chunk and 52 KB kept back the heap is TOS's free memory - 52 KB:
  the final PRG "start: TOS had 2722558 bytes free, the heap 2406120",
  "heap at start: 2349 KB". The 8 KB step is gone: every
  byte of code or BSS costs a byte of heap. s03's "heap at" lines: ~112 KB
  more free throughout (orbit start 709 -> 821 KB, battle start 448 ->
  560 KB).
- **The sale** (t_sell, s14_trade): profile 1.53 s (counting 0.45 s,
  the alien converted again 0.52 s, cb_split 0.23 s) -> 0.71 s (acb_count
  + `_cbps`) -> 0.64 s (acb_remap, the distance table). mkpack: `_cbps`
  33692 + 41336 bytes (commander 96 records, melnorme 24, none left to
  the STE); NOCBPS=1 gives stage 52's UQM.PAK byte for byte (md5
  078a61f059f4bea65030f053994bcd03). s14_trade's sale: 47 frames from the
  pack, 1 converted.
- **Hyperspace** (t_hyper's 40 frames from DoBattle's 200th, every frame
  drawn): ~448k cycles a frame with autoplay's ~51k - RedrawQueue 310k
  (DrawBatch 140k, atari_stars_draw 108k of which the stars' stamps 47k),
  SeedUniverse 95k (the radar), ClearDrawable 62k (arena_erase 48k: its
  C 27k). After item 4 the C part is ~8k. Real clock (rt_hyper,
  FPSLOG.TST, autoplay's own work included): 14.3-15.1 frames drawn a
  second before.
- **A frame not shown** (LOGIC.TST, the same 40 frames): ~96k with
  autoplay - UpdateInputState 25k (autoplay_input 6.8k, three 316-byte
  copies 5.7k, BeginInputFrame 3.7k), RedrawQueue 35k, SeedUniverse 19k,
  MoveSIS 10.5k (6 __divsi3 3.7k).
- **The conversation start** (t_comm's first, HailAlien to the first
  DoCommunication): 6.72M cycles - atari_comm_begin 1.62M (cb_pens
  0.58M), the alien's frames 1.32M, DrawSISFrame 1.32M (its fills 0.6M,
  ClearSISRect's probe and gauges 0.69M), the string tables 1.04M, the
  font 0.56M (axlat 0.26M).
- **The orbit entry** (t_worlds' second world): SURF.PAK's two streams
  5.57M (asurf_t3 / asurf_m3, ~117 cycles a point), the sphere texture
  4.8M (atexrow 1.67M, ap_shade 0.94M, acount 0.73M), ap_setup_fast 2.8M;
  the fly-in (ZoomInPlanetSphere) is paced by time.
- **A gotcha**: port/build.sh rebuilds a .c when it is newer than its
  object - a change to an #included .c (libs/uio/hashtable.c, included by
  stringhashtable.c and charhashtable.c) is not seen. Touch the includers
  or FORCE=1 (the stage's PRG is a FORCE=1 build).
- Test hooks (stage 53): PCNTCHK.TST, NOCBPS.TST, PRISTC.TST,
  NOSTILL.TST, STILLAP.TST, FSCHK.TST, NOFSNAP.TST, FSLOG.TST. Build: NOOS=1 (port/build.sh), NOCBPS=1
  (mkpack).
- **Checks** (UQM.PRG md5 fc288086fe73dba6e0fe415350217338; UQM.PAK
  md5 528fee53bdbeb91d79c057261d8f319b; MUSIC.PAK, SURF.PAK as stage 50):
  * **73 sessions IDENTICAL to stage 52's PRG** (every autoplay session
    but rt_* / b_* / surfdump / orbdump: `prgcmp.sh` OLD = stage 52's PRG
    with stage 52's UQM.PAK (GAMEOLD), NEW = this PRG with this UQM.PAK,
    SAVES = s03's save made by OLD; run as three prgcmp instances over
    parts of the list): 18666 dump lines; 348 shots pixel-identical, 0
    differ; "switch 50-50 bytes past the sync point, 0 late" in every run;
    no "out of memory". **ALT = FSCHK.TST** (NEW again, the status frame
    drawn every time and compared with the copy): 73 IDENTICAL; the frame
    put back 315 times in NEW's runs (85 taken), checked 315 times in
    ALT's, 0 differ. Also 60HZ.TST + FSCHK.TST (t_comm, s01): 8 checked,
    0 differ.
  * An earlier sweep of the -Os build alone (with item 3): 73 IDENTICAL,
    348 shots the same.
  * STILLAP.TST (item 5's shortcut under autoplay) against the PRG
    before it: s02_melee, t_hyper, t_lander, t_menus2, s04_hyper, t_teams
    IDENTICAL, shots the same (and less work: s02 -7.8 s, t_lander -5.6 s,
    s04 -4.6 s - the shortcut ran).
  * PCNTCHK.TST (t_sell): "pcntchk: done", no band differs. PRISTC.TST
    (t_hyper): IDENTICAL, shots the same. NOCBPS=1 mkpack: stage 52's
    UQM.PAK byte for byte.
  * The heap: all 764 "heap at" lines with more free memory than stage
    52's (+61 to +306 KB; the lowest 261 -> 369 KB; the smallest largest
    block 215 -> 232 KB); "heap at start" 2239 -> 2349 KB.
  * Timings (tprof totals): all 73 sessions 20856.2 -> 20748.6 s (-107.5
    s): s10_quasi -14.2 s, s12_victory -7.5 s, s05_fwiffo -5.2 s,
    s14_trade -5.1 s, t_races2 -5.1 s, s09_salvage -4.8 s, t_sbase2 -4.7
    s, s03_starbase -4.6 s; slower: s13_allies +0.5 s, t_saves +0.5 s
    (save / load at -Os), t_spin +0.3 s, others within 0.2 s (tprof's
    5 ms ticks: ~0.3 s of noise a long session). Measured directly:
    DrawSISFrame's frame 0.60M -> 0.22M cycles a call put back.
