# Stage 77

## Status entry

- **Stage 77 (20 Dec 2026): more of gcc's code and the module mixer in
  assembler, conversations and beyond.** David: "I have a deep suspicion
  that the GCC output is creating a less than optimal result for
  conversation connected and other code, hit that area hard to see what
  gains can be had from doing areas in assembler directly. The more we
  squeeze out, the more CPU time is free for more important user-facing
  problems."

  **Where the time went first** (Hatari, 8 MHz, stage 76's PRG): a
  conversation with Music = Modules was cb_split 27 % (the band splits'
  line-early wait: stage 70's real-STE margin, not touched), the module
  mixer 32 %, cb_nxt 4.4 %, TOS's own interrupts 2.8 %. **Super Melee with
  Modules: 35.7 -> 25.6 fps against the Pack, slowest second 18.9 fps** -
  the mixer was the biggest cost in the game whenever Modules was chosen.
  A simulation of every tune in MODULES.PAK (tools/modref.py's replay,
  3000 ticks each) found 86 % of the voice-samples played at their
  instrument's own volume. The setup menu's page builds (~1 s) were 54 %
  one c2p call; a module's start (the IP or hyperspace tune) added ~0.8 s
  to an entry.

  **What changed:**
  1. **The module mixer's scaled copies** (amod.s): mod_init makes, per
     sample, a copy through the volume row of the sample's own volume
     (SMP_PRE); a voice at that volume mixes it with no table look-up.
     am_chunk lists those voices first, so they pair: **two scaled voices
     52 cycles a sample (were 80)**, scaled + table voice 66, a scaled one
     alone 26 (am_pvoice). The same bytes as the table's, so the output is
     byte for byte stage 76's: tools/modtest on **all 63 tunes of
     MODULES.PAK with their gains: 63 identical**, mean mixer CPU **19.2 ->
     14.8 %** (battle 22.6 -> 16.2 %, Kohr-Ah 23.8 -> 17.1 %); half rate,
     a gain and NOPRE also identical. Memory: empty samples no longer get
     their own 2.6 KB pad (one shared zero pad), and the C side sizes the
     region from the file's header (amod_size) - the battle tune's region
     ~120 -> 69 KB with the copies; the copies only while the heap's
     largest block keeps 64 KB beyond them (else the table way, UQM.LOG
     says which). NOMODPRE.TST: never.
  2. **A module's start** (amod.s): the volume table's rows made when first
     wanted (am_vneed; a song uses a handful of the 65 - all 65 at each
     song's start were ~0.15 s), the samples copied by longs (mod_copy),
     the pads by a forward copy of the loop or by long clears (mod_pad),
     the 6 kHz duplication 8 at a time. With the copies' making included,
     **an IP entry with Modules 2.43 -> 2.01 s, a hyperspace entry 1.83 ->
     1.41 s** (rt_hyper).
  3. **Lean interrupts everywhere** (amain.c, agfx.c): stage 3's hw_lean -
     TOS's Timer C work skipped (only $4ba ticks) and its VBL routine every
     8th frame (the floppy polling with delay loops, key repeat,
     etv_timer, Dosound: none used by the game) - from the start, not only
     in the arena. ~2.9 % of a conversation, every screen outside battle.
     NOLEANALL.TST: the arena only (stage 76); NOLEAN.TST: never.
  4. **cb_nxt inline in cb_split's on-time path** (hw.s), the frame's
     handler (cb_split / cb_split2) and the anchor's line limit set once at
     the VBL (cb_vec, cb_alim): ~90 cycles a split after the colours' write
     (no deadline there since stage 70; nothing before the write changed).
     cb_nxt + cb_split 31.2 -> 29.1 % of a conversation, 0 late splits.
  5. **c2p_row_op's one-index groups** (astamp.s): 16 pixels of one index
     (backgrounds) go straight from the index's plane bits (three long
     compares and a table, ~200 cycles, were ~750). **Setup menu page
     builds 1004 -> 664 and 848 -> 609 ticks** (840 = 1 s); every opaque
     conversion gains (loads, starbase, planets). Shots identical.
     NOC2PUNI.TST: never.
  6. **The speech oscilloscope** (asound.c GraphForegroundStream): its
     row table without 256 divides (quotient and remainder stepped - the
     same row, checked on the host for every scale 1..70000 and 11
     heights), the samples' loop in inline asm (~120 -> ~40 cycles a
     sample); **the speech slider** (atrack.c track_pos) carries its ms
     count (one divu, not three 32-bit divides).
  7. **Polls and clocks** (gcc's prologues): asnd_poll's "nothing to do"
     case for a module before any register save (asnd_poll_full the rest),
     NativeGetTimeCounter's same-tick path without a call (reads $4ba),
     GetFadeAmount without its lock when no fade is pending.
  8. **cb_scan** (agfx.c, a conversation's start: the panel's pens band by
     band): a group the same as on the row above takes its pens again (two
     compares); CBLOG.TST's per-pixel check: "same". A conversation's start
     (Hayes) **10.88M -> 10.40M cycles** (with TOS's share).

  **Results** (Hatari, 8 MHz, real clock, stage 76 -> 77 on the same
  scripts):
  - Conversations (st_cmd, DoTalkSegue): **Pack 32.6 -> 30.9 ms**,
    **Modules 60.4 -> 46.3 ms** (the mixer 38 -> 28 % of the CPU while a
    module plays), **Mod 6 kHz 45.4 -> 38.7 ms** (26 -> 20 %), **with
    speech (Pack) 45.7 -> 39.6 ms**.
  - Super Melee (dbench): Pack 35.8 fps (unchanged), **Modules 25.6 ->
    29.0 fps** (slowest second 18.9 -> 21.9), **Mod 6 kHz 29.2 -> 31.1**
    (slowest second 22.8 -> 24.7).
  - Hyperspace with Modules 43.8 -> 42.1 ms a frame (Pack 41.5: the
    hyperspace pace); entries as in 2.
  - Setup menu page builds -34 % / -28 %.

### How it works
- amod.s: SMP_PRE (SMP_SIZE 24); mod_init: .ne (a sample's copy: mod_copy,
  mod_pad), .pre (the scaled copy: am_vneed, mod_scale, mod_pad), the shared
  zero pad (mod_zpad); amod_size (C: the region's size from the header);
  am_vset / am_vneed (rows on demand, am_vrowok, amod_g7); am_chunk: one
  pass, scaled voices to am_vl, the rest to am_vr then appended, am_vnp
  (scaled ones still listed), am_pk (am_pair's kind 0 / 1 / 2: AP_BLK /
  AM_BLK / AQ_BLK loops, sizes asserted at assembly time by ifne / fail);
  am_pvoice; amod_mixh's duplication 8 at a time.
- asnd_dma.c mod_start: the file read first, amod_size raw / with copies,
  atari_heap_free's largest block >= copies + 64 KB, am_nopre; UQM.LOG
  "sound: module N: region K KB (with the scaled copies | no scaled
  copies)" (first three). asnd_poll / asnd_poll_full.
- hw.s: cb_nxt (cb_vec), cb_split's .nch inline, .tp1 (cb_vec, cb_alim).
- amain.c: atari_lean_all (hw_lean from hw_init), c2p_nouni; agfx.c
  arena end: hw_lean = atari_lean_all.
- astamp.s: c2p_row_op .ug / .um (even source only), c2p_rep, c2p_nouni.
- asound.c, atrack.c, atime.c (new_tick), cmap.c (GetFadeAmount).
- agfx.c cb_scan: mlast / macc.

### Test hooks (stage 77)
- NOMODPRE.TST: no scaled copies (the table for every voice).
- NOLEANALL.TST: lean interrupts in the arena only (stage 76).
- NOC2PUNI.TST: c2p_row_op without its one-index groups.

### Tools (stage 77)
- tools/modtest/run.sh: env NOPRE=1 (modtest.s -DNOPRE: am_nopre set).

### Checks
- tools/autoplay/prgcmp.sh (virtual clock, stage 76's PRG against stage
  77's, ALT=-), the build with items 1-5, 7 (part), 8 and the lazy rows:
  **21 sessions IDENTICAL, 103 shots identical** - s01, s02, s03 (11), s04
  (3), s05, s06, s07, s08 (2), s09, s10 (5), s13 (9), s14 (2), s15 (4),
  t_comm (9), t_races (6), t_menus (6), t_intro (4), t_lander (13), t_ip
  (3), t_hyper (9), t_sell; **the final PRG** (with items 6, 7, the pads,
  frame.c as stage 76's) again: s01, s02, s03, s04, s13, s15, t_comm,
  t_races, t_menus, t_intro, t_lander, t_ip, t_hyper, t_sell - 14
  IDENTICAL, 83 shots identical.
- tools/modtest: 63 of 63 MODULES.PAK tunes byte for byte (12 s each, their
  gains); battle, Kohr-Ah, Druuge, Commander 30 s; HALF=1, GAIN=300, NOPRE=1
  identical.
- dbench: the battle state at 300/500/700 the same in every run (Pack,
  MODS, MODS6).
- st_cmd 0 late band splits (237k splits); CBLOG.TST "scan check same".
- Setup menu shots (menutime.sh) identical to stage 76's.
- SUBCHK.TST st_cmd: 1 bad check "between steps" in the Commander's talk
  (4 of 44 text pixels at 25-26, 187-196) - **stage 76's PRG gives the
  same one here** (STAGE-76 had 0 in its run: the real clock's timing);
  not from this stage, left for later (see Next).

### Found on the way
- **gcc's noinline is not free**: star_fast / star_slow (frame.c) made
  noinline to give them their own registers cost the Pack melee 0.3 % and
  gained nothing in atari_stars_draw's self time - reverted. -O3 on the
  battle's hot C files: -0.7 % frame time for 7 KB of code - not taken.
- **A module's start was ~0.8 s** of an entry with Modules (the volume
  table 0.15 s, the pads' byte loops, priming the ring 0.5 s of sound):
  now ~0.4 s with the scaled copies made.
- **The setup menu's page backgrounds** are 56-73 % one-colour 16-pixel
  groups (setupmenu-000..003.png).
- Speech in a conversation (Pack): the oscilloscope ~12 % of the CPU at
  stage 76 (GraphForegroundStream's divides and loop, atari_scope_fast,
  ascope's sc_*), the speech mix ~6 %.
- strun.sh runs **game/UQM.PRG** unless PRG= is given (profcomm.sh passes
  port/dist's): a measuring run without PRG= measures the stage tar's PRG.
- Hatari breakpoints need a skip count of 2 or more (":1" is refused:
  profcomm.sh's NOFF must be >= 2).

### Looked at, left
- cb_split's line-early wait (~512 cycles a split, ~8 % of a conversation):
  stage 70's margin for real STEs - not without hardware tests.
- The mixer's floor: a scaled voice is 14 (fetch) + 8 (step) cycles a
  sample; three scaled voices in one pass need 10 data registers (two
  more than the 68000 has).
- Voices at volume 0: 1.3 % of the voice-samples - not worth a path.
- c2p by pixel pairs (pen tables): ~45 cycles a pixel, no better.
- The setup menu's text (atext, atari_text_char, _text_blt, TextRect):
  ~70 % of a partial redraw (~150 ticks a key press) - stage 23/24/36/48's
  path, a restructuring.
- star_fast (2.7 % of a melee frame, gcc's long arithmetic) and
  CalculateGravity (1.8 %): asm candidates, ~1-2 % each.

## Next
- David / DharkStar: Modules is now ~25 % cheaper (melee 29 fps, slowest
  second 22; Mod 6 kHz above 24), conversations smoother in every music
  mode and with speech, setup pages a third quicker, IP / hyperspace
  entries with Modules ~0.4 s shorter. Everything should look and sound
  exactly as before.
- If anything sounds or looks different: NOMODPRE.TST (the mixer's table
  way), NOLEANALL.TST (TOS's interrupts outside battle), NOC2PUNI.TST.
- The SUBCHK "between steps" check in the Commander's talk (stage 76 too).
- More: star_fast / CalculateGravity in asm; the setup text path; the
  scaled copies made lazily (a module's start); the speech scope's
  scope_rows / memcmp.
