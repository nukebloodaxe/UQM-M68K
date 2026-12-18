# Stage 70

## Status entry

- **Stage 70 (19 Dec 2026): a whole line of margin for every band split.**
  DharkStar's stage 69 log and his answers:
  - **Where:** across the whole picture, mostly the middle, the bottom
    and the upper third; worst in the conversations' animation, the
    Commander's above all.
  - **Super Melee:** none. **DISPTEST:** steady.
  - **50Hz 200:** the same.
  - **Without MUSIC.PAK and SPEECH:** better, not gone. The Ur-Quan only
    at the start, the Commander throughout.
  - **His view:** worse during hard disk access.

  **What it says:**
  - Not the border and not the monitor. 50Hz 200 has no border, and
    DISPTEST is steady.
  - The colour bands: Super Melee has none.
  - Not only the disk: the Commander flickers throughout without
    streaming. The Ur-Quan's start is UQM.PAK loading (714 of its 747
    late splits came in a read).
  - Bands are 4 lines. A split one line late shows one whole line in the
    wrong band's 16 colours: a full-width streak, not the "nearly
    invisible" line stage 68's note called it.

  **The log:**
  - The new stage 69 count showed 862 on-time splits with their colours
    in mid-line (338 by over 62 px, the most 252), every one during an
    own read.
  - Every late split in the conversations interrupted `adisk_wait` or
    `adisk_poll`: the CPU idling on a read while the DMA takes the bus.
  - Their "160 bytes late" is how they're recorded. A split that finds
    line L already showing waits for its end, so the ring holds ~160 for
    any lateness under a line. They were a little late, not held a line.

  **The margin, measured in Hatari:**
  - A debug build with ~60 cycles more before the split's first look at
    the video counter made 566 of 240 000 splits late, with no disk.
  - So Timer B fired at line L-2's end as designed, but the handler's
    prologue (exception, MFP, 13-register save, colours loaded) reached
    the first look only a few dozen cycles before line L-1's end.
  - A real STE has no such room. Its MFP and wait states differ a
    little. A long instruction (DIVU, a big MOVEM; the Commander's
    palette steps run `atari_mulu16` and `acb_bands`) can be in
    progress. The DMA can halve the CPU.
  - Then a split is late (one line in the wrong band), or its colours
    land mid-line (a streak whose start moves). That happens with no
    disk read, worse with one, and most in screens whose main loop does
    heavy work.

  **Now (overscan modes, 50Hz 240 and 60 Hz):**
  - **Fired early:** every split fires a line early (one DE end less)
    when the gap allows. Stage 65 did that only while an ACSI transfer
    could run.
  - **Armed at entry:** the handler arms Timer B for the next split at
    once, before its own wait. That is valid while line L-1's DE end
    is still to come, and the first look proves it (counter short of
    its target). The write's aftermath then has no deadline; stage 58
    had warned that ~60 cycles more there made splits late.
  - **After the border:** the bottom border's resume fires the first
    split below the border a line early too. Hatari: its first look
    came at its target itself.
  - **Result:**
    - Hatari's least margin is 136-154 bytes (~550-620 cycles) in the
      conversations, s03, and under ACSITEST + SLOWACSI.
    - 60 Hz: 110 bytes.
    - Steem: 126 bytes.
    - 0 late, 0 colours mid-line.
  - **Cost:** ~1 line of polling per split, ~8 % of the CPU in banded
    screens.
- **50Hz 200** keeps stage 69's handler, copied as `cb_split2` and chosen
  in `cb_nxt` when the border is off. In Hatari, the early fire and the
  arm at entry gained that mode nothing:
  - its first looks stayed at their targets, the colours mid-line;
  - two lines early was worse;
  - the reason is not found.

  Stage 69's handler has 0 late there in Hatari.

### Bugs found on the way (fixed before release)
- On the "no margin" path, `addq.l #1,hw_cb_nomg` cleared Z before
  `bra .rdy`, whose `beq .wr` then missed. An on-time split waited a
  whole extra line, and the splits after it cascaded late: the title
  picture's three splits below the border, every frame.
- After the arm at entry, the old re-arm wrote TBDR to a running timer.
  On the MFP that only sets the reload, so the pre-armed count ran on.
  The timer is now stopped when the arm at entry is dropped.

### How it works (hw.s cb_split)
- **Entry:** colours and target loaded as before. Then, unless it is the
  last split, the bottom border comes next (bit 15) or `cb_tob`, Timer
  B is armed:
  - IPRA bit 0 cleared;
  - TBDR = next L - L - 1 when that is ≥ 2 (early: fires at the end of
    L' - 3), else next L - L;
  - `cb_pre` set.
- **First look:**
  - Counter short of target: the margin (bytes short) goes into
    `hw_cb_mgmin` (data, $7FFF at start), then the stage 69 wait.
  - At or past: `cb_pre` cleared, Timer B stopped, `hw_cb_nomg` counted,
    Z set again from d7, and the old way follows.
- **`.ok`:** on time with `cb_pre`: just `cb_ptr` and `cb_nxt`, then the
  anchor note. Otherwise the old re-arm, whose `.ear` is now early
  always.
- **`.tmo`:** Timer B stopped (it may be armed).
- **VBL:** the first split is early whenever its line allows (border on).
- **`timer_b_border`'s resume:** count L - 202 (was L - 201).
- **`cb_nxt`:** `cb_split2` as the vector when `border_on` is clear.
- **UQM.LOG:**
  - "bands: N splits fired a line early, Timer B armed for the next at
    once";
  - "bands: margin at the split's first look: the least N bytes before
    its line's end (~C cycles); M first looks at or past it" (not at
    50Hz 200).

## Checks
- Hatari, ACSITEST + DDCHK + SLOWACSI, st_cmd (Ur-Quan + Commander):
  269 004 splits, 0 late, 0 mid-line, least margin 146 bytes. DDCHK
  370 + 744, 0 differ. Borders NOT opened 0; 0 starved.
- Hatari, 60HZ: 0 late, margin 110 bytes. L200: 0 late (stage 69's
  handler).
- Steem: both conversations 0 late, margin 126 bytes; 2 late at the
  title (the harness's Fopens, as before).
- s03_starbase: DUMPS and the 11 shots identical; 969 925 splits, 0
  late, margin 154 bytes.

## Next
- DharkStar, stage 70 at 50Hz 240:
  - the new margin line on real hardware (its least, and the first
    looks at or past it);
  - late splits and mid-line colours;
  - whether the conversations still flicker.
- If they do with the margin healthy: something not yet measured (the
  pictures' redraw against the beam, the palette steps' timing).
- 50Hz 200: why Hatari's split timing differs there.
