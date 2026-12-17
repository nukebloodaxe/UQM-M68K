# UQM -> Atari STE: stage 68 note (17 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## What stage 67's log showed
It may not look different yet, but the numbers moved a lot:

| | Stage 66 | Stage 67 |
|---|---|---|
| Late band splits | 1098 of 94 035 | 599 of 121 895 |
| Late in the Ur-Quan conversation | 1050 | 195 |
| Worst lateness | 25 lines | 5 lines |

**The measurement:** "the DMA's bus use leaves the CPU 51%". While the
SD4ST+ Mini's data is arriving, his STE runs at half speed. That's what
emulators don't show.

**The cause of what's left:** nearly every remaining late split was
marked "o" (the game's own read running) and exactly one line late. The
game already arms the band splits a line early while a read is running,
but it decides that when it arms each split. A read started partway
down the screen found the next split already armed the normal way, and
that split then missed at half speed. That's one late split per read
start, and the game made about 540 reads.

## The change
The game now starts its reads only once the frame's band splits are all
done, in the gap below the bands. The next frame then starts with the
read already running, so every split is armed early. A read waits at
most 40 ms for that gap, then starts anyway. During normal play the
game checks the sound constantly while it sleeps between frames, so it
should hit the gap almost every time.

Tested in Hatari: 0 late splits, the bottom border opened every frame,
every read matching GEMDOS, and the s03 session identical to before.

## For DharkStar
A stage 68 run with UQM.LOG. Look for:
- **The late total** (599 last time) and "during stream reads" (416):
  both should be close to 0.
- **"held for the band chain's end ... started anyway M times":** M
  should be small.
- **The music sector 11641993**, which has failed in all four runs: the
  "no end" line now includes the read's length ("x n").
