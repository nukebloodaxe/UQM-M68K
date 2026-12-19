# UQM -> Atari STE: stage 75 note (20 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## The Ur-Quan's eyes over the subtitles
Fixed. The fix from stage 20 (each eye frame drawn together with the
text, off screen) needs a small work area in memory. Stage 74's new
habit of reading a conversation's music whole at the start left too
little memory for it, so the game quietly fell back to drawing the eyes
straight over the text. The work area is now set aside when a
conversation begins, before any music is read in, and a tune is only
read whole if all of it fits with room to spare.

## What to look for
1. The Ur-Quan probe's subtitles stay whole while the eyes move.
2. In UQM.LOG, the line **"comm: N stamps composed with the subtitle, M
   drawn without"**: M should be 0.
3. At a page change the old text can be seen half wiped for a frame -
   say if that bothers you; it can be done off screen too.
