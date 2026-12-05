# Stage 51

## Status entry

- **Stage 51 (5 Dec 2026): David's log call done (a conversation's
  UQM.LOG lines in one GEMDOS write); a crash at every quit since stage 1
  found and fixed (the return to user mode); hyperspace on the real clock
  9.0-10.5 -> 14.1-15.7 frames drawn a second; malloc's large requests
  walk only the big free blocks (every load a little quicker, the heap
  byte for byte as before).** (**UQM.PRG only**; UQM.PAK, MUSIC.PAK,
  SURF.PAK unchanged.)
  1. **David's items.** Stage 41's two (the intro's music to the last
     slide, "Atari STE Options") were checked in Hatari in stage 50 -
     nothing more to do. The log: **a conversation's lines are held and
     written in one GEMDOS call** at its end (uqmlog.c `log_hold`, comm.c
     HailAlien's start and end): the held lines sit in msgBuf, the 2 KB
     that only fed the PC's fatal-error box (no BSS added); an error
     line is never held (written at once, before the held ones); a full
     buffer is written and holding goes on. s03: 235 -> 168 writes to
     UQM.LOG in the session (7 conversations, ~9.6 each). Elsewhere a
     write a line, as David asked. NOLOGHLD.TST: a write a line
     everywhere. The cost: a crash inside a conversation loses its lines.
  2. **Every quit ended in a bus error** (since stage 1): TOS's
     `Super (ssp)` returns to user mode with the USP that the start-up's
     `Super (0L)` left behind - atari_startup's stack depth, not that of
     exit ()'s handlers - so atari_shutdown's `rts` popped a stray address
     ($18): TOS's bombs, Pterm (-1), and the atexit handlers registered
     before it (the log's) never ran. Hatari's GEMDOS trace: `Bus Error
     reading at address $18, PC=$18` then `Pterm(-1)` in every session;
     now `Pterm(0)`. The fix sets USP to the current stack just before the
     trap (amain.c). On a real STE the quit (Ctrl+Alt+Undo, Quit from the
     main menu) will no longer show bombs. Found because item 1's held
     lines vanished when t_comm quit inside a conversation.
  3. **Hyperspace's frames not shown skip the radar's drawing**: Real
     Time pacing (always on in hyperspace) skips drawing when behind its
     24 Hz schedule, but the frame callback (on_battle_frame ->
     SeedUniverse: the radar, ~140k cycles) ran before that was decided
     and drew anyway. battle.c now decides first; SeedUniverse then does
     the radar's game logic only (FindStar, AllocHyperElement, the
     encounters, the portal counters) and leaves the capture without the
     grid, the blips and the border (`ste_draw`), abandoned
     (frame.c `atari_memo_abandon`: the list last drawn stays the one the
     next capture is compared with); the coordinates are drawn at the
     next shown frame.
  4. **The radar's memo redrawn whole when it changed** (frame.c
     `atari_memo_begin_whole`): its grid moves with the ship, so most
     changed frames went to memo_boxes - each changed box replayed
     clipped with its own clear, ~176k cycles more than one whole replay.
     t_hyper 61.2 -> 58.5 ms a frame of work (773 frames unchanged, 127
     drawn whole; RADARBOX.TST: 18 whole + 109 by boxes, as before). The
     lander's scan map keeps the boxes. The memo's counts in UQM.LOG
     at exit ("memo:").
  5. **Hyperspace's twinkles deferred over frames not shown** (galaxy.c
     `ste_tw_steps`): the big and medium stars' next frame (~10k cycles a
     frame) is counted and made k steps at once at the next drawn frame
     (the same frames; a view change drops the count, its frames are set
     anew). NOTWDEFER.TST: every frame.
  6. **The radar's stars in one call** (starmap.c `ste_find_stars`):
     FindStar's repeated calls (~8 a frame, each with a game-state read and
     its set-up) as one binary search and one scan, the same stars in the
     same order (FindStar's stop past its last index kept); more than 48:
     FindStar as before.
  7. **Smaller ones**: hyperspace's coordinates by four divu.w (ten
     __udivsi3 / __umodsi3 calls a draw, ~8k cycles); the text contrast
     check's 12 sample points from 7 divides, not 24.
  8. **malloc's big blocks' list** (tc/cmini mallint.h / malloc.c): every
     free block of MB_MIN (116) bytes or more is also on a second list in
     address order; a large request walks it only (a free block under
     MB_MIN can never hold one) - the same choice as the whole walk (the
     smallest that fits, the lowest of equals), past ~15-35 blocks instead
     of ~100. Stage 39's size bins are gone: they turned themselves off
     under 16 big blocks, which a heap of small pieces always is. The
     list is kept through the bins' hooks (_mbin_add / _mbin_del at every
     change of a free block); _mbin_add finds a block's place from its
     free-list neighbours, both ways at once. MALLOCCHK.TST: the whole
     walk too, compared. The heap is the same, byte for byte ("heap at"
     lines as stage 50's).
  9. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 51).** David: copy **UQM.PRG** (the packs are
  stage 50's). In Steem: hyperspace should look smoother (half as many
  frames again drawn - the radar and the stars as before); quitting
  (Ctrl+Alt+Undo, or Quit) goes back to the desktop without bombs
  (Steem may have shown them; Hatari's TOS caught them quietly); UQM.LOG
  should now end with the exit lines after a quit inside a conversation.
  From stage 40: the 60 Hz picture and a 60 Hz-only display. Real STE
  with a hard disk: UQM.LOG's "disk:", "border:", "bands:" lines, how a
  save, a load, a conversation's start, an orbit entry and a system entry
  feel, and that the quit is clean. Then: hyperspace's drawn frame (~430k
  cycles without autoplay: the stars ~94k, the elements' stamps ~72k of
  which BLiTTER time ~37k - the flagship 39 x 39 and the giant stars, the
  arena's erase ~58k; a frame not shown ~110k: input, collisions, the
  radar's logic); the conversation start (atari_comm_begin's C ~0.9M
  spread, the alien's frames, the string tables ~1.2M - StringHashTable
  0.32M, the copies 0.26M, the log lines' formatting ~20k each); a
  subtitle page ~1.6M (~7k a glyph in the trace pass, ste_sub_stamp
  0.32M); malloc's small requests (the walk from the top past small
  pieces, ~1.1-1.7k a call); the comm bands' splits (~15 % of the CPU
  while a conversation shows: each split polls ~a line in Timer B - real
  hardware first); the orbit entry (~1.9 s, all in assembler); known
  issues 0c, 0d.

## Details: Stage 51

Measured under autoplay's virtual clock (pure 8 MHz work) unless the real
clock is named; the reference is stage 50's source rebuilt here (its PRG
differs from the shipped one in the build time only), with stage 50's
libcmini (the reference tree: /home/claude/r50, a git worktree of port/
at 6380852 plus tc/ with stage 50's malloc.c and mallint.h).

- **Hyperspace on the real clock** (rt_hyper.txt, new: t_hyper without
  `vtime`, FPSLOG.TST - UQM.LOG's "battle:" line every 5 s gives the
  frames run and the frames drawn): logic 24 frames a second in both;
  drawn 9.0-10.5 a second (stage 50) -> 11.6-12.8 (item 3) -> 13.5-15.9
  (item 4) -> 14.1-15.7 (all items; runs vary by about a frame a second).
  The cycle count's "~19 fps" (stage 42) was for every frame drawn: in
  Real Time pacing a frame not shown still costs its logic, and the radar
  cost ~140k of it.
- **A frame not shown** (LOGIC.TST: none drawn, t_hyper's 40 frames from
  DoBattle's 40th call): 155k -> 118k cycles (autoplay's own ~7k
  included; in real play ~10k less again, item 5's steps being 1-3 there,
  LOGIC.TST's up to 32). **A drawn frame** (every frame drawn): ~513k ->
  ~480k (autoplay's ~51k included).
- **Where the radar went** (stage 50's t_hyper profile, 40 frames):
  SeedUniverse 143k a frame - the memo's replays 46k (33 of 40 frames
  replayed by boxes), the capture's recording ~23k, the coordinates ~16k
  (two full title draws and four changed-character draws: ~100k each,
  atari_text_begin's contrast check ~11k a string of it), FindStar 13k.
- **malloc**: t_comm's second conversation start (InitCommunication to the
  first DoTalkSegue) malloc 0.88M (the large requests ~4.2k each: new_idx_z
  94 calls) -> malloc 0.43M + bigfit 0.23M; s02's melee menu and the two
  ships' loads (DoGetMelee to the first DoBattle) 15.75M -> 15.26M cycles
  (malloc 1.88M -> 1.38M). Tried first (BINSON.TST, removed): stage 39's
  bins kept on whatever the list's length - s02 DoBattle -1.65 s, the
  melee menu +0.63 s, t_races nothing.
- **The log**: a line's formatting costs ~20k cycles (doprnt; vsnprintf
  9 calls 169k in a conversation start) - not touched.
- **Looked at, left**: the last battle (b_lastbat ~370k a frame without
  autoplay: astamp_core 92k, of it the BLiTTER's ~15 stamps a frame -
  its masked stamp is ~96 cycles a group-row against ~112 for the
  pre-shifted CPU path, so neither pre-shifted copies for wider sprites
  nor the CPU would win); a subtitle page (66 glyphs, ~7.3k each in the
  trace pass: tl_add 3.7k of it, aglor 2.3k); a ship's load (per frame:
  pen checks, pre-shifted copies, Canvas set-up - no single cost);
  libcmini's memset (already movem / unrolled); a system entry (t_worlds'
  2nd: 6.97M with the status panel's snapshot missed after the fuel cheat
  - 2.7M of it; DrawSystem 2.29M).
- Test hooks (stage 51): NOLOGHLD.TST, RADARBOX.TST, NOTWDEFER.TST.
- **Checks** (UQM.PRG md5 c07bf8e8e0f328d4d340283a64d30dbc; UQM.PAK
  stage 50's, md5 0e2bc463e81f8ab22d04a88d245446dc; MUSIC.PAK, SURF.PAK
  as stage 43):
  * **71 sessions IDENTICAL to stage 50's PRG** (every autoplay session
    but rt_* / b_* / surfdump / orbdump: `prgcmp.sh` with ALT=-, SAVES =
    s03's save made by the stage 50 PRG here, UQM.PAK and SURF.PAK as
    stage 50's for both): 18484 dump lines; 345 shots pixel-identical, 0
    differ; "switch 50-50 bytes past the sync point, 0 late" in every
    run; no "out of memory".
  * The heap: all 745 "heap at" lines of the sweep the same as stage 50's
    (free and largest block) - item 8 makes malloc's choices exactly.
    MALLOCCHK.TST (the whole walk at every large request, compared):
    s03 6069, t_races 6636, s12_victory 7650, t_genocide 1955, t_comm
    2250, s02 7391 large requests, 0 differ; their dumps identical.
  * Timings from the sweep's logs (tprof totals): all 71 sessions 20831.6
    -> 20733.2 s (-98.4 s; the most: s10_quasi -22.0 s, s07_gameover
    -12.3 s, s06_encounter -12.0 s, s04_hyper -6.1 s, s09_salvage -6.0 s,
    t_hyper -3.1 s); by function DoBattle -76.4 s (hyperspace under the
    virtual clock - every frame drawn there - and the ships' loads),
    DoIpFlight -9.2 s, DoTalkSegue -4.1 s, DoPlanetSide -1.9 s; slower:
    DoGetMelee +0.47 s (the melee menu; s02's menu and loads together
    -1.2 s); no session slower.
  * The quit: every run's Hatari GEMDOS trace (t_comm, s01, s03 with
    HTRACE=gemdos) ends in Pterm (0); stage 50's in a bus error at $18
    and Pterm (-1). t_comm's UQM.LOG (quits inside a conversation) has its
    held lines and the exit lines.
  * rt_hyper (real clock, FPSLOG.TST): see the first item above.
