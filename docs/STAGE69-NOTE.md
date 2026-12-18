# UQM -> Atari STE: stage 69 note (18 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## Were we looking at the right thing?
Only partly. Since stage 63 the "late band split" count has fallen from
2.7 % of splits to 0.44 %, and the worst from 24 lines to one line at a
line's end, which you can hardly see. Yet DharkStar sees no change. So
what he sees is probably not those late splits.

**What we never measured:** a band split changes 16 colours just before
a line starts. The game counted a split as "on time" if it got there
before the line began, but never checked when the 16-colour write
*finished*. The gap between lines is ~190 CPU cycles. The wait plus the
write could take ~130 cycles, and on his STE the CPU runs at half speed
while the SD card's data comes in (stage 67 measured that). So the write
could finish ~70 pixels into the line, a different amount each frame.
That is a streak on the left that flickers and moves, exactly how he
described it, and it never showed in any "late" count.

## The change
- **A faster final wait:** for the last moments before the line starts,
  the game checks the beam every 18 cycles instead of every 30, and
  goes straight to the write. The write now finishes ~30 cycles sooner,
  ~60 at half speed.
- **A new log line** measures where each write finished: "bands: on-time
  splits whose colours went in after the line's pixels began: ...". If
  this theory is right, that line will show many, most of them "with an
  own read in flight".

The s03 session is identical to before, and every read matches GEMDOS.
Emulators show 0 on the new line, as expected.

## Please ask DharkStar
Along with the UQM.LOG:
1. **Where** are the streaks? At the left edge of the alien's picture or
   the title picture (where the colour bands are), or all over the
   screen?
2. Do they show in **Super Melee battles**? Those have no colour bands.
3. In **Setup -> Atari STE Options -> Display: 50Hz 200**, is the
   picture steady and the bottom edge clean?
4. With **MUSIC.PAK and the SPEECH folder moved out** of the game folder
   (no disk reads while playing), do the streaks go away?
5. Does **DISPTEST.PRG** look steady at 50Hz 240?
6. A short **phone video** of the screen would tell more than any log.
