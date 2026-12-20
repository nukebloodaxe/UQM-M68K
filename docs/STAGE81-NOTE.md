# UQM -> Atari STE: stage 81 note (21 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## Collision checks in crowded battles
Every frame the battle checks each object against all the others. In a
crowded fight most of those are ion trails and explosions that can never
collide. The checks now use a list of only the solid objects, with their
positions kept, so the rest are never looked at. The results are exactly
the same as before; every check of a frame of the last battle matches.

In Hatari at 8 MHz (stage 80 -> 81):
- The last battle: 81.9 -> 80.7 ms a frame (about 1.5 % quicker).
- Super Melee: unchanged (its battles are small; the old way is kept there).

## What to look for
1. Battles play exactly as before.
2. If a battle ever plays differently, an empty file NOBP.TST next to
   UQM.PRG switches back to the old checks. Say if it changes anything.
