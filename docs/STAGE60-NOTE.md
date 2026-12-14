# UQM -> Atari STE: stage 60 note (15 Dec 2026)

**Copy UQM.PRG and README.TXT** from the tar's `game/` folder. UQM.PAK
and the sound packs are unchanged.

## What DharkStar saw, and what it is
- **Text cut at the top (50Hz 200).** The game is drawn for 320 x 240;
  a 200-line picture leaves out 40 lines on every screen. Conversations
  left out rows 0-19 of 240, and most aliens' subtitles start at the
  window's top row, so their first line was cut; the answers ran 12
  lines past the bottom too. Now the subtitles start inside the shown
  lines and the answers scroll before its end. Other screens still leave
  out their top (the starship's screens: the title bar with the ship's
  name) until the 320 x 200 layout.
- **Streaks.** 96 % of his late colour changes happen while his hard disk
  is reading: the drive's driver holds interrupts off, and the music and
  speech are read all the time. The game could not place reads well on
  his machine: its estimate of his disk's speed was the slowest read it
  had seen (3.23 x a measured real STE), so it judged that no read could
  fit between frames. It now uses a typical read time, fills the gap
  with as many sectors as fit, and reads in his partition's logical
  sectors (big partitions have 2-8 KB sectors; a part-sector read costs
  the whole sector and extra driver calls).

## For DharkStar
A run with this PRG at 50Hz 200, Alt+Help once in a conversation and
once on the main menu, then quit and send UQM.LOG. The log now says how
long each read took on his machine, which programs are in his AUTO
folder, and his partition's sector size. Please also say which hard
disk interface and driver he uses. The 6258 Hz mono sound packs halve
the reading and are worth a try.

## Your question about gcc
The streaks are not CPU time: they happen while TOS's disk driver holds
the interrupts, whatever our code does. The time-critical paths (band
splits, border, mixer, blits) are already hand-written in hw.s / asnd.s
/ ablit.s; I checked gcc's output for the VBL's sound fill (asnd_vbl):
plain and bounded, no library calls.
