# Stage 17

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 17 (13 Nov 2026): speed outside melee, the Sol view's flashing
  bottom.** David: speech and sound work but the game is slow overall;
  the bottom of the solar-system view flashes.
  1. **The flashing bottom: found and fixed** (hw.s `hw_set_screen`). It
     set Timer B's border target to the new screen at once, but the base
     registers only take effect at the next VBL: for the rest of that
     frame the border handler waited for an address in a screen not on
     display and switched 50/60 Hz on a wrong line - the bottom 40 lines
     shown plane-shifted. Counted as a *good* frame (`hw_tb_late` never
     saw it). Stage 16's Sol view started/stopped the arena around every
     frame, so it hit this constantly (caught in a real-time Hatari shot,
     eval/stage17_sol_border.png). Now the target moves through the flip
     path (`flip_armed`: the VBL moves it once the counter is latched),
     and the handler refuses a wait of more than 8 lines (`hw_tb_wrong`:
     no switch, one frame without the border rather than a wrong one).
     Exit log: "border: N frames, N late, N with a target in another
     screen, largest slack N bytes" (s01: 27876 frames, 0, 0, 718).
     Very likely known issues 0b and 8b too (see there).
  2. **Solar-system view through the arena** (solarsys.c IP_frame,
     agfx.c `atari_arena_bg`): double-buffered with VBL flips; only what
     was drawn over the picture last time is put back, from a snapshot
     ("prist") of the window. A frame that is late is logic only (max 2).
     -35 % CPU a frame.
  3. **Hyperspace**: windowed arena (the SIS window, 242 wide from x = 7)
     erased from its snapshot, not fully redrawn; the radar through a
     **draw memo** (frame.c: a panel's draw calls captured and drawn only
     when they change); coordinates drawn 4 times a second; star frames
     stepped without SetAbsFrameIndex's divide; `abatch` culls off-window
     stamps before any set-up; paced in real time (frames skipped when
     behind, not under autoplay's virtual clock). -47 % CPU a frame.
  4. **Conversations** (-56 to -74 % CPU a frame): a colormap step (red
     alert, the Commander's lights) changes the raster band colours only -
     no 243 x 107 redraw of the alien; the subtitle is stamped in its own
     rows only and only when an animation touched them; the old one is
     erased by drawing the alien again in those rows; band colours fetched
     only when a colormap moved; the blank oscilloscope drawn once; the
     slider redraws the columns the button left and covers. Speech is
     mixed with plain adds when music + speech cannot leave a byte
     (`asnd_spk_fast`, ~21 v ~80 cycles a byte).
  5. **Lander surface**: the surface in one block when the heap has it
     (one blit instead of ~45; bands as before otherwise); the scan map
     under it through the draw memo, its flashing cursor put right by a
     clipped replay. ~117 -> 85 ms a frame.
  6. **A crash found by s08 on the way, and its cause**: the game went
     back to TOS (bombs, Pterm -1) at the Slylandro battle: a ship's frame
     copied into NULL (`new_idx`'s calloc unchecked - now fails soft, the
     loaders skip the frame, "out of memory: image WxH"). Memory was
     short because the solar-system view's arena made **pre-shifted
     sprite copies** (~38 KB in small blocks) that stayed after the flight
     and fragmented the heap; none are made there now (`arena_bg_mode`).
     With that s08's heap figures track stage 16's (same 96 pre-shifted
     copies dropped at the same point, no failure). How it was found:
     `HPARSE` breakpoints on `GemdosOpcode = $4C` with `m $380 96` (TOS's
     crash save: exception number, registers, the bus error frame) and
     `m a7 1024` (return addresses -> nm), see "Stage 17".
     `NOIPARENA.TST` puts stage 16's Sol view back (a fallback).
  7. **Tools**: autoplay logs a time profile per input function at quit
     ("tprof: DoTalkSegue 9052 frames ...: 36.4 ms a frame ..."; under
     vtime sleeps cost nothing, so it is the work); `tools/profap.sh`
     (Hatari profile of an autoplay session between two calls of a
     function), `tools/profcalls.py` (Hatari's caller table -> inclusive /
     exclusive cycles a frame per function).
  **s01-s08 IDENTICAL against stage 16 on the STE** (game state at every
  dump); every run's border line: 0 frames with a target in another
  screen. Melee: dbench state hashes as stage 16 (14 e5a1c0da, 14
  d3f27555, 14 d56ac72e), **36.4 fps (stage 16: 36.7)** - probably
  abatch's new off-window test per stamp (useful in hyperspace only: it
  could be skipped for the battle's window). s08 as a whole: 1083 -> 617
  s of machine time to its last battle. Figures and how-to: "Stage 17".

## Details: Stage 17 (speed outside melee, the border race)
- **Time profile (autoplay, vtime)**, stage 16 -> 17, seconds of CPU for
  the same frames (sleeps cost nothing under vtime):
  | session | screen | frames | stage 16 | stage 17 |
  |---|---|---|---|---|
  | s01 | DoTalkSegue (comm) | 9052 | 1407 s | 361 s |
  | s01 | DoIpFlight (Sol) | 1191 | 62.9 s | 40.7 s |
  | s01 | DoPlanetSide (lander) | 678 | 85.8 s | 64.1 s |
  | s04 | DoBattle (hyperspace) | 1217 | 169.9 s | 90.7 s |
  | s04 | DoTalkSegue | 7647 | 370 s | 151 s |
  | s06 | DoBattle (hyperspace) | 2587 | 346.7 s | 179.4 s |
  | s02 | DoBattle (melee) | 17026 | 849 s | 854 s |
  Hayes' greeting in real time (Hatari profile, 12 frames): 2.84M ->
  1.49M cycles a talk frame.
- **The border race** (hw.s): never write `border_target` outside the
  VBL - a base-register write shows from the next frame on. The guard
  `TB_SLACK_MAX` (8 lines) assumes the border is reached from Timer B at
  line 199 or a band hand-over at line <= 195; largest slack seen 718
  bytes. `hw_tb_wrong` / `hw_tb_wlast` / `hw_tb_wtgt` for diagnosis.
  How it was found: real-time shots (`ff off` in an hplay script after the
  load) of the stage-16 Sol view: 1 frame in 6 had the bottom 40 lines
  shifted; the late counter said 0.
- **Windowed arena** (agfx.c): `arena_erase (x, y, w, h, key)` decides by
  the window: the battle's (0,0,256,240) keeps its fills; any other is put
  back from `prist` (a copy of the window's 16-pixel groups, taken right
  after a full clear / background draw, `arena_snapshot`), whole when a
  buffer is new or rows were marked, else only the recorded groups and
  rectangles - **clipped to the window** (a record past it copied stray
  memory: grey bars at x 256-271 in the lander's panel, found by a pixel
  compare of s01's shots). Anything drawn outside the arena phase over the
  window drops the snapshot (`set_full_clear`). Exit line per arena:
  "arena: N frames, N full, N from the copy, invalidated ...".
- **Arena over a picture** (Sol view): `atari_arena_bg (rect, key)`: 1
  done, 0 draw the picture then `atari_arena_bg_done (key)`, -1 no arena.
  `atari_arena_hold` keeps RedrawQueue from ending the frame (the caller
  draws the autopilot message, then `atari_arena_end`). The arena stops
  before any transition (zoom in/out, orbit, menus, leaving).
- **Draw memo** (frame.c `atari_memo_begin` / `_end (rect)`):
  ClearDrawable, DrawPoint, DrawFilledRectangle, DrawStamp captured (48
  max, else drawn directly that time); an identical list is not drawn
  again; anything else drawing over the panel grows a dirty box
  (agfx.c `memo_touch`) and the next identical list is replayed clipped
  to it. Only while the arena runs (mark_rows). The panel must begin with
  an opaque background (the radar's clear, the scan map's stamp). Watch:
  a frame whose *pixels* change under the same FRAME pointer would not be
  redrawn (none in the radar or the scan map).
- **Comm** (comm.c / commanim.c `ste_*`): `ste_sub_y0..y1` = the
  subtitle's rows (set in add_text); `ste_DrawAlienBand (yofs)` draws the
  alien as it stands (picture, static frames, running animations' current
  frames) without advancing anything; `atari_comm_recolour` (agfx.c)
  pushes new band colours instead of a redraw.
- **Hyperspace, what is left** (~540k cycles a frame in real play, 336k
  is 24 fps): ~94 star stamps at ~1.2k each (abatch -> astamp_core: a
  plot path for 1-3 pixel stars), two clears, ~110 divides a frame in
  the star projection / FindStar (__divsi3 / __udivsi3).
- **Lander surface**: `Surf.whole` = one block for all bands (bands point
  into it) when the largest free block has it and 96 KB stays free
  elsewhere (a failed malloc would squeeze: drop the kept surface and
  sprite copies). 968 x 300: 185 KB.
- **Finding a crash that returns to TOS** (no exception the debugger
  traps: TOS's own handler bombs, then Pterm(-1)): HPARSE file with
  `symbols /tmp/x.sym 0x12576 0x12576 0x12576`, `b GemdosOpcode = $4C
  :file cmds.ini`, cmds.ini = `m $380 96` + `m a7 1024`. At $380: magic
  12345678, d0-d7, a0-a7, then the exception number in the top byte of
  $3C4, usp, and the frame (68000 group 0: status word, access address,
  IR, SR, PC). Map the stack's longs in [0x12576, text end) with nm.
  Note: Hatari's three "exceptions" at boot (e0017c, e00340, and one more)
  are TOS probing - a DEBUG= script must `c` past them; the third one in
  the s08 log was *the game's* (PC $0E053C = memcpy).
- **Memory rules learnt**: anything the solar system view keeps after
  the flight is taken from the orbit, the lander and the next battle
  (stage 16 made nothing there). Caches that grow while drawing (the
  pre-shifted copies, planar caches) fragment the heap: keep them out of
  screens that do not need them. Extra blocks are only malloc'd when the
  free list has them to spare (`atari_heap_free`), since a failed malloc
  squeezes (drops the kept lander surface and every pre-shifted copy).
- Left in the lander frame (~85 ms; **stage 22: 57 ms**, the memo and the
  location save done): the scanned objects' stamps when
  the map changes, `savePlanetLocationImage` + a CreateDrawable per frame
  (~60k cycles), the lander's own sprites; the comm frame: `add_text`
  (text into the cache, ~0.5M when a page starts), `hwb_push` (~190k at a
  colour step: fade per pen in C).
