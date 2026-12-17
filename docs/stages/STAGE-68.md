# Stage 68

## Status entry

- **Stage 68 (17 Dec 2026): DharkStar's stage 67 log - the DMA's cost
  measured, and the last race closed.**
  - **Better than stage 66:**
    - late band splits 599 of 121 895 (0.5 %; stage 66 1.2 %);
    - the Ur-Quan conversation 195 late (stage 66 1050);
    - at most 5 lines late (was 25);
    - 415 splits skipped (stage 67's snowball stop), 41 starved fills.
  - **The measurement:** "the DMA's bus use leaves the CPU **51 %**".
    While the SD4ST+ Mini's data comes in, his STE's CPU runs at half
    speed.
  - **The flags:** nearly every late split was "o" (an own read in
    flight) and exactly 160 bytes late, one line.
  - **Why one line:** stage 65 arms each split a line early when a read
    is in flight, but the check is made at the arm. A background read
    started by a sound poll in the middle of the band chain finds the
    next split already armed the normal way. The DMA then halves the
    CPU and that split misses. One per read start, about 540 reads in
    the session: the ~400 late "during stream reads".

  **Now:** own reads start only when no band split is left in this
  frame (`cb_left` 0). That's past the chain, or no bands at all. The
  next VBL then finds the read in flight and arms every split early. A
  read that finds the chain busy waits for a later poll, 40 ms at most,
  then starts anyway. A load's 64 KB commands wait the same way, before
  the first command and after each sound poll.

### How it works
- **asnd_dma.c `ar_chain_busy`**: 0 when `cb_left` (hw.s, now xdef) is 0.
  Else it notes the 200 Hz time of the first refusal and refuses (1)
  for 8 ticks. Then it lets the read through (`ar_dfr_late`).
- **`st_aread` / `sp_read_g`**: with gated (a poll), a refusal is
  "nothing done" (0). The next poll tries again. The ungated reads (a
  tune's or a clip's start, waited for) are not held.
- **`ar_chain_wait`**: `atari_pk_dread` spins on it before its first
  command and after each `asnd_poll` (when hw_rd_busy was 0 for the
  poll).
- **In play** the sleep loop (athread.c SleepThreadUntil:
  atari_pump -> asnd_poll) polls all the time, so the gap after the
  chain is found at once.
  - Under the autoplay's virtual clock the sleeps are skipped, so polls
    come at fixed points of the frame. In Hatari 205 of ~730 reads
    started on the 40 ms fallback.
- **adisk.c**: "no end" now gives the count ("sector s x n").
  - Sector 11641993 (music) has failed in all four of his runs, and
    11867291 (speech) once.
- **Tried and dropped:** moving the split already counting a line
  earlier when a read starts (Timer B stopped, its count read, one less,
  started again). Hatari made splits late with it: 20, then 4 with the
  count read before the stop.

### UQM.LOG
- "disk: own reads held for the band chain's end N polls, started anyway
  after 40 ms M times"

## Checks
- ACSITEST + DDCHK + SLOWACSI (the 8 KB-sector READ(10) image), st_cmd:
  - 1188 own reads, 0 errors;
  - DDCHK 372 + 747 compared, 0 differ;
  - 264 161 splits, 0 late; bottom border NOT opened 0; 0 starved.
- s03_starbase: DUMPS and the 11 shots identical.

## Next
- DharkStar, stage 68:
  - The late total (599) and "during stream reads" (416): both should
    be near 0.
  - "held for the band chain's end ... started anyway M times": M
    small in real play.
- What a late split left looks like after this: flags other than "o"
  (none) would be the next thing.
- Sector 11641993: "x n" on the next "no end" line. If it fails every
  time, read that range on its own and compare it through GEMDOS.
- Border Timer B "too late" 9 (stage 67, none in a read): the border's
  handler under the DMA's slowdown? Watch it.
