# Stage 69

## Status entry

- **Stage 69 (18 Dec 2026): are we looking at the right thing?**
  DharkStar's stage 68 log, and David's question after he saw "no
  change":
  - **Stage 68 itself:** late band splits 786 of 179 448 (0.44 %;
    stage 63: 2.7 %), almost all a line late at a line's end, which is
    nearly invisible. Starved fills 7. The DMA still leaves the CPU 52 %.
  - **Unchanged since stage 63:** bottom borders not opened ~200 a
    session (~1.5 % of frames, first at VBL 88, during the kernel load
    too).
  - **His report (stage 57):** "flickering streaks moving from left to
    right", the picture "somewhat jittery and unstable", the bottom edge
    not clearly defined.

  **The answer:** partly not. Every count since stage 57 has been about
  *when* a band split's handler looked at the beam ("late" = line L
  already fetching at the first look). None measured *when its colours
  were in*.
  - The 16-colour write (movem.l, 72 cycles) comes after the wait. The
    wait looked every 30 cycles and took ~30 more to reach the write,
    so up to ~130 cycles.
  - The blank between line L-1's last fetch and line L's first is ~190
    cycles. At the half speed his CPU has while the DMA moves data,
    ~130 becomes ~260.
  - So the colours can land up to ~70 pixels into line L, by a
    different amount each frame, while the split still counts as on
    time. That is a left-edge streak whose end moves - his
    description.

  **Now:**
  - The last 24 bytes of the wait look at the counter's low byte only:
    a look every 18 cycles, 12 more to the write. Worst ~102 cycles,
    ~200 at half speed.
  - Each on-time split measures where its write ended: the bytes of
    line L already fetched, read just after the write.
  - Questions for DharkStar to tell the rest (border / monitor) apart.

### How it works
- **hw.s cb_split, the wait:**
  - `movep.w` looks as before. If past the target, `.rdy` (the old
    on-time / late handling). If within 24 bytes (d7 >= -24), `.fin`:
    a3 = $FFFF8209, `cmp.b (a3),d2` / `dbeq d6` until the low byte
    equals the target's (it counts up by 2 and stands still in the
    blank), then straight into `.wr`. Else `dbra d6,.w`, then `.tmo`.
  - a3 is free there; stage 63 loads `cb_ptr` after the write.
- **After the write:** `movep.w 0(a2),d6`. For an on-time split, d6 -
  d2 > 0 means line L had begun. `cb_wpos` buckets it:
  - bucket edges at 1-3, 4-11, 12-31 and 32+ bytes, x 2 = pixels;
  - `hw_cb_wpmax` keeps the most;
  - `hw_cb_wpo` counts those with an own read in flight.
- **UQM.LOG** at the end: "bands: on-time splits whose colours went in
  after the line's pixels began: a up to 6 px, b up to 22, c up to 62,
  d more (the most N px); e of them with an own read in flight".

## Checks
- Hatari, ACSITEST + DDCHK + SLOWACSI, st_cmd: 264 077 splits, 0 late,
  the new count 0 in every bucket (Hatari models no DMA bus cost), DDCHK
  371 + 749, 0 differ, NOT opened 0, 0 starved.
- Steem, st_cmd: both conversations 0 late, the new count 0; 7 late at
  the main menu (the harness's Fopens).
- s03_starbase: DUMPS and the 11 shots identical.

## Next
- DharkStar, stage 69, a log plus answers. The new "colours went in
  after" line is the test of this theory: many with an own read in
  flight = the streaks were this.
- Questions:
  1. **Where** are the streaks: at the left edge of the conversation
     window / title picture (band edges), or across the whole screen?
  2. Do they show in **Super Melee's battle** (no colour bands)?
  3. In **50Hz 200** (Setup -> Atari STE Options -> Display), is the
     picture steady and the bottom edge clean?
  4. With **MUSIC.PAK and SPEECH moved away** (no streaming, no disk
     reads in play), do the streaks go?
  5. **DISPTEST.PRG**: is its pattern steady at 50Hz 240?
  6. A short phone video of the screen.
- If the streaks stay with the new count low: the bottom border (~1.5 %
  of frames not opened) or the monitor's take on the overscan (the
  50Hz 200 answer) is next.
