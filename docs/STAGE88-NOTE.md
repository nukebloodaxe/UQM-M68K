# UQM -> Atari STE: stage 88 note (23 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. UQM.PAK is stage 83's.

You were right about the disk. In all three of DharkStar's logs nearly
every streak happened while the hard disk was sending data: that takes
almost half the CPU's time away, and the colour changes come late. Music =
Pack reads the most, so it looked the worst.

**Music and speech reads now start where the screen has no colour changes
to make**: below the picture, up to the next frame's first one. In a
conversation, picture loads wait for that place as well.

In a model of DharkStar's STE, late colour changes in two conversations:

| Music | stage 87 | stage 88 |
|---|---|---|
| Pack | 6184 | 1 |
| Modules | 2365 | 24 |
| Modules 6 kHz | 2126 | 24 |

It is a model: a real STE has not run this yet.

## Not solved
- **Menus, title and changes of screen** can still streak while pictures
  load.
- **A conversation takes longer to start**: ~0.6 s with Pack, ~1.1 s with
  Modules.
- **60 Hz** reads as before: its frame is too short for this.

## For DharkStar
1. The same three runs as last time, Pack first. Are conversations clean?
2. Does the longer start of a conversation bother you?
3. The logs, please. To compare, one Pack run with an empty file
   NOGAPRD.TST next to UQM.PRG (the old way of reading).
