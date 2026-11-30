# Stage 19

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 19 (13 Nov 2026, evening): conversations about twice as
  fast, the missing-border frame found, orbit entry -3.7 s.**
  1. **Conversations.** A talk frame with speech (Hayes at low power,
     real time, Hatari profile of 100 frames, like for like): **913k ->
     ~415k cycles (114 -> 52 ms, ~9 -> ~19 fps)**. Autoplay (vtime, same
     frames): s01 DoTalkSegue 313.1 -> 173.1 s (-45 %), s03 881.4 ->
     568.9 s (-35 %); the response menu while Hayes' lights pulse 481k
     -> ~194k cycles a frame. Every screenshot of the test session
     (`tools/autoplay/t_comm.txt`: 9 shots in the probe's and Hayes'
     talks; `tools/autoplay/shotcmp.py OUT_A OUT_B` compares two runs) is **pixel-identical to stage 18**. What did it:
     the alien frames' banded planar versions and the subtitle cache now
     lie on the screen's 16-pixel groups, and `ablit_mask` has a
     shift-free path (whole longs) - the blitter is off while the
     raster bands show, so these are CPU blits; the subtitle text goes
     into its cache by the fast glyph path with the four trace passes
     as one; a subtitle is put back only over the boxes an animation
     step drew; colormap transform steps blend with mulu.w, and
     colormaps carry an "STE serial" that only moves when a colour
     changes in its top 4 bits per gun (pens, image caches, band words
     and the hardware table are left alone otherwise); the band words
     are rebuilt in assembler. Details in "Stage 19".
  2. **The rare frame without the bottom border (stage 18's item 7,
     known issue 0b) is found and fixed** - and it was a wrong picture
     for one frame too, so it may well be flashing David saw. On the
     STE the video counter is reloaded from the base registers all
     through the frame's last three lines; `hw_flip` writes the base as
     three bytes, and when the frame ended between two of them the
     counter kept a mix of the old and the new address (s02, VBL
     24239: 38e800 from 387a00 -> 39e800): that frame was shown from
     176 lines into the old screen, and the next one lost its border.
     About one flip in several thousand. `hw_flip` now reads the counter
     back and, if it is a mix, writes the counter itself (the STE's is
     writable). Proof: `FLIPTST.TST` puts every flip at the frame's end
     - s02 with the old code (`NOFLIPFX.TST`): 6 bad frames; with the
     fix: 11 split writes set right, 0 late, 0 wrong. In the nine
     ordinary sessions it caught one. UQM.LOG has a "flip: N base
     writes split by a frame's end (counter set right)" line.
  3. **Orbit entry**: Pluto from arrival to the rotating planet 21.3 ->
     17.6 s under vtime (s03's three orbits 68.3 -> 60.4 s): the fault
     lines 5.7 -> 3.1 s (the line walk in registers, a row's two
     segments as four updates; `DTCHK.TST`: same as the original), the
     fly-in's exp () from a table (it was 1.1 s of soft-float), and in
     real time the fly-in now follows the clock (the PC's 1.2 s; it was
     3.2 s of frames).
  4. Hyperspace: the visible-star search once a frame instead of twice
     (-13k cycles of ~445k). The lander was profiled (Pluto: 223k cycles
     a frame, mostly blitter time) and left.
  **s01-s09 IDENTICAL on the STE and the oracle** on the final build
  (s03's save byte-identical; every run 0 late, 0 with a target in
  another screen, 0 VBLs late); dbench state hashes unchanged
  (14 e5a1c0da, 14 d3f27555, 14 d56ac72e), 36.3 fps (13855 ticks; the
  flip is ~40 cycles longer).

## Details: Stage 19 (comm blits, colormap steps, the split base write, faults)
- **Time profile**, stage 18 -> 19 (autoplay under vtime unless said):
  | what | stage 18 | stage 19 |
  |---|---|---|
  | talk frame with speech, real time (Hayes, 100 frames) | 913k cycles | ~415k |
  | s01 DoTalkSegue, 9052 frames | 313.1 s | 173.1 s |
  | s03 DoTalkSegue, 38865 frames | 881.4 s | 568.9 s |
  | response menu frame, Hayes at low power | 481k cycles | ~194k |
  | a traced subtitle line into the cache | 1.78M cycles | 0.56M |
  | s04 DoBattle (hyperspace), 1217 frames | 91.0 s | 89.3 s |
  | orbit entry, Pluto (arrival -> planet shown) | 21.3 s | 17.6 s |
  | planet faults (DeltaTopography), Pluto | 5.7 s | 3.1 s |
  | planet fly-in (all 29 frames, vtime) | 3.23 s | 2.11 s (real time: ~1.2 s) |
  | dbench | 36.4 fps | 36.3 fps |
- **Aligned CPU blits** (agfx.c, ablit.s): `ablit_mask` with shift 0
  takes `.aligned` - masked: a group is two longs, `d = (d & ~m) | (s &
  m)`, nothing for an empty mask word, two `move.l` for a full one;
  opaque (no mask pointer): edge groups through their masks, the middle
  by `move.l` pairs. `ablit0_selftest` (start-up, 56 cases; 280 with the
  full self-test) compares it with a C loop: "aligned blit self-test
  FAILED" in UQM.LOG if ever. `cb_planar (c, xs, ys, cmap)` makes a
  comm frame's banded planar version `bc_xo = xs & 15` pixels in (the
  canvas is that much wider, transparent there), `atari_stamp` blits
  from `sx + bc_xo`: destination and source groups line up. A frame
  with no transparent pixel gets `mask_full` (the blit's edge masks keep
  it off the margin). `planar_of` frees a cache of another width (the
  frame drawn elsewhere later). `NOCBALN.TST`: stage 18's.
- **Subtitle cache** (comm.c): the cache frame is `STE_TC_XO` (= 
  SIS_ORG_X & 15 = 7) wider, the cache context's origin is (7, 0) - which
  is the frame's hot spot, so a stamp of it at origin 0 lands 7 to the
  left: screen-aligned. `ste_sub_stamp` puts the text back only over
  the boxes of the frames an animation step drew (commanim.c
  `ste_anim_rect[]`, up to 6; more or a full redraw: the subtitle's
  whole rows as before). `NOSUBNAR.TST`: whole rows.
- **Text into off-screen planar frames** (font.c `_text_blt`, agfx.c
  `atari_text_begin_on`): the screen's fast glyph path (solid backing,
  `atext`) for a planar frame without a mask, `txt.t` = the target.
  `NOTXTOFF.TST`: glyph by glyph through TFB_DrawCanvas_FontChar.
  **Traced text** (`font_DrawTracedText`: the string one pixel left,
  right, up, down in the trace colour, then the text): the four trace
  passes are one pass with each glyph's four copies or-ed into one mask
  of (w + 2) x (h + 2) (`atari_text_char_trace`; clipped sideways or no
  fast path: the four copies by the general path - the same pixels, they
  are one pen). `NOTRACE.TST`: five passes.
- **Colormap transforms** (cmap.c, agfx.c, amisc.s):
  * `XFormColorMap_step` blends with `atari_mulu16` (amath.h):
    `c1 + (c2 - c1) * frac / 65536` truncates toward zero, so it is
    `c1 +- (|c2 - c1| * frac >> 16)`; no multiply for a channel that
    does not change. At the first blend of a transform the colours that
    move at all are listed (`control->act`, 256 bytes malloc'd per
    control slot used); later steps copy the map (`acm_copy`) and blend
    only those, while the colormap is still the one this transform made
    (`LastMap` / `LastVer`).
  * `TFB_ColorMap.ste_serial`: a new number for every clone, but a
    transform step or a SetColorMap whose colours equal the old map's
    in the top 4 bits of every gun (`acm_same`, early exit at the first
    difference) keeps the old serial. agfx.c uses it wherever it used
    `version`: `cmap_pens` (pens come from the 12-bit colour), image
    caches' `cache_cmap`, the sparse overlays' test, and the comm bands
    (`cb.cmser`): `cb_colours` rebuilds words only when a serial moved.
    `NOCMSTE.TST`: a new serial every time.
  * `cb_colours`: `acb_words` (256 colours -> STE words) and
    `acb_bands` (the 27 x 16 band words from them) in assembler; the
    bands' 8-bit colours `cb.col` are made only when asked for
    (`cb_col_make`: fades, `cb_nearest`, the CBLOG check).
  * Measured and dropped: tracking which colours moved and updating
    only their band slots. Hayes' low-power lights move ~75 colours a
    step; the bookkeeping cost what it saved.
  * `GetColorMapColors` is one copy; `hwb_push` compares and copies a
    band's 16 words as 8 longs.
- **The split base write** (hw.s `hw_flip`; found with Hatari's CPU
  history from a memory breakpoint on `hw_vbl_lcnt`). Facts: the STE
  reloads the video counter from the base registers during lines
  310-312 (Hatari models it; `info video` showed HBL 312 at the flip),
  so (a) the counter reads "at the shown screen's start" there and the
  old `< 236 lines` test let the write through, (b) each base byte
  written there goes straight into the counter. Low, middle written,
  frame over, high written: the counter keeps old high + new middle.
  The VBL handler's "latched?" test then fails (the counter is in
  neither screen: the "VBL entered 176 lines late" of stage 18's log
  was this - the VBL was on time, the counter was wrong), the border
  target stays on the old screen, Timer B is armed normally but the
  handler waits for an address that never comes. Now, after the three
  writes: counter == new base -> done; counter within 1024 of where it
  was (or of that +-65536: a read while it counts can catch a carry
  between its bytes) -> done; still the same on a second read (it is
  not counting) -> a mix: write $FF8205/07/09 with the new base, count
  it in `hw_flip_torn`. The whole of hw_flip runs at IPL 7 now (~250
  cycles; it was IPL 5): the two reads must not be separated by a
  Timer B handler. The first version of the test had no tolerance and
  no second read and fired on a read taken mid-count ("with a target in
  another screen" once in a comm run): keep both.
  Also learnt: writing $FF8201 / $FF8203 clears $FF820D on an STE; the
  code writes low first, which only works because every screen buffer
  is 256-aligned.
- **VBL handler times**: `hw_vbl_smax` / `hw_vbl_hmax` (200 Hz ticks
  spent in `asnd_vbl` and the hook, with the VBL number), logged as
  "vbl: longest sound fill N ms ..." - 5 ms at most in every session.
- **Faults** (aplan.s `dt_rows`): the usual row (bounds stay inside the
  byte range) is `.frow`: L0 / L1 columns and error terms in d5 / d6 /
  d3 / d4, delta_y d2, the delta_x's in a4 / a5; with a = L0's column,
  b = L1's, W = width: b <= W: diff[a] += 2d, diff[b] -= 2d, diff[0] -=
  d, diff[W] += d; b > W: diff[a] += 2d, diff[b - W] -= 2d, diff[0] +=
  d, diff[W] -= d. Any other row: state written back, the old row code
  (`.row`), state read again (`.fin`). DtFault grew to 56 bytes (2d, 2W,
  2W + 2). ~380 cycles a row (was ~1100), 30000 rows a planet.
- **Planet fly-in** (pl_stuff.c): `ste_zoom_exp[28]` = exp (-2 i / 28)
  as literals (a static assert checks the frame count); the loop skips
  to the frame that is due by the clock (with the autoplay's virtual
  clock every frame is due in turn, so sessions draw all 29).
- **Hyperspace** (hyper.c SeedUniverse): the radar loop keeps the
  stars `FindStar` returned (`ste_vis[48]`), the element loop reuses
  them.
- **Profiles of what is left** (cycles a frame; vtime frames carry
  ~95k of autoplay overhead that real play does not have):
  * talk with speech, real time, ~415k: UpdateAnimations ~270k
    (atari_comm_recolour ~100k = cb_colours 60k a call when STE colours
    move + cb_push 45k a call; XFormColorMap_step ~60k; alien frames
    ~25k; subtitles ~50k averaged), UpdateSpeechGraphics ~123k (scope
    ~88k, slider ~45k), asnd_vbl ~30k.
  * hyperspace 539k under vtime (~445k real): DrawBatch 184k
    (astamp_core 24 x 4.2k, abatch own 42k, apoints 29k), arena_erase
    64k, SeedUniverse 118k (MoveGalaxy 55k, FindStar now once,
    radar memo 22k).
  * lander, Pluto: 223k (blt_masked 41 %: the surface 104k, the scan
    redraw 69k, savePlanetLocationImage 31k).
  * orbit entry, Pluto, 165M cycles: ap_light_map 49M (lm_cols 26.7M,
    lm_pass 13.2M), DeltaTopography 45M -> ~24M now, zoom 26M -> ~17M,
    ap_setup 19M, ste_sphere_texture 6.7M, DitherMap 6.7M.
- **Tools**: `tools/profgame.sh` takes the symbols from `$PRG.elf0`
  when PRG is set (profile an older build next to the current one).
  `tools/autoplay/t_comm.txt` + `shotcmp.py`: a comm test session (s01
  up to Hayes with `shot` lines in both talks and a 1000-frame wait in
  the response menu) and its screenshots compared with another run's.
  Recipes used this stage: a Hatari memory
  breakpoint must be set after start-up (`b pc = atari_startup :once
  :file set.ini`, set.ini = `b ( $ADDR ).l ! ( $ADDR ).l :trace :file
  dump.ini`; at boot the address is "invalid"); `history on 512` +
  `history 400` in dump.ini shows what ran before the breakpoint.
  `allcheck.sh` needs both arguments (PRG OUT): without them it writes
  into `/`.
- **Test hooks (stage 19)**: NOCBALN.TST, NOSUBNAR.TST, NOTXTOFF.TST,
  NOTRACE.TST, NOCMSTE.TST (above); FLIPTST.TST (every arena flip
  waits for the counter's reload and a swept delay: flips at the
  frame's very end), NOFLIPFX.TST (hw_flip without the counter check).
  Flag names must fit 8.3: a 9-letter base is cut by GEMDOS (the older
  NOPRECONV.TST is looked up as NOPRECON.TST).
- **Memory**: BSS 309.7 -> 310.1 KB, text +3.3 KB; ~9 KB less heap at
  an orbit start (434 v 443 KB free; the transform lists are 256 bytes
  per control slot used and stay).
