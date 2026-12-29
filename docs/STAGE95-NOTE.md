# UQM -> Atari STE: stage 95 note (30 Dec 2026)

**Copy UQM.PRG** (UQM.PAK and MODULES.PAK are stage 92's). New:
**SNDTEST.PRG**, a small sound test for DharkStar - next to UQM.PAK.

## Fixed (DharkStar's reports on stage 94b)
- **The two bombs after QUIT.** Ours since stage 91; harmless, gone.
- **Flicker in the menus.** It was Setup reading all its pictures (500 KB) over
  the main menu. It reads one page's now, on a black screen, and opens ~2 s
  sooner. The "out of memory" line in his Pack log was the same thing.
- **Flicker in the intro** at 50Hz 200 / 60Hz 200: one picture could keep a line
  in the wrong colours for ~12 seconds.
- **Sound:** speech and music at 6258 Hz have much less fizz.

## Not certain: the crackle
The fizz may be what he hears, or the machine or loudspeaker may do it.
SNDTEST.PRG finds out: which of the sounds 1-6 crackle, and do D (disk reads)
or V (quieter) change it?
