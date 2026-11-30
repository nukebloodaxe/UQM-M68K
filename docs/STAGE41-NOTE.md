# UQM -> Atari STE: stage 41 note (1 Dec 2026)

Stage 41's full record is `docs/stages/STAGE-41.md` inside `uqm-ste-stage41.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged.

## The intro's music
The intro plays its tune "once", and the STE stopped a tune played once at the end of the song: 138.5 s in, on "We can finish only the skeleton of one starship". On the PC the tune never stops. The MOD ends with a jump back to its 8th pattern, and the PC's MOD player takes that jump even when a tune is played once. The STE now does the same for the two tunes that are played once and loop by themselves: the intro's and the ending's (final victory). Every other tune behaves as before. The victory ditties still end, because the battle waits for them.

Checked in Hatari: a capture of the sound from 125 s to 157 s of the intro matches the tune byte for byte, and loops back at 138.5 s to 57.9 s with no silence. A new tool, `tools/modflow.py`, shows which of the game's 63 MODs loop by themselves.

## Setup: "Atari STE Options"
The page with Battle Speed, Lander Speed and Display (and the PC/3DO choices) is now **Atari STE Options**, both as the button on the main setup menu and as the page's heading. Its description lists what's on it. The text comes from UQM.PAK, so the program renames it as it loads, which is why only UQM.PRG changes.

## The top border at 60 Hz
That won't gain anything, unfortunately. The chip starts the picture at line 63 at 50 Hz and at line 34 at 60 Hz, and no setting at any rate starts it earlier than 34. Opening the top border is a 50 Hz trick: being at 60 Hz when the line-34 check comes makes a 50 Hz picture start at 34, which is 29 lines early. That is exactly where a 60 Hz picture already starts, so a 60 Hz frame has no top border to open. The text you quoted says this itself ("lacks the extra top border lines"). I checked it against Hatari's video code, whose timings come from real machines. 224 lines (34 to 257) stays the most a 60 Hz frame can show.

## Checked
- Luna and the intro sessions, stage 40's program against this one: the game state is identical at 50 Hz and at 60 Hz, the screenshots are the same, and no border switch was late.

## Worth a look in Steem
- New Game and watch the whole intro: the music should run to the last slide.
- Setup: "Atari STE Options".
- Still open from stage 40: the 60 Hz picture, and a 60 Hz-only display if you have one.
