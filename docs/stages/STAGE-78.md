# Stage 78

## Status entry

- **Stage 78 (20 Dec 2026): more of gcc's C measured against hand-written
  assembler - the battle's and hyperspace's hot loops.** David: "I have a
  deep suspicion that the GCC output is creating a less than optimal
  result for much of the C code, hit hot areas hard to see what gains can
  be had from doing areas in assembler directly."

  **Measuring first** (Hatari, 8 MHz, stage 77's PRG). prof.sh's melee is
  paced at 24 fps: ~15 % of its cycles are the wait for the next frame
  (asnd_poll_full / st_read_g called ~47 times a frame from the pump while
  idle) - not a cost. The new **tools/dprof.sh** profiles dbench's
  unpaced seeded battle instead (no idle), and **tools/profloops.py**
  splits each C function's cycles into straight-line code and its loops.
  - Melee (dbench, ~207k cycles a frame): C 49 %, assembler 51 %; the C
    spread thin - the stars' set-up (atari_stars_draw 5.4 %),
    tactical_intelligence 3.7, CalculateGravity 2.3, PlotIntercept 2.1,
    RedrawQueue 2.1, DoBattle 2.0, ProcessCollisions 1.9, nothing else
    over 1.1 %.
  - The last battle (b_lastbat): assembler 62 % (astamp_core 17 %,
    acoll_skip 10 %), autoplay's own work ~11 %; no C function over 1.7 %.
  - Hyperspace (t_hyper, ~575k cycles a frame of the game's own work):
    C 58 % - the hyperspace stars' stamps (atari_stars_draw 44k cycles a
    frame, its canvas look-ups 11k more), SeedUniverse 26k, ste_tw_steps
    20k, memo_add 13k, MoveGalaxy 10k.

  **gcc's straight-line code is not the problem.** star_fast (a star
  layer's window, wrap and runs: ~150 instructions of long arithmetic)
  was written whole in assembler and measured: ~2.2k cycles a layer
  against gcc's ~1.9k - no gain, dropped. getGameState by hand: 313 ->
  272 cycles a call (13 %). What gcc loses is in loops (the stack frame
  re-read each pass, long arithmetic, C calls for what a register test
  does) - those were taken:

  **What changed:**
  1. **The hyperspace stars' stamping** (astamp.s astars_mix): the stars
     of a layer in the display list's order, each frame -> image ->
     current canvas (as abatch) -> astamp_core, in one loop with its state
     in registers; the empty slots skipped by cmp.b / dbne (24 cycles a
     slot). The C loop does only what it cannot (no image, a cache to
     build, a full rectangle list) and goes on after. Hyperspace: 55.4k ->
     46.2k cycles a frame. NOAMIX.TST: the C loop.
  2. **The twinkle steps** (agame.s atw_steps): k steps of a star's 32
     frames at once (frame + k, less the cycle past its end - the same
     frames as k single steps), by byte offsets, no divide: 20k -> 15k
     cycles a frame. A frame outside its cycle (never seen) and the stars
     after it: the C steps. NOTWJUMP.TST: all in C.
  3. **CalculateGravity's scan** (agame.s agrav): every element against
     the one asking, its wrap and distance in words; only a pull (ARCTAN,
     the velocity change: rare) calls C (agrav_pull). Melee: the scan
     4.7k -> 2.9k cycles a frame. NOAGRAV.TST: CalculateGravity_c.
  4. **getGameState** (agame.s): a field of up to 8 bits from the word at
     startBit >> 3 (wider ones: getGameState_c). NOAGSTATE.TST: the C.

  **Results** (Hatari, 8 MHz, stage 77 -> 78):
  - Hyperspace (t_hyper, frames 100-300 profiled): **551.7k -> 526.7k
    cycles a frame** of the game's own work (-4.5 %; autoplay's ~73k a
    frame left out).
  - Super Melee (dbench, Music Pack): 35.8 -> 36.0 fps (14074 -> 13990
    ticks), slowest second 29.6 -> 29.8; the battle state at 300/500/700
    the same.
  - Conversations, the IP, the menus: as stage 77 (none of the four is in
    their frames).

### How it works
- agame.s (new, stage 78): agrav (ELEMENT offsets _Static_assert'ed in
  gravity.c), atw_steps, getGameState.
- astamp.s: astars_mix (after abatch; astamp_core directly, img/frame
  kept on the stack across it).
- frame.c atari_stars_draw's mixed path: astars_mix from j down, the C
  body for the j it returns.
- galaxy.c ste_tw_steps: atw_steps for the 30 big (frames 58-89) and the
  60 medium stars (26-57).
- gravity.c: CalculateGravity -> agrav; CalculateGravity_c, agrav_pull.
- globdata.c: getGameState_c, ags_off (amain.c: NOAGSTATE.TST).
- port/build.sh: agame.s assembled and linked.

### Test hooks (stage 78)
- NOAMIX.TST: hyperspace's star stamps by the C loop.
- NOTWJUMP.TST: the twinkle one step at a time.
- NOAGRAV.TST: CalculateGravity in C.
- NOAGSTATE.TST: getGameState in C.

### Tools (stage 78)
- tools/dprof.sh [N [SKIP]]: profile of N frames of dbench's unpaced
  battle -> /tmp/prof.txt.
- tools/profloops.py PROF NFRAMES [SYMS]: C functions by cycles a frame,
  with their loops' share.

### Checks
- tools/autoplay/prgcmp.sh (virtual clock, stage 77's PRG against stage
  78's, ALT=-): **14 sessions IDENTICAL, 83 shots identical** - s01, s02,
  s03 (11), s04 (3), s13 (9), s15 (4), t_comm (9), t_races (6), t_menus
  (6), t_intro (4), t_lander (13), t_ip (3), t_hyper (9), t_sell. With
  all four hooks (NOAMIX, NOTWJUMP, NOAGRAV, NOAGSTATE): t_hyper and s02
  IDENTICAL to stage 77 too.
- dbench: the battle state at 300/500/700 the same (14 e5a1c0da,
  14 d3f27555, 14 d56ac72e).
- t_hyper (profiled run): DUMPS.TXT the same as stage 77's.
- getGameState's word method against the C's formula on the host: every
  startBit 0..499 and width 1..8 over 20 random state arrays, 0
  mismatches.

### Found on the way
- **prof.sh's melee is paced**: ~15 % of its profile is the idle wait
  (the pump's asnd_poll -> asnd_poll_full -> st_read_g, ~1.1k cycles each
  with nothing to do, ~47 a frame). Only idle time - but a profile of
  paced play reads it as cost. dprof.sh for battle costs.
- **What a 68000 instruction costs in Hatari's profile**: ~11-16 cycles
  on average with the STE's wait states. A hand-written path wins by
  having fewer instructions in a loop, not by better instructions in
  straight code: gcc -O2's straight code is within ~15 % of hand-written.
- The hyperspace radar's star blips: RAD_X / RAD_Y are one divs each
  (~150 cycles), ~13 blips a frame - left.

### Looked at, left
- star_fast in assembler: no gain (above).
- tactical_intelligence (3.7 % of melee), PlotIntercept (2.1 %): long,
  branchy game logic with few loop passes - by hand maybe 20 %, at the
  risk of changing what the AI does; not without the oracle's sessions.
- memo_add (hyperspace, 38 calls a frame, ~340 cycles each): its cost is
  the call itself (the draw pipeline above it).
- astamp_core / acoll_skip / apost: already assembler - the last battle's
  and melee's biggest costs now.

## Next
- David / DharkStar: hyperspace a little smoother (~4.5 % less work a
  frame), melee as before or a hair quicker. Everything should look and
  play exactly as before.
- If anything looks wrong in hyperspace: NOAMIX.TST, NOTWJUMP.TST; in a
  battle near a planet: NOAGRAV.TST; anything in the story: NOAGSTATE.TST.
- More: the radar's blips (divs -> reciprocal multiplies, proved on the
  host), astamp_core's per-call set-up for small sprites (stars), the
  AI's distance loop (tactical_intelligence) with the oracle's sessions
  as the check.
