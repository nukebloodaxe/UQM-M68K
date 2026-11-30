# Stage 12

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 12 (12 Nov 2026): many more colours outside melee - raster
  bands (Iron Seed's technique).** David: comm screens etc. used a rather
  limited palette.
  1. **Comm screens:** the alien window (243x107, 63-197 colours a race)
     gets **16 colours per 4-line band** from Timer B splits (27 bands,
     ~10-11 free pens each + the frame's black/greys: up to ~300 colours
     in the window). Pens the frame, the status panel and the subtitles
     use on a band's lines stay as they are, so a split that is a few
     cycles off never shows. Fitted offline per race (`tools/commfit.py`,
     `_comm/<race>` in UQM.PAK): greedy medoids over the race's colormap
     tables, so the comm colour animations (Hayes' low power, the
     Chmmr/Slylandro/... cycles) and fades only rewrite the band palettes -
     the frames are never re-converted. **All 26 conversations** checked
     (tools/commshot.sh, COMMnn.TST): bands on, 0 late splits, no memory
     warnings; eval/stage12_comm_all.png (a few had already ended by the
     shot), eval/stage12_comm.png (stage 11 v 12).
  2. **Title, main menu, intro slides:** 16 colours per 8-line band
     (scrpal.py `screen_pic_bands`, "BND0" after the AIMG's PLN0): ~30
     bands of 16 instead of one palette - the logo, Ur-Quan head, planet,
     slides much cleaner (eval/stage12_*.png). The band chain now crosses
     the bottom-border switch (lines 196-202 have no splits; the border
     handler resumes the chain).
  3. **BLiTTER off while bands show** (CPU blits): in shared mode it holds
     the bus 64 accesses at a time, which made ~1 split in 10 late while
     Hayes talked; with the CPU: 0 late in every run.
  4. Fixed on the way: the credits after the main menu's time-out ran in
     the title's colours (now `atari_pic_palette_leave` first).
  5. **Heap:** the intro broke at first (a slide's 64 KB index array could
     not be allocated after this stage's ~12 KB of BSS): all band state is
     now allocated while used (BSS +0.6 KB). The heap is that tight at the
     intro - see Known issues 3.
  Battle unchanged: seeded base 37.3 fps, state hashes identical to stage
  11, border misses 0. Test hooks: `COMMnn.TST`, `CBLOG.TST`,
  `NOCBANDS.TST`, `NOPBANDS.TST`, `CBBLT.TST` (see "Stage 12").

## Details: Stage 12 (raster bands: comm screens, screen pictures)
- **hw.s band chain**: table from C = word n + n entries {long offset of
  line L (bit 31: use hw_pal_shadow - the comm's restore below the
  window), word L, word next (DE ends to count after this split; bit 15:
  the bottom border first), 16 colour words} (CbEnt, 40 bytes). The VBL
  takes `hw_cb_pend` (-1 = off) into `hw_cb_active`, writes the shadow
  palette every frame while active, arms TBDR = L0 - 1. `cb_split`: see
  "Hard-won facts". Diagnostics: `hw_cb_splits`, `hw_cb_late`,
  `hw_cb_lhist` (late per remaining count), logged by `CBLOG.TST` at each
  comm background redraw and at comm end.
- **agfx.c hardware bands** (`hwb_push(owner, n, lines, colours, fade,
  restore)`): three tables (malloc'd while used), never writes the active
  or the pending one (a half-written table tore a frame during Hayes'
  colormap steps); merges equal neighbours; fades like push_palette;
  turns the BLiTTER off (`CBBLT.TST`: keep it) and back on in `hwb_off`.
- **Comm bands** (comm.c calls `atari_comm_begin` after the window, frame
  and panel are drawn, `atari_comm_suspend` around the conversation
  summary, `atari_comm_end` at the end): the fit file is read
  (`_comm/<race>` from "comm.<race>.graphics"), the pens left/right of the
  window on each band's lines are scanned (`cb_scan`), the free pens =
  not those, not the static ones (black, the frame's greys), not the
  subtitles' two; `cb_pens` applies the first n reps of the greedy order
  -> `pm[cm][band][index]` pens; the fit file is freed. `cb_stamp`
  (atari_stamp): an IDX image drawn with colormap 10/11 into the window
  converts through `cb_planar` (each row through its band's pens, cached
  per screen y and fit serial); the first background draw switches the
  hardware on. `cb_colours` reads colormaps 10/11 at each alien draw:
  a new version = new band colours only. Members the fit never saw in a
  band (should not happen) get the nearest band colour.
- **commfit.py**: members of a band = (cmap, index) present in its rows
  (the background, every animation frame at its hot spot, weight 0.25),
  features = the colour in every table of the .ct (STE-quantised, 3/4/2
  weights); greedy medoid build (PAM BUILD) from the static pens; the file
  stores per band the members, their initial static pen and per step the
  rep and the members that move to it. Tried: centroid colours instead of
  medoids for single-table races (worse); band height 2/3/6/8 (4 is as
  good as 2: free pens are what count).
- **Picture bands** (scrpal.py, mkpack, agfx.c `pic_palette(c, y)`): per
  band k-means 16 colours (black, white fixed: the menu's text and
  highlight) on its rows + one of context each side, then FS dithering
  with each row's band palette. "BND0" block: u16 n, per band u16 first
  line + 48 bytes. The runtime keeps band 0 in spal_col (the shadow: the
  top), splits for the rest from the picture's screen y on (slides are
  centred: 20 lines down - the fitter avoids screen lines 196-202 for that
  offset too; hwb_push moves a split off them anyway). `spal_row(y)`:
  the colours row y shows - draw_additive (menu highlight) and the
  subtitles' pen (summed over the bands the glyphs reach) use it.
  `NOPBANDS.TST` = one palette (the indices are still per band: looks
  wrong, for comparisons only).
- Test hooks: `COMMnn.TST` (solarsys.c: on arrival in the first system,
  InitCommunication (nn), commglue.h order: 00 Arilou, 01 Chmmr, 02
  commander, 03 Orz, 04 Pkunk, 05 Shofixti, 06 Spathi, 07 Supox, 08
  Thraddash, 09 Utwig, 10 VUX, 11 Yehat, 12 Melnorme, 13 Druuge, 14
  Ilwrath, 15 Mycon, 16 Slylandro, 17 Umgah, 18 Ur-Quan, 19 Zoq-Fot-Pik,
  20 Syreen, 21 Kohr-Ah, 22 talking pet, 23 Slylandro home, 24 drone, 25
  Yehat rebels; ship races show the encounter menu first: Return =
  converse - tools/commshot.sh presses it), `CBLOG.TST`, `NOCBANDS.TST`,
  `NOPBANDS.TST`, `CBBLT.TST`. tools/hcrashplay.sh also stops on bus
  errors now; a breakpoint recipe that found the intro crash: `--parse`
  a file with `b pc = $ADDR && a0 = 0`, then `r` / `m a7 96` through a
  fifo on stdin.
- CPU: a split costs ~1 line of waiting + ~250 cycles (~650 cycles):
  comm ~28 splits = ~18k cycles a frame (11 %), pictures ~30 = 12 %.
