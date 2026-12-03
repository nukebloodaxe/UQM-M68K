# Stage 46

## Status entry

- **Stage 46 (3 Dec 2026): the starbase - a second visit of the outfit
  1.6 -> 0.8 s, of the shipyard 1.5 -> 0.6 s (their pictures kept for the
  stay, one screen's at a time), each return to the starbase's menu
  ~0.1-0.2 s quicker and every resource's release cheaper (free()'s
  search from its hint, back as well as forward), the status panel's
  frame (DrawSISFrame) -0.12M cycles (afill's one-group rows).** The work
  items of stage 45's "Next" (the rest of DrawSISFrame, the outfit /
  shipyard screens); David's own items there (the intro's music, "Atari
  STE Options", 60 Hz in Steem, a real STE) are still his. (UQM.PRG only;
  UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **afill's one-group rows** (ablit.s afill `.fone`): a rectangle one
     16-pixel group wide - a vertical line, the frame's and the boxes'
     edges - had the general loop's row count and stride on the stack
     (~155 cycles a row); its own loop keeps them in registers (~98).
     DrawSISFrame's frame (a conversation's start in s03): 721k -> 606k
     cycles. The fill self-test (agfx.c afill_selftest, every 20th case
     one group) "0 bad". NOAFILL1.TST: the general loop.
  2. **The starbase's pictures kept for the stay** (starbase.c
     `ste_sb_get` / `ste_sb_put` / `ste_sb_release`; outfit.c,
     shipyard.c). The outfit (its modules menu, the ship pieces, the
     background) and the shipyard (the hangar, the blueprint) loaded and
     converted their pictures at every visit (~0.4-0.6 s of loading and
     ~2-3M cycles of planar conversions). Now kept, with their planar
     versions, while the player is at the starbase: one screen's at a time
     (entering the other frees them: ~45-75 KB held), freed at departure (or a
     game's load), before a talk with the commander, and by malloc's
     squeeze (amain.c) when not in use. Not the rotating station: its 33
     frames (one 320 x 240) are ~470 KB with their planar versions -
     tried, it took the heap at the outfit from 854 to 388 KB free and,
     under 256 KB, cost the shipyard's power lines their sparse path
     (agfx.c sparse_stamp: a 0.3 s conversion every second frame).
     t_sbase2 (new: s03 with a second visit of each): the outfit's
     2nd visit 1645 -> 830 ms, the shipyard's 1460 -> 635 ms; the shipyard's
     first visit +0.12 s (the outfit's pictures freed there instead of at
     its exit). NOSBKEEP.TST: loaded and freed at each use.
  3. **Four non-default palettes remembered** (agfx.c atari_set_palette's
     `seen[]`: was one) - the outfit's and the shipyard's palettes get
     their versions back on a second visit, and the kept pictures' planar
     versions with them. PALSEEN1.TST: one.
  4. **free()'s search back from its hint** (tc/cmini free.c
     _mfree_slow): the hint (where the last free ended up) helped only when
     it lay below the new block; above it the search began at the head
     again - and a resource's frees go to both ends of the heap
     (two-ended malloc): ~55 steps of ~68 cycles a free. Now it walks back
     from the hint (the same place, the list is address-ordered and doubly
     linked). The starbase's station (33 frames) released: ~1M cycles of
     _mfree_slow before. NOBACKWALK.TST: from the head.
  5. "heap at outfit" / "heap at shipyard" lines; TPROF200.TST: every
     frame of 200 ms and more in UQM.LOG's tprof lines (else 1 s and more).
  6. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 46).** David: copy UQM.PRG (only that). In Steem:
  nothing should look different; going back into the outfit or the
  shipyard during one starbase stay much quicker. Still open from stage
  41: the intro's music to the last slide, "Atari STE Options"; from stage
  40: the 60 Hz picture and a 60 Hz-only display. Real STE with a hard
  disk: UQM.LOG's "disk:", "border:", "bands:" lines, and how long a save
  and a load take. Then: the starbase's menu (each return: the station's
  33 frames loaded again, ~3.4M cycles - their indices copied out of the
  read buffer 1.6M: movem copies at ~4.5 cycles a byte, the 68000's pace,
  so only not copying would help), a resource's load in general, the orbit entry (~2.7 s before the fly-in: ap_shade's
  pair searches, the orbit palette's k-means, SURF.PAK's decode and the
  light map, the texture array), the rest of DrawSISFrame (the frame's
  fills ~0.6M cycles, the probe 0.28M), the conversation start (Hayes
  ~1.7 s: atari_comm_begin 1.35M, the alien font's glyph masks ~0.4M,
  malloc 0.7M), the load screen's lander picture (2.1M at each opening),
  a ship's load, the last battle; known issues 0c, 0d.

## Details: Stage 46

Measured under autoplay's virtual clock (pure 8 MHz work), stage 45's
source rebuilt here as the reference (its PRG differs from the shipped one
only in the build time).

- **Where an outfit visit's time went** (s03, DoOutfit's first call to its
  ScreenTransition: 15.4M cycles, 1.92 s): the resources' loads 5.2M
  (atari_canvas_from_aimg 2.7M: 71 module frames 1.4M, the background
  1.3M; memmove ~1.1M), DeltaSISGauges 3.2M (a miss: the outfit's palette;
  the flagship picture converted for it 1.3M), DrawShipPiece 2.1M and the
  modules' planar conversions (planar_of from atari_stamp_lean: 27 calls,
  3.0M), DrawFlagshipStats 1.8M (text), DrawSISFrame's frame ~0.6M.
- **The starbase's menu on each return** (from the outfit): 7.4M cycles
  (0.93 s) of work - the station's load 3.4M (memcpy 1.6M), its release at
  the next exit 1.36M (_mfree_slow 1.0M before item 4), planar conversions
  0.68M, the menu's strings 0.6M - inside ~1.6 s of virtual time (the
  screen transition's own wait).
- **The conversation start** (s03, Hayes, InitCommunication to the first
  DoCommunication: 7.8M cycles, 0.97 s): atari_comm_begin 1.35M (flat:
  no line over 0.5 %), _GetFontData 1.24M (the glyph masks' loop ~0.4M:
  ~40 cycles a pixel), malloc 0.7M (HMalloc 162 calls), the resources' loads
  3.9M in all.
- **Tried and left out**: the rotating station kept with the rest (item 2:
  ~470 KB; the second return to the menu 1.7 -> 0.9 s, but the heap at the
  shipyard 830 -> 226 KB free).
- Test hooks (stage 46): NOAFILL1.TST, NOSBKEEP.TST, PALSEEN1.TST,
  NOBACKWALK.TST, TPROF200.TST. New session: t_sbase2 (no oracle
  counterpart needed: compare two PRGs).
- **Checks** (UQM.PRG md5 024f6c41499449f972f92e334977930c; UQM.PAK, MUSIC.PAK, SURF.PAK as stage
  43):
  * **71 sessions IDENTICAL to stage 45's PRG** (every autoplay session
    but rt_* / b_* / surfdump, t_sbase2 included: `prgcmp.sh` with ALT=-,
    SAVES = s03's save made by the stage 45 PRG here): 18484 dump lines;
    345 shots pixel-identical, 0 differ; "switch 50-50 bytes past the sync
    point, 0 late" in every run (s12_victory's credits included); no "out
    of memory" on either side. (moonkey_plan.txt is a key plan for
    moonkey.sh, not a session: prgcmp ran it until killed - leave it out.)
  * t_sbase2 with NOSBKEEP.TST NOBACKWALK.TST against the new PRG:
    identical (1054 dump lines, 12 shots); the fill self-test "0 bad" in
    every run.
  * The heap: every "heap at" line's free total identical to stage 45's in
    every session (free()'s back walk finds the same place); the largest
    blocks identical too but in s09_salvage (one line 1 KB smaller, one
    153 KB larger). New lines "heap at outfit" / "heap at shipyard": s03
    854 -> 780 KB free at the outfit (its background kept), 831 -> 788 KB
    at the shipyard; after departure the same as stage 45 (822 KB, largest
    block 435 KB).
  * dball: base 36.4 fps, 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e; SEED2
    38.5, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3 38.1, 11 27d99d78 /
    9 e6cde6ec / 8 5d6580fc; HEAVY2 36.7, 11 cc3af40e / 11 5672c92f / 11
    6ccaf91a; HEAVY3 31.7, 11 73e475ac / 13 e929ce33 / 13 1e3cb106 - the
    hashes as stage 39 (afill's one-group loop also erases the arena's
    narrow dirty rectangles).
  * Timings from the sweep's logs (tprof totals): all 71 sessions
    21507.3 -> 21488.5 s (-18.9 s; the most: t_sbase2 -2.8 s, s10_quasi
    -2.7 s, s12_victory -2.4 s, t_races2 -1.1 s); conversation starts
    -0.01 to -0.07 s, system entries -0.05 s, a battle's ship pick
    -0.065 s (free()'s back walk and DrawSISFrame); t_sbase2: the outfit's
    second visit 1645 -> 830 ms, the shipyard's 1460 -> 635 ms, the
    returns to the starbase's menu 1110 -> 935 ms and 1010 -> 945 ms, the
    shipyard's first visit 1815 -> 1935 ms; nothing slower by more than
    0.26 s in total in any session (s05_fwiffo +0.26 s over 1066 s).
