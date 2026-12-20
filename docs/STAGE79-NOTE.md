# UQM -> Atari STE: stage 79 note (21 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## The C code reviewed for old algorithms
The places a player waits were measured and the code behind them read.
Two leftovers from the original were found and replaced:
- **Loading a saved game**: the save file was read one byte at a time
  through the whole file layer. Now it is read in one go and parsed from
  memory.
- **The save / load list**: it tried to open all 50 slots, empty ones
  too. Now it only opens the slots that have a file.

In Hatari at 8 MHz (stage 78 -> 79):
- Loading a game from the list: 1.51 -> 1.11 s.
- Opening the save / load list: 1.17 -> 1.06 s.
- Everything else as before.

## What to look for
1. Saves load exactly as before, only sooner.
2. If anything ever goes wrong, an empty file next to UQM.PRG switches
   each part back: NOLBUF.TST (reading the save file), NOSLOTSKIP.TST
   (the slot list). Say which one fixes it.
