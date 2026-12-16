# Stage 65

## Status entry

- **Stage 65 (16 Dec 2026): band splits fire a line early while the DMA
  chip moves disk data.** David sent DharkStar's stage 64 log.
  - **Stage 64 worked:** all five packs and URQUAN.SPK were read without
    the driver. 563 of 567 own reads came in complete with the DMA
    status's error bit low, so the bit means nothing on his machine.
  - **Still late:** 2299 of 96 699 band splits, 1162 of them during
    UQM.PAK's own reads.
  - **What they interrupted** (mapped with the stage 64 map, text base
    $1B1EC):
    - `adisk_wait` / `adisk_poll` (the CPU waiting for a load's read),
      IPL 3;
    - during the background stream reads: anything at all -
      `ablit_mask`, `asnd_poll`, `ar_poll`, `TFB_ProcessEvents`,
      `NativeGetTimeCounter`... - also IPL 3;
    - the driver's $12C0E-$12C1A only after the music had gone back to
      GEMDOS (two reads with "no end -2").

  Nothing held the mask. What's left is the DMA chip itself. It takes
  the bus for every 16 bytes it brings in, so with his drive a fast
  transfer slows the CPU, and with it the band handler. Stage 63's
  margin (~200 cycles in Hatari) wasn't enough on his hardware. Hatari
  and Steem don't model that bus use.

  **The fix:** while an own read is in flight (`adisk_state` 1) or the
  driver is reading (`hw_rd_busy`), each band split fires one line
  earlier and its poll waits that line out. That costs ~512 cycles a
  split, and only during a transfer.

  **Also:**
  - Own reads now wait 8 s for the end, not 2 s. His drive went past
    2 s twice, maybe a disk spinning up.
  - After a timeout the DMA is reset, so a late transfer lands nowhere.
  - A stream gives up its own reads after the third failure, not the
    first.

### How it works
- **hw.s cb_split, `.ear`** (after CB_NEXT's bit 15 test, not for the
  border's count):
  - When `hw_rd_busy` is set or `adisk_state` is 1, and the count is 2
    or more, the count is one less and `hw_cb_early` is counted.
  - The VBL's first split does the same (`.te1` / `.te2`).
  - The poll's target is unchanged, so the split waits the extra line.
- **Timer B's pending bit cleared before each arm** in cb_split (`.arm`,
  `.arml`, `.last`: `move.b #$fe,$fffffa0b.w`, IPRA bit 0 cleared).
  - In Hatari, a split fired a line early left a Timer B pending at
    `.last`. The border's interrupt then came at once, ~77 lines early:
    "early, counted again" went from 0 to 217.
  - Found with a debug ring (who armed last, the count, IPRA bit 0 at
    the arm). With the clear: 0.
  - DharkStar's logs show 37-46 "early, counted again" on the real STE.
    This may be the same thing.
- **adisk.s**:
  - The end timeout is 1600 ticks (8 s).
  - `.tmo` toggles the DMA direction ($190 / $090: count and FIFO
    cleared) before $080.
- **asnd_dma.c ar_poll**: a failed own read sends that chunk through
  GEMDOS ("own ACSI read failed (n) - this music chunk through GEMDOS").
  At the third failure the stream goes back to GEMDOS for good.
- **UQM.LOG**: "bands: N splits fired a line early (an ACSI transfer may
  be running)" at the end.
- DISPTEST: `unsigned char adisk_state` stub (hw.s reads it).

## Checks
- **ACSITEST + DDCHK + SLOWACSI** (Hatari), on the 8 KB-sector,
  READ(10) image, st_cmd:
  - 6046 splits fired early, 263 197 splits, 0 late.
  - "early, counted again" 0 (217 before the IPRA clear).
  - DDCHK 372 + 754 compared, 0 differ.
- **s03_starbase**: DUMPS and the 11 shots identical. 868 900 splits,
  0 late, border early 0. 66 splits fired early (GEMDOS reads).
- **Steem, st_cmd**: 177 splits fired early (GEMDOS reads). Both
  conversations 0 late. 2 late at the main menu: the harness's Fopens,
  as in stage 63.

## Next
- DharkStar, stage 65:
  - "late band splits during UQM.PAK reads" (1162 in stage 64) and the
    late splits during stream reads should fall.
  - "bands: N splits fired a line early" says how often it applied.
  - "early, counted again" (37) should be 0.
- If they don't fall: two lines early (a count of 2 less), or keep big
  loads' DMA out of the band area. A 64 KB UQM.PAK command at his
  drive's speed takes several frames. Smaller commands could be started
  after the last band split.
- His hardware: still waiting on what drive and driver he uses.
