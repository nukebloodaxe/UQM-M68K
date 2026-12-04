# Stage 49

## Status entry

- **Stage 49 (5 Dec 2026): an orbit entry ~0.9-1.1 s quicker on a
  world with many colours (gas giants, topo worlds), ~0.25 s on a small
  one (each world's orbit palette, shade searches and map dither pairs
  come made offline, in UQM.PAK): t_worlds' orbits 6.5-6.6 -> 5.5-5.6 s
  from arrival to the orbit's first frame, the fly-in included (5.9-6.1
  -> 5.6-5.7 s on a small world); the .ani
  lines of every frame load in assembler (a system entry and a
  conversation's start a few tens of ms); 56 KB more heap at start (2183
  -> 2239 KB); the test hooks asked from memory - in an inner system
  every IP frame asked GEMDOS for three of them (solarsys.c
  CheckShipLocation's IPBASE / IPM1 / IPORBIT.TST): an IP frame ~0.7 ms
  of libcmini's fopen quicker here (DoIpFlight -27.6 s over the sweep),
  and on a real hard disk three directory searches a frame fewer.** The first work item of
  stage 48's "Next" (the orbit entry's palette fit and shade table), then
  what the profiles showed on the way; David's own items there (the
  intro's music, "Atari STE Options", 60 Hz in Steem, a real STE) are
  still his. (**UQM.PRG and UQM.PAK**; MUSIC.PAK, SURF.PAK unchanged. An
  older UQM.PAK works: the orbits are then worked out as before.)
  1. **Every world's orbit palette and shade searches made offline**
     (tools/mkorbit.py, tools/hostcheck/orbgen.c: `_orbt/all` in UQM.PAK,
     3.6 MB for 3649 worlds; the oracle's new `orbdump` - autoplay
     command, tools/autoplay/orbdump.txt - gives each generated world's
     orbit map colours and counts, kept as tools/orbraw.gz). The orbit
     palette's k-means (ap_orbit_palette, 355 ms on a gas giant) and the
     shade table's ~160-320 pen-pair searches (ap_shade, ~0.6 s) are
     functions of the map's colours, how much of the map each covers,
     shielded and the default palette alone. orbgen.c runs aplanet.c's
     own code on the host (as sphgen.c does for the sphere tables) and
     stores, per world, those inputs and what they give: the six free
     pens, the searches' memo (12-bit colour -> pens and mix) and the
     map's dither pairs (ap_pair_n of its colours in that palette - the
     map's first draw, ~1.4M cycles). plangen.c ste_sphere_texture looks
     the world up by seed and type (256 buckets by the top byte of seed *
     2654435761; 3-4 small reads), takes the record only where every
     input is the map's own, and then: the palette from it, ap_shade with
     the memo prefilled (aplanet.c `ap_shade_memo`, `ap_shade_prefilled`:
     no search, no pair table), the dither pairs handed to agfx.c's
     dither path with the palette they were made for
     (`atari_dith_hint_pr`, `atari_dith_hint_hw`). Anything else - a
     defined world (Earth), another input, an older pack - is worked out
     as before. NOORBT.TST: never; ORBCHK.TST: both, compared (palette,
     shade table, map pairs). UQM.LOG at exit: "orbit table: N of M orbit
     entries from UQM.PAK".
  2. **The .ani lines scanned in assembler and in place** (amisc.s
     `aani_scan`; gfxload.c): atari_scan_ani was ~3.5k cycles a line in C
     and each line was first copied out of the .ani text (ani_gets,
     ~1.8k; measured: a system entry 15-25 ms, a conversation's start
     5-25 ms quicker). aani_scan does the same token and four numbers and also
     stops at a '\n', so the line is read where it is - when the text
     ends with a newline (every .ani does). ANISCANC.TST: the C;
     ANICHK.TST: both, compared ("ani scan check: N lines, 0 differ").
  3. **56 KB of BSS to the heap** (heap at start 2183 -> 2239 KB):
     uqmlog.c's queue (128 x 256 bytes) and msgBuf (16 KB) feed only the
     message box at a fatal error, which the STE never shows (8 entries,
     2 KB now; UQM.LOG keeps every line); ap_orbit_palette's work arrays
     (17 KB) and the _orbt lookup's buffers are allocated for the call
     and freed before anything else is (the heap's layout stays).
  4. **The test hooks asked from memory** (amain.c atari_flag_present,
     atari_test_flag): the *.TST files are listed once (Fsfirst / Fsnext,
     names in GEMDOS's 8.3 form) - each check was an Fopen and an
     Fclose, several at every orbit, conversation and screen change, and
     atari_test_flag of a missing file asked again at every call:
     CheckShipLocation's three inner-system hooks (stage 11's IPBASE,
     IPM1, IPORBIT) ran at every IP frame - three Fopen calls a frame,
     ~0.7 ms of libcmini code here and on a real hard disk three trips
     through GEMDOS's directory search (Hatari's GEMDOS drive answers them
     on the host, so no profile showed the trap). Other names (SPEECH.LOC,
     SURF.LOC) through GEMDOS as before.
  5. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 49).** David: copy UQM.PRG **and UQM.PAK**. In
  Steem: nothing should look different; an orbit entry should be
  noticeably shorter before the fly-in (most of all a gas giant or a
  world with many colours), a system entry and a conversation's start a
  little. Still open from stage 41: the intro's music to the last slide,
  "Atari STE Options"; from stage 40: the 60 Hz picture and a 60 Hz-only
  display. Real STE with a hard disk: UQM.LOG's "disk:", "border:",
  "bands:" lines, and how long a save and a load take, how a
  conversation's start and an orbit entry feel. Then: a system entry
  (~1.4 s: LoadIPData 4.8M - the IP graphics read again at every entry,
  ~31k cycles a frame: new_idx_z's and TFB_DrawImage_New's mallocs ~5k,
  the pack reads and their copies ~9k, atari_canvas_from_aimg ~9k;
  DeltaSISGauges 2.7M - the panel probed but not put back here); the
  orbit entry's remaining ~1.9-2.1 s (SURF.PAK's decode 3.4M, the light
  map ~3M on a topo world, ap_setup_fast 2.7M, atexrow 1.65M,
  ap_shade's levels 1.6M with every search known, the map's
  adither_c2p 1.3M); the conversation start (atari_comm_begin 1.65M -
  cb_scan / cb_pens / cb_colours' C ~1M; _GetConversationData 1.0M,
  the string tables 1.1M, the font 0.6M); a subtitle page's ~1.6M;
  malloc's best-fit walk (~2-5k cycles a call: two a frame at a load);
  the first outfit visit (3.3M); the load screen's lander picture
  (2.1M at each opening); UQM.LOG written a line at a time (a GEMDOS
  write each - on a real disk, ~8 lines at each conversation's end: a
  buffer flushed at exit and every 2 KB would save them, at the cost of
  a crash's last lines - David's call); known issues 0c, 0d.

## Details: Stage 49

Measured under autoplay's virtual clock (pure 8 MHz work), stage 48's
source rebuilt here as the reference (its PRG differs from the shipped
one only in the build time), with the new UQM.PAK and SURF.PAK for both
(the stage 48 PRG ignores `_orbt/`).

- **Where an orbit entry went** (t_worlds' first gas giant, from
  GeneratePlanetSurface to the orbit's first frame, the fly-in left
  out): SURF.PAK's decode 3.4M, ap_setup_fast 2.7M, ste_sphere_texture
  6.1M with the record (atexrow 1.65M, ap_shade's levels 1.6M), the
  map's first draw (adither_c2p 1.3M, ap_pair_n 1.45M before the
  record's pairs). Before: + ap_orbit_palette 2.0-2.8M and ap_pair_sub's
  ~320 searches 4.3M. The PLANLOG.TST lines (t_worlds, stage 48's PRG v
  this one, a gas giant): "orbit palette" at 1275 v 955 ms, "shade
  table" at 2135 v 1230 ms, "done" 2790 v 1890 ms; the surface phase of
  t_worlds' eight worlds ("planet: done", colours used): 96 colours 2790
  / 2750 / 2730 / 2830 -> 1890 / 1890 / 1880 / 1895 ms, 55 colours 2810
  -> 2030, 22-24 colours 2300 / 2490 -> 2075 / 2060, 19 colours 2265 ->
  2055.
- **The records** (orbgen.c on the oracle's 3802 records, 3649
  distinct): 3792 with moved pens, 606182 searches (159 a record), 3.6 MB.
  The inputs stored are what the STE compares, so a record can only be
  taken where it is exact; ORBCHK.TST checks the outputs too. The
  oracle computes the map's colours with the STE's RenderTopography
  table (plangen.c oracle_orbrec, the temperature's colour map from
  DoPlanetaryAnalysis as GeneratePlanetSurface picks it). t_worlds,
  s03, s01 and every landing session: every orbit entry a hit (UQM.LOG
  "orbit table: N of N").
- **The heap's layout and one byte**: an intermediate build read the
  .ani text into a buffer one byte longer (a NUL at its end) - malloc's
  rounding made some of those blocks 4 bytes bigger, and since the
  frames' canvases are allocated while that buffer is held, s03's
  largest free block went from 534 KB to ~300 KB from its third
  conversation on (a lander session drew its arena 150 times in full
  for want of its copy: +95 ms). The text is now read in place only when
  it ends with a newline, in a buffer of its size as before: the layout
  is the reference's again (prgcmp's heap lines, 16 KB more free all
  along with the BSS moved to the heap).
- **The heap's 8 KB steps** (stage 47's fact): the PRG grew ~5 KB and the
  heap at start fell 8 KB; the 61 KB of BSS moved to the heap more than
  pay for it.
- Test hooks (stage 49): NOORBT.TST, ORBCHK.TST, ANISCANC.TST,
  ANICHK.TST.
- **Checks** (UQM.PRG md5 be2367958501bdb4b9783cb4624f4632; UQM.PAK md5 08a7e1c95ec9d943d9656506c7c862ff, the stage 48
  pack plus `_orbt/all` - built with NOORBT=1 it is stage 48's, md5
  145172da6076d49b887352d2215c5315, byte for byte;
  MUSIC.PAK, SURF.PAK as stage 43):
  * **71 sessions IDENTICAL to stage 48's PRG** (every autoplay session
    but rt_* / b_* / surfdump / orbdump: `prgcmp.sh` with ALT=-, SAVES =
    s03's save made by the stage 48 PRG here, GAME = a folder with the new
    UQM.PAK and SURF.PAK for both): 18559 dump lines; 345 shots
    pixel-identical, 0 differ; "switch 50-50 bytes past the sync point, 0
    late" in every run (s12_victory's credits included); no "out of
    memory" on either side; every orbit entry of the sweep from the
    records (42 of 42). A first sweep of an earlier build found t_chmmr's
    orbit and devices shots and t_hw_syreen's shot different (the map's
    dither pairs used for a shielded world's map, which is tinted after
    the records are read): fixed (the pairs only for the colours they
    were made for), both sessions identical with ORBCHK.TST too, then
    the whole sweep again on the final PRG.
  * With ALT flags: s03_starbase and t_worlds + ORBCHK.TST PLANLOG.TST
    (every orbit: "palette same", "shade 0 of N differ", "map pairs 0
    differ"), t_chmmr and t_hw_syreen + ORBCHK.TST, s03_starbase and
    t_races + ANISCANC.TST / ANICHK.TST ("ani scan check: 3072 lines, 0
    differ"): identical to stage 48's. NOORBT.TST: the heap's layout
    line for line as with the records.
  * The heap: "heap at start" 2183 -> 2239 KB; of the 679 "heap at" lines
    666 have 56 KB more free; the largest blocks: 637 lines 56 KB larger,
    23 the same, 4 smaller (s08's last battles 328 -> 318 KB, s09's battle
    start 516 -> 315 KB with 788 KB free).
  * Timings from the sweep's logs (tprof totals): all 71 sessions
    21028.7 -> 20969.4 s (-59.3 s; the most: t_worlds -7.4 s, t_edge -6.0
    s, t_orbits -4.7 s, s03 -4.1 s, t_sbase2 -4.0 s, t_races2 -3.9 s,
    t_report -3.8 s); by function DoIpFlight -27.6 s (the test hooks),
    DoPlanetOrbit -23.1 s (the orbit entries), DoPlanetSide -4.8 s,
    DoBattle -2.4 s; slower: s08_autopilot +0.45 s (its battles: DoBattle
    +0.56 s over 170 s - the heap's layout), no other session slower by
    more than 0.01 s.
  * t_worlds' orbit entries (arrival to the orbit's first frame, the
    fly-in included; the colours the map uses): 96 colours 6600 / 6505 /
    6490 / 6595 -> 5515 / 5480 / 5475 / 5480 ms, 55 colours 6505 -> 5605,
    19-24 colours 5900 / 5990 / 6120 -> 5645 / 5710 / 5640; t_orbits 6420
    / 6170 / 6510 / 6280 / 6495 -> 5530 / 5480 / 5440 / 5575 / 5470; Luna
    (s01) 6175 -> 5935.
  * dball: base 36.5 fps, 14 e5a1c0da / 14 d3f27555 / 14 d56ac72e; SEED2
    38.5, 9 6afb0555 / 28 d79f84b0 / 8 f6ef2bd9; SEED3 38.2, 11 27d99d78 /
    9 e6cde6ec / 8 5d6580fc; HEAVY2 36.6, 11 cc3af40e / 11 5672c92f / 11
    6ccaf91a; HEAVY3 31.7, 11 73e475ac / 13 e929ce33 / 13 1e3cb106 - the
    hashes as stage 39.
  * mkorbit.py made the same file again from tools/orbraw.gz (and with
    ap_orbit_palette's arrays on the heap: the same bytes); the oracle's
    orbdump (35 s) wrote the 3802 records orbraw.gz holds.
