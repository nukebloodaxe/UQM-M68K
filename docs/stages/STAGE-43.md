# Stage 43

## Status entry

- **Stage 43 (2 Dec 2026): system entry -18 %, a ship's load -7 %,
  the conversation start -3 %, the shield halo as on the PC (known issue
  8 closed).** The work items of stage 42's "Next" (conversation starts,
  a ship's load, the last battle, known issue 8) and what the profiles of
  the common screens showed on the way; David's own items there (the
  intro's music, "Atari STE Options", 60 Hz in Steem, a real STE) are
  still his. (UQM.PRG only; UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **A fade's palette push without library arithmetic** (agfx.c
     push_palette). Each of the 16 colours went through 3 __mulsi3 and 3
     __divsi3 (`r * fade / 255`): ~53k cycles a push, and every frame of
     a fade pushes. A system entry from hyperspace made 48 pushes: 2.0M
     cycles, 0.25 s. Now mulu.w and the n / 255 identity the band
     colours already used (stage 24: `(n + 1 + (n >> 8)) >> 8`, exact for
     n <= 65025 - checked for every n): ~11k a push. System entry (t_worlds,
     LoadIPData's 2nd call to DoIpFlight) 1.70 -> 1.48 s (with item 6:
     1.40 s). The same on every fade: the screen changes in and out of
     conversations, the starbase, the orbit.
  2. **A conversation's strings in its parse buffers** (getstr.c,
     strings.c, strintrn.h). _GetConversationData gathered every phrase,
     name, clip name and timestamp into four buffers, then gave each
     string its own HMalloc and copy (~470 for Hayes, ~1500 cycles a
     malloc in a late heap) and freed the buffers. Now the entries point
     into the buffers and the table owns them (`pool[4]`; FreeStringTable
     frees the pools). Hayes' start (t_comm, InitCommunication's 2nd call
     to DoTalkSegue) -0.1 s. NOSTRPOOL.TST: the old way.
  3. **Small canvases in one block** (agfx.c new_planar, new_idx_z): the
     Canvas and its planes and mask (planar), or its index array (IDX), in
     one malloc when the parts are 8 KB or less (`blk`: BLK_PL, BLK_MASK,
     BLK_IDX - those parts are not freed by themselves; free_canvas and
     the two places that replace a canvas's parts know it). A ship's ~170
     images were ~720 callocs. A ship's load (s02, spawn_ship's 2nd call
     to AllocElement) 7.73M -> 7.21M cycles, -6.8 %. The heap's largest
     blocks come out a little larger than before. NOCVBLK.TST: separate
     blocks.
  4. **The shield halo over the sphere again, as on the PC** (pl_stuff.c
     DrawPlanetSphere; known issue 8). Stage 11 drew the 89-pixel halo
     first because the BLiTTER's masked blit seemed to damage the sphere
     under the halo's transparent middle (CPU blits did not). Tried again
     on the Chmmr's shielded world (t_chmmr): the halo drawn last through
     the CPU (the default since stage 20 for the screen on display) and
     through the BLiTTER (VISBLT.TST) give pixel-identical pictures - the
     damage was most likely what stage 20 found, planes seen half written
     while a blit runs. The halo first differed from the PC's order in 72
     pixels of that world (the halo's inner rim over the sphere's edge).
     HALOFIRST.TST: stage 42's order.
  5. **libcmini: fast bins, off by default** (tc/cmini/sources malloc.c,
     free.c, mallint.h). Freed chunks of up to 528 bytes onto an exact-size
     LIFO list, malloc taking from it first - no walk either way. Measured:
     only ~2 % of a ship's load (the loads' requests are fresh, not reuses)
     and nothing at a conversation start, while the chunks they hold cost
     the heap its largest blocks (s08's battle start 308 -> 206 KB, s11's
     202 -> 183 KB). Kept behind FASTBIN.TST; `atari_heap_free` counts the
     bins' bytes as free. tc/build-libs.sh after a fresh unpack.
  6. **A system view's orbits in one call** (oval.c): DrawOval handed
     atari_canvas_points (stage 30) one 4-point run at a time - ~2k cycles
     of set-up (clip, pen, registers) for 1-4 points, 327 calls in a
     system entry. The points now gather in a buffer (256) flushed when
     full and at DrawOval's end: the same points in the same order. 1.48
     -> 1.40 s. NOOVALBUF.TST: a call a run. atari_canvas_points itself
     carries the row offset from the last point and takes the pen's
     planes as masks.
  7. Smaller: `atari_scan_ani` (the .ani lines) by a character-class
     table (0.67M -> 0.60M cycles of a ship's load: the byte loads' bus
     waits dominate).
  8. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 43).** David: copy UQM.PRG (only that). In Steem:
  screen changes with fades (into and out of a solar system, a
  conversation, the starbase) a little quicker; a shielded world (the
  Chmmr's at Procyon, or any world with the Ur-Quan slave shield) shows
  the shield's rim over the planet's edge as on the PC; nothing else
  should look different. Still open from stage 41: the intro's music to
  the last slide, "Atari STE Options"; from stage 40: the 60 Hz picture
  and a 60 Hz-only display. Real STE with a hard disk: UQM.LOG's "disk:",
  "border:", "bands:" lines. Then: the orbit entry's surface phase (~3 s
  before the fly-in: the sphere's texture and shades ~2 s, the dithered
  map's pen pairs 0.24 s), the outfit / shipyard screens (~2 s, flat),
  the conversation start (c2p of the alien's background ~0.27 s), the
  last battle (81 ms a frame: the BLiTTER's own time); known issues 0c,
  0d.

## Details: Stage 43

Measured under autoplay's virtual clock (pure 8 MHz work), stage 42's
source rebuilt here as the reference (its PRG differs from the shipped
one only in the build time).

- **Where a system entry's time went** (t_worlds with s03's save: the
  `hsgo` arrival, LoadIPData's 2nd call to the first DoIpFlight, 1.70 s):
  push_palette 2.0M inclusive (48 calls: the transition's fade; under
  autoplay's clock ScreenTransition's sleep loop flushes - and pushes -
  more often than on the real clock, where a fade still pushes every
  frame), the SIS frame 1.9M (ClearSISRect -> DeltaSISGauges redraws the
  whole panel), DrawSystem's ovals 1.3M, the view's final 242x227 copy to
  the screen ~0.3M each (an opaque CPU copy shifted by 9: the view frame
  is 0-aligned, the window starts at x = 7; on display, so no BLiTTER).
  After: 1.40 s; ablit_mask 9 % (the view's copies), malloc 8 % (the
  planets' frames: 138 index arrays and 140 TFB_Images), afill 6 %,
  push_palette 5 %, the pack reads' copies 4 %.
- **The conversation start** (Hayes, 1.84 -> 1.78 s): the strings 0.1 s;
  left: c2p_row_op 1.6M (~48 cycles a pixel), cb_scan / cb_pens ~1.1M
  (spread, no hot spot), amark 0.8M, the font's glyphs 0.5M (per-pixel
  C, 95 HMallocs), the alien's frames 1.0M (AANP, 95 frames: one malloc
  each now).
- **A ship's load** (7.21M cycles): malloc ~14 % (fresh large requests:
  the best-fit walk), atari_scan_ani 8 % (0.6M: 187 lines, ~20 characters
  of name each skipped; the bus waits of the byte loads), the image
  copies (canvas_from_aimg), _GetCelData.
- **The outfit screen** (s03, DoOutfit's first call to its third, 1.97
  s, unchanged): c2p_row 1.45M, ablit_mask 1.4M, text 1.6M, the AIMG
  copies (0.59M: the pixel data at an odd offset in the file when the
  palette has an odd number of colours - memcpy then copies byte by byte;
  the pack would have to pad it), the palette compare 0.5M.
- **The orbit entry** (t_worlds, LoadPlanet to DoPlanetOrbit): 3.1 s to
  the surface (ste_sphere_texture 2 s: ap_shade 0.8, ap_orbit_palette
  0.54, ap_shade4 0.25, atexrow 0.2; ap_setup_fast 0.43; SURF.PAK's decode
  0.42), the fly-in (28 frames under autoplay: ~97 ms each, ap_rend ~66
  cycles a pixel - on the real clock it skips to the due frame, stage 19,
  ~1.2 s), the map's dithered pen pairs 0.24 s (ap_pair_n, 128 colours)
  and its c2p 0.16 s.
- **The last battle** (b_lastbat, profx from DoBattle's 1000th call for
  41 frames): astamp_core 22 % - of it ~60 % the CPU waiting on the
  BLiTTER (the `tas` restart loops of the big sprites' 8 passes), so the
  BLiTTER's own time; acoll_skip 10 % (the collision pre-scan's walk, ~480
  element visits a frame), apost 7 %. 80.9 -> 81.0 ms a frame (no change).
- **Known issue 0c again**: s12_victory's credits logged one late
  bottom-border switch (166 bytes past the sync point, frame 58142 of the
  stage 43 PRG with the fast bins on; the stage 42 PRG's run beside it: 0)
  - the same 166 bytes as stage 36's, also in the credits, also with "a
  blit halted around it". A timing race that moves with the heap's
  layout; the final PRG's run: see "Checks".
- Test hooks (stage 43): NOSTRPOOL.TST, NOCVBLK.TST, HALOFIRST.TST,
  FASTBIN.TST, NOOVALBUF.TST.
- Tools: `tools/profincl.py DIR N NAMES in` lists the call edges *into*
  NAMES (who calls __divsi3, memcpy, ...). profx.sh's OFF may carry a
  hit count: `profx.sh PRG OUT SCRIPT DoBattle 1000 "DoBattle :40"` = 41
  frames of the battle from its 1000th (Hatari refuses a count of 1: ":2"
  is the next call but one). `prgcmp.sh` takes `R=dir` (its output
  folder) so a second comparison can run beside a sweep.
- **The heap** (prgcmp's a/ and b/ UQM.LOG "heap at" lines, final PRG):
  more free and larger largest blocks than stage 42's at every point -
  s08's battle starts 308 -> 357 KB largest (616 -> 630 KB free), its
  orbit 648 -> 667 KB; s11's last battle start 202 -> 225 KB (209 -> 234
  KB free): fewer block headers and splits (items 2, 3).
- **Checks** (UQM.PRG md5 e1e4da8cd2b904d8fe76b3c2154f0735; UQM.PAK,
  MUSIC.PAK, SURF.PAK as stage 42):
  * **70 sessions IDENTICAL to stage 42's PRG** (every autoplay session
    but rt_* / b_* / surfdump: `prgcmp.sh` with ALT=-; the later sessions
    with this sweep's s03 save): 17430 dump lines; 330 shots
    pixel-identical, 3 differ - the shield halo, as meant (t_chmmr's
    orbit and devices, t_hw_syreen's syreen: ~70 pixels each, all in the
    halo's box); "switch 50-50 bytes past the sync point, 0 late" in every
    run (s12_victory's credits included); no "out of memory" on either
    side. Stage 42's PRG matched stage 41's, which matched the oracle
    (stages 39/40), so this stands for the oracle too.
  * dball: base 36.5 fps, 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e; SEED2
    38.5, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3 38.1, 11 27d99d78 /
    9 e6cde6ec / 8 5d6580fc; HEAVY2 36.6, 11 cc3af40e / 11 5672c92f / 11
    6ccaf91a; HEAVY3 31.7, 11 73e475ac / 13 e929ce33 / 13 1e3cb106 - the
    hashes as stage 39 (stage 42: 36.4 / 38.6 / 38.1 / 36.6 / 31.7);
    slowest seconds 30.0 / 24.2 / 22.9 / 32.4 / 23.5. HEAVY3's two ship
    loads (real clock) 729 / 704 ms (stage 42: 770 / 754).
  * b_lastbat: dumps identical to stage 42's PRG; 81.0 ms a frame (80.9),
    the 5 long frames 4740 ms (4685).
  * t_chmmr with HALOFIRST.TST is stage 42's picture; t_chmmr with
    VISBLT.TST (the BLiTTER on the screen on display) equals the default
    (CPU) picture - the item 4 test.
