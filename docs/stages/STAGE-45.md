# Stage 45

## Status entry

- **Stage 45 (3 Dec 2026): the status panel's full redraw put back from a
  snapshot when it would draw the same again (~0.05 s at most big
  transitions), an orbit entry -0.13 s (the sphere set-up), the outfit's
  way out -0.13 s.** The work items of stage 44's "Next" (DrawSISFrame at
  every big transition, the orbit entry); David's own items there (the
  intro's music, "Atari STE Options", 60 Hz in Steem, a real STE) are
  still his. (UQM.PRG only; UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **The status panel's fixed part as a snapshot** (sis.c
     DeltaSISGauges, agfx.c atari_snap_begin / _hit / _take). A full
     redraw of the panel (DeltaSISGauges with three UNDEFINED_DELTAs: at
     every DrawSISFrame - a system entry, a conversation's start and end,
     the starbase's screens - and the save slots' summaries) cost ~1.1M
     cycles; its fixed part (the flagship picture, thrusters, jets,
     modules, escort ships, the ship's and captain's names, landers, bays:
     ~0.75M) is now first run as a probe - the partial menu redraws'
     machinery (stage 21): the draws to the screen are hashed, not done -
     and the hash, with the palette version and the panel's clip
     rectangle, compared with the last two such redraws'. The same: their
     pixels are put back (the clip rectangle's columns, the rows the draws
     reach); else it is drawn and its pixels kept. The crew and fuel
     numbers and the status message (the date moves every day) are drawn
     over it as always. For the probe the hash now also has each stamp's
     picture by its birth number (Canvas `born`: made or last invalidated)
     and its colormap's version, and each string's context origin. A
     probe is ~0.28M cycles: a hit saves ~0.45M, a miss costs ~0.3M; s03
     15 of 21 full redraws put back, t_worlds 10 of 13. The two snapshots
     (2 x 5.8 KB) are allocated at start, next to the display memory.
     NOSISSNAP.TST: drawn every time; SISCHK.TST: drawn every time and
     compared with the snapshot it would have put back ("sis snapshot: N
     put back, M taken, K checked, J differ" at exit: s03 15 checked, 0
     differ; t_worlds 10, 0).
  2. **Two parked planar versions a canvas** (agfx.c planar_of; stage
     38's parking: 8 slots, was 4 with one version a canvas). The status
     panel's 63 x 137 flagship picture went IP palette -> starbase ->
     outfit's palette -> IP: the IP version was given up when the
     starbase's was parked, and converted again on the way out (~1M
     cycles). Now the oldest of a canvas's two others goes. PARK1.TST: one.
  3. **The sphere set-up's light rows without a call a pixel** (aplan.s
     `ap_light_row2`: ap_light_row's pixel was a `bsr` with ~240 cycles
     around its divide) and **its texel offsets in assembler**
     (`ap_tex_rows`: gcc rebuilt dt[]'s address at every step, ~120 ->
     ~60 cycles a pixel); the light's direction (three doubles, two
     sqrt: ~0.4M cycles) kept for the last location - a moon's is its
     planet's. ap_setup_fast 3.22M -> 2.63M cycles. LIGHTROW1.TST: stage
     29's ap_light_row; APTEXC.TST: the C loop; APSCHK.TST: "sphere table
     check: same" for all 8 of t_worlds' tilts; tools/mksphere.py's host
     check: 2208 cases, 0 differ.
  4. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 45).** David: copy UQM.PRG (only that). In Steem:
  nothing should look different; a system entry, a conversation's start
  and end, the starbase's screens a little quicker. Still open from stage
  41: the intro's music to the last slide, "Atari STE Options"; from stage
  40: the 60 Hz picture and a 60 Hz-only display. Real STE with a hard
  disk: UQM.LOG's "disk:", "border:", "bands:" lines, and how long a save
  and a load take. Then: the orbit entry (~2.7 s before the fly-in:
  ap_shade's pair searches ~0.5 s and its rows 0.2 s, the orbit palette's
  k-means 0.3 s - a flat profile -, SURF.PAK's decode 0.36 s and the light
  map's ~0.37 s, the texture array 0.35 s - atexrow ~107 cycles a pixel
  with its tables, acount -, the light rows' divides 0.06 s), the
  remaining DrawSISFrame (the frame's fills and boxes ~0.75M cycles, the
  probe 0.28M), the conversation start (Hayes ~1.7 s), the outfit /
  shipyard screens (their resources loaded at each visit, ~5M cycles),
  the load screen's lander picture (loaded at each opening, 2.1M), a
  ship's load, the last battle; known issues 0c, 0d.

## Details: Stage 45

Measured under autoplay's virtual clock (pure 8 MHz work), stage 44's
source rebuilt here as the reference (its PRG differs from the shipped one
only in the build time).

- **Where DrawSISFrame's time went** (s03, a conversation's start: 1.9M
  cycles, 0.24 s): the fixed frame's fills and boxes ~0.75M (DrawStarConBox
  0.3M, a dozen DrawFilledRectangles over the frame - most of the screen's
  edges), DeltaSISGauges 1.15M: the flagship picture's stamp 0.17M (1.3M
  at the outfit, where it was converted for the new palette), the ship's
  name 0.17M (its gradient backing made again: TFB_DrawImage_Image ~0.1M),
  the status message 0.13M, the two gauges ~0.35M (font_DrawText ~0.1M
  each for two or three digits: atari_text_begin ~16k a string - the text
  contrast check's samples -, ~6k a glyph), the captain's name 0.09M, the
  modules' stamps ~0.15M.
- **The orbit entry's surface phase** (t_worlds' first gas giant, 2.6 s):
  ap_pair_sub 3.8M, ap_orbit_palette 2.4M (flat: no instruction over 2 %),
  asurf_t3 + asurf_tab3 2.9M, atexrow 1.5M, ap_shade_row 1.5M, ap_shade4
  1.1M, ap_light_row2 1.1M, acount 0.7M, ap_setup_planar 0.7M, axlat 0.5M.
  PLANLOG.TST's steps: the pack's decode 425 ms, the map 115, the texture
  array 350, the palette fit 355, the palette 65, the shade table 795, the
  texture 150, the sphere set-up 445 (now ~370), the first frame 60.
- **Tried and left out**: (a) image backings of font effects kept by
  effect frame, size and palette version (the ship's name's gradient,
  ~0.14M cycles at each full redraw of the panel): the outfit -0.085 s,
  but a landing +0.035-0.06 s, a ship's load +0.09 s - and before the
  palette version was in the key a shot differed (the shipyard's "FUEL"
  label in the outfit's pens: a backing's pens are those of the palette it
  was made in); (b) keeping a colormapped picture's version across palette
  versions when the pens of the indices it has stay (the outfit's
  palette): they do not - 40-69 of 256 pens differ, all of the used ones
  among them. The status panel's snapshot first (c) as one block on the
  heap made at its first use: s03's largest free block 554 -> 277 KB from
  its third conversation on (a ship's load +0.09 s), and (d) in BSS: the
  same (271 KB) - and with the snapshot off (NOSISSNAP.TST) as well: it
  was the Canvas, 4 bytes larger with `born`. Four of its flags (kdirty,
  penidx, dither, sp_state) are bytes now and it has its old size: 542 KB
  there (the stage 44 PRG 554), 436 KB at the end (397).
- Test hooks (stage 45): NOSISSNAP.TST, SISCHK.TST, PARK1.TST,
  LIGHTROW1.TST, APTEXC.TST.
- **Checks** (UQM.PRG md5 f213796e22797ab31e9b2c7175b7e5cd; UQM.PAK, MUSIC.PAK, SURF.PAK as stage
  43):
  * **70 sessions IDENTICAL to stage 44's PRG** (every autoplay session
    but rt_* / b_* / surfdump: `prgcmp.sh` with ALT=-, SAVES = s03's save
    made by the stage 44 PRG here): 17430 dump lines; 333 shots
    pixel-identical, 0 differ; "switch 50-50 bytes past the sync point, 0
    late" in every run (s12_victory's credits included); no "out of
    memory" on either side. The snapshot over the sweep: 246 put back,
    206 taken (54 %).
  * SISCHK.TST (drawn every time and compared with the snapshot that would
    have been put back): s03_starbase 15, t_worlds 10, s04_hyper 4,
    s05_fwiffo 3, s08_autopilot 3, s12_victory 2, s14_trade 3, t_chmmr 6,
    t_saves 8, t_races2 27, t_land_helix 3, t_hw_mycon 4, t_devices 1
    checked: 0 differ; their dumps identical to stage 44's.
  * APSCHK.TST (t_worlds' 8 tilts): "sphere table check: same";
    tools/mksphere.py's host check: 2208 cases, 0 differ.
  * The heap: the "heap at" lines' largest blocks within 20 KB of stage
    44's in every session but s03_starbase (its smallest 266 -> 215 KB,
    the second orbit; at its end 397 -> 436 KB); ~11.5 KB less free
    everywhere (the two snapshots).
  * dball: base 36.4 fps, 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e; SEED2
    38.6, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3 38.2, 11 27d99d78 /
    9 e6cde6ec / 8 5d6580fc; HEAVY2 36.6, 11 cc3af40e / 11 5672c92f / 11
    6ccaf91a; HEAVY3 31.7, 11 73e475ac / 13 e929ce33 / 13 1e3cb106 - the
    hashes as stage 39.
  * Timings from the sweep's logs (tprof, the long frames' sums): all 70
    sessions 1902.4 -> 1888.1 s (-14.4 s); t_worlds' orbit entries each
    -0.13 s (6745 -> 6615 ms, 6045 -> 5915 ms ...); s03's conversation
    starts -0.045 to -0.085 s, its system entries -0.05 to -0.08 s, its
    ship's load +0.065 s (not a snapshot: the heap's layout, most
    likely); a first IP view +0.055-0.06 s (a miss:
    nothing kept yet); five story sessions +0.23 to +0.34 s in all
    (s07, s11, s12, s13, s15: new situations - the load screen's
    summaries, battles, the starbase's palettes - miss, ~0.04 s each).
