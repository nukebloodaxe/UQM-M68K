# UQM -> Atari STE: stage 66 note (17 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## What stage 65 did on DharkStar's STE
**His hardware:** an SD4ST+ Mini (SD card on the ACSI port) with Pera
Putnik's ACSI driver 1.10m.

**Better:** late band splits fell from 2299 to 1374. The menus are now
nearly clean: 0-38 late per mark, where there were hundreds.

**Still wrong:**
- **The Ur-Quan conversation:** with speech streaming, 1321 splits were
  late, some by 24 lines.
- **Dropped reads:** three music reads never ended, even after waiting
  8 s, and the music starved meanwhile.

**What the log says:** the late splits interrupted ordinary game code
with interrupts allowed: animations, input, the clock, idle wait loops.
Nothing was holding interrupts off. Being 24 lines late takes another
interrupt handler running a long time at the same level as Timer B.
The best guess is his driver handling the drive's "done" signal by
interrupt. If so, its handler runs on every signal of the game's own
commands too, roughly ten per read. If it also answers that signal,
the game's read never sees its end, which would explain the reads that
never end.

## The change
- **The disk interrupt:** while the game sends its own command, the
  MFP's disk interrupt is switched off, and it's switched back on when
  the command ends. The driver never sees the game's commands.
- **Timeout:** back to 2 s. No read that missed 2 s ended by 8 s, and
  the long wait starved the music.
- **New log lines:** two "mfp:" lines near the top of UQM.LOG list
  which interrupts are on and whose code they run (ROM, the game, or
  "below the game" = a driver in RAM), plus the timer and VBL hooks.

Tested in Hatari: no change there, as expected (TOS has no disk
interrupt). Every read identical to GEMDOS, s03 identical to before.

## For DharkStar
A stage 66 run with UQM.LOG, and please include the two "mfp:" lines.
- If "GPIP5 (FDC/HDC)" shows up "below the game", that's the driver's
  handler. The conversation's late splits and the dropped reads should
  then be gone.
- If not, those lines show where to look next.
