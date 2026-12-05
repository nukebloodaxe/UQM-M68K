# UQM -> Atari STE: stage 51 note (5 Dec 2026)

Stage 51's full record is `docs/stages/STAGE-51.md` inside `uqm-ste-stage51.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are stage 50's, unchanged.

## Your items
- **The intro's music and "Atari STE Options"**: both were checked in Hatari in stage 50 and work. Nothing more is needed from you.
- **UQM.LOG**: done as you asked. A conversation's log lines (about 8–10) are now kept in memory and written in one go when the conversation ends. Everywhere else it still writes a line at a time. Errors are always written at once. If the game crashes in the middle of a conversation, that conversation's lines are lost. In s03 the log went from 235 disk writes to 168.

## A bug found on the way: every quit crashed
Testing the log change turned up a bug that has been there since stage 1: **every quit ended in a crash**. The program goes back to user mode as it exits, but it did so on the wrong stack, so its last return jumped to a bad address. Hatari quietly caught it and carried on to the desktop, which is why it never showed. On a real STE (and perhaps in Steem) it would have shown bombs when you quit with Ctrl+Alt+Undo or from the menu, and UQM.LOG lost its last lines when you quit during a conversation. It's fixed: the program now exits cleanly.

## Hyperspace is about 50% smoother
In hyperspace the game keeps its speed by skipping the drawing of frames when it falls behind. A skipped frame still drew the radar (about 1/6 of a second of CPU per second of flight). On the real clock, frames actually drawn went from **9–10.5 a second to 14–16**. The changes:
- the radar isn't drawn in frames that aren't shown;
- when the radar changes it is redrawn whole. That turned out much cheaper than redrawing it piece by piece, which suits the lander's scan map but not the radar's moving grid;
- the stars' twinkle, the radar's star search and the coordinates in the title bar each cost less.

What you see is the same as before, just more of it. Every scripted session gives the same game state and screenshots as stage 50.

## Every load a little quicker
Memory allocation now keeps a separate list of the large free blocks, so a big request no longer has to step past dozens of small fragments. It picks exactly the same block as before, checked request by request, so memory ends up laid out byte for byte as in stage 50. Loads are a few percent quicker, and a conversation start's allocation time is down by a quarter.

## Worth a look in Steem
- Hyperspace should feel noticeably smoother.
- Quitting (Ctrl+Alt+Undo, or Quit from the main menu) should go straight back to the desktop, with no bombs.
- Still open from stage 40: the 60 Hz picture.
- On a real STE with a hard disk: the "disk:", "border:" and "bands:" lines in UQM.LOG, and how a conversation start, an orbit entry and arriving in a system feel.

## The repository
`UQM-M68K-stage51.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 50's, and `origin` points at github.com/nukebloodaxe/UQM-M68K. Overwrite your target folder with it and push from GitHub Desktop. If you've committed anything yourself on top of stage 50, copy everything except `.git` over your clone instead, then commit and push as usual.
