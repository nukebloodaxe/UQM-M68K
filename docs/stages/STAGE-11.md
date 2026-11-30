# Stage 11

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 11 (12 Nov 2026): the full game - New Game -> Sol -> orbit.**
  1. **New Game works** to Sol: interplanetary flight, zoom into Earth's
     system (Earth behind its red slave shield, as on the PC), the
     starbase conversation with Commander Hayes (low power) and back to
     flight. Test hooks to get there unattended (see "Stage 11").
  2. **The orbit view was impossible on the STE**: out of memory (the
     lander's 4x map alone is a 968x300 RGB canvas, 1.16 MB) and, past
     that, ~4 minutes of soft-float per planet (atan2/cos/sin/acos/sqrt
     in doubles for every sphere pixel) and ~1.5 s a rotation frame.
     Now (`atari/aplanet.c`, `aplan.s`): the map is a palette image, scan
     tints and the shield's red are palette changes; the sphere is set up
     in fixed point (acos table from the host, checked against the
     doubles) and rendered planar in assembler from a texture of palette
     index + light variance through a dithered shade table (16 pens).
     Luna in orbit: **entry 250 s -> ~24 s** (emulated 8 MHz), rotation
     **4.7 -> 15.6 fps**, turning at the PC's speed (12 s a revolution).
  3. Planet generation exact and faster: `DeltaTopography` (faults) 44 ->
     6.9 s, `GenerateLightMap` 119 -> 10 s, both **bit-identical** to the
     originals (host checks on thousands of maps, and on the STE:
     `DTCHK.TST`, `LMCHK.TST`); `RandomContext_Random` without libgcc
     divides (as TFB_Random).
  4. **BSS 465 -> 290 KB**: the PC's sphere tables (map_rotate 180 KB,
     light_diff 22 KB) are not built on the STE - 180 KB more heap
     everywhere.
  5. **Scans** work (mineral / energy / biological / autoscan, the
     lifeform and mineral markers); planet maps and their scan tints are
     ordered-dithered (4x4 Bayer), colour pairs chosen with a dither-noise
     penalty (`ap_pair`: no yellow specks on near-white greys).
  6. **The lander works**: dispatch, site picker, landing, the surface
     scrolling under the lander with minerals and creatures, drawn through
     the battle's back buffers (no flicker). Its surface (the PC's 968x300
     TopoZoomFrame) is made when the lander goes down, in planar bands:
     **~21 s** on 8 MHz (first version 53 s) - still the next thing to
     make fast (see "Stage 11").
  7. Leaving Sol -> **hyperspace** (red star field, the ship in its
     hyperspace colours, radar) -> an encounter screen (Converse /
     Attack) all work. **Take-off** from the surface (the lander's
     special key: Right Shift for the keyboard player, or Esc) returns
     to orbit with the crew back.
  8. **Orbit around a shielded world** (Earth under the slave shield):
     a **planet pool** (120 KB taken at start-up: by orbit time the heap
     is fragmented, largest free block 34-104 KB) holds the sphere's
     buffers; the map's colours are compacted to the used ones (Earth's
     map has 255). Fixed on the way: **RGBA pixels written into an
     off-screen frame** (planar here) were all made opaque - transparent
     ones now stay transparent (agfx.c put_any; the shield halo's inside
     was black). The halo is drawn before the sphere (see Known issues
     8).
  Battle unchanged: seeded base state hashes identical to stage 10,
  37.3 fps.

## Details: Stage 11 (full game: Sol, orbit)
- **Test hooks**: `NEWGAME.TST` (main menu -> New Game), `NOINTRO.TST`
  (no slideshow), `IPP<n>.TST` (in the first solar system, straight into
  planet n's inner system; Sol: IPP2 = Earth), then `IPBASE.TST` (orbit
  moon 0: Sol = the starbase -> Hayes), `IPM1.TST` (moon 1: Luna),
  `IPORBIT.TST` (the planet itself). `PLANLOG.TST`: orbit set-up phase
  times ("planet: faults at N ms" ...). `LMCHK.TST` / `DTCHK.TST`: the
  original light map / faults too, compared ("... check: same").
  `APRCHK.TST`: the sphere's asm renderer against its C version each
  frame ("sphere check: N frames, 0 differ"); `NOAPREND.TST`: C only.
  "sphere: 100 frames in N ms" is logged during rotation; the heap lines
  "orbit start / surface / planetside / zoomed / shown" carry times.
  `atari_test_flag` now remembers 16 names (was 4).
  Harness keys: Return 28, arrows 72/80/75/77, Right Shift 54 (the
  lander's take-off; `key 1` = Esc does not reach the game from hplay).
  Script: `printf 'wait 25\n' > s.txt; tools/hplay.sh GAMEDIR UQM.PRG s.txt`
  with NEWGAME NOINTRO IPP2 IPM1 in GAMEDIR = Luna in orbit at ~45 s
  emulated. The main menu has no music in UQM 0.8.0's content (no
  `music.mainmenu`: the 3DO remix pack has it), so its time-out is 20 s
  also with the full MUSIC.PAK; scripts must not idle there.
- **Out of memory** (HMalloc/HRealloc) now logs the size, the caller, the
  heap line and the heap map (map it with tools/memmap.sh).
- **Orbit view** (plangen.c `#ifdef __ATARI__`, pl_stuff.c, aplanet.c,
  aplan.s, agfx.c `atari_frame_make_idx/_planar`, `atari_frame_idx`,
  `atari_frame_changed`, `atari_frame_set_pal`, `atari_pen_of`):
  * TopoFrame: IDX canvas, palette = the planet colormap's colours (the
    PC's RGB15 values); RenderTopography writes indices. Defined planets
    (Earth...) use their pack image (IDX). ApplyShieldTint = red 255 in
    its palette; renderTintFrame = the map's indices with tint / 2 added
    to the palette (DRAW_ADDITIVE 1/2 on the PC). TintFrame is IDX too.
  * Sphere: `ap_setup` (loc, tilt): per visible pixel its texel (nearest:
    the PC blends 4), light level 0..16 (diffuse, ambient 0.1, the
    antialiased rim) and 2x2 dither phase; `ap_setup_planar` expands the
    rows to whole 8-pixel bytes and makes the (static) mask of the two
    planar SphereFrames. Texture (Orbit->TopoColors, words) = (index *
    49 + 16 + lvf / 8) * 4 - 32768, TEX_W = MAP_WIDTH + 75 wide (rotation
    never wraps); shade4 (Orbit->ScratchArray) = per colour, 49 light
    levels, 4 dither phases: the pen * 4 (`ap_shade`: nearest pen of the
    lit colour, a second pen by error reflection, the mix in quarters;
    shielded: g, b * 3/4 and the red glow). `ap_rend` (aplan.s): per
    pixel 5 instructions, plane bits from a table per bit position,
    movep.l per 8 pixels, the rows' edge bytes masked: ~64 ms a frame.
  * 3DO shield throb: off on the STE (the PC shield). The fly-in is not
    scaled (a scaled frame went through an RGB rescale + conversion,
    ~1 s each): the sphere flies in at full size along the PC's path.
  * Rotation: PrepareNextRotationFrame advances by the time since the
    last frame (1-3 columns), so 12 s a revolution as on the PC.
  * Off-screen frames (CreateDrawable WANT_PIXMAP) are **planar** on the
    STE since stage 2 (not RGB: stage 11's first notes said RGB, wrong).
  * Planet pool (plangen.c `ste_pool_alloc`, `ste_scratch`, `ste_free`;
    amain.c takes `atari_planet_pool`, 120 KB, before anything else):
    reset at each orbit (planet_orbit_init); the texture (47.5 KB),
    shade4 (used colours x 196 bytes, <= 50 KB) and the planar pixel
    arrays (~21 KB) come from it, else HMalloc; the faults' difference
    array (37 KB) uses its free part as scratch (gentopo.c, malloc if it
    does not fit, the original DeltaTopography if that fails too).
    FreePlanet uses ste_free (pool pointers are not HFree'd).
  * The lander's 4x map (TopoZoomFrame) stays NULL on the STE. Instead
    (lander.c `ste_draw_surface`, plangen.c `ste_lander_surface`, agfx.c
    `atari_surf_*`): the map's raw elevations are kept at orbit entry
    (`ste_elev`, 18 KB, landable planets only - by landing time
    lpTopoData is the light map); when the lander goes down
    (InitPlanetSide) TopoScale4x's algorithm runs row by row, each map
    row giving 4 surface rows -> palette indices (the map's colours) ->
    dithered -> c2p into a planar band (4 rows, 1224 px = 968 + 256
    repeated columns so any 242-wide window is one blit per band; ~2.5 KB
    a band, a fragmented heap holds them). PlanetSide frees it, FreePlanet
    frees the elevations. Drawn with blit() per band; black (a filled
    rectangle, not ClearDrawable) where it does not reach.
    Elevations in 1/64 (the PC: 1/256) so every point is a word, the
    variance scaled the same; the noise is a 16-bit xorshift seeded from
    frandom, uniform in 0..factor-1 by a multiply (the PC's frandom state
    depends on what was generated before it, so no surface is ever the
    same twice there either). A point's 4x4 dither phase is its place in
    its cell, so 16 tables pm[phase][elevation] give its pen at once (the
    map's colours, the -128..127 clamp built in) and the bands only need
    c2p (`atari_surf_pens`). ~21 s (bands 3 s): an assembler cell loop is
    the next step (log: "lander surface made in N ms (bands N ms)").
  * ScrollPlanetSide draws the surface and sprites between
    atari_arena_begin/end (the battle's triple buffers and VBL flip; ends
    before RedrawSurfaceScan and the crew panel, which must reach every
    buffer); PlanetSide's end calls atari_arena_stop.
  * Dithered palette images: Canvas.dither (`atari_frame_dither`):
    planar_of makes per palette entry two pens + a mix (ap_pair) and
    converts each row through a 4x4 Bayer threshold (pens 0..15 = the
    canvas's "indices" through the identity table). TopoFrame and
    TintFrame use it. ap_pair: p1 = the LUT's nearest pen, p2 = the pen
    whose best mix with p1 has the least error + dither noise at half
    weight (mix (1 - mix) |p2 - p1|^2 / 2), weights 3/4/2. ap_shade
    memoises it per 12-bit colour.
- **Exact speed-ups** (host checks in `tools/hostcheck/`: `aplancheck.c`
  sphere set-up vs the PC's doubles, `lmcheck.c` light map, `dtcheck.c`
  faults; they extract the originals from plangen.c / gentopo.c into
  `.inc` files - see the comments for the cc lines):
  * `ap_delta_topo` (gentopo.c calls it, falls back to the original if
    its 37 KB scratch fails): each fault adds d to part of every row and
    -d to the rest, a point left alone if it would leave -128..127. Rows
    keep pending changes in a difference array and a bound (hi/lo:
    exact after a flush, + |d| per fault); while the bound stays inside
    the byte range the pending sums are exact; else the row is flushed
    and, if needed, that fault done point by point.
  * `ap_light_map`: weights are 51 * k (k 5..1): sums and divisions with
    k (exact); blocks of columns 8..w-1 made up front (the original's
    in-place reads are the same), the 8 wrapped ones lazily; the
    17-block weighted sum slides (k = box5 * box13), min/max by monotonic
    deques; interior blocks in asm (`lm_col16`). Where the 10 s go now:
    lm_col16 ~2.5 s, edge-row blocks ~1.8 s, the main loop ~3 s.
  * `ap_setup`: z from a 38-entry sqrt table, muls.w/divs.w/divu.w where
    the ranges allow, the pole test as |dy| >= 592 (exact for integer
    dy), the /sin(ya) clamped before the divide.
- Orbit entry, Luna (PLANLOG, ms from GeneratePlanetSurface): init 25,
  faults 6900, craters 7200, dither 8000, map 8700, light map 18800,
  texture 20800, sphere set-up 23600; then planet side 0.2 s, fly-in
  3.2 s. Heap: 726 KB free at orbit start (largest 205 KB), 556 KB in
  orbit, largest block 59 KB (fragmented).
- Profiling note: Hatari's profile only prints when the stop breakpoint
  fires; counts of 1 do not fire (handoff note in "Stage 9"): for a
  function called once use another that is called often after it (e.g.
  START=lm_col16 STARTN=2, OFF=ap_texel4 2). `tools/profgame.sh` =
  profload.sh without MELEE.TST (GAME=, FLAGS=). The text base is
  0x12576 here; take it from the run's "ref atari_startup" line.
