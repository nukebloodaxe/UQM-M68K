# UQM -> Atari STE: stage 40 note (30 Nov 2026)

Stage 40's full record is `docs/stages/STAGE-40.md` inside `uqm-ste-stage40.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged from stage 36.

## 50 Hz v 60 Hz
You were right that the border can be opened at 60 Hz too. It is the same trick with the two rates swapped: at the end of the last normal line (line 233 of a 60 Hz frame) the STE goes to 50 Hz for a moment, so the chip misses the end of the display, and then back to 60 Hz. Hatari shows it working on every frame.

But a 60 Hz frame can't hold 240 lines. The snippet's numbers are right (the display ends at line 234, the blanking starts at 258), but the lines are counted from the top of the whole frame. At 60 Hz the picture starts at line 34, and nothing can make it start earlier. So the most it can show is lines 34 to 257: **224 lines**. Two more lines exist under the blanking, but showing them needs a second switch, which is reported not to work on Atari's later colour monitors, so I left them out.

So at 60 Hz the game shows 224 of its 240 lines, and each screen keeps the lines that matter to it:
- **the space screens** (interplanetary, hyperspace, starmap): the top 224 lines. The title bar and the status panel's menu both stay; the bottom of the space window goes.
- **conversations**: the title bar goes; the subtitles and the whole response area stay.
- **orbit and the lander**: the top 16 lines go; the scan readouts and lander icons at the bottom stay.
- **title, menus, Super Melee, battles, slides**: 8 lines off each end.

It's a new option, **Setup -> Display**: 50 Hz (240 lines, the default) or 60 Hz (224 lines). The change happens at once and is saved.

## A bug found on the way
On the STE, writing the high or middle byte of the screen address clears its low byte. The kernel wrote the low byte first. That never mattered while every screen started on a 256-byte boundary, but some of the 60 Hz views don't. It now writes the low byte last, and in an order that keeps the stage-19 check for half-written addresses working.

## Checked
- Five scripted sessions (Luna, the starbase, conversations, hyperspace, the setup page) were run with stage 39's program and this one. At 50 Hz the game state matches stage 39's exactly and the screenshots are pixel-identical (except the setup page, which has the new line). At 60 Hz the game state also matches exactly. Neither rate had a late border or band switch. I didn't run the full 66-session sweep against the PC original this time; the game logic is untouched.
- The Super Melee benchmark: 36.4 fps at 50 Hz (as stage 39) and 36.1 fps at 60 Hz, with the same state hashes.

## Worth a look in Steem
- Setup -> Display -> 60 Hz. The bottom border should stay open: look at the title, the main menu, a conversation (Hayes), the interplanetary view with a menu open, an orbit and a melee.
- Then back to 50 Hz: everything as before.
- If you have a 60 Hz-only display (an NTSC TV or a scaler that won't take 50 Hz), is the 60 Hz picture steady on it?
