# UQM -> Atari STE: stage 84 note (22 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. UQM.PAK is stage 83's.

## The bottom border on the splash picture
Found, and it was not the second run as such: it could happen in any run.
When the game notices one slow moment on a screen with colour bands, it
handles the bands in a safer way for the next 25 frames. On pictures whose
bands go on below the border (title, main menu, intro) that safer way
forgot to open the border: the bottom 40 lines were black for half a
second. Your UQM.LOG shows two such moments ("52 frames chained").
UQM.LOG could not see those frames as lost; now it counts them.

DharkStar's STE has such a moment at every disk read, so this should be his
"bottom of the screen keeps appearing and disappearing". In our model of
his disk the title and menu had their bottom in less than 1 frame of 4 with
stage 83, and in 19 of 20 now.

## The New Game intro
- The subtitles were painted letter by letter on the screen, twice, for up
  to 0.75 s each. They now fade in and out smoothly over half a second, as
  on the PC, in the colours of each slide.
- The slide is no longer drawn whole again to take a text away.
- After the last slide the game starts about 1.4 s sooner (the tune fades
  with the slide, not after it).
- The title picture no longer flashes in wrong colours as it appears.
- A watched intro could leave the free memory split in two (553 KB the
  largest piece; it came and went from build to build). It is 1067 KB now.
- The intro is ~11 s longer than before: the fades take the PC's time.

## What to look for
1. Title, main menu, intro: does the bottom stay, first and second run?
2. The intro's subtitles: smooth fades, readable on every slide?
3. UQM.LOG: "video total: N frames without the border's interrupt" should
   be 0, or 1-2.
4. If a subtitle looks wrong: an empty file NOSLT.TST next to UQM.PRG
   draws them the old way.
5. Still wanted: DharkStar's logs - stage 84 above all.
