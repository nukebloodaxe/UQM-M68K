# Stage 4

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 4 (done, 10 Nov 2026): speed, battle + menus.** Seeded benchmark
  **33.1 fps** drawn (from 27.8; SEED2 29.5 -> 33.5, SEED3 33.0 -> 35.2;
  those two wait for VBL flips part of the time, so they understate it).
  ~240k cycles a frame (was 282k): 28% headroom at 24 fps. State hashes
  identical on all 3 seeds, frozen frames 250/450/650 pixel-equal to stage
  3c (also with NOBLIT). Real-time Smooth: 24.0 fps. Setup menus: cursor
  move 0.40 s -> 0.11 s (main page), 0.55 -> 0.14-0.23 s (option pages),
  new page 1.7 s -> 0.95 s; screenshots pixel-equal to stage 3c. Details
  in "Stage 4".

## Details: Stage 4 (speed: battle sprites, collisions, menus)
Seeded history: 27.8 -> astamp.s 30.9 -> pre-shifted small sprites 31.3 ->
collision pre-scan 31.6 -> graphics converted at load 32.1 -> star stamps
converted first (they were losing the pre-shift pool to ship frames) 33.1.
- **astamp.s** (new file): `astamp(canvas, x, y)` does a battle sprite in
  one assembler routine: clip to `ast_win`, dirty rectangle, then the 8
  BLiTTER passes (or `ablit_mask` when groups x rows < `ast_blit_min` = 3).
  Was blt_masked + atari_stamp_fast in C, ~5800 cycles a sprite; now ~2700
  with the blitter's own time. The C versions stay as the reference
  (`NOASTAMP.TST`); `ASTCHK.TST` runs 240 random cases against the plain C
  blit at start-up (clips, both methods, pre-shifted) and logs "astamp
  self-test: N bad".
- **Cache check by serial:** `atari_gfx_serial` moves on any palette or
  colormap change (cmap.c alloc_colormap); a canvas whose `ok_serial`
  matches is current: one compare instead of the colormap peek.
- **Pre-shifted small sprites** (`make_pre`, canvases <= 16 px wide and
  <= 16 rows, pool 240 KB): 16 shifted copies, drawn by astamp with 4 or 8
  word operations a row - stars, ion trails, small shots. Of ~7.6 sprites
  a frame in the benchmark 5.3 are star stamps; they call astamp straight
  from atari_stars_draw. Dropped when the planar cache is rebuilt.
  `NOPRE.TST`: off.
- **Erase:** `aerase_rects` (astamp.s) clears the rectangle list, one
  BLiTTER fill each (afill's edge path cost ~2000 cycles a small rect).
- **Collisions** (alogic.s, `acoll_skip`): ProcessCollisions' loop skips,
  in assembler, every test element the C loop would do nothing for (same
  rules; the swept-box x test first, with the element's own range kept in
  registers). ~170 cycles a rejected pair instead of ~580. Small gain in
  the benchmark (30 pairs a frame), matters with many elements.
  `NOSWEPT.TST` still gives the plain C loop.
- **Graphics converted at load:** init.c `load_animation` (ships, weapons,
  specials, asteroids, blasts, explosions) and the star stamps call
  `atari_preconvert_frames`: no c2p during the fight (`NOPRECONV.TST`: off).
  Costs ~0.2-0.4 s per ship at load. FPSLOG's first 5 s still read ~18 fps
  in real play: that window contains loading and the next-ship pick
  (longest frame is logged now); the seeded start runs at 28 fps.
- **Text** (font.c `_text_blt`, agfx.c `atari_text_begin/_char`): on the
  screen, one set-up per string (scissor, backing pen, clip), then per
  glyph only the cached 1-bit mask and `atext`. No draw command, no
  BoxIntersect call per glyph, ASCII without the UTF-8 decoder. Needs a
  solid backing and DRAW_REPLACE, else the old path (`NOTEXT.TST`: old
  path). atext skips blank mask words and the second group when nothing
  spills. Glyph cache hash was colliding (fc >> 4 with 20-byte TFB_Chars).
  Fixed on the way: the gradient-backing glyph path drew uninitialised
  planes.
- **Partial menu redraws** (widgets.c `Widget_DrawMenuScreen`, agfx.c
  probe/band): every child is first drawn in *probe* mode (draws to the
  main screen are hashed and their rows noted, nothing is drawn); children
  whose hash differs from last time give row bands; per band: clip to it
  (`atari_set_band`), background stamp, then the children reaching into
  it. setupmenu.c asks for a full page after a page change
  (`atari_menu_full`). `NOPARTIAL.TST`: always full.
- ScreenTransition returns at once (there is no cross-fade; it was 0.5 s
  of waiting on every screen change). c2p for opaque images without the
  mask lane (`c2p_row_op`, 48 instead of 66 cycles a pixel).
- Tried: compiler flags (-O3 +2% for +140 KB, -Os -6%, -fno-ivopts -2%):
  staying with -O2.
- tools: `pf.sh [flags]` (seeded profile: cycles/frame, calls/frame,
  cycles/call per function), `profhot.py PROF FUNC [min%]` (hot
  instructions), `menutime.sh` (setup redraw times + screenshots
  /tmp/menu1.png, menu2.png), `pfm.sh [script]` (profile one setup
  redraw; SKIP/N pick which). build.sh removes dist/UQM.PRG before it
  starts (stage 5), so a failed compile, vasm or link step cannot leave
  the old program behind; use `set -o pipefail` when piping its output.

Profile now (seeded, ~240k cycles/frame): RedrawQueue 10%, astars_layer
8.5%, astamp 8% (half of it the blitter), PreProcess 4.5%,
atari_stars_draw 4.3%, acoll_skip 4%, ProcessCollisions 4%,
tactical_intelligence 3%, square_root 2.7%, async_rows 2.5%.
