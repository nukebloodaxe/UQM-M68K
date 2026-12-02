# Stage 44

## Status entry

- **Stage 44 (2 Dec 2026): an orbit entry -0.3 s, a game's load -0.65 s
  of work (and one GEMDOS call per 2 KB instead of per byte for the save
  files).** The work items of stage 43's "Next" (the orbit entry's surface
  phase first) and what a profile of the load-game screen showed on the
  way; David's own items there (the intro's music, "Atari STE Options",
  60 Hz in Steem, a real STE) are still his. (UQM.PRG only; UQM.PAK,
  MUSIC.PAK, SURF.PAK unchanged.)
  1. **The orbit palette's distances from tables** (aplanet.c
     ap_orbit_palette). The nearest fixed pen of each sample was three
     `int` squares a pen - three __mulsi3 calls, ~2.3M cycles an orbit
     entry; the k-means pass indexed `tr[v][p]` per pen. Now one table of
     48 words a pen (3 dr^2, 4 dg^2, 2 db^2 by 4-bit level, made with
     muls.w), the free pens' six sums unrolled with pointer rows (gcc had
     made ~220 cycles a pen of index arithmetic), the samples' weights
     scaled by divu.w where the quotient fits (it always does: <= ~1024).
     The same palette (t_worlds' shots and the "orbit palette" lines).
     "orbit palette fit" 545 -> 355 ms on a gas giant.
  2. **ap_pair_n's searches in assembler** (aplan.s `ap_pair_sub`,
     `ap_pair_na`). ap_shade_row's pen-pair search (stage 29) is now a
     subroutine; ap_pair_n (the dithered planet maps, the lander surface's
     pairs) calls it through ap_pair_na for its colours. ~13k cycles a
     colour (was ~15k: the search is 15 candidates of 3 muls, ~9 divides
     and ~6 error sums - the C was already tight). PAIRC.TST: the C loop.
     SHADECHK.TST now also runs ap_pair_n both ways on 4096 colours
     ("pair check: 0 of 4096 differ", every orbit of t_worlds and t_chmmr).
  3. **A dithered picture's pen pairs only for the colours it has**
     (agfx.c planar_of's dither path). The orbit's map has a 128-colour
     palette and uses 19-96 of them; all 128 were searched at each orbit
     entry (~1.7M cycles). The memo of the last palette now keeps which
     colours it has (`mdone`), and a picture's colours come from amark
     (~22 cycles a byte) or, for the orbit's map, from plangen.c's own
     count (ste_sphere_texture's acount: `atari_dith_hint_idx` /
     `atari_dith_hint_used`, good for that picture's next conversion only;
     dropped when its pixels change or its canvas goes). NODITHUSED.TST:
     every colour. Colours a picture does not have get no pair - its
     pixels are the same.
  4. **ap_setup_fast's texel offsets** (aplanet.c): one bounds check a row
     instead of one a pixel, by pointers (~0.9M -> ~0.3M cycles). The host
     check (tools/mksphere.py: ap_setup_fast v ap_setup, 2208 cases) still
     says 0 differ.
  5. ap_shade4 (the planar renderer's shade bytes): a long a level (the
     pens repeated, the mix as a byte mask): "texture" step 260 -> 150 ms.
  6. **Host files through a 2 KB buffer** (auio.c). A file in the game
     folder opened only to read or only to write (the saves, UQM.CFG, the
     team files) now goes through `hb` (2048 bytes, made at first use):
     the save game is read and written a byte at a time (load.c read_8,
     save.c write_8) and each byte was a GEMDOS Fread / Fwrite - ~2200 at
     a load of s03's save, and a 1-byte GEMDOS call costs far more on a
     real disk than in Hatari's GEMDOS drive (which does not count it as
     CPU time at all). r+ / w+ / a+ streams stay unbuffered. Reads are
     timed and placed as the pack's (stage 38's atari_rd_begin / _end: the
     "disk:" line's read count includes them now). NOHOSTBUF.TST: as
     before. The save files written are byte-identical (s03_starbase,
     t_saves, t_teams).
  7. **The per-call costs of a byte's read** (auio.c uio_fread /
     uio_fwrite): a few bytes from a stream's buffer without the general
     path's multiply, divide and memcpy (~1.8k cycles a call); the save
     slot names ("uqmsave.%02u", "starcon2.%02u", 100 a slot list) without
     sprintf (~8.5k cycles each); the slot list's 8.3 names matched
     without toupper calls (dcache_absent, mangle83: ~6k cycles a slot);
     state files (state.c Read/WriteStateFile) without a divide for
     1-byte items. From the load screen's opening (LoadGame's first
     call: the 50 slots' summaries) to the loaded game's first IP frame
     (t_worlds): 32.1M -> 26.9M cycles (4.0 -> 3.35 s).
  8. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 44).** David: copy UQM.PRG (only that). In Steem:
  an orbit entry ~0.3 s quicker; loading and saving a game quicker (more
  so on a real hard disk). Nothing should look different. Still open from
  stage 41: the intro's music to the last slide, "Atari STE Options";
  from stage 40: the 60 Hz picture and a 60 Hz-only display. Real STE with
  a hard disk: UQM.LOG's "disk:", "border:", "bands:" lines, and how long
  a save and a load take. Then: the orbit entry (~2.8 s before the
  fly-in: ap_shade's searches ~0.7 s - 15 candidates each, near what the
  search can do; ap_setup_fast 0.4 s, a divide a pixel in the light rows,
  two software sqrt 0.06 s; SURF.PAK's decode 0.35-0.42 s and the light
  map's 0.37 s; atexrow + acount 0.3 s), DrawSISFrame at every big
  transition (0.24 s; 0.45 s at the outfit screen: DeltaSISGauges redraws
  the whole panel), the outfit / shipyard screens (~2 s, flat), the
  conversation start, a ship's load, the last battle; known issues 0c,
  0d.

## Details: Stage 44

Measured under autoplay's virtual clock (pure 8 MHz work), stage 43's
source rebuilt here as the reference (its PRG differs from the shipped one
only in the build time).

- **The orbit entry** (t_worlds, PLANLOG.TST: "planet: done" = the
  surface phase; tprof = arrival to the orbit's first frame, the fly-in
  included): gas giants (96 of 128 colours) 3.18 -> 2.88 s, tprof 7.18 ->
  6.82 s; topo worlds (55 colours) 3.10 -> 2.90 s, tprof 7.08 -> 6.74 s;
  small ones (19-24 colours) 2.41 -> 2.36 s, tprof 6.39 -> 6.13 s. Left in
  the surface phase of a gas giant (cycles): ap_shade 6.3M (ap_pair_sub
  ~4.3M for ~320 searches of 15 candidates, ap_shade_row's levels 1.5M),
  ap_setup_fast 3.4M, the pack's decode 3.4M, ap_orbit_palette 2.0-2.8M,
  atexrow 1.7M, ap_shade4 0.7M, acount 0.7M; the map's first draw
  (DrawOrbitalDisplay -> DrawPlanet) adither_c2p 1.3M (~50 cycles a pixel)
  + the pairs of its colours.
- **Tried and left out** (both exact - SHADECHK.TST said 0 differ):
  (a) skipping a pair candidate before its divide when its line p1-p2
  cannot beat the best (D2 (e) - num^2 / den, less a margin for the mix's
  floors: D2 (e) - 5/4 besterr - 45): only ~10 % of the candidates reach
  the test with a limit above 0 - one dither mix seldom gains much on the
  nearest pen, so the limit stays negative; (b) tables of the mix steps
  (ar k >> 4 ... for each pen pair and k, 32 KB) and the squares: ~0.4M
  saved in the error sums, ~0.8M to build per orbit. (a) is noted in
  aplan.s's comment above ap_pair_sub.
- **The load-game path** (t_worlds, LoadGame's first call - the load
  screen reading the slots' summaries - to the first DoIpFlight):
  ReadResFile 2210 calls 4.2M -> 1.2M cycles; the slot list
  (res_OpenResFile + LoadLegacyGame for the 49 empty slots) 2.2M -> 1.4M;
  WriteStateFile's divides gone. Left: ExploreSolarSys 11.6M (the system
  entry), RedrawPickDisplay 7.3M (DrawSavegameSummary 4.5M: InitLander
  loads the lander picture again, 2.1M; the SIS panel 1.2M).
- **Hatari and GEMDOS**: Hatari's GEMDOS drive answers a trap on the host,
  so a GEMDOS call costs only its trap in the profiles and the autoplay
  clock - a load's ~2200 one-byte Freads cost 0.05 s there and an
  unknown, much larger amount on a real disk (each a GEMDOS call through
  the file system and the driver; TOS 1.62 buffers sectors but not the
  call). The buffered stream makes it one call per 2 KB anywhere.
- Test hooks (stage 44): PAIRC.TST (ap_pair_n in C), NODITHUSED.TST (a
  dithered picture's pairs for every palette colour), NOHOSTBUF.TST (host
  files unbuffered, as before).
- **Checks** (UQM.PRG md5 e8e3c2e59003eddd7e108495b343d4a0; UQM.PAK,
  MUSIC.PAK, SURF.PAK as stage 43):
  * **70 sessions IDENTICAL to stage 43's PRG** (every autoplay session
    but rt_* / b_* / surfdump: `prgcmp.sh` with ALT=-, SAVES = s03's save
    made by the stage 43 PRG here): 17430 dump lines; 333 shots
    pixel-identical, 0 differ; "switch 50-50 bytes past the sync point, 0
    late" in every run (s12_victory's credits included); no "out of
    memory" on either side. The save files and team files written
    (s03_starbase, t_saves, t_teams, t_setup, t_setup2) and a UQM.CFG
    written by leaving Setup are byte-identical to stage 43's; t_setup2
    with that UQM.CFG read back: identical. An earlier build of the
    orbit work (before items 4, 6, 7): 42 orbit / lander / homeworld /
    encounter sessions identical as well.
  * With ALT flags: t_saves + NOHOSTBUF.TST and t_worlds + PAIRC.TST
    NODITHUSED.TST identical (dumps and shots) to stage 43's.
  * SHADECHK.TST (t_worlds' 8 orbits, t_chmmr): "shade table check: 0 of
    N differ", "pair check: 0 of 4096 differ"; tools/mksphere.py's host
    check: 2208 cases, 0 differ.
  * dball: base 36.4 fps, 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e; SEED2
    38.5, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3 38.1, 11 27d99d78 /
    9 e6cde6ec / 8 5d6580fc; HEAVY2 36.6, 11 cc3af40e / 11 5672c92f / 11
    6ccaf91a; HEAVY3 31.7, 11 73e475ac / 13 e929ce33 / 13 1e3cb106 - the
    hashes as stage 39 (the battle code is unchanged).
  * Timings from the sweep's logs (t_worlds, tprof): the load screen's
    opening 1435 -> 1285 ms, the load itself (to the system's first
    frame) 2785 -> 2255 ms; the first orbit entry 7120 -> 6745 ms, the
    second 7015 -> 6655 ms, a small world's 6320 -> 6045 ms.
