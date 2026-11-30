# Stage 21

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 21 (15 Nov 2026): the main menu fast again; the waits a player
  sees - conversations, solar-system views, star-system entry, orbit.**
  1. **The main menu crawled** (~2 frames a second, the cursor seconds
     behind - David, Steem): the flash overlays (newgame-001..005, small
     RGB pictures = IDX canvases) went through draw_additive's per-pixel
     loop - get_any, then disp_nearest's 16-pen search under the menu's
     picture bands: ~5000 cycles a pixel, ~1.5 s for each of the flash's 8
     cached frames, all made again after every cursor move. Now an
     indexed-source fast path (agfx.c): the result pen depends only on
     (source index, target pen, the row's colours), memoised per palette
     run of rows. Real-time shots: the highlight moves at the press
     (eval/stage21_menu.png: top stage 20, bottom stage 21).
  2. **Conversation start-up** (Hayes, InitCommunication -> first talk
     frame, Hatari profile): 4.92 -> ~4.1 s of machine time. cb_scan by
     plane logic (0.42 s -> ~0.02), cb_planar's used-index scan in
     assembler (amisc.s `amark`) and pens built only for the indices a
     band's rows use, the phrase and time-stamp files parsed from memory
     (getstr.c `cv_gets`, fgets semantics; STROLD.TST = old), AIMG index
     arrays no longer zero-filled before the decoder fills them. s01:
     DoCommunication's long frames 7.06 -> 6.03 s, page starts 11.3 ->
     9.7 s (longest 1.7 -> 1.3 s). t_comm's 9 shots pixel-identical.
  3. **Solar-system view changes** (entering / leaving a planet's
     system): 1.65-2.07 s -> 1.0-1.2 s. The orbit ellipses (DrawOval:
     ~146 ms each) drew every point through DrawBatch + a 1 x 1
     TFB_DrawCanvas_Rect: now off-screen points are plotted directly
     (agfx.c `atari_canvas_point`, NOCPOINT.TST = old) and DrawOval hands
     its points straight to TFB_Prim_Point when the target is not the
     screen. New session `tools/autoplay/t_ip.txt` (3 shots): identical.
  4. **Entering a star system** 5.77 -> 5.04 s: mkpack bundles the
     lander's and the solar system's animations too (`BUNDLE_DIRS`:
     base/lander/, base/nav/; 346 bundles) - ~330 single-file reads.
     **The tar's UQM.PAK is rebuilt** (an older pack still works).
  5. **Orbit entry: the light map 6.15 -> 4.86 s** (Luna; orbit set-up
     14.05 -> 12.76 s), bit-exact (host lmcheck 3000 maps at heights 71,
     72, 75; LMCHK.TST "same"). The blocks come from per-column state
     that slides down the map (see "Stage 21"), the normalisation by a
     256-entry table, the box-5 sums sliding. NOLMS.TST = stage 20's.
  6. **Found by s08 on the way (own bug, fixed):** the first version read
     each conversation file whole - the Melnorme's is 56 KB, and on s08's
     fragmented heap the phrase pool's HRealloc(49152) then failed (the
     game quit: jump to $18). Now a 4 KB refill window. And a bundle frame
     that cannot be decoded (out of memory) lets the bundle go and loads
     that frame and the rest file by file.
  **Checks (final build):** s01-s09 IDENTICAL on the STE and the oracle
  (every run: border switch 50-50, 0 late); t_comm's 9 shots and t_ip's 3
  pixel-identical to stage 20; light map "same" (LMCHK.TST); dbench state
  hashes unchanged (14 e5a1c0da, 14 d3f27555, 14 d56ac72e), 36.3 fps.
  7. Small: the music volume table by accumulation (a fade rebuilt it
     with 256 __mulsi3 at every step), the clock's divide only when the
     200 Hz tick moved, autoplay logs every frame of 1 s+ ("tprof: N ms
     before frame F (DoX)") - how the waits above were found.

## Next (written after this stage)

- Next (after stage 21): David to check in Steem: the main menu (cursor
  and the flashing item, no lag), a conversation start, entering Sol and
  Earth's system, Luna's orbit (copy the tar's **UQM.PAK** too: it has the
  new bundles). Then, by what a player waits for (Hatari, 8 MHz):
  entering a star system ~5.0 s (left: 335 image decodes ~0.8 s,
  DeltaSISGauges / ClearSISRect 0.43 s, DrawSystem ~0.5 s, the lander's
  graphics could load at the first landing instead); a view change ~1 s
  (DrawSystem: star background + planet stamps, the arena snapshot);
  orbit entry ~16 s (light map 4.9 s - lm_pass 1.55 s next, faults
  3.1 s, sphere set-up 2.4 s, fly-in ~1.2 s real time); conversation
  start ~4 s (the alien's ~96 frames 0.6 s: comm .ani bundles would need
  100-225 KB blocks - read them in parts; fonts 0.45 s: the player font
  could stay loaded; the c2p of the background 0.34 s - c2p_row_op for
  opaque frames); page starts ~0.4 s (add_text); talk frame ~415k
  cycles; hyperspace ~445k. From stage 19/20's list: the new sessions (a
  Melnorme *trade*: bio data first), the setup menus, known issue 8 (the
  halo blit), the sphere's CPU blit on display (aligned frames), ending
  slides' palettes, load time, the indexed copies of battle sprites
  (410 KB), real hardware.

## Details: Stage 21 (main menu, comm start-up, view changes, light map)
- **Finding the waits**: autoplay's `tprof` now logs every frame of 1 s
  or more with its frame number; a session-wide Hatari profile with
  callers: strun.sh with `HPARSE=` an ini that turns `profile on` at
  `DoIpFlight :once` and prints `profile cycles 9000` / `profile callers
  400` at `ap_quit :once`; then an inclusive table from the callers
  output (sum of the third number of each caller triple). Under vtime the
  sleeps cost nothing, so the totals are work. s01's: HailAlien 201 s
  (talk frames), DoIpFlight 141 s, orbit 96 s; DrawOval 36 calls 5.3 s
  (fixed); UpdateInputState's memmove 10 s and autoplay_* ~40 s are the
  autoplay's own (real play skips the input update when quiet).
  **Two profgame runs at once share /tmp/gp and /tmp/pstart.ini** - one
  breaks the other.
- **draw_additive IDX path** (agfx.c): `add_col` (the colour sum for one
  source colour, one target pen; `add_pair` keeps the planar path's);
  memo nc x 16 bytes malloc'd per call, reset when the row palette
  pointer changes. NOADDF.TST: the per-pixel loop for both.
- **Comm**: `cb_scan` (gm[] = per group the columns outside the window;
  each round takes every pixel with the first one's pen); CBLOG.TST also
  runs the old per-pixel scan and logs "comm bands: scan check
  same/DIFFERS". `cb_planar`: `amark` marks the indices of the band's
  rows; the margin / padding index (trans, or 0 for an opaque frame) is
  always marked - those pixels show at the window's edge columns (a first
  try without it differed in columns 7 and 248). Indices past the image's
  own palette do occur in comm frames (the colormap colours them): the
  pen table spans all 256.
- **Light map** (aplanet.c `lm_colst`, aplan.s `lms_blk` / `lms_nxt` /
  `lms_suf` / `lms_pre`): a block of column x at row y covers rows
  y-8..y+7, rows above y already changed, rows from y on original.
  Weights 1 2 3 4 5x9 4 3 2 = five nested windows [-8,7] [-7,7] [-6,6]
  [-5,5] [-4,4]: S(y+1) = S(y) + Bs + 2 c[y+8] - A + 5 (changed - original
  of row y), A = rows y-8..y-4 (changed), Bs = rows y+5..y+7 (original),
  rows outside the map 0. Max / min: changed part from the last complete
  block of 8 (suffixes) and the running prefix of the block in progress,
  original part from the suffixes of the block holding y and the prefixes
  of the next (both made when y reaches a multiple of 8). The original
  starts max at -127: clamped. 64 bytes a column (malloc'd, 15.5 KB, the
  stage-20 path if it fails). Edge blocks (rows past the map) in C. The
  C versions are what tools/hostcheck/lmcheck.c tests (AP_HOST); in C on
  the STE they were *slower* than lm_cols (gcc's byte-field code): the
  four loops had to be assembler. Where the 4.86 s go now: lm_pass 1.55,
  lms_blk 0.93, lms_nxt 0.59, suffixes 0.48, the rest C (S5, deques).
- **Off-screen points** (agfx.c `atari_canvas_point`, tfb_prim.c,
  oval.c `oval_emit`): pset = blit's 1 x 1 fill (mask bit included),
  get_clip, KD; img->dirty set as TFB_DrawImage_Rect. DrawOval's direct
  mode only when the context's frame is not the screen (the screen keeps
  DrawBatch: arena, memo, mark bookkeeping).
- **mkpack** `BUNDLE_DIRS` = PLANAR_DIRS + base/lander/, base/nav/ (the
  PLN1 planar data stays for PLANAR_DIRS only). The runtime takes a
  `_bundle/<ani>` for any .ani that has one.
- **Parked**: nothing. Branch `lms-c` in port/ = the first, C-only light
  map try (kept for reference).
- Test hooks (stage 21): NOLMS.TST, NOCPOINT.TST; STROLD.TST now also
  covers the conversation files; STRHASH.TST logs "conv N strings ..."
  per conversation.
