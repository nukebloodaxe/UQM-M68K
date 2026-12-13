# Stage 58

## Status entry

- **Stage 58 (13 Dec 2026): the first real-hardware log - the colour
  bands under disk reads.** DharkStar's report on stage 57 (Atari-forum,
  1040STE, TOS 1.62 DE, 50 Hz, SC1435; UQM.LOG with two Alt+Help marks,
  run with Alternate held - 50 Hz, 200 lines): the picture "flickers just
  as before, causing visible streaks", but only on the splash screens and
  the main menu, not in the game; "the upper and lower boundaries don't
  seem to be entirely precise in the actual game yet"; DISPTEST's F3
  (50Hz 200) is steady for him, and he asked how to put it in UQM.CFG.
  His log: every frame 246 ticks, no register writes, no border (200
  lines) - the STE itself is clean - but **band splits 68847, late 3990
  (3634 in a disk read), latest 3200 bytes (20 lines) into its line**; by
  the first mark (title and menu, MAINMENU.PAK's tune streaming) 3707 of
  40674 late, after it 143 of 19627; disk 2.38 x HWCHECK's STE, a read of
  320 ms; 69 of 402 stream reads "read at once (ring at half)". DarkLord's
  log has not come yet. (**UQM.PRG** and **DISPTEST.PRG**; UQM.PAK,
  MUSIC.PAK, SURF.PAK, MAINMENU.PAK unchanged; README.TXT updated.)
  Reproduced in Hatari with `tools/autoplay/rt_menu.txt` (new: the title
  and the menu on the real clock) and MAINMENU.PAK under SLOWHD.TST: 7.6 %
  of the splits late, the latest 2918 bytes - DharkStar's 9 % and 3200.
  1. **A late split no longer delays the rest of the frame** (hw.s
     cb_split). Each split arms Timer B with a DE-end count relative to
     *now*; a split held off q lines took off one line, so the next came
     q - 1 late, and a disk read's holds (~5 lines, again and again) added
     up down the chain: 20 lines. Now every whole line it is late comes
     off, counted from the counter read again just before Timer B is armed
     (`cb_lines`: a late split written near its line's end saw that line's
     DE end pass before the arm - the next split one line late). Only the
     late path got longer: **the on-time path from the palette write to
     the arm has ~80 cycles to spare** (agfx.c's count L' - L - 1 assumes
     Timer B armed before line L's DE end) - 60 cycles more there (a
     frame-timer note, tried first) made one split in ten a line late,
     the division on that path one in two. The last split's hand-over to
     the border fell into `.tmo` and counted "given up": fixed.
  2. **Disk reads where the bands and the border are not** (asnd_dma.c).
     Stage 38's gate (rd_safe) placed the music's and speech's 4 KB reads
     (and waited for it with loads of up to 16 KB), but
     *  it counted the table's splits below a 200-line display's end, which
        hw.s never makes (it stops the chain): no stretch was long enough,
        so every read waited until its ring was half empty and then read at
        once, anywhere - DharkStar's 69 of 402, nearly every read in
        Hatari (`rd_points`: only splits on displayed lines now);
     *  in the borders the video counter stands still, so it took every
        moment after the display for line 209 and every moment before it
        for line -1: a read "at the gap's start" could start 80 lines
        later and run over the next frame's first bands. hw.s now notes
        the frame timer (MFP Timer A, free-running since stage 57) at each
        on-time split in the display's last 40 lines and at the border
        switch (`hw_an_ta`, `hw_an_line`, `hw_an_vbl`, after Timer B is
        armed); `rd_anchor` gives the beam's line from it (1.27 lines a
        tick). (Hatari's VBL comes ~89 lines before display line 0 at
        50 Hz, not 63-66: timing from the VBL was tried and dropped.)
     *  **`rd_fit`**: where the bands' longest gap cannot hold a 4 KB read
        at the measured disk speed, 2 KB or 1 KB (whole sectors) if that
        fits with room to start it; else 4 KB at the gap's start as before
        (fewer, each crossing the fewest splits). NORDFIT.TST: 4 KB always.
     *  a read that cannot fit between the splits starts where the
        longest stretch begins only if it then ends before the next
        border's Timer B (24 lines to spare: the drive's measured speed
        can fall short); else right after the border's switch (line
        200's start). Started after the last band split below the border
        (60 Hz: line ~222), a slow drive's read had reached the next
        border: in Hatari's model 12 -> 85 lost borders at 60 Hz from the
        stream reads alone; now 2-3.
     *  the anchor is noted by late splits too (line L + the lines late):
        during a run of reads every split may be late, and the anchor went
        stale - 91 of 97 lost borders came with reads started "unsafe".
     *  UQM.PAK reads (loads) of up to 16 KB wait up to 1.5 frames for
        such a moment (was one frame: its window can be a few lines, and
        the VBL's own work can take them); a read longer than a frame on
        this drive loses a border wherever it starts: at once.
        NOPKWAIT.TST: no wait.
     *  tried and dropped: a stream poll spinning for the gap's start on
        banded screens (no gain: in Hatari the VBL's sound fill takes a
        240-line picture's gap start - its VBL is ~89 lines before
        display line 0 - and a read longer than the gap gains little from
        where in it it starts), and a start anywhere in the gap's first
        half.
  3. **The bottom border's Timer B 2 lines earlier while a disk read
     runs** (hw.s `hw_bl_eff`: 194, set by the VBL from `hw_rd_busy`), and
     the band chains' hand-over to it at line 194 always (agfx.c; the
     handler polls the 2 lines at IPL 7 - title, menu, pictures only).
     The borders lost under SLOWHD.TST came less than a line past the
     sync point (instrumented, both stages); the chain fix (1) by itself
     had made more of them late (50 Hz 54 -> 116), the read placement
     (2) more again at 60 Hz; with 5 lines of slack 60 Hz 100 -> 52, 50 Hz
     ~90 -> 67 (stage 57: 37-76 over runs - Hatari's model is noisy).
  4. **UQM.LOG says which reads cost what**: "disk: late band splits
     during UQM.PAK reads N (KB, reads over 16 KB), during stream reads N
     (KB); bottom borders lost N / N"; the stream line also gives the
     reads made smaller and those that fit nowhere; "video total: late
     band splits by splits left in the frame" (where in the frame). The
     "border: switch 32767-0" of a 200-line run (no switch made) is
     "0-0".
  5. **The 200-line view of the SIS screens from line 27** (was 24): line
     24 showed the lower half of the ship's name (lines 21-26) at the top
     edge and the menu's box touched the bottom one - the likeliest reading
     of DharkStar's "boundaries". From 27 the name is not shown, "FUEL"
     whole, and 3 lines of the panel's grey under the box. Orbit and the
     lander keep 40 (their bottom rows: the scan map, the lander icons -
     the fuel figure's top half is left out there).
  6. **DISPTEST.PRG: S saves** the choice shown (and the shift) in UQM.CFG
     (`atari_hz60`, `atari_lines200`, `atari_border_shift`; every other
     line kept, the file's line ends kept), "saved in UQM.CFG for the game"
     on the screen; the game starts with it. README.TXT: the three lines
     for doing it by hand, the bands and disk reads.
  7. With MAINMENU.PAK the game asks it for the menu's tune first: no
     "Trying to get undefined resource 'music.mainmenu'" in UQM.LOG
     (testers read it as an error; without the pack it is still there, as
     on the PC).

## Next (written after this stage)

- **Next (after stage 58).** David: copy **UQM.PRG**, **DISPTEST.PRG**
  and **README.TXT**. Reply to DharkStar: for 50Hz 200, Setup -> Atari
  STE Options -> Display (it is saved), or DISPTEST: F3 then S, or the
  three UQM.CFG lines; ask for a run of this PRG with MAINMENU.PAK (and
  one without: is the menu then steady?), Alt+Help on the title and on
  the menu, and both logs - the new "disk: late band splits" line says
  whether the stream reads or the loads cost the splits now, and "fit
  nowhere" whether his disk is too slow for any read in the gap. Ask what
  he meant by the boundaries (a photo of the screen helps). Still waiting
  for DarkLord's log (60 Hz, black screens).
  * If stream reads still cost splits on his machine: a larger music
    ring for banded screens (fewer, longer glitches) or the menu tune
    read whole when it is short; or Display at 200 lines with fewer
    bands on the menu.
  * If loads (UQM.PAK) do: black the bands while a screen loads, or
    16 KB pieces placed in the gaps on banded screens.
  Then as before: a real STE's "disk:" lines, the Mega STE at 8 MHz, the
  conversation start, hyperspace's drawn frame; known issues 0c, 0e.

## Details: Stage 58

Reference: stage 57's shipped UQM.PRG (md5 b3ff91e2af42da516b19291d21c28c3a;
this toolchain makes it again but the build stamp - 7 bytes). gcc's source
attached by David (tc/build-gcc.sh ~16 min).

- **hw.s**: cb_split's tail - the on-time path as stage 57's (cycle for
  cycle up to the arm), the late path's own arm (`.arml`) after
  `cb_lines` (the counter again, whole lines past line L's start),
  `.last`'s border count the same way and its fall into `.tmo` ended;
  `cb_anchor` (d0 = the line) after the arm for splits in the last 40
  displayed lines, late ones at line L + the lines late, and in `.last`;
  timer_b_border notes the anchor after every Timer B set-up (`.nob2`;
  d3 = the switch was made - at `.pm3` it made the bands below the border
  a line late, as above); the VBL's `hw_bl_eff` (194 in a disk read) for
  its own border count and `.last`'s; `hw_fp_prev`, `hw_fp_on`
  exported.
- **asnd_dma.c**: `rd_points` / `rd_gmax` (the frame's timing-critical
  Timer Bs, displayed lines only), `rd_anchor`, rd_safe's beam by the
  anchor in the borders and its border rule for reads that cannot fit,
  `rd_fit` (music and speech: sector-aligned ends), atari_rd_begin's wait
  (1.5 frames, none for a read longer than a frame), NORDFIT.TST,
  NOPKWAIT.TST, `pk_late` / `rd_late` / `pk_blate` / `rd_blate` /
  `pk_bytes` / `rd_bytes` / `pk_big`, the "disk:" lines; RDLOG's line
  gives the anchor.
- **agfx.c**: the band tables' hand-over to the border at line 194.
- **adiag.c**: `cb_lhist_log` ("late band splits by splits left in the
  frame"). **amain.c**: the switch range 0-0 without a switch.
- **agfx.c**: atari_set_view60's 200-line SIS view 27.
- **restart.c**: MAINMENU.PAK's tune asked first.
- **tools/disptest/disptest.c**: `cfg_save` (S), the message line.
- **tools/autoplay/rt_menu.txt**: the title and the menu on the real clock
  (a MAINMENU.PAK in GAME; SLOWHD / SLOWSTR / L200).
- Test hooks (stage 58): NORDFIT.TST (stream reads 4 KB as before),
  NOPKWAIT.TST (UQM.PAK reads never wait for the raster timing).
- **The figures** (Hatari, rt_menu, GAME with MAINMENU.PAK; band splits
  late / latest):

  | Display (SLOWHD.TST) | stage 57: late / worst / borders lost | stage 58 |
  |---|---|---|
  | 50Hz 240 | 11815 of 188360 / 19.9 lines / 105 | 8707 of 191355 / 7.4 lines / 45 |
  | 50Hz 200 | 10382 of 162138 / 18.2 lines / - | 7010 of 163064 / 7.4 lines / - |
  | 60Hz 224 | 12078 of 218082 / (one of 185 lines) / 42 | 10534 of 216559 / (the same one) / 52 |
  | 60Hz 200 | 10871 of 194805 / 20.8 lines / - | 9716 of 191861 / 6.7 lines / - |

  Without SLOWHD.TST: 0 late, 0 lost at every Display choice (stage 57:
  0 late, but "given up 66" at 50Hz 240 - the `.tmo` fall-through).
  Stream reads alone (SLOWSTR.TST, the shorter rt_menu): 50Hz 200 7213
  -> 3758 late; at 200 lines stage 57's gate read 366 of 374 stream reads
  "at once (ring at half)", stage 58 1. 60Hz 224 stays the weak one in
  this model (a 263-line frame leaves little room around a ~200-line
  read): Display 60Hz 200 has no border to lose. The one split 185 lines
  late at 60Hz 224 is in both stages, once, while the title loads
  (known issue 0e).
- **Checks**:
  * **73 sessions IDENTICAL to stage 57's PRG** (prgcmp.sh ALT=-, OLD =
    stage 57's shipped PRG, SAVES = s03's save made by OLD; NEW = the
    final PRG but the border rule's 24-line margin - a line that runs only
    with a slow drive, never on Hatari's GEMDOS drive): 18666 dump lines;
    348 of 348 shots pixel-identical; "switch 50-50 bytes past the sync
    point, 0 late" in every run; no "out of memory". An earlier build of
    the stage (before the border's slack, the late splits' anchors and the
    loads' wait) ran all 73 too: identical. The final UQM.PRG md5
    bf64f1fad806dabb280b00b5f36c8339.
  * The seeded melee benchmark 36.1 fps (stage 57: 36.2), state hashes as
    stage 57's (14 e5a1c0da, 14 d3f27555, 14 d56ac72e).
  * rt_menu at every Display choice without a slow hook: 0 late, 0 lost
    (the figures above). The heap at start 2335 -> 2333 KB.
  * DISPTEST.PRG in Hatari (hplay.sh): F1-F4, S into a missing and into an
    existing UQM.CFG (other lines and CRLF kept, the three replaced); the
    game started with it logs "50 Hz, 200 lines" and the shift.
  * The 200-line SIS view: rtburst.sh shots of IP flight at 240 and 200
    lines (rt_orbit with a `dump ip`): from line 27 no half name at the
    top, the menu's box above a grey margin.
