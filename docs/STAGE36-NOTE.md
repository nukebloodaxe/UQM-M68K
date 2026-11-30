# UQM -> Atari STE: stage 36 note (25 Nov 2026)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage36.tgz` ("Stage 36" in Status and its own section).

**Copy UQM.PRG and UQM.PAK.** MUSIC.PAK is unchanged. SURF.PAK has an optional new version (50 MB, was 36 MB) that makes orbit entries shorter. The old SURF.PAK still works.

## What got faster
All times are from Hatari on an emulated 8 MHz STE, stage 35 → stage 36.

| Where | Before | Now |
|---|---|---|
| Making the lander's surface (Luna, in the orbit's spare time) | 10.9 s of work | 6.7 s |
| The outfit screen opening | 2.9 s | 2.3 s |
| The shipyard opening | 2.4 s | 2.0 s |
| Returning to the starbase menu | ~1.25 s | under 1.1 s |
| The save screen from the solar system (s03) | 2.3 s | 0.85 s |
| The save/load screen, later openings | 1.65 s | 1.35 s |
| Back into the solar system from the starbase | 2.1 s | 1.95 s |
| Orbit entry with the new SURF.PAK | | 0.16 to 0.36 s shorter (Luna, real clock: 6.4 s → 5.9 s) |
| The planet turning at full speed again after an orbit entry (Luna) | 47 s | 34 s |

1. **The lander's surface.** It uses the same algorithm as the PC's, but each point's random variation now comes from a table instead of a multiply. Each point's colour is also worked out as the point is made. The surface is ready sooner, so the planet turns at full speed again sooner and a quick landing waits less. The PC never makes the same surface twice either, so this one can't match it exactly. The terrain looks the same: see `eval/stage36_lsurf.png`, with stage 35 on the left and stage 36 on the right.
2. **Shaded text** (the ship and captain names in the status panel, the PC menus, the outfit screen's stats) costs about 4k cycles a letter instead of about 23k. The pixels are identical.
3. **The starbase, outfit, shipyard and save-screen pictures** are now stored ready to draw in UQM.PAK. The outfit and shipyard pictures are stored in those screens' own palettes. Before, they were converted at every visit.
4. **The save/load screen** used to check all 50 save slots on the hard disk, one failed file open each. It now reads the save folder's list once.
5. **The new SURF.PAK** stores each world's terrain finished, so the orbit doesn't have to rebuild it.

## Checks
- All 31 test sessions match the PC original exactly. t_setup has no PC counterpart, and its screenshot matches stage 35's.
- Every frame of the bottom border opened, and there are no out-of-memory lines.
- I compared 158 screenshots with stage 35's. The only differences are inside the lander's surface view, which is the new random terrain. The text, menus, starbase screens and save screens are pixel-identical.
- Super Melee is unchanged: 36.3 fps and the same state hashes on all five benchmarks.
- With the new SURF.PAK, all 8 worlds and 4 gas giants checked give the same terrain, light map and random state as generating them.

## For David
1. Copy UQM.PRG and UQM.PAK, and optionally the new SURF.PAK.
2. Land on Luna: the terrain should look like before.
3. At the starbase, open the outfit screen, the shipyard and the save screen: they should be the same pictures, sooner.

## Tried and dropped
- I tried a faster malloc. It picked exactly the same blocks, but it was slower overall.
- Keeping image headers and the lander font between uses changed the order of memory blocks. Later conversations then took up to 0.2 s longer, so I removed both.
