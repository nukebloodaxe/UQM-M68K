# Stage 97

## Status entry

- **Stage 97 (31 Dec 2026): David: black areas in Super Melee's team grid after
  choosing ships; "did you check all the ship types?"** **UQM.PRG only.**

  1. **The grid: fixed.** RepairMeleeFrame draws only the boxes its rectangle
     reaches (12 Nov, 2bc5d6a). DrawTeams added the context's origin to the box
     but compared it with the rectangle as given, so only repairs near the top
     left were right: the ships behind the ship picker were skipped, until the
     cursor drew them. Both in the melee screen's coordinates now. The list of
     saved teams uses the same repair.
  2. **200 lines: the ship's panel 18 higher** (DrawMeleeShipStrings), as the
     buttons' column is since stage 94.
  3. **All ship types.** Until now: s02 (20 types) and t_ships (the other 5),
     flown by the computer, dumps only. Now allships.sh: each type by keys
     against the computer's, shots of each weapon and special, to the end, the
     PC original beside the STE at 240 and 200 lines. 24 of 25 the same; the
     **Orz**: the marine's two near-zoom pictures (turret-big 20 / 21, 3 x 4)
     have no transparent index but two pixels of index 0, which the PC's
     collision test takes as empty (TFB_DrawCanvas_Intersect: no colour key =
     key 0). The STE counted 12 solid pixels, not 10. gfxload.c gives those two
     index 0 as transparent. Every other picture of the kind is a captain's or
     an alien's: they never collide (all .ani files looked through).

## The oracle, from the package mirror
No attached files needed: `apt-get download uqm-content` (the 0.8.0 content
.uqm is inside) and `apt-get source --download-only uqm` (uqm_0.8.0+dfsg: its
folder renamed uqm-0.8.0, packed as a .tgz for build-oracle.sh). 2 minutes.

## Checks
- allships.sh: 25 types v their own and v another type (OPP=7), 240 and 200:
  100 fights with the original's game state, dumped every 100 frames (zoom left
  out at 200: its rule there). The Mycon died in seconds in both: two more
  pairings (SEED=), 4 fights, the same.
  All 25 looked at (allships.py).
- t_pick, t_load (new): the team editor and the list of teams, beside the PC's.
- 27 sessions at 240 and 200 lines: dumps the same as stage 96, 622 shots the
  same, 0 late splits; quitchk.sh: Pterm (0).
- Not run: a real STE, Steem; all of fullsuite.sh.

## Mistakes to keep in mind
- **A drawing left out must be looked at after what was over it goes.** t_ships
  has used the picker since stage 38; its shot was taken with the picker up and
  the dumps do not see pictures.
- "Every ship type has flown" meant by the computer, with nobody looking.

## Next
- DharkStar's logs and SNDTEST's answers (STAGE-95 "Next").
