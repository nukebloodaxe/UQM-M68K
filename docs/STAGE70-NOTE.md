# UQM -> Atari STE: stage 70 note (19 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.
Please test at the default **50Hz 240** display.

## What DharkStar's answers told us
Thank you, they settled it:
- **Nothing in Super Melee, and DISPTEST steady:** the cause is the
  colour bands. In conversations and on the title picture the game
  changes the 16 colours every 4 lines, timed to the beam.
- **50Hz 200 the same:** it isn't the bottom border.
- **Better without music and speech, but the Commander still flickers
  throughout:** it isn't only the disk.

## The problem
Each colour change has to land in the short gap between two lines.
Measuring in the emulator showed the game reached that gap with only a
few dozen CPU cycles to spare. On a real STE that is easily lost:
- the chips' timing differs slightly from emulators;
- the CPU may be part-way through a long instruction (the Commander's
  colour animation uses plenty);
- the disk transfer slows the CPU to half speed.

Then the change comes a little late. Because the bands are only 4 lines
tall, a line shown in the next band's colours is a full-width streak.
When the change lands part-way along a line, the streak starts at a
different place each frame. Disk reads make it worse.

## The change
- **A whole line of margin:** every colour change now starts a line
  early and waits for its moment, about 500-600 cycles to spare instead
  of a few dozen.
- **Timer set up first:** the timer for the next change is set at the
  start of each one, so nothing afterwards is in a hurry.
- **Same for the bands below the border:** the bands below the bottom
  border (title picture) get the same margin.
- **50Hz 200:** keeps stage 69's timing for now; the emulator behaves
  differently there and I haven't found why yet.

Emulators show 0 late colour changes and 0 mid-line ones, including
with a slow-disk simulation. The game plays the same as before, and
every read still matches GEMDOS. Banded screens use about 8 % more CPU.

## What to look for
1. Do the conversations (Ur-Quan, Commander) and the title picture
   still flicker?
2. The UQM.LOG. The new line "bands: margin at the split's first look"
   shows how much room the colour changes had on his STE.
