# UQM -> Atari STE: stage 89 note (24 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. UQM.PAK is stage 83's.

**Stage 88 was wrong, and the cause was my model of DharkStar's hard
disk.** I had it answering at once and sending slowly. His drive waits 6-9
ms, then sends very fast. Stage 88 began its reads at the bottom of the
screen, so on his machine the data came in just as the next frame's colour
bands were drawn.

David's worry about the smaller reads was right as well: cutting them up
made more commands, and each one was another chance to hit the bands.

## What stage 89 does
- Music and speech reads are one command each again, and bigger. All in
  all 1135 commands where stage 88 had 1978 (the old way 810: pictures
  under colour bands still load in parts).
- The game **measures the drive while it runs** and sends each command early
  enough that the data lands where no colours change.
- Stage 87's protection is back for reads that still land wrong.

With the model corrected, stage 88 fails in it as it did for DharkStar:

| Two conversations, Music = Pack | 87 | 88 | 89 |
|---|---|---|---|
| late band splits | 14 | 2532 | 1 |
| late colour changes, whole run | 5929 | 2690 | 428 |
| bottom border lost (frames) | 93 | 78 | 22 |

A real STE has not run it yet.

## Not solved
- Menus, title and intro can still streak a little while pictures load.
- A conversation starts later than in stage 87: ~0.4 s (Pack), ~1 s
  (Modules).

## For DharkStar
1. The same three runs, Pack first. Is it better than **stage 87**?
2. The logs, please: the lines "disk: the drive: ..." show how his drive
   really answers.
3. If it is worse: one Pack run with an empty file NOGAPRD.TST next to
   UQM.PRG (reads as in stage 87).
