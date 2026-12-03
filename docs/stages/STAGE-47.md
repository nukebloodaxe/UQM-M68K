# Stage 47

## Status entry

- **Stage 47 (4 Dec 2026): a conversation's subtitle pages ~1/3 quicker
  (a new page held the alien's animation 0.31-0.52 s, now 0.2-0.38 s:
  t_sbase2's three talks - the 122 pages of 200 ms and more in both runs - 52.0 -> 39.2 s), each return to the starbase's menu
  ~0.19 s quicker (the rotating station's 33 frames read into their
  places), the outfit's first visit -0.15 s.** The work items of stage
  46's "Next" (the starbase's menu, a resource's load, the conversation's
  costs); David's own items there (the intro's music, "Atari STE
  Options", 60 Hz in Steem, a real STE) are still his. (UQM.PRG only;
  UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **Image files read into their places** (agfx.c
     TFB_DrawCanvas_LoadFromFile, `aimg_pln_stream`, atari_canvas_from_pack;
     auio.c `auio_pack_read_in`, `auio_pack_read_raw`,
     `auio_pack_in_window`). A plain AIMG of 4-8 KB (the station's frames,
     109 x 58: base/ui/starbase.ani has no bundle, its 33 files are read
     one by one) went into a malloc'ed buffer and was copied out (~38k
     cycles a frame with the malloc and the free); now, unless the pack's
     8 KB window already holds it, its header is read past the window and
     its indices straight into the canvas. A file with the pack's planar
     version (PLN1 / PLNP: the outfit's and shipyard's pictures, battle
     graphics in streamed bundles) gets its planes and mask read into the
     planar canvas the same way. Files of 8 KB and more: the header through
     the window as before. The starbase's menu on each return 585-635 ->
     385-420 ms; the outfit's first visit 2015 -> 1860 ms, the shipyard's
     1935 -> 1855 ms. NOSTRPLN.TST:
     as before; NOPACKPLN.TST: a streamed bundle's frames as before.
  2. **The subtitle cache's masked version** (agfx.c pkey_canvas; amisc.s
     `apkey`): the comm subtitle is drawn into a colour-keyed planar
     frame, and every new page rebuilt its masked version (243 x 109,
     1744 groups at ~420 cycles in C: 0.73M). In assembler ~190 cycles a
     group, and only the rows written since the cache was last filled with
     its key pen (agfx.c `pkr_*`, `KDR`, comm.c `atari_pkey_rows`: the rows
     of the text, 3 lines ~40 of the 109); the other rows of the masked
     version are cleared where they held an earlier page. NOPKASM.TST: the
     C loop; NOPKROWS.TST: all rows.
  3. **The trace pass's masks in assembler** (amisc.s `atrace`, `aglyph`):
     a glyph's four-copy trace mask (atari_text_char_trace, its memset
     included) and a glyph's 1-bit mask from the font's alpha bytes
     (glyph_mask: ~40 -> ~16 cycles a pixel; a conversation's alien font
     is new each time). NOTRASM.TST: the C loops.
  4. **The trace pass's TextRect kept for the text pass** (font.c
     font_DrawTracedText / font_DrawText, `atari_tr_memo`): the same
     string, the same rectangle. NOTRMEMO.TST: computed twice.
  5. **cb_planar's band divide** (agfx.c, the comm bands' conversion of an
     alien frame): `(ys + y - cb.wy) / cb.H` a row (a __divsi3, ~700
     cycles) -> only where the band can change.
  6. **The pack's planar versions into uncleared blocks** (agfx.c
     new_planar, `new_planar_zero`): PLN0 / PLN1 / PLNP canvases are
     written whole; calloc's clearing was ~3k cycles a ship's frame.
     NOPNZ.TST: cleared.
  7. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 47).** David: copy UQM.PRG (only that). In Steem:
  nothing should look different; a conversation's subtitle pages should
  hold the alien's animation for less time, the starbase's menu come back
  a little quicker. Still open from stage 41: the intro's music to the
  last slide, "Atari STE Options"; from stage 40: the 60 Hz picture and a
  60 Hz-only display. Real STE with a hard disk: UQM.LOG's "disk:",
  "border:", "bands:" lines, and how long a save and a load take. Then:
  the conversation start (Hayes ~2.6 s from InitCommunication to the
  third talk frame under autoplay: the comm bands' conversion of the
  alien's frames 8.9M cycles - c2p rows ~3M, amark 1.1M, the rest per row
  and per band in cb_planar; a banded planar version of each alien's
  background made by mkpack would take ~0.5 s off, if commfit.py's band
  pens and cb_nearest can be replayed exactly), a subtitle page's
  remaining ~2.2M (atext, TextRect / getLineWithinWidth ~0.5M in C, the
  stamp), the orbit entry (~2.7 s before the fly-in), malloc's best-fit
  walk (~5k cycles a call in a ship's load: skip_nb_next over ~30 blocks;
  the bins never turn on there), the first outfit visit (DeltaSISGauges in
  the outfit's palette 3.3M: the flagship picture's conversion 1.3M), the
  load screen's lander picture (2.1M: per-frame overheads of 60 small
  frames), a ship's load, the last battle; known issues 0c, 0d.

## Details: Stage 47

Measured under autoplay's virtual clock (pure 8 MHz work), stage 46's
source rebuilt here as the reference (its PRG differs from the shipped one
only in the build time).

- **Where a subtitle page's time went** (t_sbase2, Hayes, DoTalkSegue
  frames 240-244: 4.0M cycles, 0.50 s): add_text 3.24M - font_DrawTracedText
  2.0M (atari_text_char_trace 1.25M of it, its own C loops ~0.6M, atext,
  glyph_mask), ste_sub_stamp 0.9M (pkey_canvas 0.73M), TextRect 0.31M,
  getLineWithinWidth 0.25M. After items 2-4: add_text 2.21M (the four frames 4.0M -> 3.0M cycles): font_DrawTracedText 1.52M (atari_text_char_trace 0.78M, atext 0.47M, atrace 0.26M), ste_sub_stamp 0.32M (apkey 0.16M), TextRect 0.27M, getLineWithinWidth 0.26M.
- **The starbase's return** (the station's 33 files): the stage 46 "Next"
  read the 1.6M memcpy as the read buffer's; it was atari_canvas_from_aimg
  copying each file out of its malloc'ed buffer (26 of 33 calls, 854k) -
  the station has no bundle (over mkpack's 64 KB), its 6.3 KB frames are
  under the 8 KB stream threshold of stage 23. Left of the return: the
  station's load 1.67M (atari_canvas_from_aimg 0.9M: palette compares
  0.23M, new canvases), the menu's strings 0.4M, rotateStarbase 0.33M, the
  screen transition's copies ~0.7M.
- **The real disk**: item 1 keeps a file the window holds coming from the
  window (a copy is cheaper than a disk read there); otherwise two
  GEMDOS reads (header, indices) instead of one read and a copy; a frame
  with PLN1 / PLNP up to four (header and tag from the window, indices,
  planes and mask). GEMDOS copies only the partial sectors at a read's
  ends; the whole sectors go straight to the canvas.
- **Tried and left out**: (a) the trace masks kept per glyph while a
  conversation runs (`gtm`): each page ~10 ms quicker, but their small
  blocks left the heap slower for the rest of the session - t_races' loads
  2-5 % slower (DoIpFlight +2.5 s, DoSelectAction +0.5 s); (b) malloc's
  bins from 48 free blocks (MB_ON 96): no change - in a ship's load they
  never turn on (few big blocks); (c) the load screen's lander picture with
  only its 12 drawn frames loaded (the others 1 x 1 stubs): -10 ms - a
  stub costs about what a small frame does (TFB_DrawCanvas_New_Paletted
  ~4.4k cycles, the .ani line's parse, TFB_DrawImage_New); keeping the
  picture between openings would pin ~60 small blocks (see (a)).
- **Not understood**: with item 1, t_races' battle starts and returns
  move by -55 to +100 ms each (net -0.1 s over the session; DoBattle
  +0.17 s, DoSelectAction +0.1 s, DoIpFlight -0.4 s); NOSTRPLN.TST takes
  them away; NOPACKPLN.TST, the heap's size at start (below) and the
  header of the big files through the window do not. Likewise t_sbase2's
  commander talks start +0.03-0.05 s (frames 32756, 38442) while Hayes'
  do not.
- **The heap at start 2199 -> 2191 KB**: the PRG's text grew 4 KB and
  amain.c's chunk (free memory - 64 KB) is rounded to 8 KB by malloc - a
  4 KB smaller margin gives the 8 KB back (tried: no change in t_races'
  timings; left at 64 KB).
- Test hooks (stage 47): NOSTRPLN.TST, NOPACKPLN.TST, NOPKASM.TST,
  NOPKROWS.TST, NOTRASM.TST, NOTRMEMO.TST, NOPNZ.TST.
- **Checks** (UQM.PRG md5 3cd6fe1199e686941018990c8d532629; UQM.PAK, MUSIC.PAK, SURF.PAK as stage
  43):
  * **71 sessions IDENTICAL to stage 46's PRG** (every autoplay session
    but rt_* / b_* / surfdump, t_sbase2 included: `prgcmp.sh` with ALT=-,
    SAVES = s03's save made by the stage 46 PRG here): 18484 dump lines;
    345 shots pixel-identical, 0 differ (t_races' and t_comm's
    conversation shots with subtitles among them - an intermediate build
    with the masked version's rows from comm.c's subtitle rows showed old
    text in 3 of them: the overlay composition reads the whole masked
    version, hence the rows written since the last key fill); "switch
    50-50 bytes past the sync point, 0 late" in every run (s12_victory's
    credits included); no "out of memory" on either side.
  * The heap: every "heap at" line 6-10 KB less free than stage 46's (the
    PRG's 4 KB more text and malloc's 8 KB rounding of amain.c's chunk:
    "heap at start" 2199 -> 2191 KB); the largest blocks 8 KB smaller in
    598 of 679 lines, the rest between -136 and +157 KB.
  * dball: base 36.4 fps, 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e; SEED2
    38.6, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3 38.1, 11 27d99d78 /
    9 e6cde6ec / 8 5d6580fc; HEAVY2 36.6, 11 cc3af40e / 11 5672c92f / 11
    6ccaf91a; HEAVY3 31.7, 11 73e475ac / 13 e929ce33 / 13 1e3cb106 - the
    hashes as stage 39.
  * Timings from the sweep's logs (tprof totals): all 71 sessions
    21488.5 -> 21268.2 s (-220.3 s; the most: s12_victory -27.3 s,
    s05_fwiffo -18.9 s, t_sbase2 -15.2 s, s03_starbase -14.8 s, s14_trade
    -11.9 s, t_races2 -11.0 s); by function DoTalkSegue -185.7 s,
    DoPresentation -15.1 s (the slides' subtitles), DoIpFlight -9.2 s,
    DoStarBase -3.8 s, DoBattle -1.7 s; nothing slower by more than 0.1 s
    in total in any session (t_land_taalo +0.09 s over 116 s). t_sbase2
    with TPROF200.TST: a subtitle page e.g. 435 -> 305, 310 -> 205, 515 ->
    380 ms; the starbase's menu 585-635 -> 385-420 ms a return.
