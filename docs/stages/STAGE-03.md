# Stage 3

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 3 (done, 9 Nov 2026):** battle **19.1 fps** on the seeded
  benchmark (`tools/dbench.sh`, frames 100-700; stage 2 was ~6). Real-time
  play: 13-20 fps, mean 17.7 (after a ~5 s warm-up at battle start).
  Triple-buffered arena with VBL flips, area erase, STE BLiTTER sprites and
  fills, asm star plotter, stamp/collision culling, 16-bit mul/mod, input
  skip, 570 KB BSS freed, bottom border never missed in benchmarks.
  Fixed a stage-2 crash: `PLRPlaying((MUSIC_REF)~0)` on ship death.
  **Optional real-time mode**: game logic at the true 24 Hz, drawing
  skipped when behind (max 2 in a row). Now a setup-menu option (stage 3b).
- **Stage 3b (done, 9 Nov 2026, afternoon):** "Battle Speed" setup option
  (Smooth default, Real Time optional), game-logic speed-ups, faster menus.
  Seeded benchmark **21.2 fps** drawn (from 19.1); game logic alone
  **-29%** (600 frames: 13327 -> 9467 ticks, ~16 ms per battle tick).
  Real-time play: Smooth ~22 fps once warmed up; Real Time keeps the true
  24 Hz game speed and draws 22-24 fps. Game behaviour verified identical
  (state hashes on 3 seeded battles, frozen frames 250/450/650 pixel-equal
  to the previous build).
- **Stage 3c (done, 9 Nov 2026, evening): speed.** Seeded benchmark
  **27.8 fps** drawn (from 21.2; SEED2 21.3 -> 29.5, SEED3 22.5 -> 33.0),
  identical state hashes on all 3 seeds, frozen frames 250/450/650
  pixel-equal to stage 3b. Real-time play, Smooth: **24.0 fps = true game
  speed** once warmed up (was ~22: the pacing itself lost 8%, see
  "Hard-won facts"). Battle start still ~17 fps for the first ~5 s.
  What did it: stars drawn from x-sorted layers (only the visible ones are
  touched), a lean stamp path, flips that complete at the next VBL, own
  Timer C + thinned TOS VBL in battle, faster sprite conversion, Smooth
  pacing on a schedule. Details in "Stage 3c".

## Details: Battle drawing (stage 3)
- `RedrawQueue` calls `atari_arena_begin/end` around the arena drawing
  (only `IN_BATTLE` and `clear`); `Battle()` calls `atari_arena_stop`.
- 3 display buffers (`buf[]` in agfx.c): the arena is drawn into one that
  is neither shown (`hw_shown`) nor waiting (`hw_flip_addr`); `hw_flip`
  completes at the next VBL (see "Video base writes").
- Erase on the arena's ClearDrawable, per buffer: the star group list
  (`apoints` appends addresses) -> `aerase_list`; a list of group-aligned
  rectangles from every other draw -> `blt_fill`/`afill`; row masks
  (`dirty[b]`, `aerase`) only when a list overflows; `full_clear[b]` after
  anything else drew into the arena area.
- Draws outside the arena phase (status panel, menus) go to the newest
  buffer and are marked in `sync_rows`; at the next begin they are folded
  into the other buffers' `acc_rows` and copied (`async_rows`).
- Stars: since stage 3c `atari_stars_draw` / `astars_layer` (see "Stage
  3c"); the older path, still used before the layers' projections are
  known: DrawBatch hands runs of POINT_PRIMs to `apoints` (ablit.s), which
  reads PRIMITIVEs directly (layout `_Static_assert`ed in frame.c).
  STAMP_PRIMs are culled in DrawBatch before any call; TFB_Prim_Stamp
  draws via `atari_stamp` without draw commands.
- Collisions: `swept_apart` (process.c) skips DrawablesIntersect when the
  swept boxes can't touch; TFB_DrawCanvas_Intersect ANDs 16-px mask words.
- Colormaps: `cmap_pens` keeps a pen serial per colormap index that only
  moves when the pens change, so colour-cycling images don't re-check.
- Test hooks (empty files next to UQM.PRG; don't ship): `MELEE.TST` (menu
  -> Super Melee), `BENCH.TST` (seeded battle; logs time, drawn fps,
  border misses, state hashes at frames 300/500/700 - identical hashes =
  identical game behaviour), `SEED2.TST`/`SEED3.TST` (other seeds),
  `CYB2.TST` (both sides cyborg; they fight but do not pick a next ship), `FREEZE.TST` (with BENCH: hang at frame
  250 for screenshots), `RTIME.TST` (real-time mode), `FPSLOG.TST` (5 s
  battle fps log), `NOBLIT.TST` (no BLiTTER), `NOFAST.TST` (C star path),
  `CHKPT.TST` (verify apoints and star_project against C), `NOSWEPT.TST`
  (no swept-box reject), `SKIP2.TST` (draw every 2nd battle frame),
  `LOGIC.TST` (battle without drawing: game-logic speed), `HUM1.TST`
  (player 1 human, keyboard), `FRZ450.TST`/`FRZ650.TST` (more freeze
  points), `SETUP.TST` (open Setup at start), `MENUTIME.TST` (log setup
  redraw times), `BLTTIME.TST` (blitter vs CPU timings), `RTIME.TST`
  (force Real Time). Stage 3c: `STARCHK.TST`, `NOSTARS.TST`,
  `CULLCHK.TST`, `NOFSTAMP.TST`, `NOLEAN.TST` (see "Stage 3c"). Stage 4:
  `NOASTAMP.TST`, `ASTCHK.TST`, `NOPRE.TST`, `NOPRECONV.TST`, `NOTEXT.TST`,
  `NOPARTIAL.TST` (see "Stage 4"). Stage 5: `HEAVY1.TST`/`HEAVY2.TST`/
  `HEAVY3.TST` (both fleets one ship type: Ur-Quan v Kohr-Ah, Chmmr v Orz,
  Chenjesu v Mycon; use with CYB2), `CPU2.TST` (with BENCH: both sides
  computer-run and picking ships - unattended melees; logs the heap every
  1000 frames), `MEMMAP.TST` (heap map at battle start), `NOABATCH.TST`,
  `NOAPOST.TST`, `NOAPREQ.TST` (the C loops instead of the assembler ones).
  Stage 6: `NOSOUND.TST` (DMA off), `NOSFX.TST` (music only), `SNDCAP.TST`
  (capture, see tools/sndcap.sh), `NOISECT.TST` (C pixel collisions),
  `ISECTCHK.TST` (both, compared: "isect check: N tests, B bad"),
  `RECTSLOW.TST` (rectangles through the draw commands), `FRZ500.TST`
  (freeze at frame 500: SEED2's explosion). Stage 7: `VOLCHK.TST`,
  `NOFPLOT.TST`. Stage 8: `SELFTEST.TST`, `LUTCHK.TST`, `NOSPAL.TST`.
  Stage 9: `FRZnnn.TST` (nnn <= 60), `C2PLOG.TST`, `CREDITS.TST` (the
  credits from the main menu), `STRHASH.TST` / `STROLD.TST`.
  Stage 10: `HEAVY4.TST` (Syreen v Earthling), `CREWLOG.TST` (crew
  abandoning ship and human special presses, with the battle frame).
  Stage 13: `IPLAND[n].TST`, `LSCHK.TST`, `NOLSASM.TST`, `LOADGAME.TST`,
  `FIGHT.TST` (see "Stage 13"). Stage 14: AUTOPLAY.TXT (a script, see
  "Stage 14"; writes DUMPS.TXT). Names are 8.3: at most 8 characters
  before .TST.

## Details: Stage 3c (speed)
Seeded benchmark history: 21.2 -> flips without waiting 21.7 -> visible
stars only 24.0 -> star scan in asm 24.2 -> lean stamp path 26.6 -> star
runs in one asm pass 27.0 -> lean interrupts 27.6 -> conversion 27.8.
- **Stars** (galaxy.c, frame.c `atari_stars_draw`, ablit.s `astars_layer`):
  in battle (lazy star offsets, step zoom) MoveGalaxy only records each
  layer's projection (offsets, dx/dy, reduction) and places the layer's
  first star (MoveGalaxy's CmpMovePoints compares it). The layers are kept
  sorted by u = x & xmask with a 256-bucket index and a $ffff sentinel.
  DrawBatch, on reaching star 179 (the list head), turns the arena window
  into one or two u runs and one row interval (raw y, possibly wrapped),
  and `astars_layer` walks only those runs: points are plotted at once
  (erase list as before), visible star stamps are listed and drawn in
  primitive order. Exact: `STARCHK.TST` compares every layer with a full
  walk (`star_slow`, star_project2's 16-bit arithmetic) and logs any
  difference; star_fast falls back to the walk near 16-bit limits.
  `atari_stars_flush` writes all star primitives (DrawBatch outside the
  arena, HQ space, stars_bake). `NOSTARS.TST`: the old path.
- **Lean stamps:** DrawBatch's arena path calls `prim_stamp` ->
  `atari_stamp_fast` (agfx.c): colormap peeked without the refcount round
  trip (`atari_peek_colormap`), planar cache checked inline, dirty
  rectangle recorded inline, blitter/CPU blit called directly. Was ~5k
  cycles of C per drawn sprite. `NOFSTAMP.TST`: TFB_Prim_Stamp as before.
- **Cull before the list:** stamps whose arena window test fails are not
  put in the display list at all (process.c, `atari_stamp_offscreen`; the
  window comes from the previous arena DrawBatch). `CULLCHK.TST` re-tests
  them in DrawBatch.
- **Lean interrupts** (hw.s, `hw_lean`, set while the arena is double
  buffered): own Timer C (only $4ba++), TOS's VBL routine every 8th frame
  (the frame counters still move). Was 2.8% of the CPU (floppy polling
  with delay loops, etv_timer...). `NOLEAN.TST`: off.
- **Conversion** (planar_of): the last partial 16-pixel group goes
  through c2p_row (padded copy, masked), 4 cached c2p table sets keyed by
  the colormap pens' serial, no modulo in the opaque check.
- **Smooth pacing** (battle.c): next = last + period; when more than a
  frame behind, restart from now (no frames are skipped in Smooth).
- Tried and reverted: an occupancy map (16-px groups x 8-line bands drawn
  this frame) so sprites over untouched black could be copied without the
  mask passes (blitter OP 3): blitter time -20%, but the bookkeeping per
  sprite and star cost more than it saved (26.8 vs 27.0 fps).
Profile now (seeded, ~276k cycles/frame): blt_masked 11% (mostly the
blitter itself), RedrawQueue 9%, ProcessCollisions 7.5%, astars_layer
7.5%, atari_stamp_fast 5.5%, atari_stars_draw 4%, PreProcess 4%, erase
(afill + Rect + async_rows) 8%, AI ~9%. Game logic alone is unchanged
(~150k cycles/tick, 9437 ticks/600 frames) and is now over half of a
drawn frame.

## Details: Game logic (stage 3b)
Per battle tick, seeded benchmark, logic only: 211k -> ~150k cycles.
- `square_root` (AI) in asm, same results (start-up check vs the C one).
- `GetNextVelocityComponents`: num_frames == 1 path without 6 muls.w
  (fract and error are always < 32, so e >> 5 is 0 or 1).
- Stars: each layer keeps a scroll offset (O(1) per frame) instead of
  moving 180 stars; `star_project2` places them (only on drawn frames in
  Real Time mode). `stars_bake` restores the rings if WrapStarBlock (HQ
  space) runs.
- `UpdateInputState`: one pass over the five parallel arrays; idle
  controls skip `_check_for_pulse`; the whole update is skipped while the
  IKBD is quiet and every control is up.
- Benchmark mode has no frame pacing (raw throughput).
Logic profile now (`FLAGS="BENCH.TST LOGIC.TST" ... prof.sh 200`):
RedrawQueue (inlined pre/post-process element walks) 16%,
ProcessCollisions 14%, PreProcess 7%, AI (tactical_intelligence,
square_root, PlotIntercept, Entice, ARCTAN) ~15%, GetNextVelocityComponents
4%, InsertPrim 4%, CalculateGravity 3%. No single hotspot left: the next
step would be rewriting the element pipeline (PreProcess / collision /
PostProcess) as one assembler pass, keeping the call order exact.

## Details: Speed plan (battle, 8 MHz)
Deterministic benchmark: `tools/dbench.sh [FLAGS...]` (fast-forward, ~50 s)
prints `BENCH: 600 frames in N ticks = F fps`; repeat runs agree to 0.02%.
Profile the same battle: `FLAGS=BENCH.TST SKIP=200 SCRIPT=$PWD/tools/profile/bench2.txt tools/prof.sh 100`
(`tools/profaddr.py /tmp/prof.txt FUNC` = per-instruction view;
`CALLERS=1` adds Hatari's caller table to /tmp/hplay.log).

Validate changes: same state hashes as before (`dbench.sh`), and for
drawing changes a FREEZE screenshot compared pixel for pixel against the
old path (e.g. with `NOBLIT.TST`); the arena must match exactly.

History (seeded benchmark, 600 frames; stage 2 was ~6 fps in play) -> triple buffer
+ dirty erase + asm stars + stamp path 15.8 -> swept-box reject 16.5 ->
BLiTTER sprites 17.3 -> rect erase + blitter fill 18.0 -> 1-word blits
18.3 -> 16-bit mul/mod 19.1 -> stage 3b logic work 21.2 (logic only:
13327 -> 9467 ticks per 600 frames).

Stage-3 snapshot (before 3b; for 3b see "Game logic"), seeded profile,
~420k cycles/frame: stars ~17% (apoints 11%, MoveGalaxy + WrapStarBlock 6%
- the latter now mostly gone); blitter time 8%; DrawBatch loop 6%; RedrawQueue (inlined
pre/post-process walks) 6%; ProcessCollisions 5%; TOS (Timer C) 3%;
TFB_Prim_Stamp/atari_stamp/blit/planar_of ~10% call overhead; logic
helpers: square_root (AI) 2%, GetNextVelocityComponents 2%, PlotIntercept
(32-bit muls), UpdateInputState 2%. Battle warm-up (first ~5 s) converts
sprite frames lazily: pre-convert at ship load or speed up planar_of's
IDX -> planar loop (C, per pixel).
