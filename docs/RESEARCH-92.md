# Research before stage 92 (28 Dec 2026)

DharkStar's stage 91 logs; no game code changed. Tried on the model
(hatari-slow), on TOS 1.62 with ICD's driver, and from outside sources.
Each point says how sure it is.

## 1. What the stage 91 logs say

| | Pack | Modules | 6 kHz |
|---|---|---|---|
| frames | 11816 | 9461 | 10030 |
| late colours, before the first talk / all | 2185 / 2754 | 2213 / 2809 | 2302 / 2424 |
| in the Ur-Quan's talk | 8 | 18 | 9 |
| in the Commander's talk | ? | ? (in the hole) | 103 |
| late splits | 16 | 23 | 11 |
| borders lost | 42 | 49 | 43 |
| starved fills | 8 | 1 | 5 |
| failed reads | 1 (status 255) | 1 (status 255) | 0 |
| hole in the log | yes | yes | no |

- The intro fault is gone: first looks past their line 17 / 14 / 8 (Pack in
  stage 90: 1939).
- Talks are nearly clean. What is left is the title, menus and intro.
- **The display and disk figures do not show 6 kHz worse than Modules.** Two
  differ: starved fills (5 against 1; stage 90 had it the other way, 1
  against 7) and the Commander's talk, where the 6 kHz run went on into the
  colour changes (59 steps, 4401 colours). The Modules log has its hole
  there, so the two cannot be compared. What he saw or heard is needed.

## 2. The lost writes: a third explanation, this one half proved
Stage 91's ("the drive saves for seconds, our reset loses it") is wrong or
not enough: both holes are back with it in.

**Proved** (tools/research92/toscache.c, TOS 1.62, ICD 6.5.5, 8 KB sectors):
Fwrite does not write. 1000 + 1683 bytes went to TOS's sector buffer and
nothing to the drive, for seconds. The WRITE came when a later GEMDOS read
of another sector needed the buffer - as the command right before that read
- or at Fclose. (How many reads it takes depends on the number of buffers;
his driver's is not known.)

**Fits the holes of stages 90 and 91, not proved:** an own read fails; we read that chunk again
through GEMDOS; TOS needs a buffer, and pushes out the log's: the driver's
WRITE is the first command to a drive that has just failed. It is lost and
reported good. The log's lines after it are added to the sector as read back
from the disk: a hole that ends where the failed read's line begins, as in
both logs. 6 kHz had no failure, no redo and no hole. After a status byte
other than 0 the code does not even call ad_sync (ad_poll0 .fin).

**Not known:** why the read fails. 255 is what an undriven bus reads. GPIP 5
is shared by the floppy controller and the hard disk port, so an early low
there would end our read too soon, the drive still sending. The DMA counter
at that moment would tell; the code has it (adisk_got) and does not log it.

**For the code:**
1. After any failed read: ad_sync, a pause, then our own read again. GEMDOS
   only after that.
2. UQM.LOG closed and opened again (or written twice) at quiet moments: only
   Fclose puts it on the disk. The same check for saved games: they are
   closed, so they are written at once; the risk there is only a failure
   just before.
3. The log line: counter, wanted end, GPIP, DMA status.
4. Command bytes as two word writes, not one long. On STEs with the
   C025913-38 DMA chip long writes to $FF8604/6 upset the address counter
   during disk *writes* (12 bytes skipped; chzsoft.de). Our commands are
   reads, for which nothing is documented; it costs a few cycles.

## 3. The model: what was missing
- One load in ten is answered in 40-60 lines, the others in 120-140. bw_note
  keeps lowest and highest, so one quick answer opens the range to "48-141"
  for many reads, and nothing fits a frame's free lines (438-500 "had no
  room").
- acsi-model-5.patch, HATARI_ACSI_ODD=10..20. Late colours before the first
  talk, stage 90's PRG with Modules: 644 without, 983-1192 with; his
  1032 (Modules), 928 (6 kHz). "No room" 370-615; his 416, 294.
- **Still short:** his stage 91 runs have ~2200 there, the model 940-2084.
  Runs with Alt+Help marks have more (stage 88: ~2400, 89: ~1430, 91:
  ~2200; stage 90, no marks: ~1000), but the marks are not shown to be the
  cause. A longer stay in the menu is not it (1006).
- Starved fills: none on the model. STARVLOG.TST on his machine would say
  where.
- "The CPU at 43-52 %" while the DMA runs (61-64 % in stage 90) is the
  measuring loop, longer since stage 91: the model does the same.

**Tried:** quick answers left out of the range (ODD=15, late colours in all):
Pack 2147 -> 946, Modules 1025 -> 759, 6 kHz 1030 -> 737. One run each.

## 4. Where the CPU goes in a talk (profile, model, % of all cycles)
| | Pack | Modules | 6 kHz |
|---|---|---|---|
| module voices mixed | 0 | 26.0 | 17.7 |
| other sound (volume, speech, polls) | 22.7 | 15.2 | 16.7 |
| bands, VBL, border | 23.3 | 22.9 | 22.3 |
| oscilloscope | 9.1 | 5.5 | 6.9 |
| drawing | 13.6 | 10.7 | 11.2 |

(Functions of 0.3 % and more; the talk runs unpaced, so shares of drawing and
scope grow with the picture rate.)

- Music through a volume table (asnd_copyvol) 5.0 %; speech (asnd_spk_fast)
  4.2 %. The same in all three.
- 6 kHz costs 68 % of Modules' mixing, not 50 %: every sample is written
  twice (2.2 %), and the tick and voice set-up stay.
- Raster splits: ~840 cycles each, only ~2 % of the CPU is waiting for the
  line's end. Little to gain (2-3 %).

## 5. Ways to spend less
Cycles measured in Hatari (tools/research92: m.s, b.c), four voices, per
sample:

| | now | patched offsets |
|---|---|---|
| voices at their own volume (scaled copies) | 122 | 63 |
| voices through the volume table | 188 | 125 |

**A. Mixer with patched offsets** (Modules, 6 kHz). `move.b d16(a1),d0`,
three `add.b d16(an),d0`, one store: all four voices in one pass, the 32
offsets of a voice written into the code when its pitch changes (22 cycles
each: 0.35 % at 40 notes a second, 1.75 % with vibrato on every voice).
Known on the STE as "generated code" (the Lance player's family).
*~9 points with Modules, ~5 at 6 kHz.* Cost: more jitter in the pitch steps -
error 20 dB below the signal against 27 now, on synthetic tones. To be
heard before it is decided. Several patterns by starting fraction bring it
back for memory.

**B. 6 kHz played as 6 kHz.** The STE's DMA has a 6258 Hz rate. We mix at
6258 and write each byte twice for 12517. The speech is 6258 Hz too. With
the DMA at 6258 in a talk the converter gets the same values for the same
time. *~6-7 points at 6 kHz* (doubling 2.2, volume 2.5, speech ~1.6-2.3).
Cost: sound effects need a 6258 Hz copy or skip there; the rate's change at
a talk's start and end must fall in silence. Nothing for Pack or Modules.

**C. Half volume without the table.** Under speech the music is at exactly
half (NORMAL_VOLUME / 2): four bytes at once by mask and shift, ~15.5 cycles
a sample against 28.5. *~2 points in all three*, the only big one Pack has.
The table stays for fades and other setup volumes.

**D. Speech scaled offline** (its level in the .SPK): *~1-1.5 points*; needs
new SPEECH files.

**E. Oscilloscope every other picture:** *~3-4 points*, visible.

**F. Voices resampled beforehand,** added four bytes at a time: ~17 cycles a
sample. MODPlay.s reports ~4 % CPU at 12.5 kHz for its version. About three
times the module's memory; a talk has 212-280 KB in one piece. Not now.

Together (A + B + C): roughly **11 points with Modules, 12-13 at 6 kHz, 2
with Pack**, estimates but for A's loops and the profile.

## 6. For Pack: the disk
Mixing costs it nothing; it pays with reads.
- the range fix (section 3): Pack had the most from it;
- a 6 kHz music pack as a choice: half the bytes, half the reads. Sound as
  Modules 6 kHz's rate. David's choice;
- 4-bit samples: ~20 cycles more a sample (3-4 %) for half the reads. Not
  measured.

## 7. Order proposed
1. The safe disk path (section 2), with the better log line.
2. The range fix (section 3): small, for all three.
3. C, then B: at most a rounding step's difference, nothing to hear.
4. A, behind a test flag, for David's and DharkStar's ears.
5. After that: E, a 6 kHz pack.

## Sources
- chzsoft.de, "A new Atari STE bad DMA investigation" (C. Zietz)
- Uko-TAL, STE_FullScreen_MOD_Play, MODPlay.s (read through a summary; its
  table's columns are not certain)
- mrange, pt_src3 (generated code; search extract only)
- Atari STE FAQ (Paranoid/Paradox); STE Developer Addendum (DMA rates)
- laurentprudhon/the-st, issue 140 (GPIP 5 shared by FDC and HDC)
