# UQM -> Atari STE: stage 55 note (8 Dec 2026)

Stage 55's full record is `docs/stages/STAGE-55.md` inside `uqm-ste-stage55.tgz`.

**Copy UQM.PRG**, plus the new `README.TXT` and `COPYING` from the tar's
`game/` folder into the folder you hand out. UQM.PAK, MUSIC.PAK, SURF.PAK
and MAINMENU.PAK are unchanged.

## What was lurking (all fixed)
Every test so far ran on one setup: Hatari's 4 MB STE, TOS 1.62, booted in
low resolution, with a complete game folder. Stage 55 tried what a
player's machine and folder can differ in:
- **A 2 MB STE bombed** (two bombs, black screen, machine hung). Now the
  game says it needs a 4 MB STE and shows the free memory. If memory is
  short but not hopeless (AUTO programs, accessories), it warns and lets
  you choose.
- **Starting from a medium-resolution desktop** (common on colour
  monitors) showed garbage: the game never set low resolution. It does
  now, and puts your desktop's resolution back when you quit.
- **Any crash hung the machine**: TOS's bombs appeared with the game's
  interrupts still installed. Now a crash puts the machine back, writes
  the fault and registers to UQM.LOG, and says on screen that the game
  stopped and that UQM.LOG should go with a bug report.
- **No machine check**: an ST, TT or Falcon would have crashed, and a
  Mega STE at 16 MHz or with its cache on would break the timed border
  and colour bands. The game now refuses machines it can't run on, and
  runs a Mega STE at 8 MHz with the cache off, putting it back at the
  quit. (Not tried on a Mega STE: Hatari won't run TOS 1.62 as one.)
- **Missing or broken UQM.PAK**: the game used to drop straight back to
  the desktop. It now says what is wrong: not found, damaged, incomplete
  (a half-finished download or copy), or from another version.
- **A monochrome monitor** now gets a message instead of a dead screen.

## Smaller things
- **MUSIC.LOC**: the sound packs can live in another folder. UQM.PAK is
  32 MB and a stereo MUSIC.PAK is 120 MB, which won't fit together on a
  small partition. It works like SURF.LOC and SPEECH.LOC.
- **SAVE and TEAMS** are created when missing. Unzip tools often drop
  empty folders, and then saving failed.
- **A cut-short MUSIC.PAK** was already harmless (the music past the cut
  just stops). UQM.LOG now says the pack looks incomplete.
- **README.TXT for players**: what's needed, installing, the packs,
  partition sizes, controls, options, what to do when something goes
  wrong, credits and licences. **COPYING** is UQM's licence file: GPL
  for the code, and CC BY-NC-SA 2.5 for the content the .PAK files are
  made from.

- **The rare music "starved fill" (an old known issue) was never a real
  dropout.** It was the silence at the very start of each tune, counted
  while the tune's first data was being read. It's counted correctly now:
  a 4-hour unattended melee soak shows 0, where it used to show 21.

## Checks
- 73 scripted sessions run identical to stage 54: every game-state dump
  (18,666 lines) and all 348 screenshots, pixel for pixel. The border is
  clean in every run, and nothing ran out of memory.
- Super Melee benchmark: 36.4 fps, the same as before.
- Two 15-minute soaks (about 4 hours of melee each): the heap stays
  steady and nothing goes wrong.

## Worth a look in Steem
- Start UQM.PRG from a medium-resolution desktop. The game should be in
  low resolution, and the desktop should be back in medium when you quit.
- Set Steem to 2 MB: you should get the "needs a 4 MB STE" message.
- Rename UQM.PAK: you should get the "not found" message.

## The repository
`UQM-M68K-stage55.tar.gz` is the repository folder, with `.git`. Its
history carries on from stage 54's, and `origin` points at
github.com/nukebloodaxe/UQM-M68K. Overwrite your target folder with it and
push from GitHub Desktop.
