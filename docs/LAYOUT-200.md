# The 320 x 200 layout (stage 94)

David, 28 Dec 2026: "It's time to investigate a 320x200 resolution build;
this is a menu option with the assets adjusted to allow this ... section by
section". Until stage 93 the two 200-line Display choices showed 200 of the
240 lines each screen was drawn in; each screen lost 40.

## The rule
**Only the drawing changes; the game does not.** ScreenHeight is 200 while the
layout is on (STE_L200), and every screen lays itself out in it. The game's own
geometry stays the 240-line one: the battle's and hyperspace's torus, speeds,
interplanetary space, the lander's surroundings. So a save works in both
layouts, a scripted session gives the same state in both, frame by frame, and
that is the test (tools/autoplay/l200.sh).

units.h has the names: SCREEN_HEIGHT, SPACE_HEIGHT, SIS_SCREEN_HEIGHT are the
screen's (200 / 200 / 187 or 240 / 240 / 227); LOGIC_HEIGHT,
LOGIC_SPACE_HEIGHT, LOGIC_SIS_HEIGHT the game's (240 / 240 / 227 always).
**New drawing code uses the first set, anything that moves, spawns or
collides the second.**

No new asset file is needed: UQM.PAK and every other pack are unchanged.
Pictures that are too tall lose rows as they are drawn (ste200.c).

## Section by section
| Screen | Rows it had to spare | What was done |
|---|---|---|
| Status panel (flagship) | 43 between the date's box (to 138) and the menu (from 181) | the menu / radar moves up by itself (RADAR_Y from the height); its clear area starts at 139, not 133 (RADAR_GAP); the icons' and modules' names 6 lower, their pictures' last 6 rows cut (ste_radar_stamp) |
| Interplanetary | none needed: the orbits are ellipses half as high as wide, only the ship uses the rest | positions squeezed 227 -> 187 (IPY); bodies, ships, stars keep their size |
| Orbit, scan | ~30 round the sphere and the readouts | sphere's centre at 56 (was 69), the readouts from 28 (was 40); the text's leading as before, the icons' 16 (was 19); the map stays 75 rows |
| Landing | view only | 107 of the 147 rows, centred on the lander (VIEW_SHIFT); launch and return pictures follow the sphere |
| Hyperspace, quasispace | view only | 200 of the 240 rows round the flagship |
| Battle | view only | 200 rows; zooms out as soon as a ship would leave them. At the far zoom two ships can be the whole 240 apart: there the positions are squeezed 240 -> 200 (process.c ste_fit_prims) |
| Battle's panel | 20 grey rows under each captain | 100 a side; 2 rows between the ship and its captain (was 4) |
| Last battle's panel | none: the Sa-Matra's picture is 120 | every sixth row left out |
| Conversations | the answers' area, 105 rows | the alien's window as it was (so are its colour bands); the answers have 65 rows, a row closer: 6 lines at once, then they scroll as before |
| Talk's summary | - | as it was, 12 lines a page (it is over the alien's window; stage 94 had 7) |
| Outfit | 9 and 12 round the hulls, struts | 28 rows of the picture left out: every other one of the struts', the gaps round the landers; the figures below in 32 rows |
| Shipyard | 12 black, ~12 grey over the doors, the power lines' middle, 14 at the bottom | 28 rows left out + the bottom; the second row of doors at 144 |
| Starbase | 20 each end of the picture, nearly | picture and buttons 4 higher: "Depart" ends at 196 |
| Starmap | scales itself | 187 rows; a cursor step is a pixel, so 1.2 x as far up or down |
| Save / load | 2 of the 5 rows | the summary as it was, 3 games a page, 9 rows each (was 13) |
| Main menu | 20 each end of the picture | cropped, the flash with it |
| Setup | the spaces | spaces from what is left (2-8), clear of the three lines of help |
| Super Melee | 22 over the buttons, 8 over Quit | the teams as they were (they end at 199); the buttons' column 18 higher, Quit 29 |
| Ship pickers, encounters, confirm boxes, intro, ending | centred by the screen's height | nothing; the intro's slides are 320 x 200 |
| Credits | - | "THE END" stops 28 lines earlier |

## Tools
- tools/autoplay/l200.sh PRG [NAME...]: every session at 240 and at 200.
- t_l200melee, t_l200base: pictures of the screens no other session shows.
- t_l200switch: Setup from 240 to 200 and back while the game runs.
- L200.TST = 50Hz 200 for a run; CROP200.TST with it = stage 93's picture
  (200 of the 240 lines).
- **tools/autoplay/talkchk.sh OUTDIR CRC (stage 94b): all 27 scripts' subtitles
  and the talks' pixels, 240 against 200.** introcmp.py: the slides.
- Over the alien's window: ALIEN_TEXT_H (comm.c), never SIS_SCREEN_HEIGHT.
- Bands of colours may start on lines 196-199 here (no bottom border).
- **A picture drawn again and again: ste_cut_cycle, not ste_cut_stamp (stage
  96), and tprofcmp.py for the time each screen takes.**
- The names over the radar's place: RADAR_NAME_ROWS of them are in it; what
  clears, frames or flashes that place starts below them.
