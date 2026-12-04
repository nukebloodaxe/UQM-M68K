# Stage 48

## Status entry

- **Stage 48 (4 Dec 2026): a conversation's start ~0.6-1.0 s quicker (the
  alien's frames come already converted through the comm bands, in
  UQM.PAK), a subtitle page ~1/5 quicker again (the traced text's second
  pass from the first one's mask, the line breaking without measuring
  each line again at every word).** s03's first conversation (the Ur-Quan
  probe) 2.57 -> 1.56 s from InitCommunication to its third talk frame,
  Hayes' 1.99 -> 1.40 s; t_sbase2's subtitle page (DoTalkSegue frames
  240-244) 2.74M -> 2.16M cycles. The work items of stage 47's "Next" (the
  conversation start, a subtitle page's remaining costs); David's own
  items there (the intro's music, "Atari STE Options", 60 Hz in Steem, a
  real STE) are still his. (**UQM.PRG and UQM.PAK**; MUSIC.PAK, SURF.PAK
  unchanged. An older UQM.PAK works: the frames are then converted as
  before.)
  1. **The aliens' frames converted by mkpack** (tools/cbplan.py:
     `_cbpl/<race>` in UQM.PAK, 1.5 MB for the 25 races with a band fit;
     agfx.c `cbp_fill`, `atari_cb_tag`; amisc.s `acbp_pens`, `acbp_mask`;
     gfxload.c tags the frames of an alien's "AANP" bundle with their cel
     numbers). cb_planar converted each alien frame at its first draw in a
     conversation, every row through its band's pens (s03: 327
     conversions, 8.7M cycles in the probe's start). The pens depend on the
     fit and on the pens kept out of the window (the frame and the status
     panel on each band's lines, the subtitle pens): the same in every
     conversation the sessions reach (`cbconv window` with CBCONV.TST).
     cbplan.py makes the conversions for those pens, at the frames' places
     (the window at 7,10 less the .ani's hot spots), per colormap 10 / 11
     where the race has both. The STE finds a tagged frame's record, makes
     the same pen lookups the conversion would (cb_nearest included, so its
     pen table ends as it would have), checks every pen the image uses
     against the file's and reads the planes (and a mask) straight into the
     planar version; the xo pixels left of an opaque frame without a
     transparent index take index 0's pen there. Anything else - another
     place, other kept pens, a record left out (86 of 1578: an index the
     fit never saw in a band), an older pack - is converted as before.
     s03: all 327 from the pack, CBPLCHK.TST "same" for each; with a pack
     made for one pen more kept in band 5 (CBPL_RESV), 22-29 of a
     conversation's frames from the pack, the others converted - the
     session identical. NOCBPL.TST: never; CBPLCHK.TST: both, compared.
  2. **cb_pens' loops in assembler** (amisc.s `acb_moves`, `acb_pm`): the
     reps' member moves and the pen table per band (~0.1 s of a
     conversation's start in C).
  3. **A traced string as one mask** (agfx.c `atari_text_line_*`, `tl_add`;
     amisc.s `aglor`, `atrline`; font.c _text_blt / font_DrawTracedText):
     the trace pass ORs each glyph into a string mask on font_DrawTracedText's
     stack and draws the mask's four copies at the end with one atext;
     when every glyph went into it, the text pass - the same glyphs at
     the same places - is that mask in the text pen, one atext and no
     glyph loop. Only traced strings (the subtitles, the slides' text);
     plain ones glyph by glyph as before. NOTLINE.TST: glyph by glyph.
  4. **getLineWithinWidth without TextRect at each word** (comm.c; font.c
     `atari_char_box`): the line breaking measured the line again from its
     start after every word (quadratic in the words); the width is now
     kept up as the characters come - TextRect's own sum, top and bottom,
     its last-character rule - and TextRect itself only past its 100
     characters (it clamps the count). NOLWINC.TST: TextRect at each word.
  5. **A font's glyphs in the font's block** (gfxload.c
     processFontCharAimg, _ReleaseFontData; font.h `atari_inl`): one
     allocation with the font instead of one HMalloc a glyph, the glyph
     bytes through amisc.s axlat (~65 -> ~26 cycles a pixel), no qsort of
     a bundle's glyphs when they come strictly in order.
  6. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 48).** David: copy UQM.PRG **and UQM.PAK**. In
  Steem: nothing should look different; a conversation should start
  sooner (most of all an alien with many frames: the Arilou, the Orz, the
  VUX) and its subtitle pages hold the alien's animation for less time.
  Still open from stage 41: the intro's music to the last slide, "Atari
  STE Options"; from stage 40: the 60 Hz picture and a 60 Hz-only
  display. Real STE with a hard disk: UQM.LOG's "disk:", "border:",
  "bands:" lines, and how long a save and a load take - and now also how
  a conversation's start feels (its frames are read from the disk, ~14 KB
  for the background). Then: the conversation start's frame loads (Hayes:
  96 frames, _GetCelData 2.7M - atari_scan_ani 0.36M parsing the .ani
  lines with atol, ani_gets 0.39M, new_idx_z 0.59M (malloc 0.44M), the
  reads 0.32M, TFB_DrawImage_New 0.28M); the orbit entry (~2.7 s before
  the fly-in: the palette fit 355 ms and the shade table 795 ms are
  functions of the world's map colours - a precomputed version per world
  next to SURF.PAK's terrain, checked as item 1 checks its pens, would take
  most of 1.1 s off; mksurf.py would need the map colours as plangen.c
  makes them, e.g. aplanet.c compiled for the host as sphgen.c is); a
  subtitle page's remaining ~1.6M (the trace pass's per-glyph C ~3.6k
  cycles a glyph of the comm font, ste_sub_stamp 0.33M); malloc's best-fit
  walk; the first outfit visit (DeltaSISGauges in the outfit's palette
  3.3M); the load screen's lander picture (2.1M); a ship's load; the last
  battle; known issues 0c, 0d.

## Details: Stage 48

Measured under autoplay's virtual clock (pure 8 MHz work), stage 47's
source rebuilt here as the reference (its PRG differs from the shipped one
only in the build time), with the new UQM.PAK for both (the stage 47 PRG
ignores `_cbpl/`).

- **Where a conversation's start went** (s03's first conversation - the
  Ur-Quan probe's message: the first InitCommunication of s03 is the
  probe's, which stage 47's "Next" called Hayes - to its third talk
  frame: 20.6M cycles): cb_stamp 8.66M inclusive (c2p_row_op 3.66M, amark
  ~0.85M, the per-band pen work and per-row set-up the rest), the
  resources' loads 3.9M (the frames 1.77M, the font 1.25M, the string
  tables 1.09M, the conversation 1.0M), atari_comm_begin 1.35M flat
  (cb_pens' loops). After items 1, 2, 5: 12.5M; cb_stamp 2.17M -> ~1.2M
  (the records' reads, the opaque masks, cb_colours).
- **Where a subtitle page went** (t_sbase2, DoTalkSegue frames 240-244,
  2.74M): add_text 2.21M - font_DrawTracedText 1.52M (the trace pass's
  atari_text_char_trace 0.79M, the text pass's atari_text_char 0.35M, the
  glyph loops' own C), ste_sub_stamp 0.32M, TextRect 0.28M and
  getLineWithinWidth 0.26M (TextRect called from it at every word). After
  items 3, 4: 2.16M, add_text ~1.58M.
- **Item 3 alone did little**: ORing a glyph of the comm font into the
  string mask (aglor, ~16 rows a glyph) costs about what its atext did;
  the per-glyph C around it stayed. What it bought is the text pass: the
  same glyphs as the trace pass, so the mask is already there (the text
  pass was ~0.35M of the four frames). An intermediate build drew the text
  pass from a mask whose rows had been reset by the text pass's own
  set-up: t_comm's six subtitle shots showed the trace only - prgcmp's
  shots caught it.
- **The real disk**: item 1 reads a frame's record header through the
  pack's window and its planes (and mask) straight into the canvas
  (stage 47's auio_pack_read_in: GEMDOS copies only the partial sectors
  at a read's ends); the background ~14 KB, a talk frame 0.2-2 KB. Reads
  go through stage 38's timing as every pack read does. The frames are
  read during the conversation (each at its first draw), as they were
  converted before.
- **The heap at start 2191 -> 2183 KB**: the PRG's text +7 KB and BSS
  +2.3 KB (the tag table: 192 frames) - malloc's 8 KB rounding of amain.c's
  chunk (stage 47's hard-won fact). `_cbpl`'s index (4 bytes a cel and
  colormap) is allocated at a conversation's first frame and freed at its
  end; each record's header (up to ~1.3 KB) only while its frame is read.
- Test hooks (stage 48): NOCBPL.TST, CBPLCHK.TST, CBCONV.TST (logs the
  window, the kept pens of each band and every conversion: what
  cbplan.py's CBPL_RESV / CBPL_TPENS / CBPL_WX / CBPL_WY must say),
  NOTLINE.TST, NOLWINC.TST.
- **Checks** (UQM.PRG md5 27bad2ac64530e5f508ab730c1767a1d; UQM.PAK md5 145172da6076d49b887352d2215c5315, the stage 47 pack
  plus `_cbpl/` - built with NOCBPL=1 it is byte for byte stage 43's;
  MUSIC.PAK, SURF.PAK as stage 43):
  * **71 sessions IDENTICAL to stage 47's PRG** (every autoplay session
    but rt_* / b_* / surfdump, t_sbase2 included: `prgcmp.sh` with ALT=-,
    SAVES = s03's save made by the stage 47 PRG here, GAME = a folder
    with the new UQM.PAK for both): 18484 dump lines; 345 shots
    pixel-identical, 0 differ (t_comm's and t_races' conversation
    shots with subtitles among them); "switch 50-50 bytes past the sync point, 0
    late" in every run (s12_victory's credits included); no "out of
    memory" on either side. s03 again with a pack made for one pen more
    kept in band 5 (CBPL_RESV: most frames converted on the STE, the rest
    from the pack): identical. s03 with CBPLCHK.TST: 327 conversions, all
    "same".
  * The heap: "heap at start" 2191 -> 2183 KB (see above); of the 679
    "heap at" lines 247 are 2 KB, 190 1 KB, 142 8 KB less free, 94 the
    same (a conversation's font is one block - ~100 small blocks' headers
    less while it is loaded); the largest blocks: 260 lines 1 KB, 142 8 KB
    smaller, the rest between -64 and +210 KB (s03 from its third
    conversation on: 324 -> 534 KB).
  * Timings from the sweep's logs (tprof totals): all 71 sessions
    21258.6 -> 21024.5 s (-234.1 s; the most: t_races2 -21.0 s, s03 -19.2
    s, t_sbase2 -19.2 s, s12_victory -18.8 s, s05_fwiffo -15.9 s, t_ultron
    -10.9 s); by function DoTalkSegue -197.9 s, DoCommunication -19.5 s,
    DoPresentation -15.6 s (the slides' traced subtitles), DoIpFlight
    -5.1 s; slower: DoBattle +2.9 s (s16_lastbattle +0.6 s over 1630 s,
    s10_quasi +0.5 s), DoPlanetSide +2.1 s (+0.1-0.3 s a session with a
    landing), DoScan +0.5 s - the heap's layout (the largest blocks above);
    no session slower by more than 0.3 s in all (t_land_maidens +0.29 s).
    Tried: the font's glyphs as small blocks again (FONTBLK-style, not
    kept): ~7 KB less free at most "heap at" lines and s03's DoIpFlight
    +3.0 s - the one block stays.
  * t_sbase2 with TPROF200.TST: DoTalkSegue 544.5 -> 525.1 s, frames of
    200 ms or more 122 -> 63, the longest 1630 -> 1135 ms; a subtitle page
    e.g. 305 -> 225, 375 -> 275, 360 -> 260, 345 -> 245 ms; the probe's first
    talk frame 1080 -> 420 ms.
  * dball: base 36.4 fps, 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e; SEED2
    38.6, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3 38.2, 11 27d99d78 /
    9 e6cde6ec / 8 5d6580fc; HEAVY2 36.6, 11 cc3af40e / 11 5672c92f / 11
    6ccaf91a; HEAVY3 31.7, 11 73e475ac / 13 e929ce33 / 13 1e3cb106 - the
    hashes as stage 39.
