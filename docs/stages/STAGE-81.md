# Stage 81

## Status entry

- **Stage 81 (21 Dec 2026): a broad phase for the battle's collision
  scans.** David: "please continue with the x-sorted list" (stage 80's
  Option 1).

  **The cost** (stage 80's PRG, the last battle b_lastbat, Hatari 8 MHz):
  acoll_skip 58.5k cycles a frame + ProcessCollisions 9.6k of ~570k.
  PreProcessQueue scans every colliding element against all elements
  after it, and acoll_skip walked the queue each time: ~15 scans a frame,
  ~333 non-solid elements passed over (ion trails, explosions) and ~160
  solid ones box-tested.

  **What it is now:**
  - **A list of the solid elements, kept** (alogic.s abp_build): once
    every element is pre-processed (after the first colliding element's
    scan), one walk of the queue makes the solid elements' list in queue
    order with their swept boxes' columns, and for every element where in
    it the solid ones at or after it begin (keyed by the element's slot in
    the queue's table: ((offset >> 1) & 255) is unique while
    sizeof (ELEMENT) / 2 is odd - asserted).
  - **The scan over that list** (alogic.s acoll_vec): the non-solid
    elements are not walked at all, a solid one is rejected on its kept
    columns by two compares; the rest of the test as acoll_skip (rows,
    CollisionPossible, the finite-life rule). It returns exactly the
    element acoll_skip would.
  - **When the list is valid** (process.c atari_bp_gen): it moves at
    every PreProcess (C and apre1), at PreProcessQueue's start, in
    ProcessCollisions wherever a pair truly touches (the boxes change),
    after the collision functions (any flag, spawn or removal) and before
    each of its COLLISION returns; the list is made again at the next scan.
    Only for PreProcessQueue's scans (process_flags PRE_PROCESS).
  - **Not for a short queue**: a queue under 32 elements (Super Melee:
    "most elements 30") gains less than the list costs to make after
    every collision - it stays with acoll_skip, the length looked at again
    24 frames later.

  **Why not sorted on x** (as planned): the list has to give the *first*
  element in queue order that passes, so x order alone does not answer;
  and the list is made again ~1.4 times a frame in the last battle (every
  real collision moves the generation) - a sort each time cost more than
  it saved in the measurements. The kept columns give the cheap reject
  that sorting was for.

  **Results** (Hatari, 8 MHz):
  - The last battle (b_lastbat, tprof DoBattle): **81.9 -> 80.7 ms a
    frame** (-1.5 %); the collision scans 68k -> 60k cycles a frame.
    DUMPS.TXT byte for byte the same (1500 frames of the fight).
  - Super Melee (dbench): 35.8 fps (13990 -> 14066 ticks: the per-scan
    check only), the battle state at 300/500/700 the same.
  - Tried on the way: the list always made (no length gate): last battle
    80.3 ms but melee 36.0 -> 35.3 fps; the first scan of a generation
    left to acoll_skip: melee 35.8, last battle only 81.3.

  **Honest summary**: exact, but a small gain. What limits it is not the
  search but how often anything may have changed: every real collision
  (and the last battle has many) invalidates the list. A bigger step
  would need incremental updates (only the two elements of a collision
  re-filed, spawned elements appended) - each such path a new way for the
  list to disagree with the queue, so it would want its own long checks.

### How it works
- alogic.s: abp_build, acoll_vec; apre1 moves atari_bp_gen.
- process.c: atari_bp_gen, bp_build (BP_MIN 32, bp_small), the scan's
  choice in ProcessCollisions (bp_from[BP_KEY (t)] -> acoll_vec), the
  generation's moves (PreProcess, PreProcessQueue, the touching pair's
  loop and block, after the collision functions, the COLLISION returns).

### Test hooks (stage 81)
- NOBP.TST: acoll_skip for every scan, as before.

### Checks
- b_lastbat (1500 frames of the last battle): DUMPS.TXT identical to
  stage 80's.
- dbench: the battle state the same.
- tools/autoplay/prgcmp.sh, stage 80's PRG against stage 81's, ALT =
  NOBP.TST: **15 sessions IDENTICAL both ways, 92 shots identical**
  (s01, s02, s03, s04, s13, s15, t_comm, t_races, t_menus, t_intro,
  t_lander, t_ip, t_hyper, t_sell, t_saves); and the battle-heavy ones
  (ALT=-): **t_ships** (every ship type, 1082 lines), **s12_victory**,
  **s16_lastbattle** - IDENTICAL, 26 shots identical.

## Next
- David / DharkStar: the last battle a little smoother (~1.5 %), the rest
  as before. If a battle ever plays differently: NOBP.TST.
- If more is wanted from the collisions: incremental updates of the list
  (above), checked on b_lastbat, s12, s16 and the melee benchmarks.
