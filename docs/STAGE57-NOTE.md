# UQM -> Atari STE: stage 57 note (10 Dec 2026)

Stage 57's full record is `docs/stages/STAGE-57.md` inside `uqm-ste-stage57.tgz`.

**Copy UQM.PRG** and the updated **README.TXT** from the tar's `game/`
folder. UQM.PAK, MUSIC.PAK, SURF.PAK and MAINMENU.PAK are unchanged.

## The two reports
- **DharkStar** (1040STE, TOS 1.62 German, 50 Hz, SC1435): streaks,
  a jittery picture, an unclear bottom edge.
- **DarkLord** (Mega STE, TOS 2.06 US, 60 Hz desktop): screens appearing
  and disappearing, glitches, a few seconds of black now and then.

Neither sent a UQM.LOG, and the log had nothing about the picture
anyway. Hatari and Steem show none of this: they emulate the STE's
chips, not the monitor.

## More logging
The CPU can't see the monitor, but it can see everything the STE does to
the picture. Every frame the game now checks four things:
- whether the **bottom border really opened** (and, every 8th frame,
  whether the lines below it were the right length);
- **each frame's length**, timed by a spare MFP timer. A frame of the
  wrong length is what makes a monitor roll, or a scaler or LCD go black
  for a few seconds while it syncs again;
- whether **something else changed the video registers** (resolution,
  rate, line offset, scroll);
- **how late the raster interrupts were** (the bottom border's and the
  colour bands'), and whether a **hard disk read** was running at the
  time. The HWCHECK reports showed the disk driver holding interrupts.

UQM.LOG gets "video" lines:
- at the start (the desktop's rate, PAL or NTSC, what the game shows);
- at each screen change where something went wrong, or a minute has
  passed, so the log is useful even if the player switches off without
  quitting;
- when the player presses **Alt+Help** (a mark: "it looked wrong just
  now");
- at the end.

**UQMOLD.LOG** keeps the previous run's log. Before, a restart after a
problem overwrote it.

## Display: two safe choices
Setup -> Atari STE Options -> Display now has four choices:
- **50Hz 240** and **60Hz 224** as before;
- **50Hz 200** and **60Hz 200**: no overscan. The STE never switches
  rate during a frame, so the picture is the plain one TOS itself makes.
  Each screen keeps its important 200 of the 240 lines.

The change shows at once, so testers can compare. If the picture is too
unstable to reach Setup, **hold Alternate while the game starts**: that
run uses 200 lines at the desktop's rate.

## DISPTEST.PRG for testers
New in the game folder: the game's own display code with a test pattern.
- **F1-F4** switch between the four Display choices at once.
- **Left / Right** move the bottom-border switch a little.
- **Esc** quits.

The screen shows the same counters the log gets. A tester can see on
their own monitor which choice is steady. If the numbers stay clean
("NOT 0", "bad 0/0"), the STE itself is doing everything right, and any
trouble left is how the monitor takes the signal. README.TXT explains
it.

## Also
- **The desktop's rate is the default.** Before, the game always forced
  50 Hz, even on a 60 Hz US desktop like DarkLord's. A 60 Hz desktop now
  gets 60Hz 224 unless a choice is saved. **In Steem with the US TOS 1.62
  the game now starts at 60 Hz** - pick 50Hz 240 in Setup to go back.
- **The bottom-border switch** now happens 4 cycles later, in the middle
  of the window where it is safe for the monitor's sync. Before, it was
  only 12 cycles from the edge, so a real machine timed a little
  differently from Hatari could have hit the edge. A new UQM.CFG setting,
  `atari_border_shift`, moves it without a rebuild.
- **A hang fixed before anyone met it.** The colour bands on the title
  and other picture screens waited for display lines that a 200-line
  picture doesn't have, and the game froze at the title. A frame whose
  bottom border failed to open on real hardware could have frozen the
  same way. That wait is now bounded.
- **Late colour bands no longer streak.** When a disk read delays a
  band's colour change, the change used to land part-way along a line:
  a streak that starts somewhere different each frame. It now waits
  for the end of the line, so the band's edge is just one line lower
  for that frame. In Hatari, with the real STE's disk timing simulated,
  2.5 % of band splits on the title, intro and conversation screens came
  late during loading. That is the likeliest cause of DharkStar's
  streaks; his log will confirm it.
- README.TXT: the Display choices, and a new section "If the picture is
  unstable or black" (Alternate, Alt+Help, what to send).

## Worth asking the testers
Run this UQM.PRG, press Alt+Help when the picture goes wrong, then send
UQM.LOG and UQMOLD.LOG with a note of the screen and the monitor, TV or
scaler. Try **50Hz 200** (DarkLord: also the new 60Hz 224 default, and
60Hz 200). HANDOFF's "Reading a real machine's video lines" says what
each figure means.

## Checks
- **The scripted sessions all match stage 56.** All 73 sessions were run
  against stage 56's PRG:
  - every game-state dump is identical (18,666 lines);
  - 346 of 348 screenshots match pixel for pixel. The two that differ
    are the Atari STE Options page, which now has the four Display
    choices;
  - the bottom border was clean in every run, and nothing ran out of
    memory.
- **The new display modes don't change the game.** s01, t_comm and
  t_orbits were also run at 60Hz 224 and at 50Hz 200, and the game state
  matched stage 56 every time. At 200 lines Hatari's trace shows no rate
  switch at all.
- **The checks behave as expected.** In Hatari, with the real STE's disk
  timing simulated, the new counters report late raster interrupts
  during disk reads. Alt+Help writes its mark, Ctrl+Alt+Undo writes the
  totals, and UQMOLD.LOG is kept.
- **Super Melee benchmark: 36.2 fps**, down from 36.4. The new per-frame
  checks cost about 0.5 %. The game state at each check point is the
  same as stage 56's.
- DISPTEST.PRG was tried in Hatari: F1-F4 and Left/Right both work.

## The repository
`UQM-M68K-stage57.tar.gz` is the repository folder, with `.git`. Its
history carries on from stage 56's, and `origin` points at
github.com/nukebloodaxe/UQM-M68K. Overwrite your target folder with it
and push from GitHub Desktop.
