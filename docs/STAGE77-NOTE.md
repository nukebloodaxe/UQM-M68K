# UQM -> Atari STE: stage 77 note (20 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## More of gcc's code in assembler, and a cheaper module player
Measured scene by scene, then the worst costs replaced:
- **The module player** (Setup -> Audio -> Music = Modules / Mod 6 kHz):
  each instrument now has a copy pre-scaled to its own volume. Most
  notes play at that volume, so those skip the volume-table lookup. The
  sound is exactly the same (all 63 tunes checked byte for byte); the
  player costs about a quarter less CPU.
- **A module's start** (entering a system or hyperspace with Modules) is
  about 0.4 s shorter.
- **TOS's own timer and VBL work** (floppy polling, key repeat: nothing
  the game uses) is now skipped everywhere, as it has been in battle since
  stage 3: about 3 % more CPU for the game outside battle.
- **Band splits**: a little less work after each colour change (the
  timing-critical part is untouched).
- **Image conversion**: runs of one colour (backgrounds) convert about
  4x faster. Setup menu pages appear about a third quicker.
- **Speech**: the oscilloscope and the speech slider no longer do slow
  divides.

In Hatari at 8 MHz (stage 76 -> 77):
- Conversation frame, Music Pack: 32.6 -> 30.9 ms; Modules: 60.4 -> 46.3
  ms; Mod 6 kHz: 45.4 -> 38.7 ms; with speech: 45.7 -> 39.6 ms.
- Super Melee with Modules: 25.6 -> 29.0 fps (slowest second 18.9 ->
  21.9); with Mod 6 kHz: 29.2 -> 31.1 fps (slowest second 22.8 -> 24.7).
  With the Music Pack: unchanged (35.8).
- Setup menu page: 1.20 -> 0.79 s (first page), 1.01 -> 0.73 s.

## What to look for
1. Everything looks and sounds exactly as before, only quicker - most
   of all with Music = Modules or Mod 6 kHz.
2. In UQM.LOG: **"sound: module N: region K KB (with the scaled copies)"**
   when a module starts ("no scaled copies" means memory was short and it
   used the old way).
3. If anything ever sounds or looks wrong, an empty file next to UQM.PRG
   switches each part back: NOMODPRE.TST (the module player's old way),
   NOLEANALL.TST (TOS's interrupts outside battle, as stage 76),
   NOC2PUNI.TST (image conversion as before). Say which one fixes it.
