# Stage 85

## Status entry

- **Stage 85 (22 Dec 2026): DharkStar's stage 83 logs: Music = Modules on
  his STE "effectively unplayable ... frozen frames and graphical
  stutters".** Two logs, Modules and Modules 6 kHz (1040STE, TOS 1.62, 50
  Hz, SD4ST on ACSI).

  **What the logs say.**
  1. The bottom border: title, menu and intro at 50 Hz lost it for whole
     stretches (the border handled in 2 % of the frames of one; 5503 of
     8609 frames at the end of the 6 kHz log); conversations and IP 100 %.
     That is stage 84's chain fault, on real hardware. He had stage 83.
  2. Conversations: the mixer 34 % of the CPU (22 % at 6 kHz), the band
     interrupts ~31 %, the game ~a quarter. ~1840 of the 2048 cycles of a
     4-line band went into cb_split's waiting.
  3. The chain ran in ~half the banded frames (4082 of 8323): 25 frames
     after every slow moment, and a disk read was one.
  4. Colours up to 2044 pixels late: a wait for the exact byte that,
     missed, went round by 256 bytes.
  5. One own ACSI read a run whose end never came: 2 s for all who wanted
     the disk.
  6. MODULES.PAK was read through the driver (reads up to 322 ms).

  **The model** (tools/autoplay/dharkstar.sh, hatari-slow's
  acsi-model.patch): stage 83 in it chains 4004 frames / 104,202 splits,
  his log 4082 / 98,714; the mixer 34 % in both.

  **What changed.**
  - hw.s, **lean splits**: Timer B, stopped as a line counter, runs as a
    clock (/4: 13.04 CPU cycles a tick) from split to split, so each
    interrupt comes just before its line and there is next to nothing to
    wait for. The first split of a frame and one after a long gap still
    start from a counted line; each later reload is corrected by a tick
    from the margin it found. Gaps of 4-6 lines (cb_lnt50 / cb_lnt60), all
    splits above line 190, no DMA running, no chain; after a late split 3
    frames the old way. Pictures with bands below the border (title, menu,
    intro) keep the old way. NOLEANB.TST turns it off.
  - The chain: only while the DMA really moves data, and 3 frames after a
    slow moment (was 25).
  - The low-byte waits end at or past the target: no 256-byte rounds.
  - asnd_dma.c: MODULES.PAK through our own reads. The mixer works in
    paces after a tune's start (the ring holds 2.6 s) and leaves the CPU
    alone for 0.4 s when a subtitle page is drawn, if the ring is half
    full. MODEAGER.TST: the old way.
  - Background reads also wait for the frame's border switch (24 ticks at
    most): lean splits had left them starting just before it.
  - A stream read that never ends is given up after 0.6 s (adisk_tmo),
    everything else after 2 s. One failed read of UQM.PAK no longer sends
    the pack through GEMDOS for good: the third does, as for the streams.

  **Results** (tools/autoplay/st_cmd: the probe's and the Commander's
  talks, DoTalkSegue; long = over 200 ms):
  | his machine modelled | stage 83 | stage 84 | stage 85 |
  |---|---|---|---|
  | Modules, ms a frame | 113.8 | 101 | 67 |
  | long frames, total | 132, 42.5 s | 31 s | 30, 10.3 s |
  | Modules 6 kHz, ms a frame | 88.9 | - | 54.7 |
  | long frames, total | 19.6 s | - | 9.9 s |
  | music pack, ms a frame | - | 48.7 | 37.7 |

  | plain 8 MHz Hatari | stage 84 | stage 85 |
  |---|---|---|
  | Modules, ms a frame / long | 95.5 / 24.4 s | 60-63.5 / 9.1 s |
  | music pack | 46.0 / 10.9 s | 35.4 / 7.95 s |

  Every 130th read never ending (4 lost in the run): the longest talk
  frame 1435 ms, 1450 with none lost; 4 starved fills, 3 with none lost
  (before the timeout and the strikes: 2470 ms, 32 fills).

## Checked
- prgcmp.sh against stage 83's PRG, plain and with CHAIN.TST: s01, s02,
  s03, s04, t_intro, t_menus, t_comm, t_races, t_sell, t_ip, t_victory all
  IDENTICAL, 57 screenshots the same.
- 60HZ.TST with Modules, both talks: 0 of 276,780 splits late.
- Steem, title + menu, a scripted run then a player's: no picture frame
  without its bottom 40 lines.
- DISPTEST.PRG rebuilt (hw.s): its screen as stage 84's.
- Steem SSE 4.2.1, TOS 1.62, Modules (before the lost-read change): 225,340 lean splits, 0 late, no
  border lost; 2000 filmed frames without a one-frame streak.
- A key hammered through both talks (~600 presses): 0 of 228,840 lean
  splits late, no keyboard overruns.
- His machine modelled: ~35 late of ~245,000 splits, borders lost 18-35 a
  run (stage 84: 24-27).
- Only models and emulators so far: his STE has not run it.

## Next
- DharkStar's log of stage 85: "bands: N frames with lean splits", its
  late count and least margin; "own ACSI read" failures; the talks' "tprof:
  DoTalkSegue" line needs TPROF200.TST.
- A conversation's start (1.0-1.6 s) is now the longest pause.
- ~3 starved fills (~10 ms each) at the first module's start.
- Lean splits for the title / menu / intro pictures (bands below the
  border: their first split there needs the border's own timer).
- "NOT opened 1 at VBL 276" in the plain runs' start-up: not looked into.
