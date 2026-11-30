# Stage 28

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 28 (18 Nov 2026, evening): orbit entry ~40% faster, conversation
  starts shorter, a session with a device used in orbit.** Open list items
  1, 2 and 3 of stage 27, in order.
  1. **Orbit entry** (Hatari 8 MHz, PLANLOG "done", t_orbits):
     | world | stage 27 | stage 28 |
     |---|---|---|
     | Jupiter, Saturn, Neptune (gas giants) | 7.9-8.2 s | 4.5-4.7 s |
     | Jupiter's / Saturn's moon with SURF.PAK | 6.8 / 7.6 s | 3.7 / 4.2 s |
     | the same moons without SURF.PAK | 14.2 s | 11.0-11.2 s |
     t_orbits' 5 shots pixel-identical to stage 27, with and without the
     pack. What did it:
     a. **The sphere's set-up from tables in UQM.PAK** (1.4 s -> ~0.4 s).
        ap_setup's texel half (tilt -> the texel each sphere pixel shows)
        depends on the axial tilt alone, its geometry (which pixels show,
        z, the normal's length, the rim) on nothing: both are made on the
        host by aplanet.c's own fixed-point code (`tools/mksphere.py`,
        called by mkpack: `_sphere/geom`, `_sphere/tNNN` for the 184 tilts
        CalcTilt and gensol.c give, 0.85 MB), only the light half runs on
        the STE (`ap_setup_fast`). Host check: 2208 suns x tilts, all
        arrays identical to ap_setup; on the STE `APSCHK.TST` runs both
        ("sphere table check: same") and compares every table's cos / sin
        with the STE's own soft-float (0 differ). A tilt without a table,
        or an older UQM.PAK: ap_setup as before. **The tar's UQM.PAK is
        rebuilt.**
     b. **The orbit pens' LUT** (stage 27's 0.4 s): the nearest of the ten
        pens that never move is a build-time table (mklut.py
        `def_lut_fix`), so an entry is that pen against the six free ones
        - in assembler (`alut_free`, amisc.s), word distances (STE colours
        are multiples of 17 a gun). LUTCHK.TST: "lut free-pens self-test:
        0 bad". `LUTFREE0.TST` = stage 27's way.
     c. **Surface pack decoder** (asurf.s): the code index by swap + lsr,
        the length and symbol from two byte tables (were one word table
        and three shifts): ~60 cycles less a point. SURFCHK.TST "same"
        (also with the C decoder, SURFC.TST).
     d. Loops in assembler (amisc.s): `acount` (the map's colour counts:
        one pass instead of two), `atexrow` (the texture rows), `avalid`
        (ValidateMap), `axlat` (RenderTopography by a 256-entry table).
     e. libgcc calls out: ap_shade's light scaling (three __mulsi3 an
        entry), ap_orbit_palette's sample weights, the faults' four
        `%` a fault (ap_delta_topo: gas giants -0.25 s), the light map's
        spread table; DitherMap takes four points from a random value
        without long shifts (the same random calls). ap_pair's per-pen-pair
        differences / D2 / divisor shift made once per palette; the
        k-means' distance tables only for the free pens;
        ap_setup_planar by runs.
     All bit-exact: faults (DTCHK), surface pack (SURFCHK), sphere tables
     (APSCHK), renderer (APRCHK), LUT (LUTCHK), shots.
  2. **Conversation start**: Hayes 2.60 -> 2.30 s, the probe 2.19 -> 1.98 s
     (t_comm's tprof; 9 shots pixel-identical). An .ani's text is read once
     and its lines taken from memory (two uio_fgets a frame were ~8k
     cycles); a font's glyphs go from the bundle's AIMG straight into the
     font's character data (`processFontCharAimg`: no canvas made and
     deleted per glyph, ~20k cycles each). `FONTCV.TST` = canvases.
  3. **New session t_chmmr** (Devices in orbit + the Chmmr story world):
     from s03's save, the Sun Device on board and the Ilwrath deceived
     (new `cheat gs ILWRATH_DECEIVED`, autoplay.c, both builds), Procyon
     by cheat pos + hsgo, orbit of planet II, Manifest -> Devices -> the
     Sun Device: the screen goes white, the Chmmr emerge and talk; orbit
     again: their second conversation. **IDENTICAL to the oracle.**
     eval/stage28_chmmr.png (oracle above, STE below: the orbit, the
     Devices list). Without ILWRATH_DECEIVED the Ilwrath fleet waits at
     planet II (their talk, then a battle) - the game's own story gate.
  **Checks (final build): 26 sessions IDENTICAL to the oracle** (s01-s16,
  t_victory, t_teams, t_saves, t_orbits, t_intro, t_comm, t_genocide,
  t_races, t_races2, t_chmmr), no "out of memory", border "0 late" in
  every run. Melee unchanged: dbench 36.4 fps, state hashes 14 e5a1c0da,
  14 d3f27555, 14 d56ac72e. Details: "Stage 28".

## Next (written after this stage)

- **Next (after stage 28).** David to check in Steem: a few orbit entries
  (moons with and without SURF.PAK, gas giants: the same pictures, sooner),
  a conversation's start, and the new UQM.PAK (copy it with the PRG).
  Then:
  1. Orbit entry left (moon with the pack ~3.7 s, Hatari): the surface
     pack's decoder ~1 s (two streams of 18150 points), ap_pair / ap_shade
     ~0.5-1 s (assembler), the light half of the set-up ~0.4 s
     (assembler), ap_orbit_palette ~0.3 s, the LUT 0.2 s, the texture /
     count / validate loops ~0.4 s. Without the pack: the faults and the
     light map (~7 s) as before.
  2. Conversation start (~2.0-2.3 s): the alien's ~96 frames (a canvas
     each, ~45k cycles: pack lookups, calloc'd canvas structs, the palette
     compare), _GetConversationData's string building (~0.55 s), the SIS
     frame's gauges (~0.3 s: 50 rectangles, 10 strings), atari_comm_begin
     (~0.25 s), malloc (~1700 cycles a call).
  3. The last battle (~13.7 fps, unchanged).
  4. More sessions: the Shofixti, the other devices (Ultron, Talking Pet,
     Portal Spawner was s10), the shipyard spin.

## Details: Stage 28 (orbit entry, conversation start, t_chmmr)
- **Where an orbit entry went** (Hatari profile, `tools/profx.sh PRG OUT
  tools/autoplay/t_orbits.txt GeneratePlanetSurface 2 ap_rend`: the 2nd
  orbit = Jupiter's moon from SURF.PAK; `... 3 ...` = Saturn): stage 27
  6.47 s = ap_setup 1.3 s, asurf_dec 1.24 s, ste_sphere_texture's loops
  0.68 s, ap_pair 0.56 s, build_lut_near_default 0.49 s, RenderTopography
  0.43 s, ap_orbit_palette 0.31 s, __mulsi3 0.3 s (ap_shade), ValidateMap
  0.24 s, ap_setup_planar 0.23 s. Stage 28: 3.84 s for the same orbit -
  asurf_dec ~1.0 s, ap_pair ~0.5 s, ap_setup_fast 0.39 s, ap_orbit_palette
  0.27 s, alut_free 0.2 s, atexrow 0.19 s, ap_shade 0.15 s, avalid 0.14 s,
  ap_shade4 0.11 s, ap_setup_planar 0.08 s. Gas giants (Saturn) also:
  DitherMap 0.5 s -> less, ap_delta_topo's `%` 0.25 s -> gone; ap_shade
  ~1 s (many colours: ~300 pair searches).
- **Sphere tables** (aplanet.c `ap_geom`, `ap_setup_fast`; plangen.c
  `ste_ap_setup`; tools/mksphere.py, tools/hostcheck/sphgen.c):
  * `_sphere/geom`: "APSG", 0, R, then per quadrant pixel (ax, ay), ay
    major, (R + 1)^2 x {z8, len8, rim factor} words (rim: 256 inside the
    radius, 0 = not shown). Transparency in ap_setup is geometry only (the
    light's ambient 0.1 keeps diff >= 1638 before the rim), so the rows'
    runs (ap_x0 / ap_nx) and ap_th follow from it.
  * `_sphere/tNNN` (NNN = tilt + 180): "APST", ct, st, count, then per row
    the first texel as (nx, ny) bytes and one byte a pixel: dny << 4 |
    dnx (signed nibbles; 0x88 = escape, then (nx, ny)). ~4.6 KB a tilt.
    The texel half was checked to be the same for two suns per tilt.
  * The light half per pixel: dot = x lx 256 + y ly 256 + z8 lz, diff =
    dot / len8 (divs.w), >= 1638, x rim / 256, level (diff 16 + 8192) >>
    14 - ap_setup's arithmetic exactly (host: 2208 cases, 0 differ).
  * The STE's ct / st come from its soft-float cos / sin, the tables' from
    the host's: APSCHK.TST compares all 184 once ("0 with another cos /
    sin than the STE's") - a texel follows from ct / st by integer
    arithmetic only, so equal ct / st = equal tables.
- **build_lut_free** (agfx.c): refuses (0) unless every gun is a multiple
  of 17 and only pens 7, 8, 10, 11, 13, 15 differ from the default (Super
  Melee's navy palette qualifies too); then `alut_free (lut, def_lut_fix,
  wr, wg, wb)`. Re-run tools/mklut.py after changing apal.c (it writes
  def_lut_fix too).
- **asurf_dec** (asurf.s): new 9th argument dsym; a6 = dsym, the ring's
  start on the stack. asurf.c builds `dlen` / `dsym` (2 x 2 KB, BSS as
  the old word table).
- **gfxload.c**: `ani_gets` (fgets on the .ani's text, read once; only
  for files inside the pack, < 32 KB); BuildCharDesc has an `aimg`
  pointer into the font bundle (kept until the font is built; the
  directory path and FONTCV.TST keep canvases).
- **t_chmmr recipe**: orbit menu down x2 = Manifest, select; down =
  Devices, select = DoManipulateDevices; select = the first device. The
  Sun Device at Procyon II: fade to white, CHMMR_EMERGING, an encounter
  that goes straight to the Chmmr's comm (DoTalkSegue); after it IP
  flight; `ipgo -1` again = their CHMMR_UNLEASHED talk (back to IP
  flight, not orbit). The Ilwrath at Procyon: `cheat nonpc` and `cheat
  win` do not remove the IP group - ILWRATH_DECEIVED does (genchmmr.c).
  Oracle branch commit "Stage 28: autoplay cheat gs ILWRATH_DECEIVED".
- Test hooks (stage 28): NOSPHTAB.TST (ap_setup always), APSCHK.TST,
  LUTFREE0.TST, FONTCV.TST.
- **Checks**: the build with the orbit work (before the conversation
  changes): **25 sessions IDENTICAL to the oracle** (s01-s16, t_victory,
  t_teams, t_saves, t_orbits, t_intro, t_comm, t_genocide, t_races,
  t_races2; SURF.PAK in the game folder), border "0 late" in every run,
  no "out of memory". **The final build: 26 sessions IDENTICAL** (the 25
  + t_chmmr), border switch 50-50 and "0 late" in every run, no "out of
  memory" line; a real-time burst of Luna's orbit (rt_orbit.txt +
  rtburst.sh) looks as stage 27's. t_orbits' 5 shots
  pixel-identical to stage 27 with and without SURF.PAK (and with
  SURFC.TST + SURFCHK.TST + APSCHK.TST: all "same"); t_comm's 9 shots
  identical (also with FONTCV.TST); dbench 36.4 fps (13835 ticks, as
  stage 27's PRG in the same run), state hashes unchanged.
