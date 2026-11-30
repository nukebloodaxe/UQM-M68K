# Stage 26

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 26 (18 Nov 2026, morning): Super Melee's navy, a session of
  five races' homeworlds, small speed-ups.** David away; open list items
  5, 3, 2 and 4 looked at.
  1. **Super Melee's navy** (known issue 2, David's list item 5): the
     menu's ship boxes, team list and frame shades came out black. The
     PC's boxes are (0,0,99): an *exact tie* between black and the
     default palette's blue (0,0,204) under the LUT's weights, and the
     first pen wins; the team list (30,30,93) and the shades truncate to
     black. Now Super Melee has its own palette while the menu shows:
     the default with pen 13 (brown: a few pixels of some ship icons,
     which go to their next nearest pen meanwhile) made navy (0x11, 0x11,
     0x55); set at InitMelee (the screen is black then), the default
     back after StartMelee's fade (before the battle loads anything:
     its pre-converted sprites need the default pens) and when Super
     Melee is left. eval/stage26_melee_navy.png (PC left, STE right).
     The battle is untouched (frozen frame 250 pixel-identical in the
     arena; dbench hashes unchanged). `NONAVY.TST` = as before. Found on
     the way: every atari_set_palette made a new palette version, so the
     round trip default -> melee -> default left the graphics converted at
     start-up stale and the benchmark lost 0.5 fps (36.4 -> 35.9); a
     palette seen before now gets its version back (36.4 again).
  2. **t_races** (new session, list item 3): from s03's save, by cheat
     pos + hsgo, the Syreen starbase, the Pkunk, Supox and Druuge
     homeworlds (their talks, goodbye; Pkunk's ships met on the way out
     talked to as well) and the Zoq-Fot-Pik's, where the Kohr-Ah are
     waiting (their talk, then the battle's ship pick). **IDENTICAL to
     the oracle**, no "out of memory". Real-time shots of the five
     conversations (rt_races.txt / rt_races2.txt + rtburst.sh: on the
     real clock the paths differ - Pkunk's ships pick a fight, at the
     Zoq-Fot-Pik's their own talk comes up): eval/stage26_races_rt.png -
     the band fits read well for all of them. Conversation starts there
     2.2-2.7 s each. **t_races2** the same for the Utwig, Orz, Yehat,
     Thraddash, Mycon and VUX homeworlds (`cheat win` before each; hostile
     ships met again on the way out get `cheat nonpc` in their talk, so
     no fight): IDENTICAL, no "out of memory" (heap at a comm end 927 KB
     free); real-time shots eval/stage26_races2_rt.png (one script per
     race from Sol: on the real clock the leaving paths differ).
  3. **Gradient text** (the flagship's name, the crew figure: the font
     effect's backing has one colour a row) by atext per run of rows
     instead of the masked sprite path. t_comm's shots identical (also
     against NOROWPEN.TST). Small (the names are short).
  4. **The pack's path hash** (every file open) in assembler
     (amisc.s apath_hash, ~90 cycles a character, the C ~165).
     `PATHC.TST` = the C.
  5. Looked at, not changed: **the orbit view's moons** (list item 5):
     their shades are dark greens / teals the default pens do not have
     (black, dark green 0x66, grey 0x44 are all far), so the dark half
     dithers to black (eval/stage26_orbit_moons.png, oracle above).
     Weighting the dither noise less (tried: a quarter, an eighth) makes
     no visible difference; it needs pens of the planet's own (a fit per
     orbit, with the status panel's pens kept) - a design question for
     David with the picture in front of him. **Orbit entry** profiled
     again (Saturn's moon 17.4 s under the virtual clock): the light map
     4.4 s (lm_pass ~660 cycles a point, lms_blk ~400), the faults 3.2 s
     (dt_rows ~410 cycles a row and fault, dt_flush 1.1 s), the zoom's
     sphere frames ~5 s (virtual clock only; real play skips frames).
     What is left in the assembler is ~10% here and there (worth ~0.5 s);
     the big step would be a pack of precomputed planet surfaces (see
     "Next").
  Test hooks: NONAVY.TST, NOROWPEN.TST, PATHC.TST.

## Next (written after this stage)

- **Next (after stage 26).** David to check in Steem: Super Melee's
  colours (navy boxes and team list; the ship icons, which lost the
  brown pen while the menu shows; a battle's colours after it), a few
  conversations of t_races' races (e.g. by playing to them), the earlier
  stages' items still open (the Real Time lander default, stage 24's
  question). Then:
  1. **Planet surfaces precomputed** (the biggest step left for the
     adventure): a landable world's orbit entry spends ~8 s on its
     topography (faults 3.2 s, light map 4.4 s) - pure functions of the
     world's seed and type. An optional pack (like the speech packs)
     made on the host by the oracle (every star system's worlds through
     the same generation; ~18 KB a world before compression, a few
     thousand worlds: tens of MB) would make those ~8 s a disk read.
     David: worth the size?
  2. The orbit view's own pens (moons' dark shades; Neptune's violet),
     after David has seen eval/stage26_orbit_moons.png.
  3. The last battle (~13.7 fps; spread out, see "Stage 25"),
     conversation starts (~2.2-2.6 s: loading 6 resources, malloc ~1000
     calls, image decoding), more sessions (the Shofixti and Chmmr
     story worlds, Devices in orbit, the shipyard's spin).

## Details: Stage 26 (Super Melee's navy, t_races, gradient text, path hash)
- **Melee palette** (agfx.c `atari_set_melee_palette`, apal.c
  `atari_def_pal`; melee.c InitMelee / StartMelee / the end of Melee):
  atari_set_palette with pen 13 = (0x11, 0x11, 0x55) - build_lut makes the
  LUT for it, atari_gfx_serial++ re-converts what the menu draws; the
  default palette's LUT is the build-time one again when it is put back
  (pal_default: PLN1 caches are used again). Where colours go with it (LUT
  weights 3/4/2, 4-bit truncation): (0,0,99) -> (0,0,6) navy (was a tie
  black / blue -> black), (30,30,93) and (3,6,93) -> navy, (40,40,124) ->
  navy, (1,2,31) - the menu picture's nebula specks - stay black (with the
  darkest blues forced to navy, tried first, the background filled with
  navy specks the PC barely shows). The in-battle ship pick (pickmele.c,
  PICK_BG_COLOR) is under the default palette: unchanged.
- **Gradient glyphs** (agfx.c TFB_DrawCanvas_FontChar, `atari_norowpen`):
  after the one-pen test fails, a per-row test: each row's backing words
  under the glyph mask must give one pen (every plane all or none); rows
  without glyph pixels take the next pen. Then atext per run of rows of
  one pen (not when the glyph is clipped left / right or the target has
  a mask: the sprite path as before). Glyphs up to 64 rows.
- **apath_hash** (amisc.s): see Status. pack_find_rel keeps its checks
  (prev == '/', len >= 255) with the last character from s[n - 1].
- **t_races** (tools/autoplay): recipes learnt - at a homeworld whose race
  has ships in the system, `ipgo 0` then `ipgo -1` ends in DoSelectAction
  (an encounter before orbit: `press select` = converse); the Supox talk
  at orbit directly; the Syreen = planet 0's moon 0 (their starbase,
  `ipgo 0` twice). Leaving a system with friendly ships can meet them
  again (Pkunk: talk again, then `ipgo out`). Sessions on the real clock
  (no vtime) take other paths: rt_races2.txt starts at the Supox.
  The text base for Hatari profiles depends on the run folder's path
  (0x12576 or 0x129bc seen here): /tmp/profx.sh-style scripts should take
  it from the run's own UQM.LOG ("ref atari_startup") first.
- **Palette versions** (agfx.c atari_set_palette): the default palette
  and the last other one keep their atari_pal_version; caches (cache_pal,
  cmap_pens' palver) made under the default stay good across Super Melee.
- **t_races2**: made by gen_races2.py from races2.json (per race: the way in - `ipgo 0`,
  `ipgo -1`, the encounter - and the way out, found on the oracle one
  failure at a time). Utwig: leaving takes four `ipgo out` (the second
  flies into a planet's view); Yehat, Thraddash, Mycon (twice): their
  ships come again on the way out.
- **Checks (final build)**: **25 sessions IDENTICAL to the oracle** -
  s01-s16, t_victory, t_teams, t_saves, t_orbits, t_intro, t_comm,
  t_genocide, t_races, t_races2 (s12_victory on the build before the
  palette-version fix, the rest on the final one), every run's border
  line "0 late", no "out of memory" line. dball: base 36.4 fps (stage
  25: 36.4), SEED2 38.6, SEED3 37.8, HEAVY2 36.7, HEAVY3 31.5, state
  hashes as stage 25 on all five. Super Melee shots and frozen arena as
  described above; t_comm's 9 and t_orbits' 5 shots pixel-identical to
  stage 25.
