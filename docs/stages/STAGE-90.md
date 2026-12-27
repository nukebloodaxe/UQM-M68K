# Stage 90

**Corrected in stage 91:** the reason given here for the lost disk write is
wrong and its fix did not work. See STAGE-91.

## Status entry

- **Stage 90 (26 Dec 2026): a disk write could be lost after a bad read;
  Pack and Modules looked at apart.** DharkStar on stage 89: Pack best,
  "only minor streaking and flickering", "flickering in the bottom third"
  while loading; Modules "effectively unplayable"; 6 kHz hit or miss.
  David: "no unified path that works for all scenarios"; "use the logs from
  this session to continue modelling that machine".

  **What the logs said.**
  - **Holes in UQM.LOG** (Pack 0.8 KB; Modules 0.8 and 2.6 KB): the disk's
    old bytes, each hole beginning where a line was to be written; later
    lines are there. In both logs the count of failed reads is one more
    than the lines shown before it: the "no end" line itself lies in a
    hole. So a read whose end signal never came left the drive in its
    command, and it took the next one - the driver's WRITE - for nothing
    and called it good. It could have been a saved game. (Three of the
    seven failures in the three runs; no hole in the logs of stages 83-88.
    That the drive stood in its command is the explanation that fits, not
    a measurement.)
  - Bottom borders lost in the Ur-Quan's talk, stage 87 / 88 / 89: Modules
    13 / 7 / 25, 6 kHz 13 / 3 / 19, Pack 8 / 10 / 15. The totals had
    hidden it (tools/logseg.py now splits a log by parts of the game).
  - UQM.PAK's reads 17-20 s a run, 8-9 s in stage 87.
  - The drive, measured: a read that goes straight on from the last one is
    answered in 20-60 lines, any other in 120-140. Stage 89 had one figure
    for both ("taken as 19-145"): no room for anything.

  **The model** (acsi-model-3.patch, dharkstar.sh): both answers, the
  swallowed command, the DMA counter moving with the bytes. Stage 89 in it:
  loads 2.2 x stage 87's time (his: 2.0 x), late colours up to the first
  talk 911 (his ~1450, longer in the menus), borders lost in the first
  talk 15-17 (15-25), Modules 73 ms a talk frame against 68.

  **What changed.**
  - **adisk.s ad_sync**: after a read or a command that did not end
    properly, TEST UNIT READY until it is answered well twice, before
    anyone else gets the disk. All bytes there and no signal for 4 ticks:
    the read counts as done (the wait was 0.6 s, and the chunk went
    through the driver).
  - **Two answers** (asnd_dma.c bw_class): reads that go on from the last
    have their own figures. bw_load takes as many sectors as fit from
    where the beam is.
  - **Loads keep off the border's switch** without bands too: the flicker
    at the bottom while loading.
  - **An alien's frames in RAM before it appears** (31-86 KB a race;
    atari_comm_begin, auio_pack_keep): a talk read 130-160 KB in 8 KB
    windows under its bands, parts of it twice. NOCBKEEP.TST: not.
  - "Urgent" reads, not aimed: under 0.16 s of sound left (was 0.65).
  - hold_room counts what is free outside the largest block; colour cycling
    by lists (agfx.c sparse) from 96 KB free (was 256).
  - **For Modules only:**
    - memory in a talk: the module's scaled samples first (a third of the
      mixer's time), the alien's frames only from what they leave (320 KB
      in the largest block, or a smaller block).
    - asnd_poll's quick way out goes by sp_read_g's own figure (sp_lo).
      Stage 89 had raised one of the two: nearly every poll was a full one.
    - scaled samples from 40 KB of room (was 64): the flight's module had
      gone without after a talk.

  **Results** (the model, st_cmd, 4 runs each with other jitters; Mod 6
  kHz one run):
  | | Pack 87 | 90 | Modules 87 | 90 | 6 kHz 87 | 90 |
  |---|---|---|---|---|---|---|
  | late colours | 5500-5630 | 440-1040 | 2960-3160 | 350-490 | 2995 | 389 |
  | borders lost | 86-96 | 7-21 | 63-80 | 12-14 | 84 | 13 |
  | late splits | 18-64 | 0-3 | 4-8 | 1-3 | 18 | 2 |
  | ms a talk frame | 39.5-39.8 | 39.8-40.5 | 67.8-68.7 | 68.7-69.4 | 55.6 | 56.1 |
  | starved fills | 0 | 0 | 0 | 0 | 0 | 0 |

  Stage 89 in the same model, Modules: 1123-1255, 39-46, 1-6, 72.6-73.9.
  The intro (Pack): late colours 4293 -> 900, borders 77 -> 18.

## Checked
- prgcmp.sh against stage 87's PRG: Pack, and with CHAIN.TST - s01, s02,
  s03, s04, s06, t_intro, t_menus, t_comm, t_races, t_races2, t_sell, t_ip,
  t_victory; Modules - s01, s03, s04, s06, t_ip, t_comm, t_races, t_races2,
  t_sell: all IDENTICAL, every screenshot the same.
- DDCHK.TST, Pack and Modules: 668 background, 631 pack, 9 held reads equal
  GEMDOS's.
- Every 60th read without an end, the next command swallowed: 21 of 21
  swallowed were TEST UNIT READY; stages 89 and 87 together lost 15 real
  ones (so the weakness is older than stage 89).
- 60 Hz: Pack late colours 8451 -> 2720 but late splits 49 -> 158 and
  borders 90 -> 106; Modules 4634 -> 2686, 44 -> 30, 63 -> 55.
- Steem SSE 4.2.1, TOS 1.62, both talks: 0 late colours, no border lost.
- hw.s is stage 89's: DISPTEST.PRG not rebuilt.
- **Not on a real STE.**

## Mistakes to keep in mind
- Totals over a run said stage 89 was better; by parts it was worse with
  Modules. Compare by parts and by music setting (autoplay/paths.sh).
- Two places that must agree on a figure need one variable.
- Memory for one thing in a talk is taken from another: "region ... (with
  the scaled copies)" in the log must stay.

## Next
- His log: "the drive asked again ...", holes gone?, "reads that go on".
- Modules cost 28 % of the CPU against 20 % at 6 kHz. If full Modules stay
  rough on his STE: 6 kHz mixing in conversations only (David's choice, it
  changes the sound).
- 60 Hz with Pack: no gain at the border.
- What is left: talks 40-200 late colours, from streams answered later
  than most.
