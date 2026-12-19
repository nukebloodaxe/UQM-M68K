# UQM -> Atari STE: stage 74 note (20 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## Less disk reading in conversations
Following DharkStar's question about all the loading:
- **A conversation's music**, when it fits in memory, is now read in one
  go at the start and played from RAM, with no more disk reads while the
  conversation lasts.
- **Speech** is read a whole reply at a time when it fits, instead of in
  small pieces while it plays.
- **Long ones** (the Commander's tune is over 2 MB) still stream as
  before.

In the emulator a test run's conversations made about half as many disk
reads (817 down to 414), with no late colour changes and no gaps in the
sound. Memory is left as it was afterwards.

## What to look for
1. Do the conversations flicker less?
2. In UQM.LOG, the line **"sound: held whole in RAM"** says how many
   tunes and speech replies were held, and how many still streamed.
3. Stage 72's questions still stand: joystick menus, and the
   **"input:"** and **"bands:"** lines.
