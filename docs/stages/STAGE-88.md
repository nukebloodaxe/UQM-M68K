# Stage 88

## Status entry

- **Stage 88 (23 Dec 2026): disk reads off the picture.** DharkStar's three
  stage 87 logs (Pack: "numerous graphical anomalies"; Modules and 6 kHz
  "nearly acceptable", some flicker and streaks). David: "I notice the
  disk access still affects normal music pak playback".

  **What the logs said.** All at 50 Hz, 240 lines, nothing starved. Splits
  whose colours went in after their line had begun: 4571 (Pack), 3454
  (Modules), 3933 (6 kHz) of ~124,000, nearly all with an own ACSI read in
  flight; a running DMA leaves his CPU 57 %. Pack reads the most (736
  stream reads, against 632 and 467), so it suffers the most. About 60 %
  of the reads had "started anyway after 40 ms": with a conversation's 27
  bands the old gate hardly ever saw a free moment. Lean splits late: 34
  (Pack), 0, 0. Borders lost 79 / 90 / 66, 17-22 of each while the game
  itself is being loaded.

  **What changed.**
  - **A background read is a request** (adisk.s adisk_req / adisk_hook):
    the interrupt that ends a frame's colour work - the bottom border's
    switch, or a picture's last split below it - starts the DMA itself.
    So many sectors as fit before the next frame's first split
    (asnd_dma.c atari_beam_win, bw_fit); a longer read goes on in pieces,
    one a frame, without a poll. A piece no interrupt took for 50 ms is
    started by the next poll.
  - **The size is measured**: bw_note times the loads (lines a sector,
    clamped 6-40 / 16); 38 lines for the command.
  - **Loads** (pictures, fonts) still go at once and whole, except in a
    conversation, where they wait (< 20 ms) for the end of the alien's
    bands (bw_talk).
  - A load, or a ring that runs low, ends a request after its running
    piece (adisk_cut); what came is kept.
  - The VBL no longer forces the split chain because a DMA is live.
  - **60 Hz: as stage 87** (atari_gap_set). A 60 Hz frame has 50 fewer free
    lines; Modules' rings ran dry there (7-24 starved fills in the model).
  - NOGAPRD.TST: the old way at 50 Hz too.
  - Log: "disk: reads kept to the frame's free lines", "UQM.PAK reads with
    bands on display", "comm bands: N splits' colours in after ..." at each
    conversation's end, "no end ..., N bytes short".

  **Results** (model of DharkStar's STE, ACSI 1.5 ms + 1.9 us a byte,
  st_cmd: New Game, the probe's talk, the Commander's; one run each):
  | | Pack 87 | Pack 88 | Modules 87 | Modules 88 | 6 kHz 87 | 6 kHz 88 |
  |---|---|---|---|---|---|---|
  | late colours in the two talks | 6184 | 1 | 2365 | 24 | 2126 | 24 |
  | late colours, whole run | 9558 | 3139 | 5807 | 2982 | 5610 | 3069 |
  | borders lost | 34 | 14 | 25 | 17 | 13 | 24 |
  | starved fills | 0 | 0 | 0 | 1 | 0 | 0 |
  | ms a talk frame | 39.7 | 40.5 | 68.1 | 66.9 | 54.9 | 54.8 |
  | the probe's start, three pauses (ms) | 1300+670+615 | 1320+1055+860 | 1550+950+1105 | 1530+1590+1540 | 1560+905+835 | 1545+1355+1105 |

  The talks' figures "87" for Modules, 6 kHz and Pack are this build with
  NOGAPRD.TST (stage 87 does not count them by talk). Borders lost: no
  clear gain - with the old way 6 kHz gave 13 in one run and 26 in
  another. The intro (t_intro,
  Pack): 10,174 -> 3222; at 1.2 us a byte 6110 -> 1747.

  **The price**: a conversation's start takes longer, by ~0.6 s (Pack) to
  ~1.1 s (Modules): the alien is on display while its later frames load.

## Checked
- prgcmp.sh against stage 87's PRG: Pack, and again with CHAIN.TST - s01,
  s02, s03, s04, s06, t_intro, t_menus, t_comm, t_races, t_races2, t_sell,
  t_ip, t_victory; Modules - s01, s03, s04, s06, t_ip, t_comm, t_races,
  t_sell: all IDENTICAL, every screenshot the same.
- DDCHK.TST, Pack and Modules: 802 + 274 background, 5 + 3 held, 314 + 377
  pack reads equal GEMDOS's.
- Lost reads (every 130th), Pack and Modules: 0 starved fills.
- 60 Hz, Pack and 6 kHz: 0 starved fills, late colours as before.
- Steem SSE 4.2.1, TOS 1.62: both talks - 1 of 233,621 splits late, no late
  colours, no border lost, no streaks on 3000 filmed frames. Intro and
  menus: the same as stage 87's PRG (20 / 21 late, 1975 / 1973 late
  colours, there in both). lost.py's 520 frames at 30 s are the "IFL
  presents" picture, black at the bottom; no border is missing.
- Steem has no ACSI own reads here: the new path ran in Hatari's model
  only, never on a real STE.
- DISPTEST.PRG rebuilt (hw.s changed; two stubs): the same picture as
  stage 87's, 891 of 891 borders open (Hatari, 60 Hz).

## Tried, not kept
- All loads in the free lines: pack reads 54 s instead of 8, pauses to 3 s.
- Loads free until the alien is shown (comm.c flag): the same pauses, the
  streaks back (50-80 a talk).

## Next
- What is left (~3000 in the run above) is from loads at the menus, the
  title and a change of screen: 8 KB reads over ~9-17 bands each. They
  could go behind black, or into the free lines in larger pieces.
- The longer start of a conversation: load the alien's later frames before
  the first is shown.
- Late colours in the intro / menus without any disk (Steem, 1973 in stage
  87 as well): not looked into yet.
- Lean splits for title, menu, intro pictures: his Modules and 6 kHz logs
  have 0 late, so the first kind is steady on a real STE.
- Borders lost while the game itself loads (17-22 a start).
- "no end -2" at sector 11646841 x 16 in both his Pack and Modules logs
  (and stage 83's): read again through GEMDOS, no gap; the log now says how
  many bytes were missing.
