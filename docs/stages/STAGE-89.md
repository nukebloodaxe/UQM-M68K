# Stage 89

## Status entry

- **Stage 89 (24 Dec 2026): stage 88 undone on the drive it was wrong
  about; reads timed by when their bytes land.** DharkStar on stage 88: "a
  graphical disaster". David: "check the changes between 87 and 88 ...",
  "my main concern was when I saw you reducing the buffer for data".

  **What the logs said** (his STE, stage 87 -> stage 88):
  | | Pack | Modules | 6 kHz |
  |---|---|---|---|
  | late splits in the two talks | 41 -> 551 | 7 -> 204 | 9 -> 291 |
  | lean splits late | 34 -> 523 | 0 -> 203 | 0 -> 289 |
  | own ACSI reads | 1250 -> 1301 (1649 commands) | 1186 -> 1244 (1333) | 1027 -> 1028 (1123) |

  3 to 5 late splits on almost every stream read.

  **What was wrong with stage 88.**
  - His drive answers a command after ~6-9 ms (100-140 display lines), then
    brings a sector in ~5 lines (adisk_wait's ticks, the counter standing /
    moving: 6.2 ms a command and 0.57 ms a KB; 4-8 KB reads mostly 150-200
    lines). Only the bytes cost the CPU (it runs at 52-58 % then).
  - The model of his STE had 1.5 ms and 15 lines a sector, and a CPU at
    76 % (`HATARI_CPU_BURST=83,40` is x2 for 40 of 83 cycles, not stopped).
  - So stage 88 began its pieces right after the border (line 200): on his
    drive their bytes came ~110-140 lines later - on the next frame's first
    bands. In the model they had ended by then.
  - It cut reads into pieces of 2-6 sectors: more commands, each a chance
    to hit. And it had taken out stage 87's guard (chained splits in a
    frame that starts with the DMA live). A lean split has ~610 cycles from
    its interrupt to its line: gone at 53 %, a whole line late.

  **The model, corrected**, does what his logs say: talks' late splits 14
  (stage 87) and 2532 (stage 88), borders lost 93 and 78 (his: 79, 90).

  **What changed.**
  - **The bytes are aimed, not the command** (asnd_dma.c bw_aim): the
    command goes out while the bands are on display, so much earlier that
    the bytes land between the border's switch and the next frame's first
    split. Streams: hw.s dsk_spl starts them at a given split (adisk_fln);
    loads under bands wait for the line (bw_load).
  - **The drive is measured as the game runs**: the target's INT as an MFP
    interrupt, once a read (adisk.s ad_end), gives each read's time; bw_note
    follows the low and high twentieths, apart for loads and streams. Not
    in chained frames (the chain holds interrupts off), nor where a driver
    has that interrupt on.
  - **No pieces**: a stream's read is one command, asked for when 8 KB of
    its ring are free (4 KB before), the most that fits the gap (8-16
    sectors on his drive, 4 at least). Loads under bands go in parts of
    that size. Commands in st_cmd, Pack: 810 the old way, 1978 stage 88,
    1135 now. The rings are 32 KB as before: 2.6 s
    of music, 5 s of speech.
  - Never over the border's switch: a lost border is 40 black lines.
  - Stage 87's guard is back, for reads that land wrong all the same.
  - 60 Hz too.
  - Loads over 16 KB under a screen full of bands: at once and whole.
  - NOGAPRD.TST: reads begin as in stage 87.
  - Log: "disk: the drive: loads / streams answered after ...", "lines from
    command to end".

  **Results** (the corrected model, 6.8-9.3 ms + 0.65 us a byte; st_cmd:
  New Game, two talks; one run each):
  | | Pack 87 | 88 | 89 | Modules 87 | 88 | 89 |
  |---|---|---|---|---|---|---|
  | late splits in the talks | 14 | 2532 | 1 | 18 | 837 | 7 |
  | late colours, whole run | 5929 | 2690 | 428 | 3108 | 1639 | 421 |
  | ... in the talks | - | 1301 | 112 | - | 277 | 79 |
  | borders lost | 93 | 78 | 22 | 74 | 90 | 37 |
  | starved fills | 0 | 0 | 0 | 0 | 0 | 0 |
  | the probe's start, ms | 1305+675+605 | 1325+995+830 | 1325+805+820 | 1540+885+1110 | 1540+1395+1520 | 1540+1260+1710 |

  6 kHz: 0 late, 303 late colours, 42 borders. The intro (Pack): late
  colours 4499 -> 1038, borders 88 -> 40 (stage 87 -> 89).
  Other drives in the model (stage 87 -> 89, late colours, Pack): 9-14 ms
  5900 -> 1710; 1.5-2 ms 1785 -> 232 (borders 77 -> 94, no gain).

  **The price**: with Modules a conversation starts ~1 s later than in
  stage 87, with Pack ~0.4 s.

## Checked
- prgcmp.sh against stage 87's PRG, Pack and with CHAIN.TST: s01, s02, s03,
  s04, s06, t_intro, t_menus, t_comm, t_races, t_races2, t_sell, t_ip,
  t_victory: all IDENTICAL, every screenshot the same.
- DDCHK.TST, Pack and Modules: 595 + 218 background, 317 + 379 pack, 5 + 3
  held reads equal GEMDOS's.
- Lost reads (every 130th): 0 starved fills, read again through GEMDOS.
- 60 Hz, Pack and 6 kHz: 0 starved fills, late colours 8576 -> 3044 and
  4519 -> 2838.
- Steem SSE 4.2.1, TOS 1.62, both talks: 0 late, 0 late colours, no border
  lost. One frame before them (in fopen, start-up): 1 late split, 11 late
  colours. Steem has no own ACSI reads here.
- DISPTEST.PRG rebuilt: the same picture as stage 87's.
- **Not on a real STE.** The model now repeats two of his logs; that is
  evidence, not proof.

## Mistakes to keep in mind
- A model is checked against a log of a build the tester has already run,
  *before* its verdict on a new one is believed. Stage 85-88's never was.
- `movem.w (sp)+,d0` sign-extends into the long: an interrupt handler that
  keeps the flags so must use `movem.l`.

## Next
- His log's "the drive" lines: are the answers where the model has them?
  Their spread sets how much can be won.
- Conversations' start with Modules (the loads wait for their lines).
- Loads over 16 KB under full-screen pictures (title, menu, intro).
- More of the tune held in RAM in a talk (~600 KB are free there).
