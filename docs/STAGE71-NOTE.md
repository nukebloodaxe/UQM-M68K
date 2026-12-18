# UQM -> Atari STE: stage 71 note (19 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.
Please test at the default **50Hz 240** display.

## What we tried
Instead of measuring one more margin, we tested the worst case all the
time: an emulator whose CPU runs at **4 MHz** for the whole game. That's
roughly what a hard disk transfer does to the STE's CPU while it runs
(the DMA takes half the bus), but here it never stops.

Stage 70 fell apart there: 9 colour changes in 10 came too late, and the
Commander was a mess of wrong-coloured stripes.

## Why
Each colour change was its own interrupt. Getting into one (saving the
registers, loading the colours, setting up the timer) takes about 570
CPU cycles before it can even look at the beam, and about as much again
to get out. At half speed that's longer than the warning it gets, and a
4-line band doesn't leave room for an interrupt per band.

## The change
- **Chained colour changes:** if a colour change finds the beam almost
  at its line (or past it), the CPU is running slow. From then on the
  game stays inside the interrupt and waits for each next band itself,
  rather than leaving and coming back. It keeps that up for about a
  second after the last slow sign, then goes back to normal.
- **Catching up:** if a band's line has already passed, it skips to the
  next one instead of falling further behind.
- **All three displays:** 50Hz 240, 60Hz 224 and 50Hz 200.

## Results (emulator)
At 4 MHz, colour changes too late:

| Display | Stage 70 | Stage 71 |
|---|---|---|
| 50Hz 240 | 92 815 of 101 459 | 188 of 273 862 |
| 50Hz 240, with hard disk reads | 128 529 of 140 341 | 222 of 385 269 |
| 60Hz 224 | 113 722 of 124 380 | 236 of 344 483 |
| 50Hz 200 | 129 483 of 138 040 | 4 551 of 243 570 |

At 4 MHz the Commander now looks the same as at 8 MHz. At the normal
8 MHz nothing changes: the CPU has plenty of room, so the chain never
starts. Every check against the previous version came out identical.
At 4 MHz the bottom border can't open (that trick depends on exact CPU
timing), but a real STE never runs at a steady 4 MHz like this.

## What to look for
1. Do the conversations (Ur-Quan, Commander) and the title picture
   still flicker?
2. The UQM.LOG lines starting **"bands:"**. If his STE ever runs short,
   a new line appears: "bands: CPU slowed at a first look: N frames
   chained their splits ...". It says how often that happened.
