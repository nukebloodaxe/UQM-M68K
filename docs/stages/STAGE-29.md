# Stage 29

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 29 (18 Nov 2026, night): orbit entry and IP returns shorter,
  conversation start shorter, a session through many pack worlds.** Open
  list items 1, 2 and 4 of stage 28.
  1. **Orbit entry** (Hatari 8 MHz, PLANLOG "first frame", SURF.PAK):
     | world | stage 28 | stage 29 |
     |---|---|---|
     | Jupiter / Saturn / Neptune (gas giants) | 4.48 / 4.69 / 4.69 s | 3.34 / 3.53 / 3.52 s |
     | Jupiter's / Saturn's moon | 3.71 / 4.16 s | 3.19 / 3.48 s |
     | t_worlds' 4 gas giants | 4.64-4.81 s | 3.48-3.62 s |
     | t_worlds' 4 solid worlds | 3.56-4.01 s | 2.95-3.45 s |
     a. **SURF.PAK format SRF3**: left-predictor residuals (rows joined),
        decoded up to 4 symbols a table lookup (asurf_t3 / asurf_m3; the
        table built per stream by an assembler walk of the code tree): the
        decode ~200 / ~250 -> ~92 / ~115 cycles a point. **Gas giants are
        in the pack too** (the bands before the dither; the dither from
        the stored RNG state): ~1 s less each. 3646 worlds, 36.4 MB.
        **Rebuild SURF.PAK** (the oracle's surfdump now dumps gas giants:
        rebuild the oracle first); an SRF2 pack still works (gas giants
        then generated).
     b. ap_shade with the pen-pair search in assembler (~25% faster);
        ap_setup_fast's light half in assembler; DitherMap with the RNG
        inline (assembler) - also without the pack.
     All exact: SURFCHK "same" (terrain, RNG, light map; gas giants too),
     TAB3CHK, SHADECHK, APSCHK, the shots.
  2. **Conversation start**: Hayes 2.30 -> 1.85 s, the probe 1.98 -> 1.64
     s. mkpack stores each conversation's text table parsed (`.cvb`, 673
     KB in UQM.PAK); the alien's frames read where the lookup found them;
     memcmp by longs for equally odd pointers.
  3. **Return from a conversation to IP flight 2.58 -> 1.95 s** (t_comm;
     load game -> IP 3.80 -> 3.67 s): the last system's star background
     is kept (280 stamps, 0.4 s; dropped first when memory runs short),
     planets.ani & co. (base/nav, over 64 KB) bundled and streamed from
     the pack.
  4. **New session t_worlds**: two systems, 8 generated worlds (4 gas
     giants) orbited, a shot and a dump each: IDENTICAL to the oracle,
     every world from the pack. `eval/stage29_worlds.png` (PC above, STE
     below).
  **Checks (final build): 27 sessions IDENTICAL to the oracle** (the 26
  and t_worlds), border "0 late" in every run, no "out of memory". Melee
  unchanged: dbench 36.4 fps, state hashes 14 e5a1c0da, 14 d3f27555,
  14 d56ac72e. Details: "Stage 29".

## Next (written after this stage)

- **Next (after stage 29).** David to check in Steem: copy the new
  UQM.PAK with UQM.PRG; rebuild SURF.PAK (recipe in "Build from scratch":
  the oracle, surfdump, mksurf.py) or keep the old one (it still works);
  a few orbit entries (a gas giant, a moon), a conversation and the
  return to IP flight. Then:
  1. Orbit entry left (~3.0-3.5 s with the pack): ap_shade_row 0.5-0.75 s
     (multiply-bound: a cheaper exact search order or bound), the palette
     fit 0.3-0.4 s, adither 0.33 s (gas giants, crater worlds: the RNG's
     four mulu), ap_shade4 0.23, the LUT 0.2, the light row 0.2, atexrow
     0.19.
  2. Conversation start (~1.6-1.85 s): cb_scan's group loop (~0.1 s),
     malloc (~800 calls x ~850 cycles), the gradient font in the SIS
     gauges (~28k cycles a character), afill, the alien palettes' compare.
  3. Return to IP flight (~1.95 s): LoadIPData's remaining reads, the
     SIS frame (0.31 s), the orbit ellipses (DrawOval -> TFB_Prim_Point
     ~2k cycles a point).
  4. The last battle (~13.7 fps); more sessions (the Shofixti, the other
     devices).

## Details: Stage 29 (orbit entry: SRF3 + gas giants in the pack, shade/light/dither in asm; conversation start)
- **Times** (Hatari 8 MHz, PLANLOG "first frame", t_orbits with SURF.PAK;
  t_comm's tprof): Jupiter 4.48 -> 3.34 s, Jupiter's moon 3.71 -> 3.19,
  Saturn 4.69 -> 3.53, Saturn's moon 4.16 -> 3.48, Neptune 4.69 -> 3.52;
  Hayes' conversation start 2.30 -> 1.85 s, the probe's 1.98 -> 1.64 s.
- **SRF3 surface pack** (tools/mksurf.py; asurf.c, asurf.s):
  * Residuals of the left predictor over the whole map in row order, rows
    joined (a row's first point from the last of the row before; the very
    first from 0): a value is the running sum of the symbols. Measured on
    150 worlds: T 6.9 KB (MED 6.8), M 4.1 KB (MED 3.2); pack 9.7 KB a
    world. `SRF=2` makes the stage-27 format; the STE reads both (the
    header names it, logged "surface pack: SURF.PAK (SRF3) ...").
  * The decode table (per stream): 2048 entries x 8 bytes (16 KB,
    HMalloc'd for the stream): bits used, symbols (1..4 whose codes fit in
    11 bits), the running sums after 1..4 of them (repeated past the
    last). `asurf_tab3` builds it by walking the canonical code tree
    (each run of indices with the same symbols filled once: ~1200 nodes,
    ~70 ms a stream); TAB3CHK.TST builds it with the C walk (fill3) too
    and compares ("srf3 table check: 0 bytes differ").
  * `asurf_t3` (terrain: 4 bytes written a lookup, the extra ones
    overwritten next; stops 4 short of the end, the tail by the single
    tables in C) ~92 cycles a point; `asurf_m3` (light map step: topo =
    lt2[topo] - v, 1..4 points by a jump) ~115. Were ~200 / ~250.
  * **Gas giants in the pack**: flags bit 1, stream T = the bands before
    the dither, no stream M; the STE seeds SysGenRNG with rng0, runs
    DitherMap, then rng1 (MakeGasGiant has no ValidateMap and no light
    map). The oracle's surfdump dumps them (branch "oracle", commit
    "Stage 29: surfdump also dumps gas giants": `oracle_gg_nodither`
    skips MakeGasGiant's DitherMap; rebuild the oracle,
    build-oracle.sh). 3646 worlds (533 gas giants), 36.4 MB. SURFCHK.TST
    logs "surface pack check: gas giant ... terrain same, rng same".
- **ap_shade in assembler** (aplan.s `ap_shade_row`, one colour's 49
  entries incl. the memo and ap_pair_t's search; lut via
  `atari_lut_ptr`): ~25% faster (Jupiter 0.92 -> 0.70 s): the search is
  bound by its multiplies and divide (~300 searches x 15 pen pairs).
  SHADECHK.TST: the C too, compared ("shade table check: 0 of N differ");
  SHADEC.TST = the C.
- **ap_setup_fast's light half** (aplan.s `ap_light_row`): z8 lz and 1638
  len8 per geometry entry once an orbit (11.5 KB malloc'd), the divide
  only at or above the clamp, divu, the rim multiply only at the rim,
  (diff + 512) >> 10. 0.39 -> 0.33 s with the offsets loop (the divide
  is 131 of ~350 cycles a pixel; 85% of pixels divide). APSCHK.TST
  "same" for every tilt; LIGHTC.TST = the C.
- **DitherMap** (amisc.s `adither`): RandomContext_Random inline (the
  same mulu.w steps), deltas by a table; ~575 cycles per 4 points (the
  four multiplies are ~230 of it); was ~880 with the call. Exact: the
  pack's rng1 and light map (both from the oracle) still match on crater
  worlds. DITHERC.TST = the C.
- **Conversation text tables parsed by mkpack** (`<txt>.cvb` next to the
  27 base/comm .txt files, 673 KB more in UQM.PAK): "CVB1" u16 count, per
  string u16 name / text / clip lengths (with their NULs, 0 = none) and
  the three. getstr.c fills the same buffers from it (timestamps still
  read from the .ts at run time, as before), sizes the buffers and the
  name hash table at once (it grew from 4 entries, resized with soft
  doubles). STRHASH.TST's hash now covers names and clip names too: the
  same with and without NOCVB.TST (t_comm, ...). An older UQM.PAK: the
  text is parsed as before.
- **Alien frames** (agfx.c TFB_DrawCanvas_LoadFromFile): a file under 8
  KB is read from where auio_pack_locate found it (auio_load looked it up
  a second time). memcmp (ablit.s): both pointers odd = one byte, then
  longs; the canvas loader keeps its palette copy at the file's parity.
- Test hooks (stage 29): TAB3CHK.TST, SHADECHK.TST, SHADEC.TST,
  LIGHTC.TST, DITHERC.TST, NOCVB.TST.
- **Left, measured** (Saturn, 3.3 s): ap_shade_row 0.75 s, the palette
  fit 0.4, adither 0.33, ap_shade4 0.23, alut_free 0.2, the light row
  0.2, atexrow 0.19. Hayes' start (1.55 s profiled): atari_comm_begin
  0.19 (cb_scan's group loop), malloc 0.15 (~850 cycles a call, ~800
  calls), afill 0.1 (atari_rect_fast), the alien's palette compare 0.08
  (768 bytes a frame), the font 0.06, path hashing 0.05.
- **Return to IP flight** (t_comm frame 3723, 2.58 -> 1.95 s; profile:
  ExploreSolarSys 2.36 s = LoadIPData 0.75, CreateStarBackGround 0.4,
  DrawSystem 0.5, DrawSISFrame 0.31, ...):
  * solarsys.c `ste_stars_cache`: UninitSolarSys keeps StarsFrame for
    CurStarDescPtr with the palette version it was drawn in
    (atari_pal_version) and SysGenRNG's state after the draws; the next
    entry of the same system at the same version takes it (and restores
    the RNG state; LoadSolarSys reseeds anyway). `ste_stars_squeeze`
    first in amain.c atari_squeeze. NOSTARCACHE.TST = drawn every time.
    The IP view after the return pixel-identical with and without.
  * mkpack: .ani bundles of base/nav up to 256 KB (planets.ani, 96
    frames, 4 more bundles; NOBIGANIB=1: as before); gfxload.c reads a
    bundle over 64 KB frame by frame from its pack offset
    (`atari_canvas_from_pack`, agfx.c: large frames into the canvas,
    small ones through a buffer, the same-palette bit kept), smaller ones
    whole as before.
- **New session t_worlds** (tools/autoplay/t_worlds.txt, SAVES = s03's
  save): from Sol by cheat pos + hsgo to the systems at 1601,1746 (Alpha
  Wolf: planets 0-4) and 1895,1041 (Beta Lyrae: 0-2), orbit, shot c0..c4,
  d0..d2, dump each. Star picks: surfdump's records per star (11-12
  generated worlds each). With SURFCHK.TST: 4 gas giants + 4 worlds
  "same".
- **Checks**: the build before the IP-return work: 26 sessions + t_worlds
  IDENTICAL (s10 and t_orbits after rerunning their oracle side: the
  first oracle runs stopped part-way - two oracle runs at once, or a
  transient; rerun the oracle when a session differs at line 6 with a
  short oracle dumps.txt). **The final build: see the Status entry.**
  t_worlds' times against stage 28 (its PRG + the SRF2 pack) in Status.
  An SRF2 SURF.PAK on the new PRG: the 4 worlds "same", the gas giants
  "not in the pack" (generated). dbench 36.4 fps, hashes unchanged.
