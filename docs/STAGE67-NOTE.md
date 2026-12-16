# UQM -> Atari STE: stage 67 note (17 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## What stage 66's log showed
**My driver theory was wrong.** The new "mfp:" lines show PP's ACSI
driver installs no interrupt and no timer or VBL hook. Stage 66's
switch-off had nothing to switch off.

**What did improve in that run:** the music starved 41 times instead of
1311, and only one read never ended. That read was at the same sector
as in stages 64 and 65.

**The pattern in the late splits:** they come in runs where every one
interrupted the same instruction, up to 30 times in a row. One long
hold makes a split late. The old catch-up then fired the next split
straight away, late again, and so on to the bottom of the window. The
game's own code got no time at all in between. One hold became a whole
frame of wrong band colours.

## The change
- **The snowball:** when a split is so late that the next split's line
  has already gone by, the game skips ahead. Those bands keep this
  frame's colours, just as late splits would have left them, and the
  CPU goes back to the game.
  - Tested in Hatari with a simulated driver holding the interrupts:
    late splits fell from 21 312 to 8 726, and give-ups from 46 to 7.
- **Better evidence:** each late split in UQM.LOG now says how late it
  was and what was going on. "o" means the game's own disk read was
  running, "d" the driver's read, "b" the BLiTTER.
- **A measurement:** while the game waits for its own reads, it now
  measures how fast the CPU runs while data is arriving versus while
  the SD card is still thinking. If the DMA slows his STE, the new
  "the DMA's bus use leaves the CPU P%" line will show it.

The s03 session is identical to before, and every read matches GEMDOS.

## For DharkStar
A stage 67 run with UQM.LOG. The lines that matter:
- "bands: N splits skipped", and the late total.
- The letters after each number in the "interrupted" lines.
- "the DMA's bus use leaves the CPU P%".

He should also say whether the Ur-Quan conversation looks better: with
the skip, a bad moment should cost part of one frame instead of a whole
one.
