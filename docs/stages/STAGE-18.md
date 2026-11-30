# Stage 18

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 18 (13 Nov 2026): menus and conversations faster, the
  oscilloscope with speech, a band-table race fixed, a won battle.**
  1. **Shipyard / outfit / text entry** (agfx.c `draw_additive`): the
     flash's highlights are additive draws, and they went pixel by pixel
     through get_any / put_any (~3500 cycles a pixel: the shipyard's cursor
     1.9 s a flash frame). Now planar onto planar: the result pen depends
     only on the (source pen, target pen) pair (and the row's colours under
     a picture palette), so it is worked out once per pair (`add_pair`),
     16 pixels at a time where the groups line up (plane logic finds every
     pixel of the group with the first pixel's pair). Same pixels
     (`NOADDF.TST`: the old way, compared by screenshot). The hangar's
     power lines (a 207 x 96 overlay, 969 pixels, recoloured 15 times a
     second: each step a c2p of the whole frame) are plotted from a pixel
     list grouped by palette index (`sparse_stamp`, amisc.s `asparse`;
     `NOSPARSE.TST`). s03: DoModifyShips 31.2 -> 1.9 s, DoShipyard 15.6 ->
     4.8, DoInstallModule 5.8 -> 1.3, DoTextEntry 2.7 -> 0.2, DoOutfit
     (s06) 15.3 -> 7.9, DoPickBattleShip about halved.
  2. **Conversations**: a colormap step rebuilt 27 bands x 16 colours and
     pushed them to the hardware table even when no STE colour changed (a
     transform's small steps mostly don't): now one table of STE words per
     map step (256 words, not 432 conversions), the band words kept
     (`cb.w`, checked against the colours under `CBLOG.TST`: 0 bad), and
     no push when nothing moved. The track player's clock used 64-bit
     divides (~16000 cycles, several a frame): 32-bit now, same results
     (840 / 1000 = 21 / 25). Talk frames -9 to -13 % (s01 DoTalkSegue
     360.8 -> 313.1 s, s03 982 -> 881 s).
  3. **The oscilloscope shows speech** (it was flat): `asnd_spk_scope`
     takes the next samples from the speech ring, `GraphForegroundStream`
     scales them with the PC's AGC (byte -> row table per scale), and the
     trace is drawn straight onto the screen over a kept copy of the blank
     scope (agfx.c `atari_scope_*`, amisc.s `ascope`: one vertical run a
     column; only the rows the old and new trace cover are touched). ~84k
     cycles an update; the PC's way (offscreen frame, 60 DrawLines, a
     stamp through the CPU while the bands show) was ~880k. Same picture
     as that way (`NOSCOPE.TST`), eval/stage18_scope.png. Without speech
     the scope stays blank (the PC would show the music's wave).
  4. **A race in the comm band tables** (agfx.c `hwb_push`): it picked a
     free table of three by reading the active one, then the pending one;
     a VBL between the reads (pending -> active) made the table just gone
     live look free, and it was rewritten while the raster code walked it.
     Seen once in s03 (deterministic in that build): Timer B at line ~21
     taken for the border - "1 with a target in another screen". Pending
     is read first now; "comm bands: N tables written while on display"
     in UQM.LOG if it ever happens (0).
  5. **Hyperspace**: the radar's universe -> radar arithmetic,
     SetRelFrameIndex's modulo and the arena erase's offset modulo by
     68000 divides (`atari/amath.h`: divs.w / divu.w where the quotient
     provably fits; libgcc's were ~600-1050 cycles). s04 DoBattle 97.5 ->
     91.0 s, s06 193.4 -> 181.6 s. (~52k cycles of a hyperspace frame
     under autoplay is the autoplay display-list check, not the game.)
  6. **s09_salvage**: from s03's save: buy a second Earthling Cruiser at
     the shipyard, hyperspace, a Slylandro probe -> Attack -> the cruiser
     flown by `fight` **wins** -> salvage (RU 382 -> 932). The first
     session with a ship bought and a battle won.
  7. **A rare frame without the bottom border, not found yet.**
     (**Found and fixed in stage 19**: a video base write split by the
     frame's end, see "Stage 19". The VBL was not late; the counter
     held a mix of two addresses.) Seen
     twice, in two builds, each time once in a whole session and gone
     after the next unrelated change (timing-dependent): an intermediate
     build's s08 (VBL 8034) and the near-final build's s02 Super Melee
     (frame 8261, DoBattle, VBL 24218). Both times the same signature:
     the border handler ran with the video counter at **line ~78.75 of
     the middle of three screen buffers**, `border_target` still on the
     buffer before it and a flip armed to the one after. That fits a VBL
     entered ~120 lines late (its "latched?" test then fails, the target
     stays old, Timer B is armed 120 lines late and fires at line ~78 of
     the next frame) - but the blitter runs in shared-bus mode and the
     VBL's own work is bounded, so what would hold it off ~61k cycles is
     unknown. Now measured: every VBL reads the counter at entry
     ("vbl: latest N bytes into the display ... N VBLs 8+ lines late" at
     exit; 0 in every final run), and UQM.LOG names the autoplay frame and
     screen of any frame without the border ("border: late at frame N
     (DoX, VBL N)") with the last late frame's counters. If it shows on
     Steem / hardware: one frame, bottom 40 lines black (no switch is
     made, so never a wrong picture).
     `tools/autoplay/allcheck.sh PRG OUT` runs s01-s08 (+ `EXTRA=`)
     on the oracle (cached in /tmp/ap_o) and the STE and compares. Also
     fixed: a forced rebuild (`FORCE=1 ./build.sh`) failed in restart.c
     (atari.h used RECT before gfxlib.h).
  **s01-s09 IDENTICAL on the STE and the oracle** on the final build
  (s03's save byte-identical; every run: 0 late, 0 with a target in
  another screen, 0 VBLs late, 0 band tables written while on display);
  dbench state hashes as stage 14-17 (14 e5a1c0da, 14 d3f27555,
  14 d56ac72e), 36.4 fps (13809 ticks; stage 17 13814).

## Details: Stage 18 (shipyard, comm colour steps, the scope, the band race)
- **Time profile (autoplay, vtime)**, stage 17 -> 18, seconds of machine
  time for the same frames (from the same save, same sessions):
  | session | screen | frames | stage 17 | stage 18 |
  |---|---|---|---|---|
  | s03 | DoModifyShips (shipyard) | 32 | 31.2 s | 1.9 s |
  | s03 | DoShipyard | 26 | 15.6 s | 4.8 s |
  | s03 | DoInstallModule | 8 | 5.8 s | 1.3 s |
  | s03 | DoTextEntry | 2 | 2.7 s | 0.2 s |
  | s06 | DoOutfit | 112 | 15.3 s | 7.9 s |
  | s01 | DoTalkSegue | 9052 | 360.8 s | 313.1 s |
  | s03 | DoTalkSegue | 38865 | 982.3 s | 881.4 s |
  | s04 | DoBattle (hyperspace) | 1217 | 97.5 s | 91.0 s |
  | s06 | DoBattle (hyperspace) | 2587 | 193.4 s | 181.6 s |
  | s01 | DoPlanetSide (lander) | 678 | 64.2 s | 64.6 s |
  A real-time Hatari profile of a talk with speech (100 frames): the scope
  880k -> 84k cycles an update (32 a second).
- **draw_additive** fast path: only when source and target are planar and
  the source has no pen key; the general loop is kept for the rest. The
  pair memo is reset when the row's palette changes (picture bands). A
  pair whose result is the target's own pen writes nothing (unless the
  target has a mask to add to). `add_pair` is the one place the colour
  sum is made.
- **sparse_stamp**: an IDX image of >= 4096 pixels, at most 2048 opaque
  and at most 1/8 of it, coming back under a newer colormap version than
  its planar cache: listed once for its screen place (group byte offset,
  bit) per palette index, drawn with `asparse` (16 code paths, one per
  pen). Only unclipped, on the 20-group main screen without a mask.
  Small images are marked "never" at the first look; the test is inline
  in atari_stamp (as a call it cost the lander ~1 %).
- **Band words** (`cb.w`): cb_colours makes the STE words while it makes
  the colours; hwb_push takes them when the fade is 255. `cb.hwsame`:
  the last step changed no STE word -> no push (cb_planar and
  atari_comm_recolour).
- **The scope** (oscill.c under __ATARI__, agfx.c, asound.c,
  asnd_dma.c): InitOscilloscope resets the "blank on screen" state for
  each comm screen; the first update with data draws the blank by the
  normal stamp, `FlushGraphics`, and keeps it (`atari_scope_capture`:
  the rectangle's 16-pixel groups, the pen at the picture's middle = the
  PC's line colour). An update first checks the rows the last trace
  covered against what it left there: different = drawn again under us,
  so the screen now is the blank (kept again). Speech samples: the ring
  bytes the VBL mixes next (a frame or two ahead of the DAC), every
  rate/11025-th (1 at 12517 and 6258 Hz). Under autoplay's virtual time
  there is no speech, so the sessions don't cover it; tested in real time
  with `SPEECH=1` (strun.sh links game/SPEECH into the run's folder) and
  the URQUAN pack (tools/mkspeech.py --only urquan).
- **amath.h**: `atari_divs16 (n, d)` (|n / d| < 32768) and
  `atari_umod16 (n, d)` (n / d < 65536) - only where the operands are
  bounded; an overflowing divs/divu leaves the register unchanged, so a
  wrong bound gives wrong numbers silently.
- **Test hooks (stage 18)**: NOADDF.TST (additive draws pixel by pixel),
  NOSPARSE.TST (colour-cycled overlays by c2p + blit), NOSCOPE.TST (the
  PC's scope drawing). CBLOG.TST also checks the kept band words.
- Session runs: s01-s09 on the final build v the oracle - see the status
  entry. The oracle needed no change (all stage-18 code is __ATARI__ or
  platform files; autoplay.c's border line is __ATARI__ and goes to
  UQM.LOG only).
