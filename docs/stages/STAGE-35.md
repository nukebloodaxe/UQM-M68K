# Stage 35

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 35 (24 Nov 2026, late evening): David's black lander picture
  fixed; a save summary's lander back; hyperspace's erase a little
  cheaper.**
  1. **David (Steem, stage 34): "If you go to the moon at the start, the
     lander graphic to the bottom left has a serious amount of missing
     colours, leading to it being a mostly black area. A second launch of
     the lander fixes it."** Reproduced in Hatari (eval/stage35_radar.png:
     PC, stage 34 first landing, stage 34 second, stage 35 first): the
     radar box under the menu (the powered-down lander, its crew pods, the
     MIN / DAT gauges) is drawn by InitLander from the site picker
     (scan.c PickPlanetSide) - *before* PlanetSide, where stage 33 moved
     the lander's graphics (LoadLanderData lazy). LanderFrame[0] was NULL:
     the picture was never drawn, only what PlanetSide later stamped over
     it (crew, engine). Second landing: the frames were loaded by then.
     Not a palette or LUT matter (LUTLAZY0.TST: the same).
     Now InitLander loads `base/lander/lander.ani` alone when it is not
     there (lander.c, `#ifdef __ATARI__`); LoadLanderData then loads the
     rest (it tests LanderFrame[5], the launch, and keeps [0]);
     FreeLanderData does not free LanderSounds that were never loaded.
     NOLANDPIC.TST: as stage 34.
  2. **The save / load screen's summary had no lander since stage 24**
     outside an orbit (interplanetary, hyperspace, the starbase, the main
     menu's Load): the same NULL frame (stage 24 frees the lander's data
     with the solar system). InitLander's picture is now loaded for it
     too, kept while PickGame's screen is up (`ste_pic_hold`: every slot
     redraws its summary) and freed at its end (`ste_lander_pic_release`)
     unless the lander itself has been loaded meanwhile. t_saves' shots
     show the lander (they did not), still IDENTICAL to the oracle.
  3. **blackcheck.py** (tools/autoplay): PC shots v STE shots of the
     batch sessions (/tmp/ap/NAME/o/*.bmp v s/*.png), 8x8 cells with 12+
     pixels the PC shows (a gun >= 100) and the STE leaves black. It flags
     stage 34's first landing (the MIN / DAT gauges' cells); over the 32
     sessions run here it flags only t_intro's title mid-fade (timing)
     and t_setup (no PC side). (The PC's dark navy - the status
     panel's grid, 0,0,93 - is below its threshold: that one is known.)
  4. **ap_shade_row** (aplan.s): a level whose (lifted) light equals the
     last one's copies its entry (the 17 dark levels are all f = 3, and
     2 more): exact (SHADECHK: 0 differ), but only ~0.04 s an orbit -
     the pair searches, not the levels, are its cost (~250 searches).
  5. **Hyperspace's window erase** (agfx.c arena_erase / arena_snapshot):
     the pristine copy's groups that are black in every row (the longest
     run: hyperspace's 1..14) are cleared (aerase_rects; the stars' 8
     bytes by two clears) instead of copied. t_hyper 9 shots identical;
     ~12k cycles a frame of ~540k (2%). PRISTCOPY.TST: as before.
  6. **Correction to stage 34's note**: SURF.PAK saves the orbit's
     terrain and light map (the ~6 s), **not** the lander's 4x surface:
     that is still made in the orbit's spare time (~11 s of work on
     Luna, UQM.LOG "lander surface ready in the orbit's spare time"),
     pack or no pack.
  7. Measured and left: the lander surface (ls_cells ~3800 cycles a
     cell, 69M for Luna's 18150: a pen table per level and phase would
     be 128 KB); the SIS frame's 1-pixel lines through afill (~150 cycles
     a row, ~0.02 s a frame); hyperspace's star stamps (BLiTTER bus time,
     as stage 31).
  8. Checks: see "Stage 35".

## Next (written after this stage)

- **Next (after stage 35).** David: copy UQM.PRG (only that); Luna at the
  start - the lander picture in the radar box at the first landing; a
  save from the starbase / hyperspace (the lander in the summary). Then
  as before: the lander surface (11 s; only a new algorithm or a lower
  share for the sphere would help), the planet's making (~2.8 s with the
  pack), the SIS frame (~0.27 s), the last battle, hyperspace (~17 fps).

## Details: Stage 35 (the lander's picture before PlanetSide, the save summary, blackcheck, hyperspace's erase)
- **The radar's lander at a system's first landing** (lander.c
  InitLander): PickPlanetSide calls InitLander (the powered-down lander
  in the radar box) before PlanetSide loads the lander's graphics (stage
  33). InitLander now loads LanderFrame[0] alone if it is NULL;
  LoadLanderData (STE) returns if LanderFrame[5] is there and loads [0]
  only if NULL; FreeLanderData skips the never-loaded LanderSounds.
  NOLANDPIC.TST: no picture load (stage 34's black box).
- **Save summaries** (gameopt.c PickGame, DrawSaveLoad -> InitLander with
  OVERRIDE_LANDER_FLAGS): the picture loaded there is `ste_pic_temp`;
  `ste_pic_hold` (set for PickGame's whole run) keeps it across the slots'
  redraws; `ste_lander_pic_release` at PickGame's end frees it if it is
  still LanderFrame[0] and nothing else of the lander is loaded
  (LoadLanderData clears ste_pic_temp: the picture becomes the lander's).
- **Session recipe** (David's case): s01's start to Luna, scan, land,
  `shot` at DoPlanetSide - the radar box is x 250-320, y 175-240
  (/home/claude/scr/m2.txt in this session: rt_moon1.txt up to `until
  DoPlanetSide`, shots, `fly special 2`, `until DoScan`, land again).
  Oracle's shots for the PC side.
- **blackcheck.py ROOT [MIN] [OUTDIR]**: see the Status entry; OUTDIR gets
  PC | STE pairs with the flagged cells marked.
- **arena_erase** (agfx.c): `prist_zg0/prist_zg1` (arena_snapshot: the
  longest run of groups zero in every row of the copy); the partial path
  clears stars there and splits each dirty rect into copied edges and a
  cleared middle (one aerase_rects call for the middles). The full-window
  copy (full_clear / pt_ovf / dirty rows) is unchanged.
- **ap_shade_row** (aplan.s): d7's high word holds the last f; `.dup`
  copies the previous entry (and steps radd).
- **Checks** (final build = the last stage 35 commit's PRG): **31
  sessions IDENTICAL to the oracle** - s01-s10, t_lander, t_lunaret,
  t_saves, t_report, t_land_egg0, t_smap, t_orbits, t_worlds, t_ip,
  t_comm, t_hyper, t_relics, t_land_helix, t_menus, t_menus2, t_teamedit,
  t_teams, t_chmmr, t_intro, t_burv, t_vault (s08 without stage 21's
  "out of memory: image") - border "switch 50-50, 0 late", no "out of
  memory"; t_setup (STE only) its shot equal to stage 34's. Shots v the
  build before the erase change: t_hyper (9), t_ip, t_lander, t_lunaret
  0 differ. SHADECHK on t_orbits with SURF.PAK: 0 differ. Melee: dbench
  36.4 fps, hashes 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e (as stage 34).
  blackcheck over these: only t_intro's intro1 (the STE's shot falls in
  the title's fade-in: timing, not a missing thing) and t_setup (no PC
  side). Not rerun (untouched paths): s11-s16, t_victory, t_genocide,
  the homeworld / landing families.
