# Stage 30

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 30 (18 Nov 2026, late night): the publishing sigil, more of the
  game checked by script, view changes a little faster.** David's request
  first, then the open list.
  1. **The sigil** (David: "Nuke Bloodaxe M68K Ports", the publishing logo
     of every port by him and Claude, as in Iron Seed): at start-up, before
     UQM's own splash, his spinning sigil (assets/SIGIL_SPIN.gif, 60
     frames, one a VBL: a turn in 1.2 s) over the line "Nuke Bloodaxe M68K
     Ports" in UQM's subtitle font (slides.fon, the intro slideshow's
     FONT 1), which comes up as the slideshow's subtitles do (black ->
     blue -> white). The gold is a 14-shade brightness ramp; ~4.6 s, then
     a fade; shown once. It plays from a VBL hook *while the kernel loads*
     (the copy is ~20% of the CPU), so start-up is ~1.5 s longer than in
     stage 29 (kernel loaded 4.8 -> 6.1 s, the sigil gone at ~6.2 s).
     Its data (`_sigil/anim` in UQM.PAK, 388 KB, tools/mksigil.py) is
     freed at the end - and put at the heap's low end while it is used,
     so the heap afterwards is exactly the one without it (melee menu:
     917 KB free / 917 largest either way). Not shown when a test hook
     (*.TST) or AUTOPLAY.TXT is next to the program (the tools' timings
     stay); SIGIL.TST shows it anyway, NOSIGIL.TST never. Real-time
     Hatari shots: eval/stage30_sigil.png. **Copy the new UQM.PAK.**
  2. **New sessions, all IDENTICAL to the oracle:** **t_relics** (the
     Androsynth ruins: orbit, autoscan, the lander's discovery report;
     leaving, the Orz meet the ship - their conversation, a battle won by
     cheat, a second Orz group and its ship picker), **t_burv** (the
     Burvixese world's report), **t_shofixti** (Tanaka at Delta Gorno: his
     conversation, the battle), **t_devices** (every device on board by
     cheat, the Devices list paged through, the Rosy Sphere used on the
     broken Ultron). eval/stage30_relics.png, eval/stage30_devices.png
     (oracle above, STE below). Autoplay: `land` now counts an energy /
     bio pick-up that brought up a report (the Androsynth ruins' nodes stay
     on the map: it walked on for ever); `cheat gs` knows the devices'
     ON_SHIP states. Both builds (oracle branch commits "Stage 30: ...").
  3. **Speed:** a solar-system view change (DrawOval's orbits: a run of
     points per call, `atari_canvas_points`) - t_comm's view changes
     1.0-1.2 s -> under 1 s, the return from Hayes to IP flight 1.95 ->
     1.915 s; the comm band scan only over the groups outside the window,
     one-pen groups at once (Hayes 1.87 -> 1.85 s). Looked at and left:
     see "Stage 30".
  **Checks (final build): 31 sessions IDENTICAL to the oracle** (the 27
  of stage 29 + t_relics, t_burv, t_shofixti, t_devices), border "0 late"
  in every run, no "out of memory". Melee unchanged: dbench 36.4 fps,
  state hashes 14 e5a1c0da, 14 d3f27555, 14 d56ac72e. Details: "Stage 30".

## Next (written after this stage)

- **Next (after stage 30).** David to check in Steem: copy the new
  UQM.PAK with UQM.PRG; the sigil at start-up (smooth spin, no tearing, the
  text blue -> white, then UQM's splash), a conversation, an orbit. Then:
  1. Hyperspace (~470k cycles a frame in real play, ~17 fps; its pacing
     keeps the game speed): the battle's lazy star layers were tried
     there (stage 30, see "Stage 30": pixel-identical, no gain - nearly
     every HQ star is in view, nothing to cull). What is left is the
     BLiTTER's time for the star stamps (~70k), abatch (~41k), the
     window's erase from its copy (acopy_rects ~33k).
  2. Orbit entry (~3.0-3.5 s with the pack): ap_shade_row 0.5-0.75 s, the
     palette fit 0.3-0.4 s, adither 0.33 s (as stage 29's list).
  3. Conversation start (~1.65-1.85 s): spread out - malloc (~900 calls,
     ~1600 cycles each), 96 alien frames (~38k cycles each: two mallocs,
     a 768-byte palette compare, the pack lookup), cb / font work.
  4. The last battle (~13.7 fps); more sessions (the Utwig / Supox Ultron
     story, the Talking Pet at the Umgah, the Syreen vault).

## Details: Stage 30 (the publishing sigil, t_relics / t_burv / t_shofixti / t_devices, view changes)
- **The sigil** (tools/mksigil.py, atari/asigil.c, amisc.s `asigil_copy`;
  starcon.c calls `atari_sigil_start` before initAudio / LoadKernel and
  `atari_sigil_finish` before SplashScreen):
  * mksigil: the GIF's frames on black (alpha), cropped to the union box,
    LANCZOS to 140 x 113 (height / 1.2: ST pixels are tall, as Iron
    Seed's 137 x 110); 14 gold shades = a 1-D k-means on luminance, each
    the mean colour of its cluster in 4-bit STE steps; a pixel's pen =
    nearest luminance (+0.15 x the RGB distance), near-black -> pen 0.
    Pen 1 = the text (slides.fon glyphs, coverage (2r + 4g + b) / 7 >= 128,
    each advance = the glyph's width as font.c; its TRACED outline is
    black on black, left out). Box 10 groups at x 80 (logo centred at
    x 90), y 46; text 207 x 13 at y 181. Each frame stored as its own box
    joined with the previous frame's (the copy clears what that one
    left): 388 KB for 60 frames (the full box would be 562 KB). Format in
    mksigil.py's docstring.
  * Playback: `hw_vbl_hook` (called by hw.s's VBL after the sound fill):
    one frame a VBL into the screen on display (`hw_shown`), by
    `asigil_copy` (an unrolled move.l row entered by a jump: ~5 cycles a
    byte; the C loop made the kernel load 9.5 s instead of 6.1). Palette:
    gold level 0..16 over 25 VBLs, the text black -> (0,6,15) -> white
    (4-bit levels) from VBL 40, written to hw_pal_shadow only when it
    moves. `atari_sigil_finish` waits for VBL 230 (4.6 s), fades 25 VBLs,
    takes the hook off, clears the screen, frees the data. The splash
    then fades from black as before.
  * Heap: `sg_low_alloc` - a filler of (largest free block - the data's
    chunk) first (malloc splits a block's top end off), so the data takes
    the rest: the block's bottom, exactly; the filler is freed at once.
    Everything LoadKernel allocates lands where it would without the
    sigil, and the freed data joins the big block again. The frame table
    lives in the same block (no BSS, no second malloc). Checked: "heap at
    melee menu" 917 KB / 917 KB with SIGIL.TST and without.
  * Skipped when `*.TST` (atari_flag_glob) or AUTOPLAY.TXT is there,
    unless SIGIL.TST; NOSIGIL.TST always. UQM.LOG: "sigil: 60 frames, N
    bytes", "sigil: shown N VBLs (N while the kernel loaded)"; an older
    UQM.PAK: "sigil: not in UQM.PAK".
  * Hatari recipe for shots at several VBLs (all breakpoints in one file;
    a breakpoint set from another's file, or one without `:trace`, drops
    into the debugger): `b VBL = N :quiet :trace :once :file shotN.ini`
    per shot, each file one `screenshot PATH`; `--parse` the list.
- **atari_canvas_points** (agfx.c; oval.c `oval_emit`): the 4 points
  DrawOval hands over per quadrant batch go to the canvas in one call
  (KD, the mode test, the clip and the pen once). NOPTRUN.TST (or
  NOCPOINT.TST) = one at a time; t_comm's 9 shots identical.
- **cb_scan** (agfx.c): the groups with columns outside the window are
  listed once (a row looked at all 20 before), a group whose four plane
  words are each 0 or $ffff is one pen. CBLOG.TST "scan check same".
- **Autoplay** (both builds; oracle commits "Stage 30: autoplay land - an
  energy/bio pick-up with a report counts", "Stage 30: autoplay cheat gs
  - the devices' ON_SHIP states (t_devices)"): `land energy|bio N ...`
  counts a modal wait (a report) as a pick-up; the sessions that land
  (s03, s05, t_report, t_lander) end their `land` at the same frame (the
  log line says "count reached" instead of "nothing to fetch"). **When
  copying autoplay.c to the oracle tree, keep its oracle-only `surfdump`
  command** (the master file has none): patch, do not overwrite.
- **Session recipes learnt**: the Orz patrol the Androsynth system's
  neighbourhood - leaving it meets them (a conversation, then a battle;
  a second group right after); Tanaka (Shofixti, sys_loc 6 = planet 5's
  system: `ipgo 5` then `ipgo ship`) talks at once and fights; the
  Burvixese system: `ipgo out` keeps flying into planet 0's view (ended
  the session there); the Rainbow World at 4681,916 has a random NPC
  group (race 16) on the way in; the Ur-Quan wreck's planet: "Planet VI"
  of Alpha Pavonis was reached by `ipgo 6` but had no energy node - not
  chased. The Devices list (IP menu -> Manifest (1 down) -> Devices (1
  down)) shows 5 rows; `press down N` holds the key N frames (one step),
  so page with repeated lines. AP_TRACE=1 on the oracle logs every IP
  group ("ipgroup race R ... sys_loc S").
- **Looked at, not changed**: conversation start (Hayes, 1.56 s profiled):
  atari_comm_begin 0.19 s, malloc 0.17 s (910 calls, ~1600 cycles each:
  the walk over ~20 free blocks), afill 0.1 s, the alien frames' palette
  compares 0.08 s (768 bytes a frame by longs - the volume), memcpy 0.18 s
  (pack_read's window copies: even, movem - the volume). Hyperspace (200
  frames of t_hyper, 568k cycles a frame with autoplay's ~95k):
  astamp_core 70k (mostly BLiTTER time; hyperstars frames are 5 x 5 to
  63 x 57), abatch 41k, acopy_rects 33k, star_project 30k, apoints 27k,
  arena_erase 20k, MoveGalaxy 16k, WrapStarBlock 12.5k (see Next).
- **Tried and reverted: the lazy star layers in HQ space** (galaxy.c:
  the battle's offsets instead of WrapStarBlock also in hyperspace;
  frame.c atari_stars_draw: a window over every frame of the stars'
  drawable, each hit drawn with its own frame). t_hyper's 9 shots
  pixel-identical to the old path, but 71.7 -> 71.8 ms a frame: in HQ
  nearly every star is in view, so the per-star listing and sorting cost
  what WrapStarBlock, star_project and apoints did. Not kept.
- Test hooks (stage 30): SIGIL.TST, NOSIGIL.TST, NOPTRUN.TST.
- **Checks**: the build before the device cheats: 30 sessions (stage
  29's 27 + t_relics, t_burv, t_shofixti) IDENTICAL, border switch 50-50
  / 0 late, no "out of memory", s03's save byte-identical to the
  oracle's; the final build (autoplay.c's cheat table only) again on s01,
  s03, t_chmmr, t_comm, t_genocide, t_devices, t_relics: IDENTICAL.
  dbench 36.4 fps, the hashes unchanged.
