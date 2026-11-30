# Stage 22

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 22 (15 Nov 2026): David's Steem findings after stage 21.** The
  main menu, conversation start, Sol and Luna (stage 21's work): all
  functional. **Bug: Luna's moonbase - the report's text never appeared**
  (the lower window stayed as it was, the game seemed stuck; Esc / Shift
  got off the moon).
  1. **Cause:** the lander's frame (lander.c ScrollPlanetSide) draws into
     the arena's back buffer between `atari_arena_begin` and
     `atari_arena_end`, and the collision check that picks up an energy
     node runs inside that block: `GenerateDefault_pickupEnergy` ->
     `runLanderReport` -> `DoDiscoveryReport`. The PC unbatches there, so
     its characters reach the screen one by one; on the STE every
     character went into a back buffer that is not on display, and the
     saved picture was put back before the frame was ever flipped. The
     report was waiting for a key at "(MORE)" all along.
  2. **Fix:** `atari_arena_suspend` / `atari_arena_resume` (agfx.c) around
     the report (report.c, `#ifdef __ATARI__`): suspend flips the frame
     drawn so far and draws go to the screen on display (marked for the
     other buffers like any draw outside the arena); resume starts a new
     arena frame with its back buffer copied from the screen, so the rest
     of the lander's frame finishes over what is shown. Outside an arena
     (the Chmmr starbase report from orbit) nothing changes. Every
     discovery report (moonbase, Fwiffo, ruins, artifacts, the gen*.c
     `landerReport` / `landerReportCycle` callers) goes through
     DoDiscoveryReport. `NOREPFIX.TST` = stage 21's way.
  3. **Test:** autoplay's `land KIND N MAX HOLD [SHOT]` holds every key up
     for HOLD modal frames (the report types out as for a player) and
     takes SHOT at the end (before: Select every other frame - the report
     drew all at once and nothing showed the bug). New session
     `tools/autoplay/t_report.txt` (s03 to the moonbase, shot `report1`
     after 120 frames, then `moonbase` / `mbback`). eval/stage22_report.png:
     top NOREPFIX (the lander view, nothing in the window), bottom the fix
     ("REPORT FROM SURFACE", "WE" typing); eval/stage22_report_page.png:
     the full first page with "(MORE)" (HOLD 1500).
  4. Looks as on the PC: the PC font's effect frame is blue
     (lander/fonteffect: rows 212 / 252 blue), so the blue text is right.
     The PC's cell grid behind the characters (nav/orbitbackground-021,
     5x5 of (0,0,49)) has no pen near it among the lander screen's 16
     colours: it shows black.
  5. **The lander ~1.5x faster: 86.7 -> 57 ms a frame** (s01's lander,
     Hatari 8 MHz; the PC runs it at 35 frames a second, ~28.6 ms, and
     the lander's world is frame-driven: it ran at ~40% of the PC's
     speed, now ~50%). Profiled (`tools/profap.sh` ScrollPlanetSide
     60 -> 260): 670k cycles a frame -> 422k.
     a. **The scan map's draw memo** (stage 17, frame.c) replayed every
        entry of the map's list at every frame: the cursor's flash dirties
        a 9 x 9 box and each replay went through all ~21 stamps (~274k),
        and any blip that crawled a pixel (the lifeforms) redrew the whole
        map and every blip (~220k). Now entries outside the replay's clip
        are skipped, and a list of the old length with some entries moved
        is replayed only in each changed entry's old + new box (one box
        when they touch) and the dirty box - when the list starts with
        something that covers the panel (a clear, or the map). Boxes are
        made once a frame (`memo_bx`). The hyperspace radar (also a memo)
        gets the same.
     b. `savePlanetLocationImage` ran every lander frame (a drawable made,
        the screen copied into it, the old one freed: ~65k) for an image
        nothing used (only the site picker restores it, after its own
        save): skipped in RedrawSurfaceScan's lander path.
     c. `async_rows` 100k -> 12k a frame (fewer rows marked by the
        replays).
     Not changed: the surface blit (~105k, BLiTTER copy of the window
     every frame - inherent to the scroll), collisions ~50k, autoplay's
     own input ~60k (real play is cheaper). **BLTTIME.TST** measured the
     BLiTTER against the CPU for small masked blits: the BLiTTER wins from
     9 x 4 up (500 blits: 9x4 43/47 ticks, 9x9 50/72, 12x16 69/119), so
     `blt_core_min` stays 3.
  6. **Bug found on the way (own, since stage 11): the lander's cargo
     gauge showed only some of its ticks** - `FillLanderHold` draws each
     tick from the collision check, inside the arena frame, so into one
     back buffer of three (it flickered in play; a full hold showed a
     patchy bar). `mark` now sends draws made during an arena frame
     outside the arena's window to every buffer after the flip, like any
     draw on the screen (agfx.c `out_rows`). s03's lander shots: the full
     red bar now (stage 21: scattered ticks).
  **Checks:** s03, s05 (Fwiffo's report), s08, s09 IDENTICAL between the
  stage-21 PRG and this one (s03's save byte-identical; border switch
  50-50, 0 late in all; s03's only pixel differences are the cargo gauge,
  item 6); t_report with and without NOREPFIX identical dumps; new
  sessions **t_lander** (10 pick-up steps, a shot after each), **t_edge**
  (the lander thrusting for 900 frames) and **t_hyper** (8 radar shots in
  hyperspace, from s03's save) pixel-identical and dump-identical between
  the stage-21 ways (NOMEMOSKIP NOMEMOBOX NOARENAOUT NOLOCSAVE) and the
  new; dbench state hashes unchanged (14 e5a1c0da, 14 d3f27555,
  14 d56ac72e), 36.3 fps.

## Next (written after this stage)

- Next (after stage 22): David to check in Steem: Luna's moonbase report
  (types out letter by letter with a click, "(MORE)" waits for a key, the
  lander view comes back after the last page); the lander's speed and
  its cargo gauge (no flicker). Then: the lander further (35 Hz needs
  ~230k cycles a frame, it is ~420k: a "Real Time" lander as in battle -
  logic at 35 Hz, draws skipped when behind - would give the PC's speed;
  or cheaper replays: one memo replay costs ~29k, ~2.4 a frame), the
  take-off (~5 s of work: 31 take-off frames at ~83 ms + AnimateLaunch's
  sphere frames 1.4 s), and stage 21's list above (star-system entry,
  view changes, orbit entry ~18 s, conversation start, ...).

## Details: Stage 22 (discovery report, lander speed, cargo ticks)
- **Arena suspend / resume** (agfx.c `atari_arena_suspend`,
  `atari_arena_resume`): suspend = atari_arena_end + wait for the flip
  (returns 0 outside an arena frame); resume = atari_arena_begin + the new
  back buffer memcpy'd from the front (160 x 240 bytes) so the rest of the
  frame finishes over what is shown. Used by DoDiscoveryReport only.
- **Draw memo** (frame.c): `memo_play_at` skips entries whose box misses
  the clip (`memo_box`: point 1 x 1, rect w x h, stamp = GetFrameRect);
  `memo_boxes` (called by atari_memo_end when the list has the old length
  but differs): entry 0 must be a clear or equal to last time and cover
  the context's clip; a changed clear, or more than 12 changed entries ->
  full redraw. Replays write each box as the context's clip
  (SetContextClipRect) with the box corner as the drawing offset, like the
  dirty-box replay. `atari_memo_moves` counts them.
- **Out-of-window arena draws** (agfx.c `mark`, `out_rows`, merged into
  `sync_rows` in atari_arena_end after the flip). The window is the
  group-aligned aw box (the lander's: the battle default 0..256 x 0..240
  unless its edge fill set another), so the right-hand panels (x >= 256)
  count as outside.
- **Autoplay**: `land KIND N MAX HOLD [SHOT]` (see stage 22 above).
- Test hooks (stage 22): NOREPFIX.TST (the report inside the arena, i.e.
  invisible), NOMEMOSKIP.TST (replays without the skip; also turns off the
  box replay), NOMEMOBOX.TST, NOARENAOUT.TST, NOLOCSAVE.TST; BLTTIME.TST
  has 12 sizes now.
