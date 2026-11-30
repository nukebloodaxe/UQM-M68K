# Stage 25

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 25 (18 Nov 2026, night): speed where the profiles pointed, and
  a Super Melee bug found by a new session.** David asleep; open list
  items 1-4 worked on in order.
  1. **The last battle** (new benchmark `tools/lbbench.sh` =
     autoplay/b_lastbat.txt: s03's save -> the Sa-Matra -> 1500 frames of
     `fight`; its dumps IDENTICAL to the oracle's): **87.0 -> 83.3 ms a
     frame** (autoplay's own ~10 ms included; real play ~73 ms, ~13.7
     fps). What it was, by profile (756k cycles a frame): sprites 204k
     (the Sa-Matra's 148 x 74 body alone is half the blitter's work - it
     is 54% transparent and stringy, no opaque core to copy without a
     mask: left as it is), the collision scan 78k, PreProcess and the
     Sa-Matra's parts ~130k, apost 54k, erase 35k. Done: the pair scan's
     non-solid elements (~300 a frame: ion trails, explosions) on a short
     path; Untarget's walk (~300 elements a frame) in assembler; the
     generators' / sentinels' / turret's `/ 5` and `% 10` / `% 6` by
     divs.w / divu.w (they went through __divsi3 / __modsi3, ~14k a
     frame); SetAbsFrameIndex skips its divu when the index is in range;
     the crew count's redraw at a hit 98k -> 76k (the font backing is
     refilled in place when the colour changes, not at all when it has
     that colour - it was deleted and made again twice per hit).
     Tried and dropped: e's y range kept in registers in acoll_skip (no
     gain: .box runs ~55 times a frame).
  2. **malloc**: the best-fit walk now compares sizes only (the list
     head's size is a sentinel while it runs): same block chosen, heap
     lines identical. With it, for a conversation's start: memchr in
     assembler (18 cycles a byte; the phrase files are scanned for line
     ends), the pack's path hash by a character table, UQM.LOG lines in
     one fwrite (fprintf went through putc: ~1200 cycles a character,
     ~75k a log line). **Hayes' conversation start 2.91 -> 2.62 s, the
     probe's 2.40 -> 2.19 s** (t_comm, shots pixel-identical).
  3. **New sessions**: **t_teams** (Super Melee: save both sides' teams,
     the load list, a file loaded into the bottom; `meleedump` = both
     teams and the list) - **found a bug**: GEMDOS 8.3 names made
     "Balanced Team 1.mle" and "Balanced Team 2.mle" both BALANCED.MLE
     (the second save replaced the first) and the team just saved was not
     selected in the list. Fixed (loadmele.c): a team's file is the first
     4 letters / digits of its name + 4 hex digits of a hash of the whole
     name (bala43d1.mle; another team's file of that name already there:
     the next hash), and the list is sorted by "<team name>.mle" read from
     the files, as the PC sorts its file names. Old BALANCED.MLE-style
     files still list and load. `TEAMS24.TST` = the old way. Now
     IDENTICAL to the oracle. **t_saves** (game menu: save into slots 1
     and 2 with a name typed - the default, the date - fly between them,
     load slot 1 and slot 2 back): IDENTICAL, the save files byte-
     identical to the oracle's. **t_genocide** (the end by time: new
     `cheat genocide` - every race's fleet gone, the Kohr-Ah at Sol, then
     their genocide event as the clock fires it -> the Kohr-Ah's last
     words -> game over -> main menu): IDENTICAL; its comm screen seen in
     real time (rt_genocide.txt + rtburst.sh: eval/stage25_kohrah_rt.png)
     reads well. (CREW shows 65535 in that screen on the PC too.)
  4. **Orbit entry 0.5 s shorter** (12.7 -> 12.2 s gas giants, 18.3 ->
     17.8 s moons, t_orbits shots pixel-identical): ap_setup's light
     terms that depend on |x|, |y| only (two square roots and a divide a
     pixel) once per quadrant pixel, the row's x terms by adds (host
     check: 4000 random suns / tilts, arrays identical). Lander frames
     58.2 -> 57.3 ms (the text contrast sampler's 24 libgcc divides and a
     __mulsi3 in pget per string).
  Test hooks: NOAUNTGT.TST (Untarget in C), NOBKFILL.TST (font backing
  remade as before), TEAMS24.TST. Details and checks in "Stage 25".

## Next (written after this stage)

- **Next (after stage 25).** David to check in Steem: Super Melee's Save
  / Load (two teams whose names start alike, e.g. "Balanced Team 1" and
  "2": both files listed, the one just saved selected), the game's save
  / load screens with a few slots, a conversation's start (shorter), an
  orbit entry. Then, in order:
  1. **The last battle** is ~73 ms a frame in real play (~13.7 fps, above
     the 12.5 floor). What is left is spread out (see "Stage 25"'s
     profile): the Sa-Matra's body blit (~60k, blitter-bound), the pair
     scan (~78k: a sorted x list or "next solid" links would need every
     state-flag change hooked to stay exact), apost (two mulu #24 an
     element), DrawablesIntersect (18k a call, flagship v the body),
     asnd_vbl's C (~2k a VBL everywhere).
  2. Conversation start (2.2-2.6 s now): the gradient-font names in the
     SIS frame (25k cycles a character), atari_canvas_from_aimg (191
     frames, 2.8M), _GetConversationData's own string work, pack reads.
  3. More cheat sessions (each ~20 lines, develop on the oracle): the
     story planets (Syreen, Chmmr, Mycon, Utwig / Supox, Pkunk,
     Slylandro gas giant), Devices in orbit, the Sa-Matra with its guard
     fleets, the shipyard's ship spin, Super Melee's team name editing.
  4. Orbit entry (~12-18 s): light map 4.9 s, delta topography 2.7 s,
     ap_setup 1.7 s; the lander frame (~450k cycles: the scan map's
     memo replay 100k, blit_core 147k); take-off.
  5. Known issue 2 (palette): Super Melee's navy ship boxes and team
     list come out black (no navy pen); orbit view moons; real hardware.

## Details: Stage 25 (last battle speed, malloc, conversation start, team files, saves)
- **Benchmarks for this stage's areas** (all under autoplay's virtual
  clock: the tprof lines in UQM.LOG are pure work on 8 MHz):
  `tools/lbbench.sh PRG OUT` (last battle, ms a DoBattle frame; first run
  the oracle once on b_lastbat.txt for the comparison, see the script);
  t_comm's "tprof: N ms before frame 4066 (DoCommunication)" = Hayes'
  conversation start; t_orbits' DoPlanetOrbit lines = orbit entries;
  t_lander's "tprof: DoPlanetSide" = the lander frame.
- **Profiling recipes learnt**: profap.sh's START/OFF counts are Hatari
  breakpoint counts (":1" is refused; ":N" = the N-th hit); for "the
  first X after the N-th Y" put the OFF breakpoint in the ON file (a
  breakpoint set from a breakpoint's command file), example below. Functions inlined or
  static may never hit (ap_quit): pick a callee that exists in nm.
  `samatra_preprocess` runs once per last-battle frame (START/OFF for
  battle profiles there; RedrawQueue also runs in IP / hyperspace).
  Callers of libgcc helpers: the profile's caller table (CALLERS=1),
  addresses minus the text base (0x12576) -> nm (a 20-line script was
  used: profile callee -> callers per frame).
  Example (Hayes' conversation start):
    pstart.ini: symbols F.sym 0x12576 0x12576 0x12576
                b pc = HailAlien :2 :once :trace :file pon.ini
    pon.ini:    profile on
                b pc = DoCommunication :once :trace :file poff.ini
    poff.ini:   profile cycles 8000 / profile callers 80
    HPARSE=pstart.ini START_T=600 autoplay/strun.sh autoplay/t_comm.txt OUT
- **Last battle profile** (290 frames at frame ~700, 39 elements; cycles
  a frame, autoplay included): DoBattle 735k; DrawBatch 258k (astamp_core
  204k: 34 stamps, the 148 x 74 body 51% of the blit area, generators
  (17 x 17, 8 of them) 21%; the blitter waits are ~120k of it); collisions
  252k incl. (acoll_skip 78k excl., apre1 -> PreProcess of each element:
  comets 33k (15 a frame), Untarget 21k, spawn_comet 18k, generators 17k,
  sentinels 14k); apost 54k (~100 instructions an element, two mulu #24);
  autoplay_displist 54k + autoplay_input 27k (autoplay only); erase 36k;
  DrawablesIntersect 27k (1.5 calls at 18k); stars 24k; asnd_vbl 23k.
  The body cannot be copied without its mask: its largest all-opaque
  rectangle is 79 x 10 (med zoom; 46% opaque).
- **acoll_skip** (alogic.s): the loop tests SKIP_COLLISION first; a
  processed non-solid element costs ~70 cycles (was ~96).
- **auntarget** (alogic.s, from Untarget): `cmp.l hTarget(a0),d1` over
  the queue; hTarget's offset 98 is _Static_assert'ed in process.c.
- **lastbat.c**: `FRMOD (x, n)` = atari_umod16 (frame index + 1 < 65537);
  the generator's `(GENERATOR_HITS - hit_points) / 5` by atari_divs16.
- **Font backing** (context.c FixContextFontEffect): a solid backing of
  the same size is refilled in place; a table of the last 8 backings and
  their colours skips the refill; DestroyContext and the remake path
  forget an image (atari_backing_forget). NOBKFILL.TST = as before.
- **malloc** (tc/cmini/sources/malloc.c `bestfit`): run tc/build-libs.sh
  after unpacking (tc/lib is in the tar, built with it). The walk's inner
  loop is `move.l 12(a1),d0; cmp.l a4,d0; bcs; move.l 4(a1),a1` (58
  cycles a block, was ~110). Heap lines identical (t_comm's UQM.LOG).
- **memchr** (ablit.s), **pack_find_rel** (auio.c: `cls[]` table),
  **log_addV** (uqmlog.c: one fwrite + fflush).
- **Conversation start profile after the stage** (Hayes, 2.6 s): loading
  6 resources 13.4M cycles of it - _GetCelData 6.1M (atari_canvas_from_aimg
  191 frames 2.8M, TFB_DrawCanvas_LoadFromFile), _GetConversationData
  4.7M (1.25M its own parsing, cv_gets, memmove 1.8M overall: line copies
  at odd addresses go byte by byte), _GetFontData 2.4M, atari_comm_begin
  2.2M (1.6M its own), DrawSISFrame 2.6M (DeltaSISGauges: the flagship
  and captain names with the gradient font effect take the slow per-pixel
  font path - 25k a character), pack_find_rel 1.5M, malloc 1.9M, memcmp
  0.7M, log lines ~0.1M. Next candidates in that order.
- **ap_setup** (aplanet.c): `qg` = (z8, len8, rad8) per |x|, |y| (lazily,
  0xffff = not yet); xl8 / xct / xst / rad_2 by adds along the row. Host
  check: compile the stage-24 ap_setup renamed next to the new one with
  -DAP_HOST and compare ap_off / ap_lq / ap_th / ap_x0 / ap_nx / ap_count
  for random (locx, locy, tilt) (4000 cases, 0 differ).
- **Orbit entry profile** (Luna under vtime, 18.6 s): GeneratePlanetSurface
  12.7 s - ap_light_map 4.9 s, ap_delta_topo 2.7 s, ap_setup 2.2 -> 1.7 s,
  DitherMap 0.84 s, ste_sphere_texture 0.8 s, LoadLanderData 0.75 s
  (first orbit of a system), RandomContext_Random 5596 calls 0.4 s,
  square_root 0.4 s; ZoomInPlanetSphere's 2.7 s is vtime only (real play
  keeps the PC's 1.2 s by skipping frames).
- **Lander frame profile** (t_lander, 450k cycles a drawn frame): blit_core
  147k (7.5 calls), RedrawSurfaceScan 135k (the scan map: atari_memo_end
  100k), font_DrawText 44k, CheckObjectCollision 30k, DrawablesIntersect
  19k; ScrollPlanetSide still has 5 __modsi3 a frame (the map wrap, signed).
- **Team files** (loadmele.c, `ste_team_file`, `ste_sort_teams`,
  `ste_team_name_of`): see Status. The names are lower case like the
  listing auio gives (strcasecmp anyway). Sorting reads each .MLE once
  per list build (69 bytes each).
- **autoplay**: `meleedump` (Super Melee's teams, the team list's size,
  top and cursor; "melee none" outside it). melee.c sets pMeleeState to
  NULL when Super Melee ends (it pointed at a dead stack frame). Both on
  the oracle branch (commit "Stage 25: autoplay meleedump").
- **Session recipes learnt**: the Super Melee menu starts on Battle; up =
  Load (top), up = Save (top); down from Battle = Load (bottom), Save
  (bottom), Control, Quit. A save shows the team list with the file just
  saved selected. Saving a game: IP menu (Starmap first) down x2 = Game
  -> Save Game (first) -> the slot list (cursor on the last used slot):
  down, select -> DoTextEntry (the name, default the date): select ->
  back to DoSolarSysMenu with the cursor on Game; down = Navigate,
  select = flight. Load Game = one down in the game menu; loading puts
  the game in DoIpFlight. From flight, `press cancel` opens the IP menu
  on Starmap.
- **Checks (final build)**: **22 autoplay sessions IDENTICAL on the STE and the
  oracle** (tools/autoplay/allcheck.sh with EXTRA="s09_salvage s10_quasi
  s11_samatra s12_victory s13_allies s14_trade s15_urquan s16_lastbattle
  t_victory t_teams t_saves t_orbits t_intro t_comm"), every run border
  switch 50-50 and 0 late, no "out of memory" line; on the shipped build
  (with `cheat genocide`, added last) s01-s08, s16 and t_genocide again
  IDENTICAL. dbench state hashes unchanged on all five scenarios (base
  14 e5a1c0da, 14 d3f27555, 14 d56ac72e; 36.4 fps); t_comm's 9 shots,
  t_orbits' 5 and t_lander's 13 pixel-identical to the stage-24 build;
  t_comm's heap lines identical (malloc). Environment notes as stage 24's;
  the oracle branch has this stage's autoplay.c (meleedump, genocide) and
  melee.c's pMeleeState = NULL; tc/build-libs.sh after unpacking (the
  malloc change lives in tc/cmini, outside port/'s git).
