# Stage 91

**Corrected 28 Dec 2026:** the explanation given here for the lost disk writes
is wrong or not enough: the holes are back in DharkStar's stage 91 logs. See
RESEARCH-92.

## Status entry

- **Stage 91 (27 Dec 2026): the intro held in the slow mode by its own band
  table; disk writes no longer cut off.** DharkStar on stage 90: Pack "a
  disaster from start to finish"; Modules and 6 kHz "relatively okay, aside
  from the usual well-known issues". The Modules and 6 kHz logs are whole;
  the Pack log still has a hole.

  **Pack.** 4581 of its 5191 late colours came before the first talk, in
  6557 frames of menus and intro (his other two stage 90 runs: ~2400). 1939
  first looks at or past their line (others 16, 24), 64 reads begun by the
  80 ms poll (1), ~1900 late colours with no read in flight (~55).
  - tools/autoplay/st_dhark.txt plays as he does (menus, the whole intro,
    two talks). st_cmd, the script the releases were compared with, skips the
    intro. t_intro shows the fault on stage 90 as well (2476 first looks past
    their line): nobody looked at that figure, and stage 87, the build
    compared with, has the same fault.
  - On the model stage 90 then gave 1968 / 60 / ~1850: his figures.
  - Cause: one slide's table has bands every 8 lines to line 160, the next
    at 176. After a slowed CPU (a disk read) the splits "chain"; a gap over
    8 lines ends the chain, and Timer B is armed from there - ~500 cycles
    after the write, line 160's DE end already past. The count was a line
    too long, the first look at 176 stood exactly at its target, which
    means "slowed CPU": chain 3 more frames. So ~1930 frames in a row, at
    full speed. While frames chain, the reads aimed at a split never fire
    (the 80 ms poll starts them anywhere).
  - Fix (hw.s cb_split .ea1): armed from the chain, a line earlier, as the
    VBL already did for a chained frame's first split.
  - **Not new in stage 90**: stages 87 and 89 do the same in this script
    (2354, 2034). Not tied to Pack either; it takes the intro being watched
    and a read at the wrong moment.

  **The lost writes: stage 90's explanation was wrong.** The hole (bytes
  6973-9250) is one GEMDOS write: the lines held through a talk, written at
  its end. In all his logs the reads without an end signal come right after
  lines were written, and reads that did end took up to 3.4 s. So: the drive
  says "done" to a WRITE and saves afterwards; a read in that time brings
  its bytes but not its end signal. Whoever gives that read up and sends new
  commands loses what was not saved yet. Waits so far: 2 s to stage 84 (no
  hole), a stream's read 0.6 s from stage 85 (87: two such reads, no hole;
  89: holes in two of three logs), stage 90 20 ms and then TEST UNIT READYs
  (one such read, a hole). The best fit so far, not a measurement: stage
  87's two reads would have been luck.
  - adisk.s: for 6 s after a GEMDOS write (the trap #1 guard notes Fwrite,
    Fcreate, Fclose, Fdelete, Frename; before the guard is in, always) a
    read may take 4 s. Otherwise as stage 90. "disk: the drive's end signal
    came late N times ... ms at most" in the log.
  - uqmlog.c: from the main menu on the lines are held and written together
    (log_burst, log_idle): at most once a minute, when 6 KB are full, at an
    error, a crash, Alt+Help and the end. ~200 writes a session -> ~55, most
    of them before the menu. NOLOGHLD.TST: a write a line. **A machine that
    hangs loses up to a minute of lines.**

  **Results** (the model, st_dhark, three timings, 90 -> 91):
  | | Pack | Modules | 6 kHz |
  |---|---|---|---|
  | late colours | 2914-3230 -> 619-893 | 465-707 -> 782-851 | 522-842 -> 550-805 |
  | borders lost | 31-38 -> 15-18 | 15-20 -> 19-22 | 11-15 -> 11-17 |
  | late splits | 54-65 -> 2-16 | 1-14 -> 14-19 | 3-14 -> 2-17 |
  | poll starts | 58-60 -> 1-3 | 0 -> 0-1 | 0 -> 0-2 |

  Modules' rise is chance: ~200 late colours and ~14 late splits hang on
  how one 29 KB load falls as the main menu opens. Five more timings to the
  menu: 401-704 (91), 384-631 (90), late splits 1-15 and 1-14.

  A drive busy 1.5 s after every 8th write: writes lost 16 (Pack) and 7
  (Modules) with stage 90, 0 and 0 now. 3.3 s after every 5th: 26 and 10,
  now 0 - but the music runs dry then (142-179 fills over 8 such waits;
  the ring holds 1.3-2.6 s). With the few writes left it should be rare.

## Checked
- prgcmp.sh against stage 90's PRG: Pack and CHAIN.TST - s01, s02, s03,
  t_menus, t_setup; Pack - s04, s06, t_intro, t_comm, t_ip, t_races, t_sell,
  t_victory; Modules: s04, s06, t_comm, t_ip, t_sell. (Modules through
  FLAGS=MODS.TST.) All IDENTICAL, every screenshot the same.
- DDCHK.TST: 894 background, 320 pack, 4 held reads equal GEMDOS's.
- CHAIN.TST on the model: late 38 -> 23, borders lost 151 -> 178.
- Every 60th read without an end: both talks to the end; Pack 216 starved
  fills (the longer wait after a write), Modules 0. Stage 90 not run so.
- 60 Hz (60HZ.TST), st_dhark, 90 -> 91: Pack late splits 219 -> 42, late
  colours ~19 900 -> ~7 400, borders lost 138 -> 117, first looks past the
  line 2618 -> 63; Modules 27 -> 47, ~4 800 -> ~5 200, 65 -> 58.
- Steem SSE 4.2.1, TOS 1.62, st_dhark whole: 0 late colours, no border
  lost, 1 late split.
- DISPTEST.PRG rebuilt (hw.s changed).
- **Not on a real STE.**

## Mistakes to keep in mind
- The test script skipped what the tester watches. Compare the frames per
  part in his log (logseg.py) with the script's, and read every "bands"
  figure, not only the ones that improved.
- An explanation that "fits" (stage 90's) was shipped as the cause. The
  other half of the evidence - what came just before each failed read, and
  how long good ones took - was already in the logs.
- A new trap guard does not see what happened before it was installed.

## Next
- His log: no hole; "the drive's end signal came late"; "first looks at or
  past it" in tens; starved fills (3 / 7 / 1 in stage 90, not explained).
- "odd" frames (line 200 begun as a 60 Hz line: the bottom 40 lines 2 bytes
  off for a frame): ~10-20 in 12 000 on the model in 90 and 91 alike, 2-11
  counted in his logs, which look at every 8th frame only. The return's
  rounding (.btt2) is not it: 5, 8, 11 cycles gave 9-12, 11-15, 14-19.
- The load as the main menu opens (0.2 s of streaks).
- 6 kHz mixing in talks only: David's choice, unanswered.
