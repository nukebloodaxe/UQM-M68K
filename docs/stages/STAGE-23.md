# Stage 23

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 23 (17 Nov 2026): the far end of the game, reached by script -
  QuasiSpace, the Sa-Matra, the ending.** Aim: everything in place for
  full play. Sessions can now start deep in the game (autoplay `cheat`),
  and the first three such sessions found five faults, four fixed:
  1. **Autoplay `cheat`** (autoplay.c `ap_cheat`, both builds): ru / fuel /
     crew / bio / landers N, `gs NAME V` (a table of game states), `pos X Y`
     (hyperspace place), `equip`, `ally RACE`, `escort RACE N`, `win` (the
     next battle is won at once), `nonpc` (the fleet met has no ships),
     `victory 1` (the game is won: the ending starts). New sessions (all
     from s03's save): **s10_quasi** (Portal Spawner from the Devices menu
     -> QuasiSpace -> the Arilou homeworld and conversation -> a portal back
     to hyperspace -> a fleet met), **s11_samatra** (Sa-Matra's system, the
     Ur-Quan's last words, the Sa-Matra conversation, the last battle),
     **s12_victory** (the same, won: ending, outtakes, credits, main menu;
     79 000 frames - oracle only so far), **t_victory** (straight to the
     ending: 7 shots; 17 000 frames, ~7 min on the STE).
  2. **The ending did not work on the STE: fixed.** Its first sequence
     draws the flagship turned and scaled for 125 frames (intro.c DRAW SIS):
     RotateFrame made an RGB canvas per angle (4 bytes a pixel: "out of
     memory: rgb 132x254", so no ship at all) and each frame took 10-14 s.
     Now `atari_rotozoom` (agfx.c): the ship once as bytes of pens, turned
     and scaled in one fixed-point pass into an IDX frame of pens; RESTBG
     puts back only the box the last ship covered (the PC copies 320 x 200
     and then draws: on a screen on display that flickers); a frame the STE
     is late for is skipped (real time only, never two running). t_victory:
     IDENTICAL to the oracle, the whole presentation 175 s of machine time
     for 16 900 frames, longest frame 5.5 s (the explosion's first frames -
     see Next). `NORZ.TST` = the old way.
  3. **The ending's final slides in their own colours**: ending-001..005
     are SCREEN_PICS (tools/scrpal.py) - **the tar's UQM.PAK is rebuilt**.
     Not yet seen in real time (autoplay shots use the top palette only).
  4. **Text that did not show** (agfx.c `atari_text_begin_on`): the status
     panel's **date** (dark green on green) and "CAPTAIN" (blue on blue)
     had the pen of their background - the date was never visible. A
     string whose box already has its pen at every sampled point (12
     points) takes the nearest other pen. Not in comm bands or over
     picture palettes. `NOTXTCON.TST` = off.
  5. **QuasiSpace: the flagship was all but invisible** (greens on bright
     green, and the 16 pens have two greens). While in QuasiSpace colormap
     pens come from a steeper green curve (cmap_pens, `atari_quasi`):
     bright -> the background's pen, then dark green, then black.
     `NOQUASI.TST` = off.
  6. **"out of memory: image 243x227"** (known issue 8c, now seen at every
     hyperspace encounter late in a session: no star background behind the
     fleet): the loader read the file whole and then copied it - two 55 KB
     blocks. Plain AIMGs of 8 KB+ are read straight into their index array
     (auio.c `auio_pack_locate` / `auio_pack_read`). `NOISTRM.TST` = old.
  7. **Open: the last battle runs out of memory** (s11 on the STE, before
     item 6's fix: "Couldn't get cel data for base/ships/flagship/
     blaster-sml.ani" - the battle is abandoned, back to the main menu).
     476 KB free / largest block 101 KB when the Sa-Matra's graphics load,
     inside its solar system (whose graphics stay loaded: 254 KB free in
     that system's flight, 479 in Sol's). See Next, item 1.
  **Checks:** see the end of this entry in "Stage 23" below.

## Next (written after this stage)

- **Next (after stage 23) - the list for full play.** David to check in
  Steem: the status panel's date and "CAPTAIN"; a hyperspace encounter's
  star background; and, with `t_victory.txt` copied next to UQM.PRG as
  AUTOPLAY.TXT *without its `vtime` line* (or by playing there): the
  ending - the flagship's approach, the explosion, the final slides'
  colours, the outtakes. Then, in order:
  1. **The last battle's memory** (stage 23 item 7): run s11 with
     `FLAGS=MEMMAP.TST` (tools/memmap.sh on its UQM.LOG: who holds the heap
     at "battle start" and "comm end"). Candidates: the solar system's
     graphics during IN_LAST_BATTLE (free them: the game never returns to
     that system), the lander's graphics loaded at system entry (load at
     the first landing: also -0.3 s per system), the 120 KB planet pool
     idle outside orbit (lend it to the battle's loader), the indexed
     copies of battle sprites that have planar caches (410 KB). Then a
     `fight`-like helper for the Sa-Matra (shoot the generators, then
     ram): s11's `fight` loses in ~700 frames (the oracle's run; it ends at
     the main menu, which is the defeat path - also worth a shot).
  2. **s12_victory on the STE** (79 000 frames: ~40 min; needs item 1) and
     the **outtakes**: the comm window sits at y = 5 for them (credits.c
     CommWndRect) - the autoplay shot of the first outtake looked wrong
     below the alien picture (a blue block; shots show no raster bands, so
     take real-time shots: tools/autoplay/rtburst.sh with a script without
     `vtime`). Check cb_scan / the band lines follow the moved window.
  3. **The ending's explosion** (victory2: 239 unscaled draws of up to
     160 x 165 pictures, each a c2p + CPU blit on the screen on display):
     frames of 1-5.5 s. Pre-convert the .ani at its load (PLN1 in the pack
     for cutscene/ending), and the first sequence's flagship: ~0.4 s a
     frame at full size (the pass ~100 cycles a pixel in C, then c2p) - an
     assembler pass straight to planar would halve it. The music of the
     three sequences is in the full sound pack only (--only leaves it out).
  4. **More cheat sessions** (each ~10 lines now; add states to `ap_cheat`'s
     table as needed): the starbase with allies (`cheat ally N` -> ships
     for sale, every module), the Melnorme trade (`cheat bio 500`, sell,
     buy fuel / technology / information), the Syreen / Chmmr / Mycon story
     planets, the Slylandro gas giant, an Ur-Quan / Kohr-Ah battle group,
     Devices in orbit (Sun Device, Ultron...), the Sa-Matra with the
     Ur-Quan *not* messed up (the guard fleets in IP), the game-over
     by date (cheat the clock: `forwardToNextEvent` in uqmdebug.c), Super
     Melee's team editor and its save / load, Setup's pages, a second save
     slot and the load screen's summary.
  5. QuasiSpace's title bar read "Earth" where the PC shows "QuasiSpace"
     and the coordinates, right after the Arilou homeworld (s10's shot
     quasi2) - the STE draws the coordinates 4 times a second (stage 17):
     see what DrawHyperCoords does on the first frame back.
  6. Speed, from stage 22's list (unchanged): a "Real Time" lander (logic
     at 35 Hz, draws skipped when behind; ~420k cycles a frame now, 230k
     needed), the take-off (~5 s), star-system entry ~5 s, view changes
     ~1 s, orbit entry ~16 s, conversation start ~4 s.
  7. The whole-file path for screen pictures (title, slides: a 130 KB file
     buffer next to the 64 KB index array - the intro is ~64 KB from
     failing, known issue 3): read the AIMG's blocks in parts like stage
     23's plain images (PLN0 / BND0 straight into their arrays).
  8. Known issues 8 (halo blit), real hardware, the palette items of
     known issue 2 (orbit view, shipyard, victory animations).

## Details: Stage 23 (cheats, the ending, QuasiSpace, text contrast, image reads)
- **Cheat sessions**: `/tmp`-free recipe: oracle `SAVES=<oracle s03
  save dir> tools/autoplay/oracle.sh S.txt OUT`; STE `SAVES=<STE s03 run>/g/
  SAVE tools/autoplay/strun.sh S.txt OUT 1800`; `apcmp.py`. Develop the
  script on the oracle (a run is ~10 s), then run the STE once. Facts:
  the hyperspace menu is DoHyperspaceMenu (cancel opens it; Manifest = 1
  down, then Devices = 1 down: DoManipulateDevices, select uses the
  device); the Portal Spawner opens QuasiSpace ~400 frames later; QuasiSpace
  portals are plandata.c's "QuasiSpace locations" (5000 +- 20 n), the
  Arilou homeworld 6134 5900 (arrival = their conversation at once);
  `hsgo` flies on through a portal's exit. Sa-Matra: star 6200 5935,
  `cheat pos 6190 5925` then `hsgo`; `ipgo 4`, `ipgo 0` reaches the
  Sa-Matra (planet 5's moon): DoSelectAction -> select = the Ur-Quan
  talk; with URQUAN_MESSED_UP + `cheat nonpc` the remnants are gone and the
  Sa-Matra's own encounter follows (select = its conversation, 5000
  frames, then DoPickBattleShip: select = the flagship). `cheat win`
  stays set until a battle uses it. The credits with outtakes cannot be
  cancelled before they have run: `press down` x14 = fastest scroll.
- **atari_rotozoom (src, angle, scale)** (agfx.c): src = a planar frame
  (key pen or mask = transparent -> 16); result = an IDX frame (palette =
  the 16 pens + transparent 16, `atari_frame_make_idx` penidx) with the hot
  spot at the turned centre; the last (angle, scale) is kept, so the 40
  frames at 256 / 270 are blits only. intro.c: `ste_last_sis` (the ship's
  box on the screen), `ste_bg_pending`, `ste_pres_skip`;
  `atari_rotozoom_free` at the presentation's end. Angle sign: intro.c
  passes -angle as it does to RotateFrame (checked against the oracle's
  shot mid-turn).
- **Text contrast**: font.c sets `atari_text_box` (the string's box) for
  screen text; `atari_stat_txtcon` counts the strings moved to another
  pen.
- **Image reads**: TFB_DrawCanvas_LoadFromFile -> header + palette into a
  780-byte static buffer, `aimg_stream_at` = the pack offset;
  atari_canvas_from_aimg then reads the indices itself. Only when the
  file is exactly header + palette + w x h (no PLN0 / PLN1 / BND0).
- Test hooks (stage 23): NORZ.TST, NOTXTCON.TST, NOQUASI.TST, NOISTRM.TST.
- **Checks (final build):** s01-s10 IDENTICAL on the STE and the
  oracle (s03's save byte-identical; every run: border switch 50-50, 0
  late; s08's first oracle run died in the oracle's known sound race
  after a load - re-run, identical); t_victory IDENTICAL; s11 differs at
  the last battle (the open memory fault: the STE never reaches DoBattle);
  dbench state hashes unchanged (14 e5a1c0da, 14 d3f27555, 14 d56ac72e),
  36.3 fps. Shots: eval/stage23_ending.png (oracle above, STE below:
  flagship approach x2, explosion x2, final slides x2 - these two in the
  top band's palette only - and the first outtake),
  eval/stage23_quasi.png (QuasiSpace x2, an encounter, after the fixes).
  Environment note: a fresh container needs ~25 min for gcc
  (tc/build-gcc.sh), then `ln -s <tree> /home/claude/uqm-ste` (tools
  have that path), the ROM at /home/claude/rom/tos162us.img, and
  `git -C port worktree prune` before tools/autoplay/build-oracle.sh.
