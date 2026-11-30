# Stage 27

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 27 (18 Nov 2026, afternoon): David's three answers.**
  1. **Lander Speed is its own setup option, Smooth by default** (David:
     "Real Time only if the player wants it"). Setup's main page now has
     Battle Speed and **Lander Speed** (Smooth / Real Time), saved as
     `config.atari_landerrt`; before, the lander followed Battle Speed.
     LANDRT.TST = Real Time (NOLANDRT.TST still wins).
  2. **The optional planet-surface pack, SURF.PAK** (31 MB, 3113 worlds:
     every star system's planets and moons whose surface is generated).
     With it a landable world's orbit entry skips the faults, the craters
     and the light map: **Saturn's moon 13.05 s -> 6.8 s, Jupiter's 13.05
     -> 7.6 s** to the first rotating frame (Hatari, PLANLOG). Bit-exact by
     construction and checked (SURFCHK.TST: terrain, RNG state and light
     map "same" on every pack world visited). Without the pack: as before.
     Made by `tools/mksurf.py` from the oracle's new `surfdump`.
  3. **The orbit view's own pens** (David: "strategic with the colours...
     make sure it doesn't look awful"). At orbit entry six pens (green,
     dark green, light blue, cyan, brown, dark red) move to the planet's
     colours (a constrained k-means over its map colours under the
     sphere's light levels); black, white, the greys, red, orange, yellow
     and the bar's blue / magenta stay. What else uses the six pens takes
     the planet's tint while in orbit (the date box goes the planet's
     colour - David's "illuminates the rest of the view"). The default
     palette comes back when the orbit ends (FreePlanet). Plus a small
     **dark-side lift** (light levels below 0.5 raised: 0 -> 3/16): 16 pens
     and a 4x4 dither lost the PC's dim night side. Moons now show their
     whole disc: `eval/stage27_orbit_pens.png` (oracle above, STE below;
     stage 26's picture was `eval/stage26_orbit_moons.png`). Cost: ~1.2 s
     more per orbit entry (fit ~0.7 s, LUT ~0.4 s, colder shade memo):
     gas giants 6.7-6.9 -> 7.9-8.2 s. NOORBPAL.TST = default pens,
     NODARKLIFT.TST = no lift.
  Details and checks in "Stage 27".

## Next (written after this stage)

- **Next (after stage 27).** David to check in Steem: the orbit view of
  a few worlds (moons, gas giants, a red world; the panel's tint while in
  orbit), the lander with Lander Speed both ways, and with SURF.PAK next
  to UQM.PRG an orbit entry of a moon (~6 s shorter). Then:
  1. The orbit palette's cost (~1.2 s): the fit in assembler or stored in
     SURF.PAK per temperature band; the near-default LUT (~0.4 s) in
     assembler; Neptune's violet has no pen (a seventh free pen?).
  2. The last battle (~13.7 fps, spread out), conversation starts.
  3. More sessions: the Shofixti and Chmmr story worlds, Devices in orbit,
     the shipyard spin; a session through many pack worlds.

## Details: Stage 27 (Lander Speed option, SURF.PAK, the orbit view's pens)
- **Lander Speed** (setupmenu.c ATARI_LRT_CHOICE = CHOICE_COUNT + 1, a
  copy of the Battle Speed widget with its own texts; uqm.c reads
  `config.atari_landerrt`; lander.c `atari_lander_rt`). Stage 24's Real
  Time lander code is unchanged, only its switch.
- **SURF.PAK**:
  * Oracle (branch "oracle", oracle only): autoplay command `surfdump
    PATH` (solarsys.c `oracle_surfdump`): for the 502 stars, the game's
    generatePlanets / GenerateMoons, and for each world with a TOPO or
    CRATERED type plangen.c `oracle_topo`: the terrain before the dither,
    the final terrain, the light map, SysGenRNG before the dither and
    after the terrain. `tools/autoplay/surfdump.txt` (~30 s) ->
    /tmp/sd/SURF.RAW (178 MB, 3269 records, 3113 distinct keys).
  * `tools/mksurf.py RAW OUT [--check N]` (~20 s): key = (rand_seed, type
    without PLANET_SHIELDED); per world rng0, rng1, min/max of the final
    terrain, crater flag; stream T = the terrain before the dither, stream
    M = S - L mod 256 (S = the light map's spread-scaled terrain, L the
    light map). Streams: MED (LOCO-I) residuals, per-stream canonical
    Huffman (codes <= 11 bits), word-padded. 9.8 KB a world (zlib on the
    raw maps: ~24 KB). Index: 256 hash buckets + 12-byte entries (with
    the blob length) - three small reads and one ~10 KB read per orbit.
  * STE (asurf.c, asurf.s; plangen.c `ste_surf_from_pack`): if the world
    is in the pack, the terrain is decoded, DitherMap (crater worlds, from
    rng0) and ValidateMap run as in the game, SysGenRNG = rng1; the light
    map = ltab[terrain] - M row by row (asurf_dec's ring mode, 2 rows of
    M). Gas giants and defined surfaces (Earth...) as before. A world not
    in the pack: logged ("not in the pack") and generated.
    SURF.LOC (one line: the pack's full path) as SPEECH.LOC.
  * Exact: the generation is a pure function of (rand_seed, type) and the
    STE's faults / light map were already bit-identical to the PC's.
    SURFCHK.TST generates as before as well and compares ("surface pack
    check: world ... terrain same, rng same" / "light map same").
    Host check of the C decoder against SURF.RAW: 89 worlds, 0 differ.
  * Times (PLANLOG, Saturn's / Jupiter's moon): terrain 4.2 s -> 0.87 /
    1.69 s (file reads, decode ~0.25 s, dither + validate), light map
    5.3 s -> ~0.7 s; the C decoder (SURFC.TST) took ~0.5 s more a stream.
- **Orbit pens** (aplanet.c `ap_orbit_palette`, called from
  ste_sphere_texture before ap_shade):
  * Samples: each used map colour (weighted by its pixel count) at 8
    light levels (2..24 sixteenths, the night half weighted most; f = 16
    doubled for the scan map), shielded worlds through the same red
    filter as ap_shade; deduplicated by 12-bit colour.
  * Constrained k-means (6 rounds, weights 3/4/2 as the LUT): the 10
    fixed pens' nearest distance per sample once; the 6 free pens move to
    their samples' mean + their default colour at 2% of the weight; a
    free pen nobody chose (rounds 0-2) jumps to the worst-served sample
    (distance > 24). Logged with PLANLOG ("planet: orbit palette ...").
  * agfx.c `build_lut_near_default`: the default LUT's choice stands
    unless a changed pen is nearer (first-best tie rule kept); entries
    whose default pen changed get a full search. LUTCHK.TST: "lut
    near-default self-test: 0 bad" (12 random near-default palettes).
  * The palette version machinery (stage 26) keeps the default caches:
    back in IP flight the default version returns.
  * Dark-side lift (aplanet.c `ap_lift`, ap_shade and the sampler): f < 8
    -> 3 + 5f/8.
- **Checks**: **25 sessions IDENTICAL to the oracle** (s01-s16, t_victory,
  t_teams, t_saves, t_orbits, t_intro, t_comm, t_genocide, t_races,
  t_races2) on the build before the assembler decoder, with SURF.PAK in
  the game folder; no "out of memory", border "0 late" everywhere, no
  world missing from the pack. The final build again on s01, s03,
  t_orbits, t_races, t_races2, s13, s14 with SURFCHK.TST: all IDENTICAL,
  6 pack worlds checked "same" (terrain, RNG, light map), none differ.
  dball: base 36.4 fps, SEED2 38.5, SEED3 37.8, HEAVY2 36.7, HEAVY3 31.5,
  state hashes as stage 26 (stage 26's PRG in the same run: the same).
  LUTCHK.TST: both LUT self-tests 0 bad. `tools/autoplay/t_setup.txt`:
  the compatibility page's shot (`eval/stage27_setup.png`: Lander Speed
  under Battle Speed). Pictures: `eval/stage27_orbit_pens.png`,
  `eval/stage27_moons_zoom.png`.
- **Found on the way**: the 200 Hz counter ($4ba) read in user mode bombs
  (a diagnostic of this stage read it before the game's Super() call;
  removed). hw_ticks is called at an early fatal exit ("Cannot open
  UQM.PAK") in user mode too: a bus error after the log, harmless.
  build.sh names objects by source path: an .s next to a .c of the same
  name needs another object name (atari_asurfs.o).
