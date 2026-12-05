# Stage 52

## Status entry

- **Stage 52 (5 Dec 2026): David's two findings - the cargo display at
  Hayes' mineral sale in the alien's band colours (now its own colours,
  the alien unchanged beside it) and Earth's long orbit entry (real clock:
  arrival to the first orbit frame 18.7 -> 5.9 s; its set-up 15.9 -> 3.1
  s).** (**UQM.PRG and UQM.PAK**; MUSIC.PAK, SURF.PAK unchanged.)
  1. **The cargo display beside the comm bands.** The bands give each
     4-line band of the alien window its own colours for the pens the
     frame, the status panel and the subtitles do not use on those lines
     (stage 12); which pens those are was read once, when the window
     opened (cb_scan). Hayes' (and the Melnorme's) sale then draws the
     cargo display in the status panel - pens 9-11 for its background,
     amounts and selection, the elements' icons in others - and on the
     window's lines those pens showed the alien's colours (David: "the
     colour banding seriously in trouble for the top-right window"). Now
     (agfx.c `atari_comm_panel_pens`, called by cargo.c DrawCargoStrings
     when the display opens, through comm.c `ste_comm_panel_drawn`): the
     pens outside the window are counted band by band; where the panel
     drew something new, a band keeps first the cargo display's own
     colours (the caller's list: background, selection, text), then its
     most used new pens (the icons), as many as leave **8 free pens for the
     alien** (CB_PANEL_FREE) - never taken away while the conversation
     lasts. If a band gained one, the fit (`_comm/<race>`, freed once the
     pens were first made) is read again, the free pens are dealt out
     again (cb_pens), the alien is drawn whole for the new pens
     (commanim.c ste_DrawAlienBand, the subtitle over it) and only then
     are the new band colours shown (`atari_comm_rescan_done`; `cb_hold`
     keeps cb_push off meanwhile). Every pixel outside the window whose pen
     its band does not keep goes to the nearest kept pen
     (`atari_comm_panel_fix`: the icons; after each later redraw of an
     element's line or the "Free" line only the cargo colours a band lacks
     are looked for, by plane logic, in those rows). NOCOMMRS.TST: as
     before. The first try kept every new pen (Hayes then had 3-4 free
     pens in those bands: much of his picture in the plain palette); the
     second kept them by count only (an icon's pen beat the selection's,
     whose row then lost its numbers).
  2. **Shots with the bands** (aautoplay.c, shot2png.py): a shot now
     carries the raster bands' table that shows ("BAND" after the screen),
     and `BANDS=1 shot2png.py` applies it line by line - the first shots of
     a comm screen as the STE shows it (without BANDS the PNG is as before,
     so shots compare with older PRGs'). This is how item 1 was judged.
  3. **A shielded world's halo in integers** (plangen.c CreateShieldMask):
     the 89 x 89 halo was ~3500 pixels of soft-float doubles (~5 s at
     Earth's orbit entry): now the same pixels from the integer square
     root, mulu.w and divs.w (the double expressions are truncations of
     rationals with denominators 256 and 1792, which a double never rounds
     up to an integer: exact). SHIELDDB.TST: the doubles. Its
     WriteFramePixelColors into a planar canvas went through put_any a
     pixel (1.4 s): now a 16-pixel group at a time, the planes and mask
     made in registers (agfx.c TFB_DrawCanvas_SetPixelColors).
  4. **Earth made offline** (UQM.PAK `_orbt/defd`, type 254 in
     `_orbt/all`): Earth is a defined world (its map and elevations are a
     picture), which SURF.PAK and stage 49's orbit records (the oracle's
     orbdump never orbits Earth) both left out: its light map (5.1 s) and
     its orbit palette and shade searches (1.8 s) were worked out at each
     orbit. DEFDUMP.TST writes the STE's own inputs and results
     (DEFORB.RAW: the map's colours and counts as an orbdump record;
     DEFLMAP.RAW: the elevations and their light map), kept as
     tools/deforb.gz and tools/deflmap.gz; mkorbit.py adds the first to
     orbgen's input and makes `_orbt/defd` from the second. plangen.c takes
     the light map only where the stored elevations are the map's, all
     18150 bytes compared (`ste_defd_light`; NODEFLM.TST: never;
     DEFLMCHK.TST: compared with ap_light_map - "same"), the orbit record
     as stage 49's (ORBCHK.TST: "palette same", "shade 0 of 12446 differ").
  5. **The heap at start kept**: stage 52's code (~1.5 KB of it after
     -Os on the functions that run once a sale or an orbit, and cb_pens
     no longer inlined in two places) took the PRG past one of malloc's 8 KB
     steps (2239 -> 2231 KB at start). amain.c now keeps 60 KB back from
     malloc, not 64: the chunk is rounded up to 8 KB, so TOS keeps 52-60
     KB (53.5 KB here; the stack is in the program's own memory,
     `_stksize`). UQM.LOG's new "start:" line gives what TOS had and the
     heap. The PRG is ~40 bytes under the step: see "Hard-won facts".
  6. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 52).** David: copy **UQM.PRG and UQM.PAK** (the
  pack has Earth's light map and orbit record; with stage 50's pack Earth
  works as in stage 51 apart from the halo, ~6 s quicker). In Steem: sell
  minerals to Hayes - the cargo window in its own colours, Hayes as before
  beside it (the sale starts ~1.4 s later than before: the alien is
  converted again for the panel's pens - press a key and it ends at once,
  as on the PC); go into Earth's orbit (~5 s, was ~18). From stage 40: the
  60 Hz picture and a 60 Hz-only display. Real STE with a hard disk:
  UQM.LOG's "disk:", "border:", "bands:" lines, how a save, a load, a
  conversation's start, an orbit entry and a system entry feel, and that
  the quit is clean. Then: **the heap step** (the PRG is ~40 bytes under
  it - the next stage that adds code should first take some out, or keep
  BSS small); the sale's start (the alien converted again in C: ~0.85 s,
  the pens counted ~0.5 s); hyperspace's drawn frame (~430k cycles); the
  conversation start (string tables ~1.2M, the font 0.46M); a subtitle
  page ~1.6M; malloc's small requests; the comm bands' splits (~15 % of
  the CPU while a conversation shows - real hardware first); Earth's
  remaining 3.1 s (the texture array, shade rows for its 254 colours, the
  sphere set-up, the halo's frame); known issues 0c, 0d.

## Details: Stage 52

Measured under autoplay's virtual clock (pure 8 MHz work) unless the real
clock is named. Reference: stage 51's source rebuilt here (the same bytes
as the shipped PRG but its build time) with stage 50's UQM.PAK
(/home/claude/ref51).

- **Earth** (t_earth.txt, new: New Game, ipgo 2, ipgo -1 after the
  probe's message, until DoPlanetOrbit; PLANLOG.TST): the orbit's set-up
  (GeneratePlanetSurface) light map 5145 -> 405 ms (from the pack), orbit
  palette fit + shade table 2145 -> 1000 ms (the record: the searches
  memo'd), the halo ("first frame") 7730 -> 850 ms (item 3: the doubles
  6.2 s, put_any 0.6 s), in all 15.9 -> 3.1 s; tprof's wait before the
  first orbit frame 20.7 -> 8.0 s (with the fly-in, which the virtual
  clock draws frame by frame: 3.4 s). **On the real clock** (rt_earth.txt,
  the same without vtime): arrival to the first orbit frame 18.7 -> 5.9 s,
  orbit start to the planet shown 18.0 -> 5.3 s (Luna: ~3.7 s). The
  profile of stage 51's (GeneratePlanetSurface to PlanetOrbitMenu, 19.4 s):
  soft-float 25 %, the light map 22 %, the orbit palette / shade searches
  11 %, put_any 5.6 %, the zoom's stamps the rest.
- **The sale** (t_sell.txt, new: s03's save, Luna's orbit and back, the
  starbase, Hayes, "minerals to offload"; CARGOSHT.TST shots CRGnn at the
  display's opening and each selection, CRGEND at the sale's end;
  SLOWSALE.TST: a unit at a time though autoplay holds a key): 100 units
  sold in 3.9 s (stage 51 / NOCOMMRS.TST) -> 6.1 s - the alien drawn again
  for the new pens 0.85 s (cb_planar in C: the pack's converted frames
  are for the old pens), the pens counted 0.56 s, the rest ~8 ms a unit.
  Steps on the way: every redraw scanned all 107 window rows (9.0 s), its
  rows only (8.7), plane logic for the cargo colours a band lacks (7.4),
  the panel's groups only (6.5), the groups' masks and kept pens made once
  per deal (6.1). With autoplay's held key (as when a player presses one)
  the sale ends at once, as before.
- **The crash on the way**: a write to `mark_rows`, NULL outside an arena
  frame, put the panel fix's marks into the exception vectors (address
  y * 4): bus errors in unrelated code (lm_cols) a while later. Hatari's
  debugger (strun.sh DEBUG="c;c;r;m a7 192") showed the wild PC; the
  NOCOMMRS runs were clean. And cb_pens read cb.band[], which pointed into
  the fit freed at the conversation's start: the fit is read again now.
- **mkpack**: NODEFORB=1 NODEFLM=1 gives stage 50's UQM.PAK byte for byte
  (md5 0e2bc463e81f8ab22d04a88d245446dc); with them +39692 bytes (Earth's
  record ~3.4 KB, `_orbt/defd` 36316 bytes).
- **The heap**: "start:" line - TOS had 2610650 bytes free with the PRG
  before item 1's last changes; chunk = free - 60 KB rounded up to 8 KB.
- Test hooks (stage 52): NOCOMMRS.TST, CARGOSHT.TST, SLOWSALE.TST,
  SHIELDDB.TST, DEFDUMP.TST, NODEFLM.TST, DEFLMCHK.TST.
- **Checks** (UQM.PRG md5 122a6ed56ec0eb3ffcbb4b681dc93e68; UQM.PAK md5
  078a61f059f4bea65030f053994bcd03; MUSIC.PAK, SURF.PAK as stage 50):
  * **73 sessions IDENTICAL to stage 51's PRG** (every autoplay session
    but rt_* / b_* / surfdump / orbdump, t_earth and t_sell included:
    `prgcmp.sh` with ALT=-, OLD = stage 51's PRG with stage 50's UQM.PAK
    (GAMEOLD), NEW = this PRG with this UQM.PAK, SAVES = s03's save made
    by OLD in the sweep): 18666 dump lines; 348 shots pixel-identical, 0
    differ; "switch 50-50 bytes past the sync point, 0 late" in every
    run; no "out of memory".
  * The heap: 764 "heap at" lines, 756 the same; 8 sessions with a line
    1 KB apart in free or in largest block, both ways (s02 battle start
    largest 391 -> 392, s03 battle start free 449 -> 448, t_orbits orbit
    largest 594 -> 593, ...) - the PRG's text is 6.6 KB longer, so the
    heap's blocks start 6.6 KB further on; "heap at start" 2239 KB as
    stage 51's (item 5).
  * Timings (tprof totals): all 73 sessions 20876.1 -> 20856.2 s (-20.0
    s): t_earth -12.7 s, t_hw_syreen -6.9 s, t_chmmr -6.9 s (shielded
    worlds: item 3; Earth also item 4), s02_melee -0.5 s; slower: s14_trade
    +2.9 s (the Melnorme's sale: the cargo display - item 1), t_sell +2.7
    s, others within 0.1 s.
  * Earth: shots earth1 / earth2 pixel-identical to stage 51's with and
    without SHIELDDB.TST; ORBCHK.TST "palette same", "shade 0 of 12446
    differ"; DEFLMCHK.TST "same".
  * The sale (t_sell, SLOWSALE.TST, CARGOSHT.TST): the panel's redraws
    by rows and by the cargo colours give the same screens and band
    tables as fixing every row of the window each time (CRGnn, CRGEND).
