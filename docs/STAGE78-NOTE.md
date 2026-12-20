# UQM -> Atari STE: stage 78 note (20 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## More of the C code measured against hand-written assembler
Each hot spot was timed both ways first. gcc's code turned out close to
hand-written for straight-line code; the gains are in loops, and those
were taken:
- **Hyperspace's stars**: drawn in one assembler loop, and their twinkle
  stepped in one go when frames were skipped.
- **Gravity** (planets in battle): the check of every object in
  assembler.
- **Game state reads** (used everywhere): in assembler.

In Hatari at 8 MHz (stage 77 -> 78):
- Hyperspace: about 4.5 % less work a frame.
- Super Melee: 35.8 -> 36.0 fps.
- Everything else as before.

## What to look for
1. Everything looks and plays exactly as before.
2. If anything ever looks wrong, an empty file next to UQM.PRG switches
   each part back: NOAMIX.TST and NOTWJUMP.TST (hyperspace's stars),
   NOAGRAV.TST (gravity), NOAGSTATE.TST (game state reads). Say which one
   fixes it.
