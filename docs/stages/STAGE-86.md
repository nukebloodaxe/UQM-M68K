# Stage 86

## Status entry

- **Stage 86 (22 Dec 2026): conversations - their start, their subtitle
  pages, their end.** David: "Could you tackle the conversations now?"
  (stage 85's "Next": a conversation's start was the longest pause left.)

  **Measured first** (COMMTIME.TST, new: every step of a talk's start and
  end with its pack bytes; the model of DharkStar's STE, dharkstar.sh).
  Stage 85, the probe with Modules: 4.0 s from the encounter to the second
  talk frame (1.6 s before the alien is up, 0.7 s the tune, 0.75 s the
  first animation step); every subtitle page 0.2-0.35 s; 2.0-2.7 s after
  the talk.

  **What changed.**
  - **Subtitle pages drawn ahead** (comm.c STE_PAGE, agfx.c
    atari_pkey_swap / _make, atrack.c atari_next_subtitle): a second cache
    frame gets the next page a line every other frame, then its mask; when
    the page is due the two change places. Only the first page of a reply
    is still drawn at once (it is not known before). Any mismatch (text,
    place, a seek): drawn as before. NOSUBPRE.TST.
  - **Holds filled in the background** (asnd_dma.c hold_bg, hold_piece,
    ar_who 3 / 4): stage 74 read a reply's speech (up to 256 KB) whole
    before it played, 0.55-0.8 s. Now 8 KB, then 16 KB at a time while it
    plays, none in its first 0.4 s. A tune that is held: the same.
    HOLDSYNC.TST: whole first.
  - **A module's scaled copies while it plays** (amod.s amod_prestep,
    am_pend): were made before the first note (~0.25 s); now 1 KB each
    20 ms from 2 s after its start, samples that play first. The mix is
    the same bytes either way. The ring keeps pace with the clock at first
    and grows later; the mixer's figures are made once a tune; a second
    poll in the same 5 ms returns at once (the pacing's divides at a dozen
    polls a frame had cost 5 % of a talk).
  - **Phrases** (getstr.c): no name table (GetStringByName has no caller;
    made at its first use), timestamps without strstr / strcspn a
    character: 280 -> 190 ms.
  - **The speech pack's FAT chain** (adisk.c runs): a run in one loop a
    sector: ~50 ms.
  - **The IP graphics stay through a talk** (solarsys.c ste_ip_talk) with
    Music = Pack and 340 KB in one block: the freeze after a talk 2.1 ->
    1.05 s. Given up before a battle (comm.c), when memory runs out, and
    for the finished starbase. With Modules they are freed as before:
    beside them a module got no scaled copies (mixer 32 %, not 29).
    NOIPTALK.TST: never.

  **Results** (his machine modelled, st_cmd: the probe, then the
  Commander):
  | Music = Pack | stage 85 | stage 86 |
  |---|---|---|
  | probe: three pauses of its start | 1595 + 1300 + 585 ms | 1305 + 675 + 635 ms |
  | Commander: its start | 1605 + 840 + 290 ms | 1305 + 305 + 265 ms |
  | pauses over 0.2 s in the talks | 32, 10.8 s | 6, 2.5 s |
  | after a talk | 1960 / 1990 ms | 1050 / 1075 ms |

  | Music = Modules | stage 85 | stage 86 |
  |---|---|---|
  | probe: three pauses of its start | 1615 + 1435 + 970 ms | 1475 + 1145 + 975 ms |
  | Commander: its start | 1615 + 900 + 290 ms | 1490 + 570 + 365 ms |
  | pauses over 0.2 s in the talks | 33, 11.0 s | 22, 8.1 s |
  | after a talk | 2710 / 2740 ms | 2525 / 2580 ms |
  | Mod 6 kHz: pauses in the talks | 9.9 s | 8, 3.8 s |

  An ordinary talk frame: 67.5 -> 68 ms (Modules), 37.6 -> 39.9 ms (Pack:
  the pages' lines are in it now), 54.7 -> 55.1 (6 kHz).

## Checked
- prgcmp.sh against stage 85's PRG, plain and with CHAIN.TST: s01, s02,
  s03, s04, s06, t_intro, t_menus, t_comm, t_races, t_races2, t_sell,
  t_ip, t_victory all IDENTICAL, 63 screenshots the same (talks into
  battles among them: s03, t_races, t_races2).
- modtest, 21 of the 63 modules at full and half rate, 20 s each: with the
  copies made while it plays (PRESTEP=700) the same bytes as stage 85.
- runs() against the old one: 200,000 random FATs (fragmented, broken,
  short), 127,161 mapped, none differ.
- DDCHK.TST: 759 background, 4 held and 315 pack reads equal GEMDOS's.
- Every 130th read never ending (Pack, Modules): 0 / 4 starved fills.
- STRHASH.TST: the phrases' and timestamps' hashes as stage 85's.
- SUBCHK.TST (an earlier build of this stage): the text whole (its one note in the Commander's talk is
  stage 76's too).
- rt_seek (new): rewinding and winding on, the same pages as stage 85;
  12.4 -> 2.0 s of pauses.
- Steem SSE 4.2.1, TOS 1.62, Pack, filmed: 0 of 233,288 splits late, no
  border lost, 8000 frames without a streak (the one frame the test marks
  is a page's change: old text off, new text on).
- Models and emulators only: DharkStar's STE has not run stage 84, 85 or 86.

## Tried and dropped
- Reading ahead in the pack: the start's reads are 8 KB windows; ~8 % of
  the waits to gain at half the CPU.
- 0.3 s of a module mixed before it plays (was 0.5): the ring ran dry in
  the loads that follow.

## Next
- With Modules a talk's start is still ~3.6 s (probe): the module's read
  (75 KB) could run while the alien's frames are converted.
- The alien's frames (62-85 KB, 370-430 ms) are the largest single step
  before its picture (about a quarter of that time).
- 5 starved fills (~10 ms each) in the New Game intro with Modules.
- Stage 85's list.
