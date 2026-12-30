# Stage 96

## Status entry

- **Stage 96 (30 Dec 2026): David's stage 95 reports, both of the 200-line
  layout (stage 94).** **UQM.PRG only.**

  1. **The shipyard "far slower than it ever has": fixed.** animatePowerLines
     draws the hangar's frame 24 anew at each colour step, 15 a second. At 240
     lines that is agfx.c's list of its 969 pixels (sparse_stamp, stage 18); at
     200 ste_cut_stamp drew it as clipped strips, which the list refuses: a
     c2p of the whole frame and a dozen blits, ~0.3 s a step. ste_cut_cycle
     (ste200.c) hands the rows to leave out to sparse_stamp (atari_sparse_cut),
     which makes the list without them; strips only until it can (the first
     draw). Same pixels. For the same steps, DoModifyShips:

     | session | 240 | 200, stage 95 | 200, stage 96 |
     |---|---|---|---|
     | t_modules | 4155 ms | 12120 | 4075 |
     | s13_allies | 18125 | 58900 | 17800 |

  2. **The outfit's modules: the second line of a name over the last one's:
     fixed.** At 200 lines the names sit 6 lower, so their second line is in
     the radar's place, which DrawModuleStrings did not clear (names are
     letters with holes). ste_radar_stamp clears all 11 rows in grey now
     (RADAR_NAME_ROWS, 6), so the ships' names and the 3DO menus' too.
  3. Found on the way: the selection's flash took that line with it (SetFlashRect
     starts below it now), an empty slot's box was 6 rows taller than a
     module's, and the black under the price went a row below the radar's place
     and stayed there.

## Checks
- t_modules (new): 20 steps through the modules and the hangar, all shots
  looked at; the power lines the same pixels as stage 95's.
- tprofcmp.py (new) over 77 sessions of stage 94b: the shipyard's two screens
  were the only ones over 5 % slower at 200 lines than at 240.
- 27 sessions at 240 and 200 lines: dumps the same as before, 0 late splits;
  622 shots: only the names' second lines and the dash differ; no screen over
  5 % slower at 200 lines (tprofcmp.py).
- Steem SSE, 50Hz 200, t_modules (steemrun.sh takes SAVES= now): DoModifyShips
  4055 ms, as Hatari; 1 late of 7,400. quitchk.sh: Pterm (0).
- Not run: all of fullsuite.sh / l200.sh; a real STE.

## Mistakes to keep in mind
- **The dumps and the pictures do not see time.** Stages 94-95 passed every
  session with a shipyard up to 6 times slower. After a change of the layout:
  tprofcmp.py on l200.sh's folder.
- **atari_stamp_lean (stage 37) is a second way to the screen**: the first
  version left a whole copy of the power lines in the hangar, drawn there. What
  atari_stamp must see first has to be refused in it.
- Fixing the text made the flash's fault plainer (a light bar): look at a
  flashing thing in both its states.

## Next
- DharkStar's stage 95 / 96 logs and SNDTEST's answers (STAGE-95 "Next").
