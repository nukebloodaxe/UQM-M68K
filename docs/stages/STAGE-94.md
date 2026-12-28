# Stage 94

## Status entry

- **Stage 94 (28 Dec 2026): the 320 x 200 layout.** David: "It's time to
  investigate a 320x200 resolution build ... identifying section by section
  what needs to be done, and plan accordingly". Setup -> Display -> 50Hz 200 /
  60Hz 200 (and Alternate held at the start) no longer show 200 of the 240
  lines: every screen is laid out in 320 x 200. **UQM.PRG only** (UQM.PAK and
  MODULES.PAK are stage 92's). The section-by-section table and the rules for
  new code: **docs/LAYOUT-200.md**.

  **The game is the same in both layouts.** ScreenHeight is 200 for the
  drawing; the torus, interplanetary space and the lander's surroundings keep
  the 240-line geometry (units.h LOGIC_*). Saves work in both; the sessions'
  dumps are identical but for the battle's zoom.

  What was made:
  - units.h: LOGIC_HEIGHT / LOGIC_SPACE_HEIGHT / LOGIC_SIS_HEIGHT, STE_L200,
    IPY, RADAR_GAP. LOG_SPACE_HEIGHT is a constant now (a variable's
    multiplication before).
  - ste200.c: pictures without some of their rows as they are drawn
    (ste_cut_stamp and its tables: outfit, hangar, Sa-Matra), parts moved
    (ste_part_stamp: Super Melee's buttons), the radar's pictures
    (ste_radar_stamp). No asset file changes.
  - process.c: the view is SPACE_HEIGHT high; at the battle's far zoom and in
    interplanetary flight the display list's lines are squeezed just before
    DrawBatch and put back after it (agame.s afit / afit_back: a still view's
    places are not made again).
  - agfx.c: atari_layout200, atari_layout_hook (setup.c: the status window,
    the battle panels' halves), the frame snapshot dropped at a change.
  - restart.c: the selected item's flash moved with the picture when Setup
    changed the layout; the pack's flash frames found 20 lines higher.
  - CROP200.TST (with L200.TST): stage 93's cropped 200 lines.

  **Battle speed** (dbench, seeded): 36.5 fps at 200 lines, 35.7 at 240
  (stage 93, 240: 35.5).

## Mistakes to keep in mind
- **The context's origin is the screen frame's hot spot, one for all
  contexts.** SetContextOrigin left on in the lander's frame moved the map and
  the panels too (a black strip under the moonbase's map). Only round the
  draws that want it.
- **The display list holds the ~240 stars.** The first ste_fit_prims walked
  them: 27.0 fps instead of 36.5, every picture and every dump right. Only
  dbench showed it: **run dbench at 240 and at 200 after touching a frame.**
- strun.sh without PRG= runs game/UQM.PRG, not port/dist's.

## Checked
- fullsuite.sh at 240 lines, 82 tests, 0 failed (stage 93's PRG with Pack
  against this one with Modules; every tune; rt_battle x 4).
- l200.sh, 71 sessions at 200 lines against stage 93 at 240: 70 the same state
  in every dump, every one to its end. The one that differs, s08_autopilot,
  steers the Starmap's cursor by pixels; with 20 or 21 steps up for its 25 it
  runs to its end too.
- After those runs one line of drawing was added (the black under a module's
  price, outfit.c): s03, s13, t_sbase2 at 240 and s03, s13 at 200 again, the
  same.
- Looked at: ~130 shots at 200 lines; text and pictured menus and scans; Setup
  from 240 to 200 and back while running.
- Real clock, Hatari, Modules, intro + two talks: 50 Hz 490,830 and 60 Hz
  590,641 band splits, 0 late.
- Steem SSE 4.2.1 (TOS 2.06) at 50Hz 200: two talks, 230,329 splits, 0 late;
  Super Melee's menu.
- dbench: 35.7 fps at 240, 36.5 at 200, the same battle state.
- Not on a real STE.

## Next
- DharkStar and DarkLord: 50Hz 200 / 60Hz 200 is the picture for monitors that
  do not take the overscan; ask them to try it first.
- The three screen buffers are still 240 lines high: 40 x 160 bytes each could
  go to the heap (~25 KB) when the game starts at 200 lines.
- 60Hz 224 still leaves out 16 of the 240 lines; the layout could be made for
  224 the same way (ScreenHeight 224) if anyone misses them.
