# Stage 37

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 37 (25 Nov 2026, evening): David: "continue with outstanding
  tasks or playing through bug-hunting, your choice". A sweep of every
  scripted session (63 + t_setup) on the final build: all IDENTICAL to the
  oracle, every shot pixel-equal to stage 36's; three speed-ups.** (UQM.PRG
  only; UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **The lander's cursor on the scan map** (scan.c RedrawSurfaceScan,
     agfx.c `atari_memo_clean` / `atari_memo_touch`, frame.c
     `atari_memo_drew_over`): drawn again at the same place every frame,
     it made the memo replay its box at the next one (most lander frames).
     Now it is drawn when it moves or the memo drew over it; its own draw
     leaves the panel clean; its old place is put right by the memo (its
     box touched before the memo's end). The memo's same-list replay makes
     its entry boxes once (memo_bx). CURALWAYS.TST: as stage 36.
  2. **A lean screen stamp** (agfx.c `atari_stamp_lean`, from
     tfb_prim.c TFB_Prim_Stamp): outside the arena phase, a plain unscaled
     replace with no probe, comm bands, subtitle overlay, picture palette
     (CV_IDX >= 288x180) or sparse path: atari_stamp's clip, planar cache,
     blit and pal_push, without the colormap's reference / mutex and the
     layers. ~10.5k -> ~8.5k cycles a small stamp. NOLEANSTAMP.TST: off.
  3. **The filled oval's rows outside the clip** (oval.c `ste_oval_rows`):
     not handed to DrawBatch (the Starmap's fuel range at 16000 fuel: most
     of ~300 rows). NOOVALCLIP.TST: all drawn.
  Measured (vtime): t_lander's lander frames 56.8 -> 53.4 ms; t_smap's
  Starmap opening 1585 -> 1315 ms (DrawStarMap: 502 star stamps ~1.5k
  cycles cheaper each, the oval ~0.2 s).
  4. **Bug hunt**: s12_victory on the stage 36 PRG logged **one late
  bottom-border switch** in the credits ("switch late at frame 73468
  (DoCreditsInput ...; most 166 bytes past the sync point"): the switch
  landed 116 bytes after the poll, i.e. something held the bus between
  the handler's sync poll and its SYNC writes (not a missed Timer B: that
  is "0 late" in the first line). On the stage 37 PRG the same session
  has 0 late (107539 frames) - a rare timing race, see known issue 0c.
  Nothing else found: s11-s16, t_victory, t_genocide, the 12 t_hw_*,
  the t_land_* family, t_shofixti / t_devices / t_ultron / t_utwig /
  t_supox / t_pet / t_races / t_races2 all IDENTICAL.
  5. Tried and dropped (measured): a colormap pen serial kept across a
  palette change when the pens come out the same (the flagship picture's
  pens differ under the orbit palette: no gain); four remembered
  palettes instead of one for the version memo (the Starmap round trip
  re-dithers nothing: no gain).
  6. Checks: see "Stage 37".

## Next (written after this stage)

- **Next (after stage 37).** David: copy UQM.PRG. Look at: a landing on
  Luna (the scan map's cursor follows the lander, the map's blips as
  before), the Starmap from an orbit (the same picture, sooner), the
  credits at the end (one frame's bottom border: watch for a flicker).
  Then, as before: the lander's frame (~420k cycles: the surface blit
  ~110k is BLiTTER bus time - only fewer words would help; the memo's
  machinery ~27k a frame; the replays ~2 stamps of ~8.5k each, 1.8 a
  frame for the crawling creatures), hyperspace (~17 fps), the SIS frame
  at orbit / IP / conversation entries (~0.4 s: the flagship picture
  converted again under each palette, 0.17 s; its pens differ between the
  orbit and default palettes, so only a second cache slot would help), the
  orbit's palette fit and shade table, conversation starts, malloc in a
  fragmented heap.

## Details: Stage 37 (the lander's cursor, a lean screen stamp, the oval's clipped rows, the bug-hunt sweep)
- **The cursor** (scan.c): `ste_cur_at` / `ste_cur_box` (the box drawn,
  context coordinates: corner - hot spot, extent = cursorRect's),
  `ste_cur_ok` (it is on the panel, not covered by the memo),
  `ste_memo_clean` (atari_memo_end's result: 1 = skip / part / moves,
  0 = full draw). Before the memo's end: if the cursor will move (the new
  location >> MAG_SHIFT differs) or there is no new location,
  `atari_memo_touch` (screen coordinates: + the clip's corner) adds its
  box to the dirty box, so the memo puts that place right. After: not
  drawn when ok, memo clean, same place and `atari_memo_drew_over (box)`
  is 0; else drawn, and if the dirty box was empty before the draw and the
  memo was clean, `atari_memo_clean` empties it again (the cursor is not
  "something else drawn over the panel"). frame.c `memo_drew`: one box
  round what the last atari_memo_end drew (context coordinates; the whole
  panel after a full draw or an overflow).
  Counted on t_lander (a debug build): of 768 frames 480 had the cursor
  drawn over by its own replay before (the circle: draw -> dirty ->
  replay -> draw); now ~93 of 176 frames draw it (it moves).
- **atari_stamp_lean** (agfx.c, before TFB_Prim_Stamp's colormap work):
  taken when mode is DRAW_REPLACE, not `arena_rec`, no `atari_probe`, no
  `cb.draw`, no `ovl_cap` / `ovl_on`, `mainc->mask` 0; a CV_IDX source not
  288x180 or more (pic_palette's pictures) and not one the sparse path
  could take (atari_stamp's own condition); CV_PLANAR or CV_IDX only. The
  colormap by `atari_peek_colormap` (as atari_stamp_fast_c); clip as
  atari_stamp (with band_y0 / band_y1); the planar cache check as
  atari_stamp_fast_c; `blit` (blit_core: mark, BLiTTER or ablit_mask by
  the same rules); pal_push. Returns 0 to fall back. The arena phase keeps
  DrawBatch's atari_stamp_fast.
- **ste_oval_rows** (oval.c DrawFilledOval only): prim[0] / prim[1] (rows
  B - y and B + y) each tested against the context's clip (rows are in
  context coordinates); invisible ones are left out of the batch (prim[1]'s
  link cut and restored). Clip extent 0 or start != 1: DrawBatch as before.
- **Where the lander frame's time is now** (t_lander, profx from the 150th
  ScrollPlanetSide to the next shot, 175 frames, 9.49 s): ~435k cycles a
  frame; blt_masked 25% (the surface: ~110k a frame, BLiTTER bus time:
  4 plane passes x ~148 rows x 16 words, op 3), memo machinery (memcmp,
  memo_box, memo_add, memo_play_at's loop) ~27k, CheckObjectCollision /
  DrawablesIntersect ~25k, the creature replays ~2 stamps x 8.5k, autoplay
  ~35k (not in real play).
- **The Starmap** (t_smap, profx from StarMap to DrawOrbitalDisplay):
  DrawStarMap 1.54 s before this stage: 502 star stamps (DrawStamp ->
  TFB_Prim_Stamp -> atari_stamp ~10.5k cycles each), DrawFilledOval 0.42 s
  (each row a DrawBatch), divides 0.19 s. The return to the orbit (~1.4 s
  measured from DrawOrbitalDisplay's 3rd call): ScreenTransition's sleep
  (the lander surface's job runs there: free time), DrawSISFrame 0.48 s
  (DeltaSISGauges: the flagship picture 0.17 s - converted again: its
  cache was made under the other palette).
- **s12's late border switch (stage 36 PRG)**: hw.s timer_b_border's
  "late" counts switches landing more than pmin + 24 bytes past the sync
  point (hw_tb_pslow). Once in 107196 frames, in the credits (frame
  73468, VBL 105088): 166 bytes. The handler halts a running blit before
  its poll; what took the bus for ~230 cycles between the poll's exit and
  the SYNC writes is not known (the BLiTTER restarting? a DMA?). The stage
  37 PRG: 0 in 107539 frames. To chase it: s12 takes ~4 min in Hatari
  (strun.sh, SAVES = s03's oracle save); a trace around VBL 105088 on the
  stage 36 PRG (`/tmp/prg36.prg` here = the tar's packs/UQM.PRG of stage
  36) with `--trace video_sync,blitter`.
- Test hooks (stage 37): CURALWAYS.TST (the cursor every frame, as stage
  36), NOLEANSTAMP.TST (atari_stamp's usual path), NOOVALCLIP.TST (every
  oval row drawn).
- **Checks** (final build, UQM.PRG md5 3018d878a00b0f1ffa6c3c418533e074; UQM.PAK
  170278284b7b0d9aa96c97885cc6a9aa as stage 36; SURF.PAK (FINAL) as stage
  36): **63 sessions IDENTICAL to the oracle** - the 31 of stage 36 (s01-
  s10, t_lander, t_lunaret, t_saves, t_report, t_land_egg0, t_smap,
  t_orbits, t_worlds, t_ip, t_comm, t_hyper, t_relics, t_land_helix,
  t_menus, t_menus2, t_teamedit, t_teams, t_chmmr, t_intro, t_burv,
  t_vault) and s11-s16, t_victory, t_genocide, the 12 t_hw_*, t_land_egg1 /
  egg2 / maidens / taalo, t_shofixti, t_devices, t_ultron, t_utwig,
  t_supox, t_pet, t_races, t_races2; t_setup (STE only) its
  shot equal to stage 36's. **228 shots of 44 of these sessions
  pixel-equal to the stage 36 PRG's** (the 31, s11-s16, t_victory,
  t_genocide, 4 t_hw_*; the others had no stage 36 run here). Border: "switch 50-50, 0 late" in every run; no
  "out of memory". t_smap with NOLEANSTAMP.TST + NOOVALCLIP.TST: the
  Starmap 1645 ms, shots equal (the hooks work). dbench: 36.4 fps, hashes
  14 e5a1c0da / 14 d3f27555 / 14 d56ac72e (as stage 36).
