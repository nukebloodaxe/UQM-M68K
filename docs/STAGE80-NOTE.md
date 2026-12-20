# UQM -> Atari STE: stage 80 note (21 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## Quicker text
Drawing text spent twice as long on bookkeeping per letter as on the
letters' pixels. That per-letter work is now one assembler loop.
The letters are exactly the same; menus and other text screens redraw
quicker.

In Hatari at 8 MHz (stage 79 -> 80):
- Setup menu, a key press: 7-16 % quicker (e.g. 0.18 -> 0.16 s).
- Setup menu page: 0.73 -> 0.68 s.

## What to look for
1. Text looks exactly as before.
2. If any text ever looks wrong, an empty file NOATR.TST next to
   UQM.PRG switches back to the old way. Say if it fixes it.
