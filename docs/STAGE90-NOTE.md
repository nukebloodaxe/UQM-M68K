# UQM -> Atari STE: stage 90 note (26 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. UQM.PAK is stage 83's.

## Please replace older builds: a disk write could be lost
Two of DharkStar's stage 89 logs have holes: pieces of the file were never
written. It fits this: when a hard disk read ends without the drive's
"finished" signal, the drive is still busy with it and ignores the next
command - here the writing of the log. **It could hit a saved game too.**
Older stages have the same weakness, though none of their logs shows it.
The game now makes sure the drive is listening again before anything else
uses the disk.

DharkStar: please check that your saved games from the stage 89 runs load,
and run a disk check on that partition if you have a tool for it.

## What else
- **Two speeds**: his drive answers a read that continues the last one much
  sooner than any other. Stage 89 did not know; it made loading slow and
  hit the bottom border.
- **The bottom third while loading**: reads now keep clear of that line.
- **Conversations**: the alien's pictures are read before it appears, not
  while it moves.
- **Modules on their own terms**: two of stage 89's changes for Pack had
  slowed Modules down. Pack and Modules now have their own rules for
  memory and polling, and every build is tested with all three settings.

On the model of his STE, now with his drive's measured times:

| | 87 | 89 | 90 |
|---|---|---|---|
| Pack: late colour changes | ~5550 | ~1130 | ~680 |
| Pack: bottom border lost (frames) | ~91 | 36 | ~15 |
| Modules: late colour changes | ~3060 | ~1200 | ~415 |
| Modules: bottom border lost (frames) | ~74 | ~43 | ~13 |

## Not solved
- Modules at full rate still take 28 % of the CPU: conversations run at
  ~14 pictures a second, 25 with Pack.
- A few streaks are left. 60 Hz gains less than 50 Hz.
- A real STE has not run it yet.

## For DharkStar
1. The same three runs, Modules first.
2. The logs, please.
