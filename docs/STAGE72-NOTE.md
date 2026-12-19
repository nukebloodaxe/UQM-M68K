# UQM -> Atari STE: stage 72 note (20 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.
Please test at the default **50Hz 240** display.

## Thank you, DharkStar
Your stage 71 report found a real bug, and the log showed exactly where.

## What went wrong in stage 71
Stage 71 fixed the streaks by keeping the CPU busy with the colour
changes for the whole picture, about 7 ms each frame. During that time
the keyboard chip couldn't be read. The keyboard and joystick send a
byte about every 1.3 ms, so bytes got lost:
- a joystick message missing its first byte was read as a key press, and
  "up" is the same code as **Esc**, which cancels the menu ("menu
  skipping");
- a lost "released" message left a key or the stick held ("input
  repetition").

In the emulator, with keys pressed every 20 ms, 228 bytes were lost
this way.

## The changes
- **The keyboard is read in between colour changes** when there's time
  to spare. Same test: 0 bytes lost, and still no late colour changes.
- **If a byte is ever lost anyway**, all keys and the stick are let go
  and the joystick's position is read again, so nothing stays stuck.
- **The joystick in menus** steps once per push. Holding it for a full
  second (instead of half a second) starts the auto-repeat, so long
  lists still scroll. The keyboard works as before.
- **The busy mode starts less often** and stops sooner, which gives the
  menus back some speed.
- **The log now records** how close the colour changes come to being late
  on your STE, frame by frame, and whether any keyboard bytes were lost.

## Your question: why so much loading?
Everything the game uses adds up to far more than an STE can hold. The
graphics pack alone is 32 MB, and the Commander's speech is almost
8 MB. In a conversation your log shows about 0.8 MB free, which is
roughly a minute of music at the default quality. So the music and
speech are streamed: about 12 KB a second for music and 6 KB for
speech. Two ways to load less:
- the **6258 Hz music pack** halves the music's reads;
- **turning speech off** removes its reads entirely.

Keeping a short tune whole in memory when it fits is on the list for
later.

## What to look for
1. Menus with the joystick: one step per push? Any skipping or
   repeating left?
2. Do the conversations still look as good as in stage 71?
3. The UQM.LOG lines:
   - **"input: keyboard ACIA overruns"** should be 0 or close;
   - **"bands: frames by their least first-look margin"** shows how much
     time your STE has for each colour change;
   - **"bands: CPU slowed ... chained"** shows how often the busy mode ran.
