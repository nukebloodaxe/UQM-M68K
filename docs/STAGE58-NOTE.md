# UQM -> Atari STE: stage 58 note (13 Dec 2026)

Stage 58's full record is `docs/stages/STAGE-58.md` inside `uqm-ste-stage58.tgz`.

**Copy UQM.PRG, DISPTEST.PRG and README.TXT** from the tar's `game/`
folder. UQM.PAK, MUSIC.PAK, SURF.PAK and MAINMENU.PAK are unchanged.

## What DharkStar's log said
DharkStar held Alternate, so his run used 50 Hz with 200 lines. That
means no overscan, and the STE never switched rate during a frame.
- **The STE itself was clean.** All 9,520 frames were the right length,
  and nothing else touched the video registers.
- **The streaks were the colour bands.** The title, the main menu, the
  intro pictures and the conversations get more than 16 colours by
  changing the palette every few lines, from a raster interrupt.
  - Up to his first Alt+Help (the title and the menu), 3,707 of 40,674
    palette changes came late, 3,404 of them during a disk read.
  - In the game after that, only 143 of 19,627 were late.
  - The worst one was 20 lines late.
- **His hard disk is slow.** Its reads took 2.4 times as long as on his
  HWCHECK run, and one took 320 ms. A real hard disk driver holds off
  interrupts while it reads, which delays the colour changes.
- **On the menu, the music streams from disk** (MAINMENU.PAK).

Hatari reproduced it with the slow-disk model and the menu tune: 7.6 % of
palette changes late, the worst 18 lines (his were 9 % and 20).

## What was wrong, and what changed
- **One late change delayed every later one in that frame.** Each change
  sets up the next one by counting lines from the moment it runs. A late
  one only allowed for one line of its lateness, so the rest of the
  frame's bands came late too. Repeated holds during a read added up.
  - Now each change allows for all of its lateness, so a hold affects
    only the bands it actually overlaps.
  - The handler's normal path has only about 80 cycles to spare. The fix
    adds nothing to it, only to the late path. (Two first attempts that
    added to the normal path made bands a line late even with no disk
    reads.)
- **The music's disk reads were placed blind.** Stage 38 already tried to
  put the music's 4 KB reads between frames, but two things were wrong:
  - In the borders the video counter stands still, so the game could not
    tell where in the gap the screen was. A read meant for the start of
    the gap could start 80 lines later and run into the next frame's
    first bands.
  - At 200 lines it also counted bands below the visible picture, so it
    never found a gap. Every read then waited until the music buffer was
    half empty and read at once, wherever the screen happened to be.

  Now the game times the gap with a spare MFP timer from the last band
  of each frame. It reads 1 or 2 KB instead of 4 KB where that fits the
  gap at the speed it measures for the disk.
- **Reads that can't avoid the bands now avoid the bottom border.** When
  a read is too long for the gap, it is started so that it ends before
  the next frame's border switch, or else right after a switch. A lost
  border blacks out the bottom 40 lines for a frame, which is worse than
  a band edge a few lines late.
- **The bottom border's interrupt now comes 2 lines earlier while a disk
  read runs.** Every border lost in the model arrived less than a line
  too late, so 5 lines of slack instead of 3 save most of them.
- **Loads wait a little longer for a good moment.** A UQM.PAK read can
  now wait up to 1.5 frames instead of one, and a read longer than a
  frame no longer waits at all, since it will lose a border wherever it
  starts.
- **The log now says which reads cost what**: a new "disk: late band
  splits during UQM.PAK reads ... during stream reads ...; bottom borders
  lost ..." line.

Results in Hatari with the slow-disk model (title and menu, about 60 s,
the menu tune playing):

| Display | Late palette changes | Worst | Borders lost |
|---|---|---|---|
| 50Hz 240 | 11,815 → 8,707 | 20 → 7 lines | 105 → 45 |
| 50Hz 200 | 10,382 → 7,010 | 18 → 7 lines | (no border) |
| 60Hz 224 | 12,078 → 10,534 | one odd case in both | 42 → 52 |
| 60Hz 200 | 10,871 → 9,716 | 21 → 7 lines | (no border) |

- At 200 lines, stage 57 read 366 of 374 music chunks "at once"
  (anywhere on the screen). Stage 58 read 1 that way.
- 60Hz 224 is the weak spot in this model. A 60 Hz frame leaves little
  room around a read this slow, and it loses a few more borders than
  before. 60Hz 200 has no border to lose.

Without the slow-disk model, no palette change is late and no border is
lost, at any Display choice.

**Expect less, not none.** On a disk as slow as DharkStar's, a 4 KB read
does not fit in the gap between frames, so some band edges at the top of
the picture can still be late for a frame now and then. They are now a
few lines late at most, not a whole stack of bands pushed down. His next
log will say how often this still happens.

## "The boundaries"
At 200 lines, the solar-system and other status-panel screens showed the
bottom half of the ship's name at the top edge, and the menu box touched
the bottom edge. They now show from line 27 instead of 24: the name is
left out, FUEL shows whole, and there is a grey margin under the menu.
Orbit and the lander are unchanged. Their bottom rows (the scan map and
the lander icons) matter more, so the top half of the fuel figure stays
cut off there. It's worth asking him whether this is what he meant.

## His UQM.CFG question
He has three ways to keep 50Hz 200:
- **Setup -> Atari STE Options -> Display -> 50Hz 200.** It is saved as
  soon as he leaves Setup.
- **DISPTEST.PRG: press F3, then S** (new). It writes the choice into
  UQM.CFG and the screen says "saved in UQM.CFG for the game".
- **By hand:** these lines in UQM.CFG:
  ```
  atari_hz60 = BOOLEAN:false
  atari_lines200 = BOOLEAN:true
  atari_border_shift = INT32:0
  ```

## Also
- With MAINMENU.PAK present, UQM.LOG no longer says "Trying to get
  undefined resource 'music.mainmenu'". Testers could read that as an
  error.
- README.TXT has DISPTEST's S key, the three UQM.CFG lines, and a short
  note about the colour bands and disk reads.

## Worth asking DharkStar
- Run this UQM.PRG on the title and menu, pressing Alt+Help there. Do it
  once with MAINMENU.PAK and once without it (rename it), and send both
  logs (UQM.LOG and UQMOLD.LOG).
- Is the menu steady without the tune? If it is, the remaining streaks
  come from the music's reads.
- Do the in-game edges look right now? A photo would help.
- In DISPTEST at F1 (50Hz 240), try Left and Right a few steps each way.
  Does any shift make the overscan picture steady on his SC1435?

DarkLord's log (Mega STE, 60 Hz, black screens) hasn't arrived yet.

## Checks
- **All 73 scripted sessions match stage 57**: every game-state dump
  (18,666 lines) and all 348 screenshots. The bottom border was clean in
  every run, and nothing ran out of memory.
- **Super Melee benchmark: 36.1 fps** (36.2 before), with the same game
  state at each check point.
- Without the slow-disk model, the title and menu runs had no late
  palette changes and no lost borders at any of the four Display choices.
- DISPTEST was tried in Hatari: F1-F4 and S work, both with no UQM.CFG
  and with an existing one (its other lines are kept). The game then
  starts with the saved choice.

## The repository
`UQM-M68K-stage58.tar.gz` is the repository folder, with `.git`. Its
history carries on from stage 57's, and `origin` points at
github.com/nukebloodaxe/UQM-M68K. Overwrite your target folder with it
and push from GitHub Desktop.
