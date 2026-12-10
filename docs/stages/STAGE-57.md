# Stage 57

## Status entry

- **Stage 57 (10 Dec 2026): the screen on real hardware - logging, a
  picture without overscan, the desktop's rate.** The first two
  real-hardware reports (Atari-forum, 10 Dec; both testers ran Iron Seed's
  HWCHECK in November, Project `claude/ref/ref-hwcheck-measurements.md`):
  * **DharkStar**, 1040STE, 8 MHz, TOS 1.62 DE (50 Hz), SC1435: good
    speed, but "flickering streaks moving from left to right", the picture
    "somewhat jittery and unstable", the bottom edge not clearly defined;
    nothing about it in UQM.LOG.
  * **DarkLord**, Mega STE, TOS 2.06 US, desktop at **60 Hz**: the first
    screens "appear and disappear" several times; graphic glitches; "every
    so often a black screen for a few seconds", on every screen, at 16 MHz
    + cache and at 8 MHz without.
  David: more logging for screen problems; the game is "essentially
  unplayable" on both. (**UQM.PRG only**; UQM.PAK, MUSIC.PAK, SURF.PAK,
  MAINMENU.PAK unchanged; game/README.TXT updated.)
  1. **What the CPU can and cannot see.** A monitor's reaction to the
     signal is invisible to software; what the machine itself does to the
     picture is not. hw.s now measures, every frame:
     * **did the bottom border open?** After the switch, Timer B counts
       39 more display lines (23 at 60 Hz): they exist only if it did
       (`tb_check`). Every 8th frame it also waits for the counter to stand
       still in a line's blank and checks the lines were 160 bytes long.
       A check that never fired is a frame without the border - unless
       Timer B had counted some of the lines or its interrupt is pending
       (the mask held by a disk read: counted as late, not as a miss);
     * **each frame's length**: MFP Timer A free-running at 2.4576 MHz /
       200 (no interrupt), read at each VBL - 246 ticks a 50 Hz frame,
       205 a 60 Hz one (+-8: VBL jitter - TOS's Timer C holds the VBL off up to ~4 lines - and NTSC v PAL clocks). A frame of
       another length is what makes a monitor roll or a scaler blank for
       seconds while it syncs again. The last 8 odd ones (VBL, ticks)
       are kept;
     * **the video registers** behind the game's back (resolution, rate,
       line offset, fine scroll; every 8th VBL): counted, put right;
     * **how late** the border's Timer B arrived (2+ / 1-2 / under 1 line
       to spare, too late) and the bands' splits (latest, at which VBL),
       **and whether a disk read or a log write was running** then
       (`hw_rd_busy`, set by asnd_dma.c around Fread / atari_rd_begin..end
       and by uqmlog.c around its writes): a hard disk driver holds the
       interrupt mask (HWCHECK: up to 5 lines).
  2. **UQM.LOG** (new adiag.c): "video:" lines at start (the desktop's
     rate and sync, TOS, PAL / NTSC, country, what the game shows); a
     "video at <screen>" line at each screen change (atari_heap_log) when
     anything went wrong since the last one, or a minute has passed - so a
     log is useful even when the player switched off instead of quitting;
     **Alt+Help** writes a MARK with the counters and the last odd frames
     at that moment (a tester's "it went wrong just now"; Help alone stays
     UQM's pause); five "video total:" lines at the end. **UQMOLD.LOG**:
     the previous run's log is kept (UQM.LOG was opened "w": a tester who
     reset after a problem and started again lost it).
  3. **Display: four choices** (Setup -> Atari STE Options -> Display, at
     once): 50Hz 240, 60Hz 224 (stage 40), and **50Hz 200 / 60Hz 200 - no
     overscan**: the bottom border is never opened, the rate never
     switched within a frame, the plain picture TOS itself makes. 40 of
     the 240 lines are left out by screen with stage 40's machinery (SIS
     screens from line 24 - the status panel's menu still ends at 223;
     conversations, pictures, menus and melee 20 off each end; orbit and
     the lander keep the bottom 200). UQM.CFG `atari_lines200`.
     **Alternate held at start** (Kbshift in atari_preflight): 200 lines
     at the desktop's rate for that run, for a picture too unstable to
     reach Setup.
  4. **The desktop's rate**: hw_init no longer forces 50 Hz (a 60 Hz
     desktop's monitor or scaler had to sync to 50 Hz, then perhaps back),
     and without a saved choice the game starts at the desktop's rate - a
     60 Hz desktop (US TOS, DarkLord's Mega STE) gets 60Hz 224. Test runs
     (any *.TST, AUTOPLAY.TXT) keep 50 Hz, so every session is as before.
     **In Steem with the US TOS 1.62 the game now starts at 60 Hz** unless
     UQM.CFG has a choice.
  5. **The border switch in the middle of its safe stretch**: 476 (60 Hz
     frames 468), 4 cycles later than stages 1-56. Hatari 2.4.1's STE
     timings (measured on real STEs): HSYNC starts at 460 (60 Hz: 456)
     and ends at 500 (496); the bottom check is at 500. Written before
     HSYNC's start, the switch moves the pulse's leading edge by 4 cycles
     - a phase jump at line 199 of every frame, which a monitor shows as
     a wobble; written between 496 and 500 the GLUE misses the pulse's
     end (a line-long HSYNC). The stretch is 460-496: stage 1's 472 had
     12 cycles one side, 24 the other; 476 has 16 / 20. Hatari's
     video_sync trace: 476 / 16 (60 Hz: 468 / 20). Any real machine whose
     video counter runs a few cycles off Hatari's could have put stage 1's
     switch at the edge. **UQM.CFG `atari_border_shift = INT32:n`** (-8 to
     6, 2 cycles a step - 4 in effect on the ST's bus) moves it for a
     tester without a rebuild; the return stays at 16.
  6. **Mega STE register's bits** in the "machine:" line: bit 0 = cache,
     bit 1 = 16 MHz (HWCHECK on DarkLord's machine); hw.s's comment had
     them the other way round (the write of 0 was right either way).
  7. **The band splits** (cb_split): **never an endless wait** - a
     split whose line L-1 is past the display's last line (200 lines;
     found as a hang at the title with the first 200-line build: the
     title's picture bands go to line 240) stops the frame's chain, and
     every poll is bounded (~2.5 lines, `hw_cb_tmo` "given up") - a real
     frame whose bottom border failed to open, with bands below line 200,
     could have hung the same way; **a late split waits for its line's
     end** (NOCBWAIT.TST: not): written while line L shows, the colours
     changed part-way along it - a streak starting at another place each
     frame; now the whole line keeps the band above's colours, the edge
     one line lower for that frame. Hatari never makes a split late, so
     only SLOWHD.TST runs show the path.
  8. **DISPTEST.PRG** (game folder; tools/disptest): the game's hw.s
     with a test pattern - a frame on lines 0 / 239 and columns 0 / 319,
     line marks every 10 lines, colour bars, 1-pixel lines (jitter shows
     there), the overscan lines labelled; **F1-F4** the four Display
     choices at once, **Left / Right** the switch's shift (-8 to 6:
     Hatari's trace 460 to 488, the return at 16), Esc quits; the
     counters live (border open / NOT / odd, Timer B late, frame lengths,
     ticks, registers). For a tester to see on the real machine and
     monitor which choice is steady, and whether the STE itself is
     clean (NOT 0, bad 0/0) - then the rest is the monitor.
  9. **README.TXT**: the Display choices, "If the picture is unstable or
     black" (Alternate, Alt+Help, what to send), UQMOLD.LOG.

## Next (written after this stage)

- **Next (after stage 57).** David: copy **UQM.PRG** and **README.TXT**.
  Ask both testers for a run with this PRG and their UQM.LOG (and
  UQMOLD.LOG) - Alt+Help when the picture goes wrong, a note of the screen
  and the display device - and to try **50Hz 200** (DarkLord: also the
  new default, 60Hz 224, and 60Hz 200). What the lines say decides stage
  58 (HANDOFF "Reading a real machine's video lines"):
  * streaks with "band splits ... late N (M in a disk read)" high: the
    comm / picture bands' splits under disk reads - make the reads fit the
    bands' longest gap (smaller reads while bands show), or black the
    bands during a screen's loading;
  * jitter with all counters clean and 50Hz 200 steady: the monitor
    dislikes the switch itself - try `atari_border_shift` -4 and 4, or
    make 200 lines the default on that machine;
  * "frame length off" or "NOT opened": the GLUE's own timing on that
    machine - the counter and the cycle positions differ from Hatari's;
  * "registers changed": something else writes the video registers.
  Then as before: a real STE's "disk:" lines, the Mega STE at 8 MHz, the
  conversation start, hyperspace's drawn frame; known issues 0c, 0d.

## Details: Stage 57

Reference: stage 56's shipped UQM.PRG (md5 33d3ff1fd51004dfd47000677a9e03e3;
this toolchain makes it again but the build stamp - 7 bytes). The gcc
source was not attached this time: tc/build-gcc.sh's fetch from
security.ubuntu.com took 10 s.

- **hw.s**: `tb_check` (Timer B's dispatch: first, while `bchk_on`), the
  VBL's frame timer (Timer A, `hw_fp_*`, ring of 8), the missed check
  (`hw_bc_miss`, unless TBDR moved or IPRA bit 0 is pending: `hw_bc_late`,
  the pending bit cleared), the register watch (`rw_note`), the border's
  slack buckets (`hw_tb_sh`), late border / splits in a disk read
  (`hw_tb_lrd`, `hw_tb_lnrd`, `hw_cb_lrd`, `hw_cb_lmax`), `hw_set_lines`
  (200 lines: border_on off, flip_lim 196 lines, hw_vis_lines 200),
  timer_b_border skips the switch when border_on is off (a band chain's
  hand-over at line 196 still comes: stage 56 would have opened the border
  there), `hw_bsh` / `hw_bhold` (the switch's position: add.w + lsl.l
  before it, move.w + lsl.l in the hold, BORDER_NOPS 6 / HOLD_NOPS 1 /
  HOLDJ 6 keep the old total and the return), hw_init keeps the desktop's
  rate (`hw_old_sync` for C), Timer A saved and put back.
- **adiag.c** (new): atari_video_start / _log / _mark / _total /
  _flags, atari_keep_old_log. Built -Os (build.sh's cold list).
- **agfx.c**: atari_set_display (mode bit 0 = 60 Hz, bit 1 = 200 lines;
  atari_set_hz60 kept for the old callers), atari_set_view60's 200-line
  offsets, the desktop's rate as the default, `L200.TST`,
  `atari_border_shift`; the view log line says "view" (not "60 Hz view").
- **setupmenu.c**: the Display choice has 4 options (3 a row:
  maxcolumns 3); opts.atari_hz60 carries the mode; UQM.CFG
  `atari_lines200` saved with `atari_hz60`.
- **ainput.c**: Alt+Help -> atari_video_mark; Help with Alt is not
  KEY_PAUSE. **amain.c**: Alternate at start (atari_safe_display), the
  totals before hw_exit, the test hooks before hw_init. **uqmlog.c**:
  hw_rd_busy around its writes, log_flush_held (the mark in a
  conversation). **uqm.c**: UQMOLD.LOG.
- Test hooks (stage 57): L200.TST (200 lines), NOBCHK.TST (no border
  check), NOFPCHK.TST (no frame timer), NOCBWAIT.TST (a late band split
  written at once, as before).
- **cb_split**: the colours in d0/d1/d3-d5/a0/a1/a4 (a4 saved too: d6 is
  the poll's count, `dbpl` / `dbge` with CB_TMO 80), the CB_LINE check
  against hw_vis_lines before any wait, `.tmo` / `.stop` clear cb_left;
  the last split's count to the border one less when it waited past its
  line (as the other splits' arm already did).
- **What a real hard disk does to the bands** (t_comm under SLOWHD.TST,
  stage 38's model of the real STE's reads): 4125 of 159051 band splits
  late, 3406 of them during a read - most at a conversation's start, when
  its pictures load (0.2 % in the rest of the session). Late border
  Timer Bs 61, 53 during a read. That is the likeliest source of
  DharkStar's "streaks" on the banded screens (title, main menu,
  conversations, pictures); his log will say.
- **Checks** (see the stage note for the final figures): the seeded
  melee benchmark 36.2 fps (stage 56: 36.4; the checks' interrupts and the
  VBL's reads ~0.5 %), state hashes as stage 56's (14 e5a1c0da, 14
  d3f27555, 14 d56ac72e); NOBCHK + NOFPCHK 36.2 too. t_comm at 50Hz 240,
  60Hz 224, 50Hz 200 and with SLOWHD.TST: the video lines as expected
  (every border opened and checked, every frame 242-247 ticks at 50 Hz,
  202-206 at 60 Hz; at 200 lines no switch at all - Hatari's video_sync
  trace shows no write).
  * **73 sessions IDENTICAL to stage 56's PRG** (prgcmp.sh ALT=-, OLD =
    stage 56's shipped PRG, SAVES = s03's save made by OLD; the final PRG,
    UQM.PRG md5 b3ff91e2af42da516b19291d21c28c3a): 18666 dump lines; 346
    of 348 shots pixel-identical - t_setup's and t_setup2's STE page
    differ (the Display line's four choices); "switch 50-50 bytes past the
    sync point, 0 late" in every run; no "out of memory". (An earlier
    build of the stage, before the band and check changes, ran the first
    36 too: identical.)
  * s01_luna, t_comm, t_orbits with 60HZ.TST and with L200.TST: dumps
    IDENTICAL to stage 56's at 50 Hz; at 200 lines no border, no switch.
  * The heap at start 2341 -> 2335 KB (adiag.c ~3.7 KB -Os, hw.s ~1.3 KB).
  * Hatari's video_sync trace: the switch at 476 / 16 (50 Hz), 468 / 20
    (60 Hz); atari_border_shift -8: 460, 6: 488, the return at 16.
  * DISPTEST.PRG in Hatari: F1-F4, Left / Right, Esc (hplay.sh).
