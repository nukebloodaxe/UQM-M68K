# Stage 40

## Status entry

- **Stage 40 (30 Nov 2026): 60 Hz with the bottom border open (224
  lines); the STE's base low byte.** David: look at the 50 Hz v 60 Hz
  issue - is the border switchable so it shows at 60 Hz too, with 240
  lines being before the 60 Hz vertical blank at line 258? (UQM.PRG only;
  UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **What the GLUE allows** (Hatari 2.4.1's video.c, whose numbers were
     measured on real STF/STE; alive.atari.org's overscan articles; the
     stage-1 border work). A 50 Hz frame is 313 lines of 512 cycles: the
     display (vertical DE) from line 63 to 263, the vertical blank from
     308, VSYNC (and the video counter's reload) at 310. A 60 Hz frame is
     263 lines of 508 cycles: DE from line **34** to **234**, the blank
     from **258** (checked at line 257), VSYNC and the reload at 260. The
     comparators are equality matches with the rate in force at the
     moment of the check (cycle ~500 of the line on the STE).
     - The bottom border opens at 60 Hz with the same trick the other way
       round: 50 Hz across the check at line 233 (display line 199), so
       234 is missed, 60 Hz again before line 234's display starts (cycle
       52) and its length is set (56). The display then runs on until the
       60 Hz blank at 258: **224 lines** (34-257). Lines 258-259 still have
       DE under the blank; a second switch at line 257 would show them
       (226), but the same trick at 50 Hz is reported not to work on
       Atari's later colour monitors (Brandt's fullscreen notes) - not
       used.
     - **240 lines cannot fit in a 60 Hz frame**: the display cannot start
       before line 34 (there is no 60 Hz top border to open - 34 is
       already the earliest start of any rate) and the frame ends at 263:
       34 + 240 = 274. The pasted snippet's 234/258 are right; its "240
       lines are before 258" counts from line 0, not 34.
  2. **hw.s**: `hw_set_hz (hz60)` switches the rate while the display is
     inside lines 40-140 (written past the new rate's last line - 60 Hz on
     lines 263-312 - the GLUE would miss its end of frame and run its
     counter round once; this way one frame is just short or long);
     `timer_b_border` has a 60 Hz path (`.b60`): the same wait and jitter
     cancel, then `move.b #2` / `clr.b` instead of `clr.b` / `move.b #2`.
     Hatari's trace (video_sync): 50 Hz written at line 233 cycle 464, 60
     Hz at line 234 cycle 20, every frame (34246 frames; the 50 Hz path
     writes at 262/472 and 263/16; check at 500, DE start at 52/56).
     `flip_lim`: hw_flip writes the base at once only below line 216 at
     60 Hz (236 at 50) - the counter stands still from line 224 on.
  3. **The view offset** (`hw_vofs`, `hw_set_vofs`): which buffer line is
     display line 0. hw.s adds it wherever it writes the base
     (hw_set_screen, hw_flip, the VBL) and to the border target and the
     bands' base; `hw_shown` stays the buffer's address for C. hwb_push
     (agfx.c) writes the band tables in display lines (`atari_vofs_lines`
     subtracted); bands above display line 2 become the top's colours (the
     VBL loads entries at line 0 into the palette). asnd_dma.c's read
     gate (rd_safe) counts 263 lines a frame at 60 Hz and the display's
     224. The comm "terminated" hold is 30 VBLs at 60 Hz (half a second).
  4. **Which 224 lines, by screen** (agfx.c `atari_view60_base / _push /
     _pop / _sis`, agfx.h `V60_*`): SIS screens (IP, hyperspace, starmap,
     the status panel's menus) 0 - the title bar to line 223, where the
     status panel's menu ends (stage 24's shots); conversations 10 - the
     subtitles to the responses' area's last line (the title bar goes);
     orbit and the lander 16 - the scan readouts and lander icons at the
     bottom (the title bar goes); main menu, Super Melee, battles, slides
     8 off each end. Pushed around atari_comm_begin / atari_comm_end
     in comm.c (not inside them: atari_comm_begin starts with an
     atari_comm_end, which popped the view at once), LoadPlanet
     (FreePlanet), Battle, ShowPresentation;
     DoRestart and Melee set the base; DrawSISFrame sets SIS when nothing
     is pushed. At 50 Hz all of it is a no-op (offset 0).
  5. **Setup -> Display** (engine page, after Lander Speed): 50 Hz (240
     lines, default) / 60 Hz (224). At once; saved as
     `config.atari_hz60`. `config.atari_view60 = INT32:n` (0-16) forces one
     offset for every screen (-1, the default: by screen). 60HZ.TST: 60
     Hz for a test run.
  6. **Found on the way: the STE clears the base's low byte** ($FF820D)
     when the high or mid byte is written (Hatari: video.c "On STE/TT,
     reset screen base low register"; the same on the real chip - ST
     compatibility). hw.s wrote low, mid, high: harmless while every base
     was 256-aligned, fatal with a 10-line offset (1600 bytes): the flip
     never latched (the VBL waited for 0x387940, the counter came from
     0x387900) and atari_set_view60 hung at the first conversation. Now
     mid, high, low - mid first because hw_flip's torn-base check (stage
     19) tells a half-written base by its middle byte: with high first a
     half-written base sat 64 KB from the old one, was taken for a carry
     while reading the counter, and one frame in s01 lost its border.
  7. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 40).** David: copy UQM.PRG (only that). In Steem:
  Setup -> Display -> 60 Hz; the picture should keep its bottom border at 60 Hz with 224 lines - the
  title, the main menu, a conversation (Hayes), the IP view with a
  status-panel menu open, an orbit (the scan readouts at the bottom), a
  melee. Then back to 50 Hz. Whoever has a 60 Hz-only display (NTSC TV,
  a scaler that will not take 50 Hz): does it hold the 60 Hz picture
  steady? Real STE with a hard disk: UQM.LOG's "disk:", "border:",
  "bands:" lines, as before. Then: hyperspace (~17 fps), the lander's
  frame, conversation starts, a ship's load, the last battle; known issue
  0d.

## Details: Stage 40

- **The 60 Hz frame, line by line** (Hatari's STE timings, video.c
  Video_InitTimings; lines from the GLUE's counter 0): 0-15 blank; 16-33
  top border; 34-233 the normal display; 234-257 the bottom border (the
  display with it open); 258-259 DE under the blank; 260 VSYNC, the
  counter's reload (cycle 60); 263 lines. 508 cycles a line; DE 52-372
  (50 Hz: 56-376); the line's length is set by the rate at cycle 56.
  The VBL interrupt comes after the reload, as at 50 Hz.
- **Timer B and the bands** count DE lines, so display line numbers are
  the same at both rates (the border's Timer B at 196, no split on
  196-202); a 60 Hz display has 226 DE lines (224 + the 2 under the
  blank), so band entries below 225 never fire - harmless (the VBL stops
  Timer B and arms it again every frame).
- **hw_set_hz** waits up to 50 ms for display lines 40-140 (border_target
  - 199 lines = the display base), else writes anyway.
- **What a 60 Hz frame costs**: a VBL 60 times a second instead of 50
  (the sound fill, the palette, TOS's VBL); the frame is 133,604 cycles
  instead of 160,256. dbench (seeded melee): 36.3 fps at 50 Hz, 36.1 at
  60 Hz, the same state hashes; border slack 334 / 340 bytes.
- **The view offset and the flip**: hw_flip's "write the base now" test
  and the torn check measure from hw_shown + hw_vofs; the VBL's latch test
  compares the counter with flip_armed (base + offset) and gives C
  hw_shown = flip_armed - offset. A new offset takes effect through
  hw_flip (hw_shown): atari_set_view60 waits for a flip in flight first.
  An offset of 8 or 16 lines is 256-aligned (1280 / 2560 bytes), 10 is
  not (1600) - which is how the low-byte clearing showed.
- **Looked at, left**: a seam (rewriting the video counter in Timer B to
  skip 16 lines in the middle of the screen) - every 16-line stretch of
  a UQM screen holds something (the space window is 227 lines high);
  per-screen offsets lose less. Two more lines under the 60 Hz blank
  (above). A 60 Hz frame longer than 263 lines: the GLUE's frame ends
  only at 263 (60) or 313 (50).
- Test hooks (stage 40): 60HZ.TST.
- Tools: `tools/autoplay/prgcmp.sh OLD.PRG NEW.PRG NAME...` - sessions on
  the STE side only (no oracle): OLD and NEW at 50 Hz side by side, NEW
  again with ALT flags (default 60HZ.TST); one line each: NEW's and
  NEW+ALT's game-state dumps against OLD's, NEW's shots against OLD's
  (pixels), the border lines.
- **Checks** (final build, UQM.PRG md5 45807e529ffd122ce80750b31f81d4c7; UQM.PAK, MUSIC.PAK, SURF.PAK
  as stage 36):
  * prgcmp.sh (stage 39's shipped PRG v this one, sessions s01_luna,
    s03_starbase, t_comm, t_hyper, t_setup; run on the build before the
    conversation's push moved to comm.c and the debug logs went - neither
    touches game state or 50 Hz): every session's dumps IDENTICAL to stage
    39's at 50 Hz **and at 60 Hz** (60HZ.TST); shots pixel-identical (t_setup's
    differs: the new Display line); border 0 late, bands 0 late at both
    rates (s03 at 60 Hz: 56769 frames, 1035137 splits). The full 66-session
    sweep against the oracle was not run (5 sessions x 3 runs took the
    time; game logic untouched).
  * s01 on the build with the high byte written first: one border late
    (VBL 1640, counter 39edec in the armed screen, target in the old) -
    with mid first: "flip: 1 base writes split by a frame's end (counter
    set right)", 0 late.
  * dbench, the base scenario (this PRG): 36.4 fps at 50 Hz, 36.1 at 60 Hz, 14
    e5a1c0da / 14 d3f27555 / 14 d56ac72e both (stage 39: 36.4, the same).
  * Hatari trace (video_sync, ~34000 frames at 60 Hz): 50 Hz at line 233
    cycle 464, 60 Hz at line 234 cycle 20, every frame but two at start-up
    (late, as the 50 Hz path's two in the same place).
  * Shots (Hatari, display): the main menu at 60 Hz = the 50 Hz picture 8
    lines down (rows 0-223 equal but the comet's and the three lines the
    border's Timer B keeps free); Hayes at 60 Hz from line 10, bands 0
    late (the alien window's colours differ between runs - the starbase's
    low-power flicker, an animated palette); a melee at 60 Hz.
