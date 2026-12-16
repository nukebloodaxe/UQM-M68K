# Stage 67

## Status entry

- **Stage 67 (17 Dec 2026): DharkStar's stage 66 log - the driver theory
  ruled out; the snowball stopped, and better evidence asked for.**
  - **The theory is out:** the new "mfp:" lines show no GPIP5 (FDC/HDC)
    interrupt, etv_timer in ROM ($E0B660) and only TOS's entry in the
    VBL queue. PP's ACSI driver 1.10m has no interrupt or timer hooks,
    so stage 66's switch-off had nothing to switch.
  - **What stage 66 still improved:** starved fills 1311 -> 41, "no end"
    3 -> 1 (sector 11641993 again, the same as in stage 64 and 65).
  - **Still late:** 1098 of 94 035 splits, 1050 of them in the Ur-Quan
    conversation, up to 25 lines.
  - **The pattern (stage 66 map, text base $1B1EC):** each run of late
    splits shares one PC, repeated up to 32 times:
    - asnd_spk_fast+$9E at IPL 4 (the VBL's speech fill);
    - adisk_poll, adisk_check, UpdateInputState, SetContext,
      BoxIntersect;
    - TOS's ROM timer code ($E0B660-$E0B676, $E28CCC) at IPL 5.

    The main code made no progress between those splits: after one long
    hold, every following split was late and Timer B took all the time
    to the frame's end. stage 58's catch-up (the next count minus the
    lines late, at least 1) made the next split come at once, late
    again, and so on.

  **Now:**
  - **The snowball:** when the next split's line is already (nearly)
    past, those entries are skipped. Their bands keep this frame's
    colours, as late ones would have, and the CPU gets back to the game.
  - **Evidence:** each late split's log entry now says how many bytes
    late it was and what was running (an own read, the driver's read,
    the BLiTTER).
  - **A measurement:** the CPU's loop rate while waiting for own reads,
    with the DMA's address counter moving vs standing. That says whether
    the DMA's bus use slows his STE.

### How it works
- **hw.s cb_split, late path** (`.nbd`, d7 >= 160):
  - `cb_lines` gives q lines late, as before. If the next count minus q
    is under 2, then unless `cb_tob` is set (the border is next),
    entries are skipped while the next one is neither the last nor
    flagged bit 15 (the border comes before it).
  - Each skip adds CB_NEXT + 1 to the count, moves `cb_ptr` on, takes
    one from `cb_left` and counts `hw_cb_skip`. Once the count is 2 or
    more: arm, `cb_nxt`, and out (no beam anchor: a3 is no longer line
    L's entry).
  - Otherwise as before: count 1.
- **The late ring** (`.nrd`, late path only):
  - `hw_cb_lby[32]`: d7, the bytes past line L-1's end at the first
    look.
  - `hw_cb_lfl[32]`: bit 0 `adisk_state` 1, bit 1 `hw_rd_busy`, bit 2
    the BLiTTER busy ($FF8A3C bit 7).
  - UQM.LOG: "off/IPL/bytes[o][d][b]", e.g. "d3e4a/3/750d".
- **adisk.s `adisk_wait`**: per loop it notes the 200 Hz ticks and
  whether $FF860D (the DMA counter's low byte) changed since the last
  loop. It sums loops and ticks for "moving" and "standing":
  `adisk_lmv` / `adisk_tmv`, `adisk_lst` / `adisk_tst`.
  - At the end: "disk: the CPU waiting for own reads: L loops a tick
    with the DMA's counter standing (T ticks), M while it moved (U
    ticks) - the DMA's bus use leaves the CPU P%".
  - Hatari's HDC transfers at once, so the line does not appear there.
- **asnd_dma.c**, at the end: "bands: N splits skipped (their line
  already past after a long hold)".

## Checks
- **SLOWHD.TST** (Hatari: GEMDOS reads hold the interrupts like a
  driver), st_cmd with music and speech:

  | | stage 66 | stage 67 |
  |---|---|---|
  | late splits | 21 312 | 8 726 |
  | given up | 46 | 7 |
  | skipped | - | 10 021 |
  | starved fills | 0 | 0 |
  | bottom borders not opened | 11 | 19 |

- ACSITEST + DDCHK + SLOWACSI: 1198 own reads, 0 errors, DDCHK 370 +
  759, 0 differ, 263 196 splits 0 late.
- s03_starbase: DUMPS and the 11 shots identical.

## Next
- DharkStar, stage 67:
  - "bands: N splits skipped" and the total late count.
  - The "interrupted" entries' flags: o (own read), d, b, or none. That
    says whether the holds happen during the DMA's transfers.
  - "disk: the CPU waiting for own reads ... leaves the CPU P%": under
    ~80 % means the DMA's bus use is real on his STE.
- If the flags show no read and no BLiTTER during the holds, the
  remaining suspect is the speech: asnd_spk_fast in the VBL was the
  interrupted code in the longest run. Time it in the VBL and see what
  it does at IPL 4 that could stall the bus (its 6258 Hz path on a
  12517 Hz DMA).
- Sector 11641993 ("no end" in three runs out of three): the music read
  that starts there - its count and whether it crosses something on
  the SD card. Log the count with "no end".
