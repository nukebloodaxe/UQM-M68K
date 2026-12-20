# Stage 76

## Status entry

- **Stage 76 (20 Dec 2026): the conversation screen's code in assembler.**
  David: "I have a deep suspicion that the GCC output is creating a less
  than optimal result for conversation screen connected code, hit that
  area hard to see what gains can be had from doing areas in assembler
  directly."

  **Where a conversation frame went** (Hatari, 8 MHz, st_cmd: the probe's
  talk and the Commander's, 600 DoTalkSegue frames after the 200th,
  tools/profcomm.sh, STILLAP.TST so the input path is as in real play):
  211k cycles of work a frame, of which 48k waiting for the next frame;
  the band splits' interrupts on top (~31 % of the CPU, the stage 70
  line-early wait - not touched). The biggest piece was gcc's: stage 20 /
  75's subtitle composition copied the frame's screen groups into a
  scratch copy and back with a C loop (10 cycles a byte, a `mulsw` a row):
  **44k cycles a frame in two copy loops**. Then ablit_mask (the alien's
  frames, 39k), libgcc's divides (`__divdi3` 6.6k a call for the speech
  slider, `__umodsi3` ~1.3k, the clock's `__udivsi3`), the subtitle's
  re-stamp after every step that went over the text (~30k each).

  **What changed:**
  1. **The frame under the text by a mask** (agfx.c ovl_compose, ablit.s
     `ablit_maskx`): when a frame meets the subtitle, the text is already
     on the screen - so the frame goes straight onto the screen through
     its own mask less the text's pixels. Every group is written once, the
     text's pixels are never touched (on screen at any moment: the old
     frame or the new one, and the text) - what the scratch way showed,
     without the scratch copy and its two copies. The text's mask is the
     subtitle cache's own (it sits on a group boundary and the frame lies
     inside the columns its stamp reached: the usual case), else one made
     once a text (`ovl_tmask`: the rows and columns where that text's
     first stamp landed - comm.c bumps `atari_ovl_gen` when new text goes
     into the cache, atari_stamp notes the stamp's clipped rectangle). The
     frame's rows outside the text's rows go straight on. An unaligned
     frame, or a text whose stamp was not seen, takes the scratch way.
  2. **The scratch way** (now the fallback): only the rows that meet the
     subtitle are composed (the rest go straight on); the copies are
     `acopy_grp` (ablit.s: a jump into 40 unrolled long moves, 5 cycles a
     byte); an opaque frame's copy in is its edge groups only. Also closes
     a stage 75 gap: a frame more than 112 rows high (OVL_H) was drawn
     straight over the text (st_cmd with SUBCHK.TST, the stage 75 build:
     2 checks "after the frames" bad; now 0).
  3. **No re-stamp of an untouched text** (comm.c UpdateAnimations): after
     a step in which every frame that met the text came by the mask or the
     scratch copy (`atari_overlay_clean`: none drawn plainly over it) and
     the same text is still up, the text is not stamped again (it was
     ~30k cycles each time). Any other draw onto the screen during the
     step (agfx.c OVL_TOUCH: a rectangle, line, image, glyph, a stamp
     fill, the sparse colour-cycle way) counts as plain - the text is
     stamped again, as before.
  4. **ablit_mask's aligned loops** (the alien's frames: cached at their
     screen alignment): masked - the first and last groups (edge masks)
     apart, the middle ones in their own loop, a run of transparent groups
     scanned by `dbne` at 18 cycles a group (was ~60), a part group by
     d ^= (d ^ s) & m; opaque - the middle groups by a jump into unrolled
     long moves. 18.6k -> 14.9k cycles a call (st_cmd).
  5. **gcc's helpers program-wide** (`port/src/atari/alibgcc.s`, linked
     ahead of libgcc): `__mulsi3` with one mulu when both high words are
     0 (two when one is; libgcc: three), `__udivsi3` with one divu for a
     dividend under 2^16 and a large divisor's shift found 8/4/2/1 bits at
     a time (libgcc: one bit a round), `__umodsi3` / `__modsi3` with the
     remainder straight from the divu (libgcc: a divide call, a `__mulsi3`
     call and a subtract - ~1270 cycles for a small divisor, here ~300),
     `__divsi3` without the nested call. **The same results as libgcc's
     for every input**: tools/divtest (on the STE, libgcc's own against
     these, renamed): 2 001 936 cases, 0 different (a copy with one shift
     step removed: 27 874 of 51 936 different - the test bites). Every
     part of the game takes them (battle logic, the orbit, the lander...).
  6. **The clock** (atime.c NativeGetTimeCounter): a new tick carried on
     from the last answer and its remainder (a mulu and a divu) instead of
     `__udivsi3`; a long gap (or the clock's start) the full divide.
  7. **The speech slider** (atrack.c GetTrackPosition): width x position
     in 32 bits while it fits (a width under 512, a position under 2^22
     units: 83 minutes), the answer kept while the position stands (the
     64-bit divide was ~6600 cycles every animation step); `advance` keeps
     the current chunk's end (units' divide at every look).
  8. **The module mixer in pairs** (amod.s am_chunk / `am_pair`): the
     playing voices listed, then mixed two at a time - both summed in a
     register, one store a sample (80 cycles a sample for two voices; one
     at a time 40 for the first and 48 for each other). The bytes add
     modulo 256: the output is byte for byte the same (tools/modtest
     AMODDIR=the stage 75 amod.s: OUT.wav identical for the Ur-Quan and
     Commander tunes, 12517 Hz and 6 kHz). Mixer alone: Ur-Quan 32.0 ->
     30.1 % of the CPU, Commander 20.2 -> 19.4 % (voices often rest, so
     fewer pairs than voices).
  9. **A whole masked canvas in one pen** (blit_core's first case: font
     backings) by `afill_cvm` (ablit.s).

  **Results** (Hatari, 8 MHz, st_cmd's 151 s of the two talks, DoTalkSegue
  on the real clock; stage 75 -> 76):
  - Music Pack (default): **40.9 -> 32.6 ms a frame** (3506 -> 4435
    frames: the conversation now runs at its animation's pace with time to
    spare - a frame's work 211k -> 147k cycles, waiting 48k -> 72k).
  - Music Modules: **89.2 -> 60.4 ms a frame** (1353 -> 2237 frames;
    frames over 200 ms 137 -> 54).
  - Mod 6 kHz: **69.4 -> 45.4 ms a frame** (2000 -> 3078; 45 -> 37 long).
  - Interplanetary flight unchanged (33.4 ms); a conversation's start
    (Hayes, t_comm, virtual clock) 11.10M -> 10.87M cycles (loading and
    malloc dominate there - see "Looked at").

### How it works
- agfx.c: `ovl_compose` (the mask way, then the scratch way), `ovl_tmask`,
  `atari_ovl_gen`, `atari_ovl_nm` (counted: UQM.LOG "comm: N stamps
  composed with the subtitle (M of them under it by its mask), K drawn
  without"), `atari_overlay_clean`, atari_stamp's ovl_v* (the first stamp
  of a text: its clipped rectangle), blit_core -> afill_cvm.
- comm.c: add_text bumps atari_ovl_gen after ClearDrawable of the cache;
  UpdateAnimations skips the re-stamp when atari_overlay_clean ().
- ablit.s: `acopy_grp`, `ablit_maskx`, `afill_cvm`, ablit_mask's aligned
  loops (AMP / AMG macros; the stage 75 ones kept as `.oaligned` for
  NOALBLIT.TST and an opaque middle of more than 20 groups).
- alibgcc.s (new, port/build.sh links it after amod.o).
- amod.s: am_chunk lists the playing voices (am_vl), `am_pair`, `am_wb`
  (a voice's state after a chunk, as am_voice's).
- atime.c, atrack.c: items 6 and 7.

### Test hooks (stage 76)
- NOSUBMSK.TST: the scratch way only (no mask way).
- NOSUBROW.TST: the scratch way composes the frame's every row, all its
  groups copied in (stage 75's).
- NOSUBSKP.TST: the text stamped again after every step that went over
  it (as before).
- NOALBLIT.TST: ablit_mask's stage 75 aligned loops.
- NOMODPR.TST: the module voices mixed one at a time.
- NOFILCVM.TST: blit_core's C loop for a whole masked canvas.

### Tools (stage 76)
- tools/profcomm.sh OUT [SKIP [N]]: N conversation frames (DoTalkSegue)
  after SKIP of an autoplay script (SCRIPT, default st_cmd) profiled in
  Hatari - OUT/prof.sum per function; CALLERS=1 for the call tree
  (tools/profcalls.py OUT/run/hatari.log N 60 /tmp/uqm.sym); a span
  between two points: BPON=f (its SKIP-th call) BPOFF=g (its NOFF-th call
  after that), e.g. BPON=InitCommunication BPOFF=DoTalkSegue NOFF=3.
- tools/divtest/run.sh [N]: alibgcc.s against libgcc on the STE.
- tools/blittest/run.sh [N]: ablit_mask's aligned loops against the stage
  75 ones, acopy_grp / ablit_maskx / afill_cvm against C references.
- tools/modtest/run.sh: env AMODDIR (another folder with amod.s and
  amod_tab.i) - compare OUT.wav with the last stage's mixer.

### SUBCHK.TST (stage 75's check) made exact
- The snapshot of the text's pixels now takes only those inside the
  rectangle where the text's stamp landed (ovl_v*): the cache holds glyph
  parts the stamp's clip leaves off the screen (below the last baseline +
  6, ste_band_clip), and where such a pixel's screen pen happened to equal
  the cache's it was noted and then "changed" by a frame - a text pixel
  that was never shown. (The scratch way also painted these in wherever a
  frame passed, so stage 75 counted them whole.)

### Found on the way
- **Hatari's "profile callers" exclusive cycles include the interrupts
  that came inside a function** (cb_split's ~30 % of the CPU in a
  conversation): blit_core showed 407k "exclusive" at a conversation
  start, 24k in the flat profile. For exclusive costs use the flat profile
  (profsum.py / the address list); the callers table for call counts and
  inclusive costs.
- Under autoplay UpdateInputState never takes stage 53's quiet-frame
  shortcut (autoplay_on: q = 0): its ~30k cycles a frame in a profile are
  autoplay's, not a player's (STILLAP.TST takes the still-frame one).
- st_cmd's DUMPS differ from stage 75's in their frame numbers only (more
  conversation frames in the same time); under the virtual clock
  (prgcmp.sh) every session is identical.

### Looked at, left
- cb_split's line-early wait (~27 % of the CPU in a conversation, ~450
  cycles a split): stage 70's margin for real STEs (DharkStar's streaks).
  Not touched without hardware tests.
- cb_nxt (~4 %): each split's next target, colours and vector made from
  the table again; could be made once per table.
- The mixer (~30 % with modules, 40 cycles a voice and sample): the volume
  table lookup and the fetch are the floor of this design.
- A conversation's start: cb_scan (~0.74M, the panel's pens band by band:
  bounded by its plane tests either way), malloc's walk (~0.8M; its
  choices are kept byte for byte on purpose), the frames' loading.
- The input pulse loop (~8k a frame with a key held): already fair code.

## Checks
- Toolchain: stage 75's source rebuilt here = the shipped stage 75 PRG but
  for the build time string.
- prgcmp.sh (virtual clock, stage 75's PRG against stage 76's, ALT=-):
  21 sessions IDENTICAL, dumps and shots - s01 (4 shots), s02, s03 (11),
  s04 (3), s05, s06, s07, s08 (2), s09, s10 (5), s13 (9), s14 (2), s15
  (4), t_comm (9, in the probe's and Hayes' talks), t_races (6), t_menus
  (6), t_intro (4), t_lander (13), t_ip (3), t_hyper (9), t_sell; the
  final PRG (with OVL_TOUCH, the 8.3 names, the exact snapshot) again for
  s01, s02, s03, s05, s13, s14, s15, t_comm, t_sell: IDENTICAL.
- SUBCHK.TST: st_cmd 0 bad (stage 75's PRG here: 2 bad after the frames);
  t_comm's probe talk 1677 + 1665 checks, 0 bad (stage 75: the same
  counts, 0 bad).
- tools/divtest 2 001 936 cases 0 bad (the final source again: 501 936);
  tools/blittest 150 000 (aligned loops) + 40 000 (ablit_maskx) + 30 000
  (afill_cvm) cases 0 bad (the final source, all of them: 60 000);
  tools/modtest OUT.wav identical (4 cases).
- Steem SSE 4.2.1 (tools/steemrun.sh, st_cmd's probe talk, SUBCHK.TST):
  stage 76 22 + 11 checks 0 bad, all 25 stamps under the text by its
  mask; NOSUBMSK.TST (the scratch way) 0 bad; stage 75's PRG 0 bad.
  (Before the snapshot was made exact, stage 76 showed 2 of 5 checks
  "after the frames" bad there - pixels outside the stamp's rectangle,
  see "SUBCHK.TST made exact".)
- st_cmd's DUMPS (real clock) as stage 75's but for frame numbers;
  interplanetary flight 33.4 ms a frame both.

## Next
- David / DharkStar: conversations should look the same and run smoother,
  most of all with Music = Modules / Mod 6 kHz (setup's Audio page);
  UQM.LOG "comm: N stamps composed with the subtitle (M of them under it
  by its mask)" - M near N.
- If the alien's frames or the subtitle ever look wrong: NOSUBMSK.TST
  (the scratch way), NOSUBSKP.TST, NOALBLIT.TST, NOMODPR.TST narrow it
  down.
- More: cb_nxt once per table; a conversation's start (malloc for the
  frames in one block, cb_scan); the module mixer's volume step.
