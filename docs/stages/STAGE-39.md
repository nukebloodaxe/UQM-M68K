# Stage 39

## Status entry

- **Stage 39 (26 Nov 2026): "Communications terminated"; hyperspace's
  coordinates; malloc's size bins.** David: the multi-colour banding
  pauses when a screen changes - turn the comm screen's banded area black
  with "Communications terminated" in red at its centre before the
  transition, and do the same (without the words) wherever else it
  happens. (UQM.PRG only; UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **The end of a conversation** (comm.c `ste_comm_black`, agfx.c
     `atari_comm_blackout` / `atari_comm_hold`). What was seen: at a
     conversation's end the raster bands went off while the alien's
     picture stayed on the screen until the next screen drew over it -
     the picture in the plain palette's colours (and the colour cycling
     stopped) for as long as the next screen took to load. Now, while the
     bands still show: one band table with every band's alien pens black
     (the plain ones - the panel's - keep their colours), the window
     filled black with plain pens, "Communications terminated" in red
     (the player font) at its centre, half a second's hold (not under
     autoplay: its clock is virtual), then the bands off - the plain
     palette shows the same picture. Real-time shots (rt_commend.txt,
     the probe): the talk, one frame black, the words ~0.75 s, the
     interplanetary view. Also: the conversation summary's start (the
     window black, no words, before the bands go off for its text) and
     the ending's conversation (WON_LAST_BATTLE: black, no words). Not
     after a quit or a load (CHECK_ABORT / CHECK_LOAD). NOCOMMEND.TST:
     stage 38's way. COMMSHOT.TST: under autoplay a shot of the
     terminated window (ENDnn.SHT -> ENDnn.png).
     The other banded screens - the title, the main menu, the intro and
     ending slides - already leave through a palette fade
     (atari_pic_palette_leave) and switch the hardware palette only
     after the next picture is on the screen; a comm start blacks its
     window before the bands come on (rt_commend's first burst: the
     window black while the alien's background converts, ~0.7 s for
     Hayes). Nothing else needed it.
  2. **Hyperspace's coordinates** (sis.c `ste_DrawHyperCoords`, hyper.c,
     border.c): the title-box string was ~145k cycles a draw (4 times a
     second at speed; snprintf alone 22k). The string is made by hand;
     when the box still shows the last one (a generation count bumped by
     every DrawSISTitle and DrawSISFrame, and LoadHyperspace) and every
     character's advance is known from a full draw (TinyFont: one each),
     only the runs of changed characters are cleared over their cells
     and drawn again. t_hyper: 9 shots identical to stage 38's, DoBattle
     69.5 -> 68.4 ms a frame (autoplay's clock; ~1.6 %). NOHCFAST.TST:
     always the full draw.
  3. **malloc's size bins** (tc/cmini malloc.c / free.c / realloc.c /
     mallint.h). The best-fit walk passes every free block after the
     first fit; late in a session (~100 blocks) that was ~5.7k cycles a
     large request - 13.7 % of the outfit screen's start. Free blocks of
     116 bytes or more are also kept in one bin an octave (links in the
     block's first 8 bytes after the header, a bitmap of non-empty bins);
     a large request takes the smallest block of its bin that fits (the
     lowest of equals), else the smallest of the next non-empty bin: the
     walk's choice exactly (MALLOCCHK.TST: both, compared - s03: 8617
     then 1770 checked, 0 differ). The bins are kept only while the free
     list is long (built when a count every 64 large requests finds more
     than 96 blocks, dropped under 16 big ones): on a short list (Super
     Melee) keeping them cost more than the walk (+25 % of a ship's
     load with 4 bins an octave kept always; now +2 %). Outfit screen's
     start 2.28 -> 2.08 s; a conversation start unchanged (1.94 s,
     Hayes: the list is short there).
  4. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 39).** David: copy UQM.PRG (only that). In Steem: end a conversation (the probe,
  Hayes, an encounter in hyperspace) - the alien window should go black with
  "Communications terminated" in red for about half a second before the
  next screen; the conversation summary (cancel in the response menu)
  should open on a black window. Whoever runs it on a **real STE with a
  hard disk**: UQM.LOG's two "disk:" lines and the "border:" / "bands:"
  lines after a session. Then, as before: hyperspace (~17 fps: the star
  stamps are BLiTTER bus time), the lander's frame (~435k cycles, a quarter
  of it the surface's BLiTTER copy - a CPU copy was estimated no faster),
  conversation starts (cb_planar's conversion of the background), a ship's
  load, the last battle; known issue 0d (the band chain under heavy
  lateness).

## Details: Stage 39

- **atari_comm_blackout** (agfx.c): cb_col_make, then per band the
  colours of the pens with rep 0xffff (the plain palette's, kept for the
  panel) and black for the others, pushed as owner 1 with the restore
  line (hwb_push) - the next frame shows it; cb.draw = 0, so the fill and
  the text go through the plain LUT. comm.c draws with its own context on
  the Screen frame, clip = CommWndRect (the clip moves the origin), black
  DrawFilledRectangle, then font_DrawText ALIGN_CENTER at the window's
  centre (+3 for the baseline), FlushGraphics. atari_comm_end's
  cb_hw_off then waits a VBL and the plain palette takes over: the same
  picture. The red is MAKE_RGB15 (0x1f, 0, 0) through pen (): the plain
  palette's nearest (def_pal's 0xcc0000).
- **ste_DrawHyperCoords** (sis.c): runs of changed characters, merged
  when closer than 3 unchanged ones; each run: clip rect = the run's
  cells (x from the full draw's TextRect corner + the advances),
  ClearDrawable, the run's characters ALIGN_LEFT at the run's x. The
  advances are learnt from the full draw's TextRect deltas (the last
  character's delta is one short - not learnt); a character without one
  forces a full draw. The fast path draws nothing outside the cells: it
  relies on TinyFont's glyphs being their cells (hot spot 0) - t_hyper's
  shots (every digit at several places) are pixel-identical.
  Measured: a partial draw of 2 runs, 5 glyphs ~144k -> the hand-made
  string and no neighbours: DoBattle -1.6 %.
  Tried and dropped: one run from the first to the last change with a
  neighbour each side (13 -> 10 glyphs: no gain); a per-run neighbour
  (each glyph ~8k with its set-up, atari_text_begin ~13k a call).
- **Bins** (mallint.h): `MB_MIN` = 116 (the large path's least request:
  ALLOC_EXTRA + 96 + 4), `_mbin (s)` = floor (log2 s) by a byte table,
  32 bins; `_mbin_del` before and `_mbin_add` after every change of a
  free block's size or membership (malloc's split - skipped when the rest
  stays in its bin - and unlink, the new sbrk chunk, free's merges and
  insert, realloc's grow in place); both do nothing while the bins are
  off. `bins_build` walks the list once. bestfit is forced inline (-Os
  left it a call: +100 cycles a request).
  Measured on the way (s02's third ship load, 1.30 s): 4 bins an octave
  kept always 1.67 s (_mbin's shift loop as a call), with a table and
  inline 1.60, + a bitmap 1.43, + 1 bin an octave 1.385, + the bins only
  on a long list 1.337, + bestfit inline 1.326.
- **Looked at, left** (profiles): the conversation start (Hayes 1.94 s:
  the alien background's banded conversion cb_planar ~0.7 s of it -
  c2p_row_op 1.95M cycles for 107 rows, amark 0.84M; resources 0.65 s;
  string tables 0.22 s); a ship's load (memcmp 5.8 %: ablit.s's cmpm.l
  version already - planar_of's pen check and the AIMG palettes);
  hyperspace's frame (astamp_core 17 %, BLiTTER bus time of the star
  stamps; autoplay_displist 9 % is autoplay's own).
- Test hooks (stage 39): NOCOMMEND.TST, COMMSHOT.TST, NOHCFAST.TST,
  MALLOCCHK.TST.
- Tools: `tools/autoplay/rt_commend.txt` (rtburst.sh keys `pre`, `talk`,
  `replay`: the probe's conversation on the real clock, its start and
  end).
- **Checks** (final build, UQM.PRG md5 c86d186171e42bec6c3970a9633bd8ca -
  the shipped one; UQM.PAK, MUSIC.PAK, SURF.PAK as stage 36):
  * **66 sessions IDENTICAL to the oracle** on the final build (the full
    list of STAGE-38's sweep). t_devices' first oracle run died at its
    start (6 lines): rerun, IDENTICAL. Border "switch 50-50, 0 late" and
    no "out of memory" in every run.
  * MALLOCCHK.TST: s03 1770 large requests with the bins on, 0 differ
    (8617 / 0 with the bins kept always, the first version); s08's free
    list never grew long enough for the bins (0 checked), IDENTICAL.
  * Shots pixel-identical to stage 38's PRG: t_hyper 9, t_comm 9, t_ip 3,
    t_menus2 9 (COMMSHOT.TST shots: the probe (IP) and s06's Spathi in
    hyperspace - black window, red words, the panel unchanged).
  * dball (this PRG): base 36.4 fps, 14 e5a1c0da / 14 d3f27555 /
    14 d56ac72e; SEED2 38.6, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3
    37.9, 11 27d99d78 / 9 e6cde6ec / 8 5d6580fc; HEAVY2 36.7, 11 cc3af40e /
    11 5672c92f / 11 6ccaf91a; HEAVY3 31.5, 11 73e475ac / 13 e929ce33 /
    13 1e3cb106 - all as stage 38.
