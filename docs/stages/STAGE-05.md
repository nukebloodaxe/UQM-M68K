# Stage 5

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 5 (done, 10 Nov 2026, evening): memory, speed, a melee that
  goes on.** Three things, in order of importance:
  1. **The heap was running out** (stage 4's "graphics converted at load"
     took the last of it): with some ship pairs the arena's display
     buffers could not be made and the battle fell back to ~10 fps without
     a word. 700 KB recovered (shared palettes and pen tables), the
     buffers are made at start-up: 650-880 KB free in battle (was 130).
  2. **A melee never got past its first kill:** the silent sound kernel
     said the winner's ditty was still playing, for ever. It now ends
     after 3 s; next-ship pick, further ships and whole melees run
     (45 000 frames unattended, several complete melees, heap steady).
  3. **Speed:** seeded benchmark **37.5 fps** drawn (from 33.1; SEED2
     38.4, SEED3 39.8, HEAVY2 38.6, HEAVY3 33.2), ~214k cycles a frame:
     **36% headroom at 24 fps** (was 28%). Slowest second of each
     scenario (ship explosions, 30-40 elements): 30.9 / 23.6 / 23.0 /
     35.8 / 23.8 fps (were 27.2 / 17.7 / 17.3 / 31.5 / 21.4). State hashes
     identical to stage 4 on all scenarios, frozen frames 250/450/650
     pixel-equal in the arena. Details in "Stage 5".

## Details: Stage 5 (memory, speed, melee flow)
Seeded history (base scenario; 33.1 = stage 4, 32.7 with the new
per-frame benchmark bookkeeping): 32.7 -> afill/async_rows 33.2 -> pipeline
helpers in line 34.5 -> abatch 35.0 -> apost 35.6 -> apreq 36.1 ->
square_root 36.6 -> pre-process inside the collision scan 37.5.
- **Benchmark:** every run now also logs the slowest 24-frame stretch and
  the largest element count ("BENCH: slowest second 23.6 fps (frames
  491-515), most elements 33"): the dips are ship explosions (30-40
  elements, the captain's window closing with five rectangles a frame).
  Profile one with `SKIP=491 NF=24 tools/pf.sh SEED2.TST CYB2.TST`.
  `tools/dball.sh` runs base, SEED2, SEED3, HEAVY2, HEAVY3. Note HEAVY1 is
  over in 600 frames (the Dreadnought wins); SEED2/SEED3 wait for VBL flips
  part of the time, so their averages understate.
- **Heap** (agfx.c): `blob_intern`/`blob_release` keep one counted copy of
  each distinct palette (n colours, not 256) and each 256-byte pen table
  (`cache_pens`); `set_pal`/`pal_get` are the only palette accessors (never
  read `pal[]` past `ncolors`). `used` lists are sized to fit. Arena
  buffers come from TFB_InitGraphics. The hash and compare go in long
  steps: a byte loop cost 3 s at the melee menu (582 images).
- **afill** (ablit.s): an edge group is two long and/or operations with
  the masks and patterns prepared once (was ~250 cycles a group through
  the stack). **async_rows** steps over empty 16- and 8-group stretches
  (the status panel is groups 16-19: it spent 18k cycles a frame shifting
  through zero bits).
- **Element pipeline** (process.c, alogic.s). PreProcessQueue: `apreq`
  walks the list, PreProcess in line for the ordinary element (`apre1`:
  preprocess function, intersect frame, velocity step, end point, life,
  flags; the C PreProcess for appearing / disappearing / dying ones),
  calls ProcessCollisions, and hands each PLAYER_SHIP back to C for the
  camera work. PostProcessQueue: `apost` does the ordinary element (wrap,
  display coordinates, zoom-level frame, postprocess function, current =
  next, intersect points, flags, cull test, append to DisplayLinks) and
  returns the first one it does not handle (not yet pre-processed,
  disappearing, a line): the C loop does that one and calls again. Both
  only for step zoom. `equ_frame` (process.c) / the same shortcut in
  SetEquFrameIndex: no modulo, and the same frame back when it already
  belongs to the target drawable. ~2300 -> ~1200 cycles an element in
  PostProcess.
- **Collisions:** the first element's ProcessCollisions used to get every
  successor back from `acoll_skip` just to call PreProcess on it; the scan
  now pre-processes them itself (`apre1`) and takes e's box again
  afterwards (anything may have moved). ProcessCollisions is entered for
  real candidate pairs only.
- **abatch** (astamp.s): DrawBatch's STAMP case hands the display list to
  assembler: frame -> image -> canvas (current when `ok_serial` matches),
  `astamp_core`, next primitive; back to C for anything else (another
  type, a cache to rebuild, a full rectangle list, the stars' index).
  Was ~950 cycles of C per sprite around the blit, now ~480.
- **square_root** (ablit.s): normalise, 192-entry table estimate (never
  below the root), one Newton step, one multiply to settle: ~400 cycles
  (bit-by-bit: ~1100). Exact floor (sqrt); model checked on the host for
  all values below 2^21 and millions of others, 4000 cases against UQM's C
  one at start-up.
- Looked at, not done: the stars are thin at close zoom because the layers
  are that sparse (old and new paths agree, STARCHK clean) - not a bug.
  The status panel's rectangle path costs ~11k cycles a rectangle through
  the draw-command layers (see "Known issues").

Profile now (seeded base, ~214k cycles/frame): astars_layer 9.5%,
astamp_core 9%, atari_stars_draw 5%, apost 5%, acoll_skip 4.5%,
ProcessCollisions 4%, tactical_intelligence 3.5%, CalculateGravity 2.2%,
aerase_rects 2.1%, __mulsi3 1.9%, PlotIntercept 1.8%, DoBattle 1.8%,
MoveGalaxy 1.7%, timer_b 1.4%, square_root 1.2%. The starfield as a whole
(layers, stamps, MoveGalaxy, erase) is ~20% of a frame.
Heavy second (SEED2 frames 491-515, ~340k cycles/frame): status panel
rectangles and their copies ~54k, sprites ~50k, collisions ~35k, element
pipeline ~45k, stars ~26k, AI ~20k.
