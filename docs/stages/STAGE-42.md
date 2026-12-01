# Stage 42

## Status entry

- **Stage 42 (1 Dec 2026): hyperspace's frame -13 %, the pre-shifted
  pool, MUL16, the alien's background rows, a ship's load -6 %.** The
  work items of stage 41's "Next" (hyperspace ~17 fps, conversation
  starts, a ship's load, the last battle); David's own items there (the intro's music, "Atari STE Options",
  60 Hz in Steem, a real STE) are still his. (UQM.PRG only; UQM.PAK,
  MUSIC.PAK, SURF.PAK unchanged.)
  1. **Hyperspace's star field keeps the layers' offsets** (galaxy.c,
     frame.c `atari_stars_draw`). Stage 3c's battle way - the stars stay
     put, each of the 3 layers keeps a scroll offset, DrawBatch places only
     the visible ones (star_project2, astars_layer) - was battle-only:
     hyperspace moved all 180 stars every frame (WrapStarBlock,
     star_project) and drew them through abatch. The difference in
     hyperspace: the big and medium stars twinkle, each with a frame of its
     own (32 frames from 58 / 26 of the ambient drawable). So the layer's
     window is widened by `atari_stars.margin[k]` (how far any of the
     layer's 32 frames reaches from its hot spot: 7 for the big ones, 4 for
     the medium; galaxy.c hq_margins, once per drawable) and each hit is
     stamped with its own frame and hot spot (astamp clips), in the list's
     order (a slot a star instead of sorting the hits). The next twinkle
     frame is found by the frame pointer (frames 25, 57, 89 wrap back 31)
     instead of GetFrameIndex's call a star. NOHQSTARS.TST: stage 41's
     way; NOFRAMEPTR.TST: GetFrameIndex again.
  2. **The pre-shifted pool gives up older copies** (agfx.c pre_room). The
     240 KB pool of pre-shifted small sprites (stage 4) was found full in
     hyperspace: 95 copies, 197 KB, made in the menus and before - the
     hyperspace stars (3x3..15x15) got none and took the BLiTTER's 8
     passes: ~4.8k cycles a star against ~1k pre-shifted. Each copy now
     records the arena session it was made in (`pre_gen`; the session
     number moves when an arena stops, so a battle's loads count with the
     battle); when the pool is full, every copy from an earlier session is
     dropped at once (one atari_gfx_serial step: a canvas drawn again gets
     its copy back) and only then a new one is refused. `pre_old_n`
     counts the older copies, so a full pool with none costs nothing (the
     first version walked the list for every refused sprite: +60 ms a
     ship's load). The arena's exit line in UQM.LOG gives the pool and
     the copies given up. NOPREEVICT.TST: stage 41's way.
  3. **MUL16 through muls.w** (agfx.c, amath.h atari_muls16). As a C
     product `(long) (short) a * (short) b` gcc's loop optimiser turned 40
     of them back into __mulsi3 calls (~400 cycles each) - among them 3 a
     row in cb_planar (the alien's background) and planar_of's. The asm
     keeps them one instruction. cb_nearest's colour distances: 16-bit
     products too.
  4. **The alien's background without the row copy** (agfx.c cb_planar):
     an opaque banded picture with an x offset (stage 19's alignment)
     copied every row into a buffer first - a byte copy (~20 cycles a
     pixel; the source is odd-aligned against it). Now the first 16-pixel
     group comes from a 16-byte copy and the rest straight from the row.
     NOCBDIRECT.TST: the copy again.
  5. **A ship's load -6 %** (s02's second battle ship: 1.030 -> 0.964 s
     of work). planar_of's pen check (are the colormap's pens the ones
     the pack's planar version was made with?) compared up to 256 bytes
     for each of a ship's ~170 images, the same answer every time: the
     last answer is kept (the cmp_cache entry and its pen serial, the
     interned pens - forgotten when that blob is freed). NOPENMEMO.TST:
     the memcmp each time. And libcmini's calloc multiplies by mulu.w
     when both factors are under 64 K (723 callocs a ship's load,
     __mulsi3 ~240 cycles each); tc/build-libs.sh after a fresh unpack.
  6. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 42).** David: copy UQM.PRG (only that). In Steem:
  hyperspace should feel a little smoother (Real Time pacing there: fewer
  frames left out), the battle's heavy moments a little steadier; nothing
  should look different. Still open from stage 41: the intro's music to
  the last slide, "Atari STE Options"; from stage 40: the 60 Hz picture and
  a 60 Hz-only display. Real STE with a hard disk: UQM.LOG's "disk:",
  "border:", "bands:" lines. Then, as before: the lander's frame (~435k
  cycles; the surface's BLiTTER copy ~110k of it, at its limit), the
  conversation start (c2p_row_op ~0.2 s, near what a table c2p can do),
  a ship's load, the last battle (81 ms a frame); known issues 0d, 8.

## Details: Stage 42

- **Where hyperspace's frame went** (t_hyper's first 70 frames from the
  save, profx from DoBattle's 40th call to the shot after 80 frames; 40
  frames; autoplay's own ~50k a frame included both times): 24.23M ->
  21.82M cycles, of which 0.37M is the one-time making of the stars'
  pre-shifted copies: ~606k -> ~536k a frame (without autoplay ~556k ->
  ~486k, -13 %). Gone: star_project 1.23M, apoints 1.18M, WrapStarBlock
  0.51M, most of abatch 1.27M, GetFrameIndex 0.24M, ablit_mask 0.29M,
  astamp_core -0.42M (BLiTTER stamps 546 -> 152, the pre-shifted path 167
  -> 860); new: atari_stars_draw 1.16M, astars_layer 0.36M, astars_fplot
  0.35M, star_project2 0.06M. Left: astamp_core 3.0M (of it ~4 BLiTTER
  stamps a frame at ~10k: the star systems wider than 16 and the
  flagship), arena_erase + aerase_rects 1.8M, SeedUniverse + FindStar
  (the radar) 1.1M.
- **Measured** (how stamps went: a temporary histogram in astamp_core's
  BLiTTER/CPU branch, by canvas size and whether it had a pre-shifted
  copy): hyperspace before the change - 1x1 1665, 3x3 233, 5x5 361, 7x7
  323, 9x9 787, 11x11 96, 13x13 46, 15x15 67 without a copy; the pool
  97 % full when hyperspace began. In Super Melee (s02) small sprites
  without copies too, but there because the heap was under 400 KB at the
  battle's loads (make_pre's "low" rule: kept - copies scattered in a
  short heap fragmented it in stage 17).
- **The conversation start** (t_comm: InitCommunication's 2nd call, Hayes,
  to DoTalkSegue): 1.946 -> 1.844 s (scopy_d / copy16_d -0.33M: the row
  copy; __mulsi3 -0.35M). What is left there: c2p_row_op 1.63M (~48
  cycles a pixel; a per-pixel table c2p does not get much under that:
  two-pixel tables need pens first - looked at, not done), amark 0.85M,
  the resources 0.66 s (images 0.43 s, string tables 0.23 s), DrawSISFrame
  0.24 s (DeltaSISGauges redraws the whole panel), malloc ~1000 cycles a
  call (471 HMallocs: the small-block walk).
- **The last battle** (b_lastbat, tprof): 83.0 -> 80.9 ms a frame; the 5
  long frames 4690 -> 4685 ms (4810 before pre_old_n). Its frame:
  astamp_core ~15 % (12.5 BLiTTER stamps a frame at ~4.8k), acoll_skip
  ~10 %, apost ~7 %; __mulsi3 / __udivsi3 there are autoplay's trace.
- **A ship's load** (profx from spawn_ship's 2nd call to AllocElement,
  s02): 8.50M -> 7.95M cycles (memcmp -0.39M, __mulsi3 -0.16M). What is
  left: malloc 15 % (~1190 cycles a large-block request: the best-fit walk
  of a free list under stage 39's 96 for bins; 723 of them from calloc:
  new_planar's 3 a canvas), atari_scan_ani 7.5 % (the .ani lists parsed
  at each load), atari_canvas_from_aimg 6.6 %. dbench HEAVY3's two loads
  (real clock): 820 / 800 ms (stage 41's PRG), 850 / 794 before this
  item.
- **The lander** (t_lander, ScrollPlanetSide 150 -> next shot, 175
  frames): ~434k cycles a frame, blt_masked 25 % (the surface: 4 plane
  passes x ~148 rows x 16 words, ~11.6 cycles a word - the BLiTTER's
  copy rate; a CPU copy with shifts would be ~3x slower) - left.
- Test hooks (stage 42): NOHQSTARS.TST, NOFRAMEPTR.TST, NOPREEVICT.TST,
  NOCBDIRECT.TST, NOPENMEMO.TST.
- Tools: `tools/autoplay/prgcmp.sh` takes `ALT=-` (no third run) and
  `SAVES=dir` (an s03 save made elsewhere); prgcmp.sh had lost its x bit
  in the tar (`bash tools/autoplay/prgcmp.sh` or chmod +x).
- **Checks** (UQM.PRG md5 8a9708eb0581f7b472534e1bda613f43; UQM.PAK, MUSIC.PAK,
  SURF.PAK as stage 41):
  * **69 sessions IDENTICAL to stage 41's PRG** (every autoplay session
    but rt_* / b_* / surfdump: `prgcmp.sh` with ALT=- - its stage-42 form;
    the s03 save of stage 41's s03 run for the later ones): 16949 dump
    lines, 327 shots pixel-identical, "switch 50-50 bytes past the sync
    point, 0 late" in every run, no "out of memory" on either side. Stage
    41's PRG matched the oracle in stage 39/40's sweeps, so this stands for
    the oracle too.
  * 60HZ.TST (this PRG) against stage 41's 50 Hz dumps: t_hyper, t_comm,
    s01_luna IDENTICAL, border 50-50, 0 late.
  * dball: base 36.4 fps, 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e;
    SEED2 38.6, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3 38.1,
    11 27d99d78 / 9 e6cde6ec / 8 5d6580fc; HEAVY2 36.6, 11 cc3af40e /
    11 5672c92f / 11 6ccaf91a; HEAVY3 31.7, 11 73e475ac / 13 e929ce33 /
    13 1e3cb106 - the hashes as stage 39 (stage 41's PRG: 36.3 / 38.4 /
    37.8 / 36.5 / 31.4); slowest seconds 30.1 / 24.1 / 22.9 / 32.6 / 23.4
    (stage 41's 29.6 / 24.1 / 22.9 / 30.1 / 21.1). HEAVY3's two ship
    loads (real clock) 770 / 754 ms (stage 41's PRG 820 / 800).
  * STARCHK.TST (the fast layer path against the slow one, every frame):
    t_hyper 22 "stars ok" lines (one in 128 checks is logged), s10_quasi
    210, no "stars: layer" warning in either; t_hyper's dumps as stage
    41's.
  * b_lastbat: dumps identical to stage 41's PRG; 80.9 ms a frame (stage
    41's 83.0), the 5 long frames 4685 ms (4690).
