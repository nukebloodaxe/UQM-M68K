# UQM -> Atari STE: stage 91 note (27 Dec 2026)

**Corrected 28 Dec 2026:** the explanation given here for the lost disk writes
is wrong or not enough: the holes are back in DharkStar's stage 91 logs. See
RESEARCH-92.

**Copy UQM.PRG** from the tar's `game/` folder. UQM.PAK is stage 83's.

## Why the Pack run was so bad
One picture in the intro set off a fault in the display code: a slow moment
from the disk switched on an emergency mode, and with that picture the mode
kept itself on, for about 40 seconds. Reads were then also started at the
wrong time. DharkStar's Pack run watched far more of the intro than his
others did.

The fault is older than stage 90 and not really about Pack. The script I
compare builds with skipped the intro, so I missed it. It now plays menus,
intro and two conversations, and before the fix it gave the same figures as
his log.

On the model of his STE, stage 90 -> 91, same session:

| | Pack | Modules | Modules 6 kHz |
|---|---|---|---|
| late colour changes | ~3070 -> ~730 | ~620 -> ~810 | ~680 -> ~720 |
| bottom border lost (frames) | ~35 -> ~17 | ~18 -> ~20 | ~13 -> ~14 |

Modules did not really get worse: the difference is one load at the main
menu that falls well or badly by chance, in both builds.

## The missing pieces in the log
My stage 90 explanation was wrong, and that fix did not work. What fits the
logs best, though I cannot measure it from here: his SD drive says "done" before it has saved, then saves for up to
3.4 seconds. The game grew impatient with the next read, reset the drive,
and the unsaved data was gone. **It could hit a saved game.** Now the game
waits. It also writes its log far less often.

## Not solved
- If the drive takes seconds over a write, the music can stop briefly.
- After a freeze, up to the last minute of the log can be missing.
- Modules at full rate still make conversations run at ~14 pictures a
  second (25 with Pack).
- A real STE has not run it yet.

## For DharkStar
1. The same three runs, Pack first, and please let the intro play through.
2. The logs, please. Leave the game through the menu, so that the log's end
   is written.
3. Please check that saved games from stages 89 and 90 still load.
