# Stage 60

## Status entry

- **Stage 60 (15 Dec 2026): DharkStar's second log (stage 59b) - the
  top edge at 200 lines, and stream reads on his disk.** His report
  (Atari-forum, 1040STE, TOS 1.62 DE, SC1435): DISPTEST F3 + S, then the
  game at 50Hz 200; the picture is centred now, but "text output near
  the top of the screen still appears slightly cut off"; streaks and
  flicker "still present, including during gameplay, for instance when
  encountering and communicating with an alien race" (8 Alt+Help marks,
  two conversations: the Ur-Quan probe, the commander). Not yet tried
  without MAINMENU.PAK.

### What the log says
- The STE itself is clean: 47774 frames all 246 Timer A ticks, no
  register writes, no VBL 8+ lines late, no border (200 lines).
- Band splits: 457026, late 13216 - **12745 of them in a disk read**
  (96 %). Stream reads 2989 (11776 KB, 12517 Hz mono music + 6258 Hz
  speech), late splits during them 9343 (~3 a read); UQM.PAK reads 3348.
- "18965 fit nowhere, 92 made smaller": the gate's disk factor ended at
  **3.23 x** HWCHECK's STE - a 4 KB read modelled at ~21 ms (326 lines),
  1 KB at ~14 ms: nothing fits a 200-line picture's 113-line gap, so
  every read went at the gap's start whatever its size.
- That factor was the **slowest read seen**, held: stage 38's estimate
  went up at once to any slower read and down 1/32 a read. The same log
  has "longest sound fill 15 ms (at VBL 41238)" in the commander's
  conversation - asnd_vbl's own work is bounded (two VBLs of samples,
  the mixing in asnd.s; its gcc output checked), so 10-15 ms in the VBL
  is most likely something of his machine's at a higher level (TOS's
  Timer C chain: a resident program's etv_timer hook?). A read with such
  a VBL in it measures 2-3 x its time.
- The late splits by "splits left" are spread evenly over the comm
  frame - not reads that just overran the gap's end. Which it is (a
  genuinely slow drive, or a few slow reads) the log cannot say: stage
  60 logs each read's time.
- 287 starved fills (5.7 s of 954): not looked into yet (their times
  are not in the log); the ring is forced at half (195 times).

### What changed
- **The gate's disk factor** (asnd_dma.c rd_learn): up 1/16 for a slower
  read, down 1/112 for a quicker one - it settles where ~7 reads in 8
  are quicker (the first reads seed it); the slowest is kept apart
  (`rd_smax`). OLDSLOW.TST: stage 38-59's estimate and stage 58's rd_fit
  sizes, for comparison.
- **rd_fit**: the most whole sectors (512 bytes at least, not 1 KB) that
  fit the frame's longest stretch with 16 lines for the poll (was 24),
  not just halves; where even the least does not fit by far and the
  ring has room, **8 KB** (a read runs past the stretch by its time less
  the stretch: when a read's own set-up is longer than the stretch,
  fewer, longer reads run past fewer times; where it fits, the smallest
  read that fits runs past none).
- **Reads in the drive's logical sectors** (`rd_unit`: BIOS Getbpb of
  the pack's drive, logged once a drive: "disk: drive C: logical sectors
  of N bytes"). A 60-120 MB sound pack is on a partition over 32 MB,
  whose logical sectors are 2-8 KB; GEMDOS reads a whole logical sector
  it is asked for part of into its buffer, and whole ones straight into
  place. Music and speech reads are now at least a logical sector (4 KB
  at least) and always end on one (stage 58 aligned only the shortened
  reads to 512) - a driver call a read instead of two or three.
  UNIT8K.TST: 8 KB, as on a 256 MB partition.
- **UQM.LOG**: "disk: N stream reads up to MARK n / the end; display
  lines each took (<25 <50 <75 <100 <150 <200 <313 more) 1 KB ..., 2 KB
  ..., 4 KB ...; late band splits each (0 1 2 3-5 6-10 11+) ...; the
  gate's factor" at every Alt+Help mark and at the end (since the last
  one: a conversation's reads apart from the menu's); "machine: cookies
  ...; boot drive C, AUTO: ..." at start (the cookie jar's names and the
  boot drive's AUTO\*.PRG - a driver, a cache, a resident program; not
  on a floppy boot drive: a disk access with no disk waits for TOS's
  alert); "... fit nowhere (N of them 8 KB)".
- **Conversations at 200 lines** (comm.c `ste_view_top`,
  `ste_resp_bottom`): the alien's subtitles start no higher than the
  view's top (most races' text starts at the window's top: the first
  line was cut - DharkStar's "text near the top"), the responses scroll
  before the view's end (they ran 12 lines past it), the "more" arrow at
  the shown bottom. 60Hz 224 gets the same (4 lines). 240 lines: as
  before.
- **SLOWX15 / SLOWX2 / SLOWX3.TST**: the slow-disk model 1.5 / 2 / 3 x
  HWCHECK's STE; **SLOWJIT.TST** every 37th read 12 ms longer (hw.s
  `hw_hdsim_us`, asnd_dma.c `hd_sim`).
- README.TXT: why 200 lines leave edges out (a 320 x 240 game; a 320 x
  200 layout planned), what helps on a slow drive (6258 Hz mono packs,
  speech only if wanted, the packs on the fastest drive), and asks for
  the drive interface and driver.

## Checks
- rt_commend (the probe on the real clock, 12517 mono full MUSIC.PAK,
  URQUAN.SPK 6258, L200.TST, SLOWHD.TST):
  - HWCHECK's disk: stream late splits OLDSLOW 257 -> 219, factor 1.25 /
    1.36 (slowest 2.76 / 2.42); 4 KB reads 100-200 lines, nearly all
    with 0 late splits - Hatari's comm stretch holds them.
  - 1.5 x + SLOWJIT: OLDSLOW's factor ended at 2.99, the new 2.01; the
    reads (4 KB 150-313 lines) overran either way (8026 / 8197 late):
    in that model no read fits a comm frame.
  - UNIT8K: 8 KB reads, no starved fill, music and speech played.
- Comm shots at 200 lines (c200.txt / t_comm with L200.TST): the probe's
  subtitles whole from the view's first line (were cut), Hayes' too;
  the responses inside the 200 lines.
- s03_starbase: DUMPS identical to stage 59b's; heap at start 2330 ->
  2326 KB (the new code).
- dbench: 35.9 fps (59b: 36.0, run beside another Hatari), hashes 14
  e5a1c0da, 14 d3f27555, 14 d56ac72e as before.
- The full sweep was not rerun: the changes are the sound streams' read
  sizes, logging, and comm layout only at 200 / 224 lines.

## Next
- DharkStar: a run with this PRG, Alt+Help in a conversation and on the
  menu; the new "disk: ... stream reads" lines say how long his reads
  take and whether 2 KB would fit; the "machine: cookies / AUTO" line
  and his drive interface and driver. Try the 6258 Hz mono packs (half
  the reading).
- If his reads are genuinely ~20 ms (a slow driver): no read fits a
  banded frame; then the comm bands themselves (fewer splits while a
  read runs, or a plainer palette for the rows a read covers).
- The 15 ms VBL: log the longest VBL with what ran in it (TOS's Timer C
  chain is not ours: hook etv_timer's time?).
- 287 starved fills: log when (VBL, screen) they happen.
- Next session (David): a 320 x 200 layout - the screens' elements
  brought closer, so the 200-line pictures lose nothing.
