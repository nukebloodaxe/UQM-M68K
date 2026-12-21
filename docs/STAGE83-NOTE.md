# UQM -> Atari STE: stage 83 note (21 Dec 2026)

**Copy UQM.PRG and UQM.PAK** from the tar's `game/` folder. Both changed.

## The main menu
The menu's pulsing highlight was slow to make. Each pulse has 9 steps,
and each step took 0.3-0.45 s to work out, all of them again every time
the cursor reached an item: after a key press the menu stalled for 2-3
seconds. The steps are now worked out when UQM.PAK is built and only
copied in, so a move costs a tenth of what it did. In Hatari the menu's
work over a minute of moving the cursor fell from 41 000 to 4 000 ticks,
and no frame takes longer than 200 ms any more (66 did before).

The highlighted item's colours were also worked out against the colours
at the top of the picture, not where the item is, so its letters could
come out in odd pens. That is fixed.

## Setup
Opening Setup took about 8 seconds, every time. Most of it was the menu
sorting its own text: each new line was compared with every line before
it, letter by letter. A quick index now finds them. Setup's text and
pictures also stay in memory while you are at the main menu. Opening it
now takes about 1.8 s the first time and about 0.6 s after that. The
screens look byte for byte the same.

## Lines in the pictures
The title, the main menu and the intro and ending pictures had thin
coloured lines in places (a green line across the menu's box, a blue one
next to "Super Melee!", red specks under the title). They came from how
the pictures were converted to the STE's colours, not from the display
timing. The new UQM.PAK has them converted without the lines.

## What to look for
1. Moving up and down the main menu: does the highlight follow at once?
2. Opening Setup and going back: quicker?
3. The menu's box, the title, the intro pictures: no thin coloured lines.
4. UQM.LOG has two new lines each time the main menu is left: "main menu:
   entry ... moves ..." (the times, in 1/840 s) and "main menu: N flash
   frames from UQM.PAK". The second should say 0 made.
5. If the highlight looks wrong: an empty file NOMFLASH.TST next to
   UQM.PRG works the steps out as before (slower). If Setup shows
   anything wrong on a second visit: NOSETKEEP.TST.
6. Still wanted: the log of DharkStar's second Mod 6 kHz run ("serious
   graphical issues"), and how the bottom edge looks with stage 82.
