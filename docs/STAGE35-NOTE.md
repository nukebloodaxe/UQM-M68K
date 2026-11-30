# UQM -> Atari STE: stage 35 note (24 Nov 2026)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage35.tgz` ("Stage 35" in Status and its own section).

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged.

## Your Steem finding
**The black lander picture at Luna.** I reproduced it in Hatari: at the first landing in a system, the radar box under the menu (the lander, its crew pods, the MIN/DAT gauges) was almost all black. A second landing was fine. Picture: `eval/stage35_radar.png` (PC, stage 34 first landing, stage 34 second, stage 35 first).

The cause was a missing picture, not missing colours. Since stage 33 the lander's graphics load when the lander goes down, which saves time in every orbit where you don't land. But the landing-site picker draws the lander in the radar box *before* that, so its picture wasn't there yet. Only the parts drawn later (crew, engine) showed. Now the picker loads the lander's picture itself, and the rest still loads at the landing.

## Found and fixed on the way
**The save/load screen had no lander picture** when you saved outside a planet's orbit: in interplanetary space, hyperspace, the starbase, or Load Game from the main menu. It's the same cause, and it has been there since stage 24. The picture is now loaded for that screen and freed when you leave it. Before/after: `eval/stage35_summary.png`.

## Done
1. **Hyperspace:** the window's black middle is now cleared instead of copied from a saved picture. That is about 2% of a frame, and the pictures are identical.
2. **Orbit entry:** the shade table skips repeated light levels. That saves about 0.04 s, and the pictures are identical.
3. **A test tool (`blackcheck.py`)** puts the PC's screenshots next to the STE's and lists places the STE leaves black. It catches your lander bug, and in the 32 sessions run here it finds nothing else (apart from one title screenshot taken mid-fade).

## A correction to the stage 34 note
SURF.PAK saves the orbit's terrain (about 6 s). It does **not** make the lander's own close-up surface. That is still made in the orbit's spare time: about 11 s of work on Luna, with or without the pack. If you land quickly, you may wait a few seconds after the lander goes down.

## Checks
- 31 test sessions match the PC original exactly. The 32nd, t_setup, has no PC counterpart, and its screenshot equals stage 34's. The 31 include the Luna and moonbase runs, the starbase, hyperspace, Fwiffo, the encounters, QuasiSpace, saves and loads, and several orbits and landings. There are no out-of-memory lines, and the bottom border opened in every frame.
- Screenshots match the previous build in hyperspace, interplanetary flight, the lander and Luna's return.
- Super Melee is unchanged: 36.4 fps and the same state hashes.

## For David
1. Copy UQM.PRG. Go to Luna at the start and land: the radar box should show the lander, the gauges and "MIN DAT" straight away.
2. Optional: save from the starbase or hyperspace. The summary should now show the lander.

## Measured and left
- The lander's surface takes about 3800 cycles a cell. A faster pen lookup would need a 128 KB table.
- Hyperspace (about 17 fps) is limited by the BLiTTER's star stamps, as in stage 31.
- The status panel's thin lines take about 0.02 s per redraw.
