# Stage 71

## Status entry

- **Stage 71 (19 Dec 2026): a 4 MHz CPU in Hatari, and chained band
  splits that survive it.**
  David's idea: rather than another margin, slow the emulated CPU to
  4 MHz for the whole run - a disk transfer's DMA "chug" (the CPU at
  about half speed) all the time, not just during reads - and make the
  bands hold up under that.

  **The 4 MHz Hatari** (`tools/hatari-slow`): Hatari 2.4.1 patched so
  that with env `HATARI_CPU_DIV=2` every CPU cycle it counts is doubled -
  a 68000 at 4 MHz on an 8 MHz STE's bus, video, MFP and DMA. The FDC /
  ACSI DMA's own bus cycles and the BLiTTER's are not scaled; within an
  instruction (CE mode) a register read can land ~16 cycles early.
  `HATARI=hatari-slow HATARI_CPU_DIV=2 tools/autoplay/strun.sh ...`.

  **What stage 70 did at 4 MHz** (st_cmd, 50Hz 240): 92 815 of 101 459
  splits late, every first look at or past its target, the least margin
  30 bytes; the Commander a mess of wrong-band colours
  (`eval/stage71_4mhz_s70.png`). With own ACSI reads + SLOWACSI on top:
  128 529 of 140 341 late. 50Hz 200 (stage 69's `cb_split2`): 129 483 of
  138 040 late.

  **Why:** a split costs ~570 CPU cycles from the interrupt to its first
  look at the counter (exception, the MFP, 13 registers saved, colours
  and target loaded, the arm for the next) and about as much again to
  return. Fired a line early, it has two lines' notice: 1024 cycles at
  8 MHz, 512 CPU cycles at 4 MHz - less than the prologue. And a 4-line
  band (2048 cycles at 8 MHz) leaves a half-speed CPU no room for an
  interrupt per band.

  **Now: chained splits.** When a split's first look shows a slowed CPU
  (`cb_starved`: under 64 bytes short of its target, or past it - in
  `cb_split2` only past it), the frame chains: after each write the
  handler stays in the interrupt and polls straight on to the next split
  up to 8 lines away (Timer B stopped), instead of returning and taking
  another interrupt. The chain is a tight loop of its own: target and
  colours straight from the entry, a coarse wait to within 64 bytes (a
  look every ~54 cycles is 54 bytes of the beam at half speed, wider
  than stage 69's 24), the counter's low byte, the write; a catch-up
  skips a band when the next one's line has come already. The chaining
  stays on for 50 frames after the last slowed first look (the first
  split then fires one more line early, at the VBL). Not across the
  bottom border's hand-over, nor past the display's last line; a chained
  split's successor that is not chained is armed after its write
  (stage 69's way), not at the start.

  **At 8 MHz nothing changes**: margins are 110-150 bytes, so the chain
  never starts (Hatari 50Hz 240, 60Hz 224, 50Hz 200, ACSITEST; the s03
  dumps and shots byte-identical to stage 70's).

  **Results at 4 MHz** (st_cmd, Hatari):
  | display | stage 70 late | stage 71 late |
  |---|---|---|
  | 50Hz 240 | 92 815 / 101 459 | 188 / 273 862 |
  | 50Hz 240 + ACSITEST + SLOWACSI | 128 529 / 140 341 | 222 / 385 269 |
  | 60Hz 224 | 113 722 / 124 380 | 236 / 344 483 |
  | 50Hz 200 | 129 483 / 138 040 | 4 551 / 243 570 |
  The Commander's picture at 4 MHz is now the same as at 8 MHz
  (`eval/stage71_4mhz_s71.png`, `eval/stage71_8mhz_s71.png`; Hatari's
  own screenshots, which draw palette writes where the beam was).

  **What 4 MHz still shows:**
  - The colours land a little into the line: detection, the exit and
    the 16 colours' write take ~290 of the 192-cycle blank's time at
    half speed. The higher pens change within the first ~20 pixels -
    not visible in the shots. The "went in after the line's pixels
    began" count puts nearly all of them "more" than 62 px because its
    own read comes ~30 bytes after the write at half speed.
  - The bottom border never opens at 4 MHz: its switch is timed in CPU
    cycles (NOPs), and the hold doubles. Not a real machine's case (the
    DMA takes bus slots, it does not slow every instruction) - the
    border is not tested by this model.
  - 50Hz 200's first split of each frame is still often late at 4 MHz
    (`cb_split2` has no early fire): ~2 400 of the 4 551.

### How it works (hw.s)
- **`cb_starved`**: sets `cb_chain` (this frame) and `cb_chainf` = 50
  (`CB_CHAIN_FR`); counts `hw_cb_chfr` the first time in a frame.
  Called at cb_split's first look (margin under `CB_CHAIN_MG` = 64 bytes,
  or at/past the target) and cb_split2's (past the target only: fired
  without the head start its first looks are near their targets anyway).
- **VBL**: `cb_chain` = `cb_chainf` > 0 (counted down); while chaining the
  first split fires one more line early (any display).
- **`CB_CHAIN` macro** (both handlers' `.ok`, after `.last`'s test):
  `cb_chain` set, not NOCHAIN.TST, not `cb_tob`, the next entry's
  CB_NEXT not negative (border) and at most `CB_CHAIN_GAP` = 8, its line
  within `hw_vis_lines`: Timer B stopped, IPRA cleared, then the
  catch-up (`.ck`) and the chained split (`.ck9`): `move.l (a3),d2` (bit
  31: the shadow's colours), `movem.l CB_COL(a3)`, the slack noted
  (`hw_cb_chmin`), the coarse wait (`CB_CHAIN_WIN` = 64 bytes,
  `CB_CHAIN_TMO` = 400 looks), `cmp.b (a3),d2` on $FFFF8209, the write;
  late (`.cl`) when the counter is past the target at a look (at it
  exactly: on time). Then `.cn`: the next entry's checks only (the
  frame's invariants not repeated; the catch-up only after a late one),
  or `.nch` - the handler's usual re-arm - or `.last`.
- **cb_split2**: a first look before its wait (calls `cb_starved` when
  past), `.wc` label, `.nch` after `.ok`'s `beq .last`.
- **UQM.LOG**: "bands: CPU slowed at a first look: N frames chained their
  splits, M splits reached by the chain (polled, no interrupt), L of them
  late; the chain's least slack S bytes (~C cycles)" (only when it
  happened).

### Test hooks
- `NOCHAIN.TST`: never chain (stage 70's way).

### Tools
- `tools/hatari-slow/build.sh` + `cpu-div.patch`: builds
  `/usr/local/bin/hatari-slow` from Ubuntu's hatari 2.4.1 source package.
- `tools/autoplay/strun.sh`: env `HATARI` (the binary; default hatari).

## Checks
- Hatari 4 MHz: the table above; DDCHK 375 + 213 compared, 0 differ;
  sound 0 starved fills.
- Hatari 8 MHz, st_cmd: 50Hz 240 0 late (margin 146 bytes), 60Hz 224 0
  late (110), 50Hz 200 0 late; no chaining in any.
- Hatari 8 MHz, ACSITEST + DDCHK + SLOWACSI (8 KB-sector READ(10) image at
  sector 2 200 000), st_cmd: 262 805 splits, 0 late, margin 146 bytes;
  686 own reads, 0 errors; DDCHK 366 + 251, 0 differ; no chaining.
- s03_starbase (8 MHz): DUMPS identical to stage 70's PRG, the 11 shots
  identical; 981 049 splits, 0 late, margin 150 bytes.
- Steem SSE 4.2.1 (TOS 2.06, st_cmd, music + speech): 232 271 splits, 1
  late (on the title, VBL 760 - stage 70 had 2 there: the harness's
  Fopens); it chained the next 51 frames there (99 splits by the chain, 0
  late, the chain's least slack 480 bytes); both conversations 0 late,
  margin 126 bytes (as stage 70).
- The stage 70 sources rebuilt here give stage 70's UQM.PRG byte for byte
  (but `__TIME__`).

## Next
- DharkStar, stage 71 at 50Hz 240: does the flicker go; UQM.LOG's
  "bands: margin" line and whether "CPU slowed ... chained" appears (on
  his STE the chain would start only if the margin falls under 64 bytes:
  then it says how often).
- If his margin is healthy and it still flickers: what stage 70's Next
  said (the pictures' redraw against the beam, the palette steps).
- 50Hz 200 at 4 MHz: the first split of a frame (no early fire in
  cb_split2).
- The bottom border under DMA: the switch's hold is CPU-timed; a burst
  between the two SYNC writes lengthens it (stage 20). Not testable with
  the uniform 4 MHz model.
